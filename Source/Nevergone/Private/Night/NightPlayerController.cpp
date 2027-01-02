// Copyright Xyzto Works

#include "Night/NightPlayerController.h"

#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"
#include "Characters/PlayerControllers/CommonControls.h"
#include "Cycle/CycleMenu.h"
#include "Interface/MenuHostComponent.h"
#include "Night/NightAudio.h"
#include "Night/NightBarrier.h"
#include "Night/NightBot.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightSurvivorComponent.h"
#include "Nevergone.h"
#include "Weapons/WeaponDefinition.h"

#include "Camera/CameraComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"

namespace
{
	// Interact held this long is a repair and not a tap.
	constexpr float HoldSeconds = 0.22f;

	// The highest the view goes with nothing else to stop it.
	constexpr float HighestLook = 80.0f;

	// The gun is never turned to meet the lens nearer than this: it would point
	// at the floor.
	constexpr float NearestAim = 500.0f;
}

ANightPlayerController::ANightPlayerController()
{
	bAutoManageActiveCameraTarget = false;

	Host = CreateDefaultSubobject<UMenuHostComponent>(TEXT("Host"));
	Host->bPausesWorld = true;
}

ANightGameMode* ANightPlayerController::GetMode() const
{
	return ANightGameMode::Get(this);
}

UExplorationModeComponent* ANightPlayerController::GetExploration() const
{
	return GetPawn() ? GetPawn()->FindComponentByClass<UExplorationModeComponent>() : nullptr;
}

bool ANightPlayerController::CanPlay() const
{
	return Controlled && Controlled->CanAct() && GetMode() && !GetMode()->IsOver() && !IsPaused() && !Host->IsOpen();
}

// ---------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------

void ANightPlayerController::BuildActions()
{
	if (NightContext)
	{
		return;
	}

	NightContext = NewObject<UInputMappingContext>(this, TEXT("NightContext"));

	auto Add = [&](const TCHAR* Name, std::initializer_list<FKey> Keys)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);

		Action->ValueType = EInputActionValueType::Boolean;

		for (const FKey& Key : Keys)
		{
			NightContext->MapKey(Action, Key);
		}

		Actions.Add(Name, Action);
	};

	Add(TEXT("Fire"), { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger });
	Add(TEXT("Aim"), { EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger });
	Add(TEXT("Reload"), { EKeys::R, EKeys::Gamepad_FaceButton_Right });
	Add(TEXT("Swap"), { EKeys::Q, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::Gamepad_FaceButton_Top });
	Add(TEXT("Next"), { EKeys::Tab, EKeys::Gamepad_RightShoulder });
	Add(TEXT("One"), { EKeys::One, EKeys::Gamepad_DPad_Left });
	Add(TEXT("Two"), { EKeys::Two, EKeys::Gamepad_DPad_Up });
	Add(TEXT("Three"), { EKeys::Three, EKeys::Gamepad_DPad_Right });
	Add(TEXT("Four"), { EKeys::Four, EKeys::Gamepad_DPad_Down });
	Add(TEXT("Five"), { EKeys::Five });
	Add(TEXT("Six"), { EKeys::Six });
	Add(TEXT("Order"), { EKeys::C, EKeys::MiddleMouseButton, EKeys::Gamepad_LeftShoulder });
}

void ANightPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);

	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());

	if (!Input || !Subsystem)
	{
		return;
	}

	BuildActions();

	PauseContext = CommonControls::MakePauseContext(*this);

	Subsystem->AddMappingContext(CommonControls::GetContext(), 0);
	Subsystem->AddMappingContext(PauseContext, 0);

	// Above the common ones, for the keys the old game still has in them.
	Subsystem->AddMappingContext(NightContext, 10);

	Input->BindAction(CommonControls::Find(TEXT("IA_Move")), ETriggerEvent::Triggered, this, &ANightPlayerController::OnMove);
	Input->BindAction(CommonControls::Find(TEXT("IA_MouseLook")), ETriggerEvent::Triggered, this, &ANightPlayerController::OnLook);

	auto Held = [&](const UInputAction* Action, void (ANightPlayerController::*Function)(bool))
	{
		Input->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Function](const FInputActionValue&) { (this->*Function)(true); });
		Input->BindActionValueLambda(Action, ETriggerEvent::Completed, [this, Function](const FInputActionValue&) { (this->*Function)(false); });
		Input->BindActionValueLambda(Action, ETriggerEvent::Canceled, [this, Function](const FInputActionValue&) { (this->*Function)(false); });
	};

	Held(CommonControls::Find(TEXT("IA_Sprint")), &ANightPlayerController::Input_Sprint);
	Held(CommonControls::Find(TEXT("IA_Crouch")), &ANightPlayerController::Input_Crouch);
	Held(CommonControls::Find(TEXT("IA_Jump")), &ANightPlayerController::Input_Jump);
	Held(Actions[TEXT("Fire")], &ANightPlayerController::Input_Trigger);
	Held(Actions[TEXT("Aim")], &ANightPlayerController::Input_Aim);
	Held(CommonControls::Find(TEXT("IA_Interact")), &ANightPlayerController::Input_Interact);
	Held(Actions[TEXT("Order")], &ANightPlayerController::Input_Order);

	auto Pressed = [&](FName Action, TFunction<void()> Function)
	{
		Input->BindActionValueLambda(Actions[Action], ETriggerEvent::Started, [Function](const FInputActionValue&) { Function(); });
	};

	Pressed(TEXT("Reload"), [this]() { Input_Reload(); });
	Pressed(TEXT("Swap"), [this]() { Input_Swap(); });
	Pressed(TEXT("Next"), [this]() { Input_NextSurvivor(); });
	Pressed(TEXT("One"), [this]() { Input_Survivor(0); });
	Pressed(TEXT("Two"), [this]() { Input_Survivor(1); });
	Pressed(TEXT("Three"), [this]() { Input_Survivor(2); });
	Pressed(TEXT("Four"), [this]() { Input_Survivor(3); });
	Pressed(TEXT("Five"), [this]() { Input_Survivor(4); });
	Pressed(TEXT("Six"), [this]() { Input_Survivor(5); });
	Input->BindActionValueLambda(CommonControls::Find(TEXT("IA_Pause")), ETriggerEvent::Started, [this](const FInputActionValue&) { Input_Pause(); });
}

void ANightPlayerController::BeginPlay()
{
	Super::BeginPlay();

	SetInputMode(FInputModeGameOnly());

	SetShowMouseCursor(false);

	ANightGameMode* Mode = GetMode();

	if (!Mode)
	{
		return;
	}

	if (UCycleMenu* Menu = Host->GetMenu())
	{
		const auto Tell = [Menu](const FText& Keyboard, const FText& Gamepad, const FText& Does) { Menu->Controls.Add({ Keyboard, Gamepad, Does }); };
		const auto Hold = [](const FText& Key) { return FText::Format(NSLOCTEXT("Night", "HoldKey", "Hold {0}"), Key); };

		Tell(NSLOCTEXT("Night", "KeyMouse", "Mouse"), INVTEXT("RT  LT"), NSLOCTEXT("Night", "HelpShoot", "Shoot, aim"));
		Tell(INVTEXT("R"), INVTEXT("B"), NSLOCTEXT("Night", "HelpReload", "Reload"));
		Tell(INVTEXT("Q"), INVTEXT("Y"), NSLOCTEXT("Night", "HelpSwap", "Change weapon"));
		Tell(INVTEXT("Tab  1-6"), INVTEXT("RB  D-pad"), NSLOCTEXT("Night", "HelpSwitch", "Change survivor"));
		Tell(INVTEXT("E"), INVTEXT("X"), NSLOCTEXT("Night", "HelpUse", "Use"));
		Tell(Hold(INVTEXT("E")), Hold(INVTEXT("X")), NSLOCTEXT("Night", "HelpRepair", "Repair"));
		Tell(Hold(INVTEXT("C")), Hold(INVTEXT("LB")), NSLOCTEXT("Night", "HelpOrder", "Order"));
		Tell(INVTEXT("Shift"), INVTEXT("L3"), NSLOCTEXT("Night", "HelpRun", "Run"));
		Tell(INVTEXT("Ctrl"), INVTEXT("R3"), NSLOCTEXT("Night", "HelpCrouch", "Crouch"));
		Tell(NSLOCTEXT("Night", "KeySpace", "Space"), INVTEXT("A"), NSLOCTEXT("Night", "HelpJump", "Jump"));

		Menu->OnScreen.AddUObject(this, &ANightPlayerController::LetGo);
		Menu->OnNight.BindWeakLambda(this, [this]() { GetMode()->RestartNight(); });
	}

	Mode->OnHelpless.AddUObject(this, &ANightPlayerController::HandleHelpless);
	Mode->OnOrderEnded.AddUObject(this, &ANightPlayerController::HandleOrderEnded);

	if (Mode->GetCommandLine().Scenario == TEXT("Bot") && Mode->GetSetup().bWaves)
	{
		UNightBotComponent* Bot = NewObject<UNightBotComponent>(this, TEXT("NightBot"));

		Bot->RegisterComponent();
	}
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

bool ANightPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	Host->NoteDevice(Params);

	return Host->HandleKey(Params) || Super::InputKey(Params);
}

