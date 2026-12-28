// Copyright Xyzto Works

#include "Night/NightPlayerController.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"
#include "Night/NightAudio.h"
#include "Night/NightBarrier.h"
#include "Night/NightBot.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightSurvivorComponent.h"
#include "Nevergone.h"

#include "Camera/CameraComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	// Interact held this long is a repair and not a tap.
	constexpr float HoldSeconds = 0.22f;

	TSoftObjectPtr<UInputAction> ExplorationAction(const TCHAR* Name)
	{
		return TSoftObjectPtr<UInputAction>(FSoftObjectPath(FString::Printf(TEXT("/Game/Input/Actions/%s.%s"), Name, Name)));
	}
}

ANightPlayerController::ANightPlayerController()
{
	bAutoManageActiveCameraTarget = false;

	// The result screen restarts from a paused world.
	bShouldPerformFullTickWhenPaused = true;

	ExplorationContext = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Input/IMC_Default.IMC_Default")));

	MoveAction = ExplorationAction(TEXT("IA_Move"));
	LookAction = ExplorationAction(TEXT("IA_MouseLook"));
	SprintAction = ExplorationAction(TEXT("IA_Sprint"));
	CrouchAction = ExplorationAction(TEXT("IA_Crouch"));
	JumpAction = ExplorationAction(TEXT("IA_Jump"));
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
	return Controlled && Controlled->CanAct() && GetMode() && !GetMode()->IsOver() && !IsPaused();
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

	auto Add = [&](const TCHAR* Name, std::initializer_list<FKey> Keys, bool bWhenPaused = false)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);

		Action->ValueType = EInputActionValueType::Boolean;
		Action->bTriggerWhenPaused = bWhenPaused;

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
	Add(TEXT("Interact"), { EKeys::E, EKeys::Gamepad_FaceButton_Left });
	Add(TEXT("Next"), { EKeys::Tab, EKeys::Gamepad_RightShoulder });
	Add(TEXT("One"), { EKeys::One, EKeys::Gamepad_DPad_Left });
	Add(TEXT("Two"), { EKeys::Two, EKeys::Gamepad_DPad_Up });
	Add(TEXT("Three"), { EKeys::Three, EKeys::Gamepad_DPad_Right });
	Add(TEXT("Four"), { EKeys::Four, EKeys::Gamepad_DPad_Down });
	Add(TEXT("Five"), { EKeys::Five });
	Add(TEXT("Six"), { EKeys::Six });
	Add(TEXT("Order"), { EKeys::C, EKeys::MiddleMouseButton, EKeys::Gamepad_LeftShoulder });
	Add(TEXT("Pause"), { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right }, true);
	Add(TEXT("Confirm"), { EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }, true);
	Add(TEXT("Quit"), { EKeys::Delete, EKeys::Gamepad_Special_Left }, true);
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

	if (UInputMappingContext* Context = ExplorationContext.LoadSynchronous())
	{
		Subsystem->AddMappingContext(Context, 0);
	}

	// Above the exploration's, so that a key used by both is the night's.
	Subsystem->AddMappingContext(NightContext, 10);

	Input->BindAction(MoveAction.LoadSynchronous(), ETriggerEvent::Triggered, this, &ANightPlayerController::OnMove);
	Input->BindAction(LookAction.LoadSynchronous(), ETriggerEvent::Triggered, this, &ANightPlayerController::OnLook);

	auto Held = [&](const UInputAction* Action, void (ANightPlayerController::*Function)(bool))
	{
		Input->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Function](const FInputActionValue&) { (this->*Function)(true); });
		Input->BindActionValueLambda(Action, ETriggerEvent::Completed, [this, Function](const FInputActionValue&) { (this->*Function)(false); });
	};

	Held(SprintAction.LoadSynchronous(), &ANightPlayerController::Input_Sprint);
	Held(CrouchAction.LoadSynchronous(), &ANightPlayerController::Input_Crouch);
	Held(JumpAction.LoadSynchronous(), &ANightPlayerController::Input_Jump);
	Held(Actions[TEXT("Fire")], &ANightPlayerController::Input_Trigger);
	Held(Actions[TEXT("Aim")], &ANightPlayerController::Input_Aim);
	Held(Actions[TEXT("Interact")], &ANightPlayerController::Input_Interact);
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
	Pressed(TEXT("Pause"), [this]() { Input_Pause(); });
	Pressed(TEXT("Confirm"), [this]() { Input_Confirm(); });

	Pressed(TEXT("Quit"), [this]()
	{
		if (IsPaused() || (GetMode() && GetMode()->IsOver()))
		{
			UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
		}
	});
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