void ANightPlayerController::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();

	Input_Move(Axis.X, Axis.Y);
}

void ANightPlayerController::OnLook(const FInputActionValue& Value)
{
	Look.Read(*this);
}

void ANightPlayerController::PostProcessInput(const float DeltaTime, const bool bGamePaused)
{
	Super::PostProcessInput(DeltaTime, bGamePaused);

	if (bGamePaused || IsLookInputIgnored())
	{
		Look.Clear();

		return;
	}

	const FVector2D Wanted = Look.Take(DeltaTime, Controlled && Controlled->IsAiming());

	if (!Wanted.IsZero())
	{
		Input_Look(Wanted.X, Wanted.Y);
	}

	if (const ANightGameMode* Mode = GetMode())
	{
		const UNightConfig* Config = Mode->GetConfig();

		FVector2D Kick = Recoil.Take(DeltaTime, Config->RecoilRise, Config->RecoilReturn);

		// Looking almost straight up, or as high as the fixed gun goes, there is
		// less room for it, and as much less to come back.
		const double Highest = Controlled && Controlled->GetMounted() ? Config->TurretHighest : HighestLook;

		const double Room = FMath::Max(0.0, Highest - FRotator::NormalizeAxis(GetControlRotation().Pitch + RotationInput.Pitch));

		if (Kick.Y > Room)
		{
			Recoil.Forgive(FVector2D(0.0, Kick.Y - Room));

			Kick.Y = Room;
		}

		Turn(Kick);
	}
}

void ANightPlayerController::Input_Move(float Right, float Forward)
{
	if (!CanPlay() || Controlled->IsRepairing())
	{
		return;
	}

	// Walking away is how the fixed gun is left without thinking about it.
	if (Controlled->GetMounted())
	{
		if (Forward < -0.6f)
		{
			Controlled->Dismount();
		}

		return;
	}

	// Straight to the body: there is no taking cover at night.
	if (ANevergoneCharacter* Body = Cast<ANevergoneCharacter>(GetPawn()))
	{
		Body->DoMove(Right, Forward);
	}
}

void ANightPlayerController::Input_Look(float Yaw, float Pitch)
{
	if (IsPaused())
	{
		return;
	}

	Recoil.Correct(FVector2D(Yaw, Pitch));

	Turn(FVector2D(Yaw, Pitch));
}

void ANightPlayerController::Turn(const FVector2D& Degrees)
{
	// Not through AddYawInput: the project scales that by the engine's old 2.5.
	RotationInput.Yaw += Degrees.X;
	RotationInput.Pitch += Degrees.Y;
}

void ANightPlayerController::Input_Sprint(bool bHeld)
{
	if (UExplorationModeComponent* Exploration = GetExploration())
	{
		bHeld && CanPlay() ? Exploration->Input_SprintPressed() : Exploration->Input_SprintReleased();
	}
}

void ANightPlayerController::Input_Crouch(bool bHeld)
{
	if (UExplorationModeComponent* Exploration = GetExploration(); Exploration && (!bHeld || CanPlay()))
	{
		bHeld ? Exploration->Input_CrouchPressed() : Exploration->Input_CrouchReleased();
	}
}

void ANightPlayerController::Input_Jump(bool bHeld)
{
	if (UExplorationModeComponent* Exploration = GetExploration(); Exploration && CanPlay() && !Controlled->GetMounted())
	{
		bHeld ? Exploration->Input_JumpStart() : Exploration->Input_JumpStop();
	}
}

void ANightPlayerController::Input_Trigger(bool bHeld)
{
	if (Controlled)
	{
		Controlled->SetTrigger(bHeld && CanPlay());
	}
}

void ANightPlayerController::Input_Aim(bool bHeld)
{
	if (Controlled)
	{
		Controlled->SetAiming(bHeld && CanPlay());
	}
}

void ANightPlayerController::Input_Reload()
{
	if (CanPlay())
	{
		Controlled->Reload();
	}
}

void ANightPlayerController::Input_Swap()
{
	if (CanPlay())
	{
		Controlled->SwapWeapon();
	}
}

void ANightPlayerController::LetGo(ECycleScreen Screen)
{
	if (Screen == ECycleScreen::None)
	{
		return;
	}

	InteractHeld = -1.0f;
	bOrdering = false;

	Input_Sprint(false);
	Input_Crouch(false);

	if (Controlled)
	{
		Controlled->ReleaseCommands();
	}
}

void ANightPlayerController::Input_Interact(bool bHeld)
{
	if (!CanPlay())
	{
		InteractHeld = -1.0f;

		return;
	}

	if (bHeld)
	{
		InteractHeld = 0.0f;

		return;
	}

	// Let go before it became a repair: a tap.
	if (InteractHeld >= 0.0f && InteractHeld < HoldSeconds)
	{
		Controlled->Interact();
	}

	InteractHeld = -1.0f;

	Controlled->SetRepairing(false);
}

void ANightPlayerController::Input_NextSurvivor()
{
	const ANightGameMode* Mode = GetMode();

	if (!Mode || Mode->IsOver() || IsPaused())
	{
		return;
	}

	const TArray<TObjectPtr<UNightSurvivorComponent>>& People = Mode->GetSurvivors();

	const int32 Current = People.IndexOfByKey(Controlled);

	for (int32 Step = 1; Step < People.Num(); ++Step)
	{
		UNightSurvivorComponent* Next = People[(Current + Step) % People.Num()];

		if (Next->CanAct())
		{
			TakeControl(Next);

			return;
		}
	}
}

void ANightPlayerController::Input_Survivor(int32 Index)
{
	const ANightGameMode* Mode = GetMode();

	if (Mode && !Mode->IsOver() && !IsPaused() && Mode->GetSurvivors().IsValidIndex(Index) && Mode->GetSurvivors()[Index]->CanAct())
	{
		TakeControl(Mode->GetSurvivors()[Index]);
	}
}

void ANightPlayerController::Input_Order(bool bHeld)
{
	if (bHeld)
	{
		bOrdering = CanPlay();

		return;
	}

	if (!bOrdering)
	{
		return;
	}

	bOrdering = false;

	if (!CanPlay())
	{
		return;
	}

	if (UNightSurvivorComponent* Who = NightOrders::Give(*GetMode(), OrderPreview, Controlled))
	{
		LastOrder = OrderPreview;
		LastExecutor = Who;
		SinceOrder = 0.0f;

		NightAudio::PlayInterface(this, GetMode()->GetConfig(), TEXT("OrderGiven"));
	}
	else
	{
		// Nothing there, nobody free or nothing to do it with: it says so.
		HandleOrderEnded(nullptr, OrderPreview, ENightOrderEnd::Impossible);
	}
}