void ANightPlayerController::NoteDevice(const FInputKeyEventArgs& Params)
{
	if (Params.Event == IE_Pressed || FMath::Abs(Params.AmountDepressed) > 0.4f)
	{
		bGamepad = Params.Key.IsGamepadKey();
	}

}

bool ANightPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	NoteDevice(Params);

	return Super::InputKey(Params);
}

void ANightPlayerController::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();

	Input_Move(Axis.X, Axis.Y);
}

void ANightPlayerController::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();

	const float Scale = LookSensitivity * (Controlled && Controlled->IsAiming() ? AimSensitivity : 1.0f);

	Input_Look(Axis.X * Scale, Axis.Y * Scale);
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

	AddYawInput(Yaw);
	AddPitchInput(Pitch);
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
	if (UExplorationModeComponent* Exploration = GetExploration(); Exploration && CanPlay())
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
	if (GetMode() && !GetMode()->IsOver())
	{
		SetPause(!IsPaused());
	}
}

void ANightPlayerController::Input_Confirm()
{
	if (GetMode() && GetMode()->IsOver() && GetMode()->GetCommandLine().ReportPath.IsEmpty())
	{
		GetMode()->RestartNight();
	}
	else if (IsPaused())
	{
		SetPause(false);
	}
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
	}

	InteractHeld = -1.0f;

	bOrdering = false;

	Controlled = Person;

	ACharacterBase* Body = Person->GetBody();

	// The view starts where the ally was already looking.
	const FRotator View(0.0f, Body->GetActorRotation().Yaw, 0.0f);

	Possess(Body);

	SetControlRotation(View);

	Person->ReleaseCommands();

	SetViewTargetWithBlend(Body, bAtOnce ? 0.0f : GetMode()->GetConfig()->SwitchBlend, VTBlend_EaseInOut, 2.0f, true);

	OwnArm = Body->GetCameraBoom()->TargetArmLength;
	OwnShoulder = Body->GetCameraBoom()->SocketOffset.Y;
	OwnFov = Body->GetFollowCamera()->FieldOfView;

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

void ANightPlayerController::GetAimRay(FVector& OutOrigin, FVector& OutDirection) const
{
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

	const bool bClose = Controlled->IsAiming() && Controlled->CanAct();

	USpringArmComponent* Boom = Body->GetCameraBoom();

	UCameraComponent* Lens = Body->GetFollowCamera();

	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, bClose ? Config->AimArm : OwnArm, DeltaTime, 12.0f);

	// Further over the shoulder, or the head covers what is being aimed at.
	Boom->SocketOffset.Y = FMath::FInterpTo(Boom->SocketOffset.Y, OwnShoulder + (bClose ? Config->AimShoulder : 0.0f), DeltaTime, 12.0f);

	Lens->SetFieldOfView(FMath::FInterpTo(Lens->FieldOfView, bClose ? Config->AimFov : OwnFov, DeltaTime, 12.0f));
}

void ANightPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	ANightGameMode* Mode = GetMode();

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

	FVector Origin;
	FVector Direction;

	GetAimRay(Origin, Direction);

	Controlled->SetAimRay(Origin, Direction);

	if (ANightTurret* Turret = Controlled->GetMounted())
	{
		Turret->PointAt(Direction);

		// Behind the grips, wherever they were when they took it.
		const FVector Place = Turret->GetGunnerPoint();

		ACharacterBase* Body = Controlled->GetBody();

		const FVector Here = Body->GetActorLocation();

		Body->SetActorLocation(FMath::VInterpTo(Here, FVector(Place.X, Place.Y, Here.Z), DeltaTime, 10.0f), true);
	}

	OrderPreview = bOrdering ? NightOrders::Pick(*Mode, Origin, Direction) : FNightOrderTarget();

	UpdateCamera(DeltaTime);
}