void ANightPlayerController::HandleOrderEnded(UNightSurvivorComponent* Person, const FNightOrderTarget& Order, ENightOrderEnd End)
{
	if (GetMode()->IsOver())
	{
		return;
	}

	Notices.Add({ Order, Person, End });

	if (Notices.Num() > 3)
	{
		Notices.RemoveAt(0);
	}

	NightAudio::PlayInterface(this, GetMode()->GetConfig(), End == ENightOrderEnd::Done ? TEXT("OrderDone")
		: End == ENightOrderEnd::Cancelled ? TEXT("OrderCancelled") : TEXT("OrderImpossible"));
}

void ANightPlayerController::Input_Pause()
{
	if (GetMode() && !GetMode()->IsOver() && !Host->IsOpen())
	{
		Host->GetMenu()->Open(ECycleScreen::Pause);
	}
}

void ANightPlayerController::OpenResult()
{
	const ANightGameMode* Mode = GetMode();
	const FNightReport& Report = Mode->GetReport();

	bToldResult = true;

	TArray<FCycleTally> People;

	for (const UNightSurvivorComponent* Each : Mode->GetSurvivors())
	{
		People.Add({ Each->GetProfileSpec().Name, FText::GetEmpty(), Each->IsAlive() && Each->IsBitten(), !Each->IsAlive() });
	}

	TArray<FCycleFigure> Figures =
	{
		{ NSLOCTEXT("Night", "ResultKills", "Zombies"), FText::AsNumber(Report.Kills()) },
		{ NSLOCTEXT("Night", "ResultGrabs", "Grabs"), FText::AsNumber(Report.Grabs) },
		{ NSLOCTEXT("Night", "ResultRescues", "Rescues"), FText::AsNumber(Report.Rescues) },
		{ NSLOCTEXT("Night", "ResultPerimeter", "Barricades lost"), FText::AsNumber(Report.PerimeterLost + Report.PostBarriersLost) },
	};

	TSet<FName> Told;

	for (const UWeaponDefinition* Weapon : Mode->GetConfig()->Weapons)
	{
		bool bTold = false;

		Told.Add(Weapon->Ammo, &bTold);

		if (!bTold && Report.AmmoLeft.Contains(Weapon->Ammo))
		{
			Figures.Add({ FText::Format(NSLOCTEXT("Night", "ResultAmmo", "{0} left"), Weapon->AmmoName), FText::AsNumber(Report.AmmoLeft[Weapon->Ammo]) });
		}
	}

	Figures.Add({ NSLOCTEXT("Night", "ResultMaterial", "Material left"), FText::AsNumber(Report.MaterialLeft) });

	Host->GetMenu()->OpenNight(Report.Outcome == ENightOutcome::Victory, Mode->IsCampaign(), People, Figures);
}

// ---------------------------------------------------------------------------
// Control
// ---------------------------------------------------------------------------

void ANightPlayerController::TakeControl(UNightSurvivorComponent* Person, bool bAtOnce)
{
	if (!Person || Person == Controlled)
	{
		return;
	}

	UNightSurvivorComponent* Old = Controlled;

	if (Old)
	{
		Input_Sprint(false);

		Old->ReleaseCommands();
		Old->SetUnseen(false);

		RestoreLens(*Old);
	}

	InteractHeld = -1.0f;

	bOrdering = false;

	Controlled = Person;

	ACharacterBase* Body = Person->GetBody();

	ANightTurret* Gun = Person->GetMounted();

	// The view starts where the ally was already looking.
	const FRotator View = Gun ? Gun->ClampView(Person->GetAimDirection().Rotation()) : FRotator(0.0f, Body->GetActorRotation().Yaw, 0.0f);

	Possess(Body);

	SetControlRotation(View);

	ReadOwnLens();

	Shoulder = 0.0f;
	AtGun = 0.0f;

	if (Gun)
	{
		Gun->SetLens(View, false, 1.0f);
	}

	Look.Clear();
	Recoil.Clear();

	Person->ReleaseCommands();

	SetViewTargetWithBlend(GetOwnView(), bAtOnce ? 0.0f : GetMode()->GetConfig()->SwitchBlend, VTBlend_EaseInOut, 2.0f, true);

	SinceSwitch = 0.0f;

	if (UNightAllyComponent* Brain = UNightAllyComponent::Of(Old))
	{
		Brain->SettleAt();
	}

	if (!bAtOnce)
	{
		NightAudio::PlayInterface(this, GetMode()->GetConfig(), TEXT("Switch"));
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightPlayerController] Controls %s"), *GetNameSafe(Body));
}

void ANightPlayerController::HandleHelpless(UNightSurvivorComponent* Person)
{
	if (Person != Controlled)
	{
		return;
	}

	// Nobody plays the one being held, on the ground or turning. With no one
	// else able, the view stays.
	if (UNightSurvivorComponent* Next = GetMode()->FindNearestLiving(Person->GetFeet(), Person, true))
	{
		TakeControl(Next);

		// Turned to the one in trouble: two seconds are not enough to search.
		const FVector To = Person->GetEye() - Next->GetEye();

		SetControlRotation(FRotator(FMath::Clamp(float(To.Rotation().Pitch), -30.0f, 30.0f), To.Rotation().Yaw, 0.0f));

		Next->GetBody()->SetActorRotation(FRotator(0.0f, To.Rotation().Yaw, 0.0f));
	}
}

AActor* ANightPlayerController::GetOwnView() const
{
	if (ANightTurret* Gun = Controlled->GetMounted())
	{
		return Gun;
	}

	return Controlled->GetBody();
}

void ANightPlayerController::ReadOwnLens()
{
	const ACharacterBase* Kind = Controlled->GetBody()->GetClass()->GetDefaultObject<ACharacterBase>();

	OwnArm = Kind->GetCameraBoom()->TargetArmLength;
	OwnFov = Kind->GetFollowCamera()->FieldOfView;
}

void ANightPlayerController::RestoreLens(UNightSurvivorComponent& Person) const
{
	ACharacterBase* Body = Person.GetBody();

	Body->GetCameraBoom()->TargetArmLength = OwnArm;
	Body->GetFollowCamera()->SetFieldOfView(OwnFov);

	if (UExcursionCoverComponent* Cover = Body->FindComponentByClass<UExcursionCoverComponent>())
	{
		Cover->SetExtraShoulder(0.0f);
	}
}

void ANightPlayerController::GetAimRay(FVector& OutOrigin, FVector& OutDirection) const
{
	// From the gun's own lens, even while the view is still on its way there.
	if (const ANightTurret* Gun = Controlled ? Controlled->GetMounted() : nullptr)
	{
		OutOrigin = Gun->GetLens()->GetComponentLocation();
		OutDirection = Gun->GetLens()->GetForwardVector();

		return;
	}

	FRotator View;

	GetPlayerViewPoint(OutOrigin, View);

	OutDirection = View.Vector();

	if (const APawn* Body = GetPawn())
	{
		// From beside the body on, or a zombie between the lens and the back
		// would take the shot.
		OutOrigin += OutDirection * FMath::Max(0.0f, float((Body->GetActorLocation() - OutOrigin) | OutDirection));
	}
}

void ANightPlayerController::UpdateCamera(float DeltaTime)
{
	ACharacterBase* Body = Controlled->GetBody();

	const UNightConfig* Config = GetMode()->GetConfig();

	const ANightTurret* Gun = Controlled->GetMounted();

	AActor* Seen = GetViewTarget();

	// Taken or left since the last frame. A view that is neither of the two is
	// somebody else's, as in a photograph.
	if (Seen != GetOwnView() && (Seen == Body || Seen->IsA<ANightTurret>()))
	{
		SetViewTargetWithBlend(GetOwnView(), Config->TurretBlend, VTBlend_EaseInOut, 2.0f, true);

		Seen = GetOwnView();
	}

	AtGun = Gun && Seen == Gun ? AtGun + DeltaTime : 0.0f;

	// Half way there, or the body would vanish in front of the lens.
	Controlled->SetUnseen(AtGun > Config->TurretBlend * 0.5f);

	const bool bClose = Controlled->IsAiming() && Controlled->CanAct() && !Gun;

	USpringArmComponent* Boom = Body->GetCameraBoom();

	UCameraComponent* Lens = Body->GetFollowCamera();

	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, bClose ? Config->AimArm : OwnArm, DeltaTime, 12.0f);

	// Further over the shoulder, or the head covers what is being aimed at. The
	// walls have a say in it, so the one who keeps the camera out of them is asked.
	Shoulder = FMath::FInterpTo(Shoulder, bClose ? Config->AimShoulder : 0.0f, DeltaTime, 12.0f);

	if (UExcursionCoverComponent* Cover = Body->FindComponentByClass<UExcursionCoverComponent>())
	{
		Cover->SetExtraShoulder(Shoulder);
	}

	Lens->SetFieldOfView(FMath::FInterpTo(Lens->FieldOfView, bClose ? Config->AimFov : OwnFov, DeltaTime, 12.0f));
}

void ANightPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	ANightGameMode* Mode = GetMode();

	// Measured nights quit by themselves.
	if (Mode && Mode->IsOver() && !bToldResult && Mode->GetCommandLine().ReportPath.IsEmpty())
	{
		OpenResult();
	}

	if (!Mode || !Controlled || IsPaused())
	{
		return;
	}

	SinceOrder += DeltaTime;

	for (FNightOrderNotice& Notice : Notices)
	{
		Notice.Age += DeltaTime;
	}

	Notices.RemoveAll([](const FNightOrderNotice& Notice) { return Notice.Age > FNightOrderNotice::Seconds; });

	SinceSwitch += DeltaTime;

	// Dead, or held while nobody else could take over: the first able one.
	if (!Controlled->CanAct())
	{
		if (UNightSurvivorComponent* Next = Mode->FindNearestLiving(Controlled->GetFeet(), Controlled, true))
		{
			TakeControl(Next);
		}
	}

	if (InteractHeld >= 0.0f)
	{
		const bool bWasTap = InteractHeld < HoldSeconds;

		InteractHeld += DeltaTime;

		if (bWasTap && InteractHeld >= HoldSeconds && CanPlay())
		{
			Controlled->SetRepairing(true);
		}
	}

	ANightTurret* const Turret = Controlled->GetMounted();

	// The view stops where the gun does, or the middle of the screen would lie.
	if (Turret)
	{
		SetControlRotation(Turret->ClampView(GetControlRotation()));

		Turret->SetLens(GetControlRotation(), Controlled->IsAiming(), DeltaTime);
	}

	FVector Origin;
	FVector Direction;

	GetAimRay(Origin, Direction);

	Controlled->SetAimRay(Origin, Direction);

	if (Turret)
	{
		const FVector Point = Mode->FindAimPoint(Origin, Direction, Mode->GetConfig()->FixedGun->Spec.Range);

		Turret->PointAtSpot(Origin + Direction * FMath::Max(NearestAim, float(FVector::Dist(Origin, Point))));

		// Behind the grips, wherever they were when they took it.
		const FVector Place = Turret->GetGunnerPoint();

		ACharacterBase* Body = Controlled->GetBody();

		const FVector Here = Body->GetActorLocation();

		Body->SetActorLocation(FMath::VInterpTo(Here, FVector(Place.X, Place.Y, Here.Z), DeltaTime, 10.0f), true);
	}

	OrderPreview = bOrdering ? NightOrders::Pick(*Mode, Origin, Direction) : FNightOrderTarget();

	UpdateCamera(DeltaTime);
}
