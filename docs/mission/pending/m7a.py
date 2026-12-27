from ed import sub
P='Source/Nevergone/Public/Night/'; C='Source/Nevergone/Private/Night/'
s=open(P+'NightTypes.h',encoding='utf-8-sig',newline='').read().replace('\r\n','\n')
i=s.index('struct NEVERGONE_API FNightGrowth'); end=s.index('\n};\n',i)+4
last=s[:end].splitlines()[-2]
sub(P+'NightTypes.h',[('#include "NightTypes.generated.h"','#include "NightTypes.generated.h"')])
new='''
// One person of the night, before it begins.
USTRUCT()
struct NEVERGONE_API FNightPerson
{
	GENERATED_BODY()

	// Whoever sent them knows them by this. 0 for the night by itself.
	UPROPERTY() int32 Id = 0;

	UPROPERTY() ENightProfile Profile = ENightProfile::Strength;

	// Theirs alone: the profile's numbers, or better or worse ones.
	UPROPERTY() FNightProfileSpec Spec;

	// The name of the post's actor. None takes the first free one.
	UPROPERTY() FName Post;

	UPROPERTY() bool bShotgun = true;

	// One more bite kills.
	UPROPERTY() bool bBitten = false;

	// Will not last the night: becomes one of them, among the others.
	UPROPERTY() bool bTurns = false;
};

// ---------------------------------------------------------------------------
// FNightSetup
//
// What a night begins with. The night by itself makes one out of UNightConfig;
// a campaign makes its own (ANightGameMode::MakeSetup).
// ---------------------------------------------------------------------------
USTRUCT()
struct NEVERGONE_API FNightSetup
{
	GENERATED_BODY()

	UPROPERTY() int32 Night = 1;

	UPROPERTY() TArray<FNightPerson> People;

	UPROPERTY() int32 Shells = 0;

	UPROPERTY() int32 Material = 0;

	UPROPERTY() int32 Safeguards = 0;

	// Share of its health each barrier begins with, by the actor's name. Whole
	// when it is not here.
	UPROPERTY() TMap<FName, float> Barriers;

	// With this on, only the traps and charges listed are there, each with that
	// many uses.
	UPROPERTY() bool bChosenDefences = false;

	UPROPERTY() TMap<FName, int32> Defences;

	UPROPERTY() bool bWaves = true;
};
'''
import io
raw=open(P+'NightTypes.h','rb').read(); crlf=b'\r\n' in raw
t=s[:end]+new+s[end:]
open(P+'NightTypes.h','w',encoding='utf-8',newline='').write(t.replace('\n','\r\n') if crlf else t)

sub(P+'NightGameMode.h',[
('	int32 GetNight() const { return Report.Night; }\n','	int32 GetNight() const { return Report.Night; }\n\n	const FNightSetup& GetSetup() const { return Setup; }\n'),
('	float GetDawn() const;','	virtual float GetDawn() const;'),
('	void RestartNight();','	virtual void RestartNight();\n\n	// What the confirm button does on the result screen.\n	virtual FText GetConfirmText() const;'),
('private:\n\n	void GatherLevel();','''protected:

	// What the night begins with. By itself: the three of UNightConfig, one at
	// each post, and everything whole.
	virtual FNightSetup MakeSetup() const;

	// The level is gathered and nobody is in it yet.
	virtual void DressLevel() {}

private:

	// Whoever is due becomes one of them, after a warning.
	void UpdateTurning(float DeltaSeconds);

	void GatherLevel();'''),
('	FNightCommandLine CommandLine;\n','	FNightCommandLine CommandLine;\n\n	UPROPERTY(Transient) FNightSetup Setup;\n'),
])
g=C+'NightGameMode.cpp'
sub(g,[
('	Report.Night = FMath::Max(1, CommandLine.Night);\n',''),
('	bAlliesActive = CommandLine.Scenario != TEXT("NoFire");\n','''	bAlliesActive = CommandLine.Scenario != TEXT("NoFire");

	Setup = MakeSetup();

	Report.Night = FMath::Max(1, Setup.Night);

	bWaves = Setup.bWaves;
'''),
('void ANightGameMode::StartPlay()\n{\n	GatherLevel();\n','''FNightSetup ANightGameMode::MakeSetup() const
{
	FNightSetup Made;

	Made.Night = CommandLine.Night;
	Made.Shells = Config->StartShells;
	Made.Material = Config->StartMaterial;
	Made.Safeguards = Config->StartSafeguards;

	for (const ENightProfile Profile : { ENightProfile::Strength, ENightProfile::Dexterity, ENightProfile::Skill })
	{
		FNightPerson& Person = Made.People.AddDefaulted_GetRef();

		Person.Profile = Profile;
		Person.Spec = Config->GetProfile(Profile);
	}

	return Made;
}

FText ANightGameMode::GetConfirmText() const
{
	return NSLOCTEXT("Night", "PlayAgain", "to play the night again");
}

void ANightGameMode::StartPlay()
{
	GatherLevel();

	DressLevel();
'''),
('	Shells = Config->StartShells;\n','	Shells = Setup.Shells;\n'),
('	Material = Config->StartMaterial;\n','	Material = Setup.Material;\n'),
('	Safeguards = Config->StartSafeguards;\n','	Safeguards = Setup.Safeguards;\n'),
('		Barrier->Setup(Config);\n','		Barrier->Setup(Config, Setup.Barriers.Contains(Barrier->GetFName()) ? Setup.Barriers[Barrier->GetFName()] : 1.0f);\n'),
('		Trap->Setup(Config);\n','		Trap->Setup(Config);\n\n		if (Setup.bChosenDefences)\n		{\n			Trap->SetMounted(Setup.Defences.FindRef(Trap->GetFName()));\n		}\n'),
('		Explosive->Setup(Config);\n','		Explosive->Setup(Config);\n\n		if (Setup.bChosenDefences)\n		{\n			Explosive->SetMounted(Setup.Defences.FindRef(Explosive->GetFName()) > 0);\n		}\n'),
])
# spawn: rewrite the loop
raw=open(g,'rb').read(); crlf=b'\r\n' in raw; s=raw.decode('utf-8-sig').replace('\r\n','\n')
a=s.index('	const ENightProfile Profiles[] = '); b=s.index('		FActorSpawnParameters Params;',a)
s=s[:a]+'''	TArray<ANightPost*> Free(Posts);

	for (int32 Index = 0; BodyClass && Index < Setup.People.Num(); ++Index)
	{
		const FNightPerson& Who = Setup.People[Index];

		ANightPost* const* Asked = Free.FindByPredicate([&Who](const ANightPost* Each) { return Each->GetFName() == Who.Post; });

		ANightPost* Post = Asked ? *Asked : nullptr;

		// The one who is good with the fixed gun starts beside it.
		if (!Post && Who.Profile == ENightProfile::Skill)
		{
			ANightPost* const* Gun = Free.FindByPredicate([](const ANightPost* Each) { return Each->Turret != nullptr; });

			Post = Gun ? *Gun : nullptr;
		}

		// One somebody else did not ask for, before any.
		for (int32 Pass = 0; Pass < 2 && !Post; ++Pass)
		{
			for (ANightPost* Each : Free)
			{
				const bool bWanted = Setup.People.ContainsByPredicate([&](const FNightPerson& Other) { return &Other != &Who && Other.Post == Each->GetFName(); });

				if (!Post && (Pass == 1 || (!bWanted && !Each->Turret)))
				{
					Post = Each;
				}
			}
		}

		Free.Remove(Post);

		// More people than posts: beside the stock, ready to take one over.
		const FVector Where = Post ? Post->GetStandPoint() : FVector(-190.0f, 0.0f, 0.0f);

'''+s[b:]
old='''Post->GetStandPoint() + FVector(0.0f, 0.0f, 98.0f),
			Post->GetActorRotation(), Params);'''
assert s.count(old)==1; s=s.replace(old,'''Where + FVector(0.0f, 0.0f, 98.0f),
			Post ? Post->GetActorRotation() : FRotator::ZeroRotator, Params);''')
old='Person->Setup(this, Profiles[Index]);'; assert s.count(old)==1; s=s.replace(old,'Person->Setup(this, Who);')
old='	if (bWaves)\n	{\n		UpdateWaves(DeltaSeconds);\n	}\n'; assert s.count(old)==1
s=s.replace(old,old+'\n	UpdateTurning(DeltaSeconds);\n')
old='void ANightGameMode::BeginWave()\n'; assert s.count(old)==1
s=s.replace(old,'''void ANightGameMode::UpdateTurning(float DeltaSeconds)
{
	const float Killed = float(Report.Kills()) / FMath::Max(1, Report.ZombiesTotal);

	for (UNightSurvivorComponent* Person : TArray<TObjectPtr<UNightSurvivorComponent>>(Survivors))
	{
		if (Person->IsAlive() && Person->IsDueToTurn() && Killed >= Config->TurnAtKilledShare && Person->UpdateTurning(DeltaSeconds))
		{
			const FVector Feet = Person->GetFeet();

			OnPersonDied.Broadcast(Person);

			// Not one of the horde's: the night does not wait for it to be over.
			if (ANightZombie* Risen = bWaves ? SpawnZombie(ENightZombieType::Common, Feet) : nullptr)
			{
				Risen->bWasOneOfUs = true;
				++Report.ZombiesTotal;
			}
		}
	}
}

'''+old)
# a turned one inside
old='	return NightRules::IsExposed(Shelter->GetZone(Person.GetFeet())'; assert s.count(old)==1
s=s.replace(old,'''	// One of them among us: nobody in here is safe behind the boards.
	if (Zombies.ContainsByPredicate([this](const ANightZombie* Zombie) { return Zombie->bWasOneOfUs && Zombie->IsAlive() && Shelter->GetZone(Zombie->GetFeet()) == ENightZone::Shelter; }))
	{
		return true;
	}

'''+old)
open(g,'wb').write((s.replace('\n','\r\n') if crlf else s).encode())

sub(P+'NightBarrier.h',[('	void Setup(const UNightConfig* InConfig);','	// Share of its health it begins with: 0 is down.\n	void Setup(const UNightConfig* InConfig, float Share = 1.0f);')])
sub(C+'NightBarrier.cpp',[('void ANightBarrier::Setup(const UNightConfig* InConfig)','void ANightBarrier::Setup(const UNightConfig* InConfig, float Share)'),
('	Health = MaxHealth;\n','	Health = MaxHealth * FMath::Clamp(Share, 0.0f, 1.0f);\n\n	SetBlocking(IsStanding());\n')])
sub(P+'NightDefences.h',[('	// Takes uses off it, as crossings do.\n','	// With no uses it is not there at all.\n	void SetMounted(int32 Uses);\n\n	bool IsMounted() const { return !IsHidden(); }\n\n	// Takes uses off it, as crossings do.\n'),
('	// False when it has gone off or is about to.\n','	// Without it there are no drums outside and nothing to set off inside.\n	void SetMounted(bool bMounted);\n\n	bool IsMounted() const { return !IsHidden(); }\n\n	// False when it has gone off or is about to.\n'),
('	bool IsReady() const { return !bSpent && FuseLeft < 0.0f; }','	bool IsReady() const { return !bSpent && FuseLeft < 0.0f && IsMounted(); }')])
sub(C+'NightDefences.cpp',[('void ANightTrap::Wear(int32 Uses)\n','''void ANightTrap::SetMounted(int32 Uses)
{
	UsesLeft = FMath::Clamp(Uses, 0, Config->TrapUses);

	SetActorHiddenInGame(UsesLeft <= 0);

	Refresh();
}

void ANightTrap::Wear(int32 Uses)
'''),
('bool ANightExplosive::Trigger()\n','''void ANightExplosive::SetMounted(bool bMounted)
{
	SetActorHiddenInGame(!bMounted);

	SetLit(bMounted);
}

bool ANightExplosive::Trigger()
''')])
sub(P+'NightZombie.h',[('	int32 Wave = ','	// It was one of the group, and is already inside.\n	bool bWasOneOfUs = false;\n\n	int32 Wave = ')])
sub(P+'NightConfig.h',[('	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyDodgeRange','	// Somebody whose infection runs out tonight turns past this share of the\n	// horde, after this long of showing it.\n	UPROPERTY(EditAnywhere, Category = "People") float TurnAtKilledShare = 0.4f;\n\n	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float TurnWarning = 14.0f;\n\n	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyDodgeRange')])
c=C+'NightSurvivorComponent.cpp'
sub(P+'NightSurvivorComponent.h',[
('	void Setup(ANightGameMode* InMode, ENightProfile InProfile);','	void Setup(ANightGameMode* InMode, const FNightPerson& InWho);'),
('	bool CanAct() const { return !bDead && !IsGrabbed(); }\n','''	bool CanAct() const { return !bDead && !IsGrabbed(); }

	int32 GetId() const { return Who.Id; }

	bool HasShotgun() const { return Who.bShotgun; }
	void SetShotgun(bool bHas);

	// By day: nothing in the hands and nothing to shoot with.
	void SetHandsEmpty(bool bEmpty) { bHandsEmpty = bEmpty; }

	bool IsDueToTurn() const { return Who.bTurns; }

	// Showing it already.
	bool IsTurning() const { return TurnTime > 0.0f && !bDead; }

	// True when it is over and the one on the ground is no longer a person.
	bool UpdateTurning(float DeltaTime);
'''),
('	ENightProfile GetProfile() const { return Profile; }','	ENightProfile GetProfile() const { return Who.Profile; }'),
('	const FNightProfileSpec& GetProfileSpec() const;','	const FNightProfileSpec& GetProfileSpec() const { return Who.Spec; }'),
('	ENightProfile Profile = ENightProfile::Strength;\n','	UPROPERTY(Transient) FNightPerson Who;\n\n	bool bHandsEmpty = false;\n\n	float TurnTime = 0.0f;\n	float NextGroan = 0.0f;\n'),
])
raw=open(c,'rb').read(); crlf=b'\r\n' in raw; s=raw.decode('utf-8-sig').replace('\r\n','\n')
a=s.index('const FNightProfileSpec& UNightSurvivorComponent::GetProfileSpec() const'); b=s.index('}\n',a)+3
s=s[:a]+s[b:]
import re
m=re.search(r'void UNightSurvivorComponent::Setup\(ANightGameMode\* InMode, ENightProfile InProfile\)',s); assert m
s=s.replace(m.group(0),'void UNightSurvivorComponent::Setup(ANightGameMode* InMode, const FNightPerson& InWho)')
assert s.count('	Profile = InProfile;\n')==1
s=s.replace('	Profile = InProfile;\n','	Who = InWho;\n	bBitten = Who.bBitten;\n')
old='	Loaded[static_cast<int32>(ENightWeapon::Shotgun)] = '; assert s.count(old)==1
s=s.replace(old,'	Loaded[static_cast<int32>(ENightWeapon::Shotgun)] = !Who.bShotgun ? 0 : ')
old='!CanAct() || Mounted)\n	{\n		return;\n	}\n\n	CancelReload();\n\n	Carried = Weapon;'
if s.count(old)!=1:
    i=s.index('void UNightSurvivorComponent::SelectWeapon'); print('SELECT:\n'+s[i:i+500]); raise SystemExit(1)
s=s.replace(old,old.replace('Mounted)','Mounted || (Weapon == ENightWeapon::Shotgun && !Who.bShotgun))'))
old='void UNightSurvivorComponent::SwapWeapon()\n'; assert s.count(old)==1
s=s.replace(old,'''void UNightSurvivorComponent::SetShotgun(bool bHas)
{
	Who.bShotgun = bHas;

	if (!bHas)
	{
		SelectWeapon(ENightWeapon::Pistol);
	}
}

bool UNightSurvivorComponent::UpdateTurning(float DeltaTime)
{
	TurnTime += DeltaTime;
	NextGroan -= DeltaTime;

	if (NextGroan <= 0.0f)
	{
		// Closer together as it goes.
		NextGroan = FMath::Lerp(3.5f, 1.2f, FMath::Clamp(TurnTime / Config->TurnWarning, 0.0f, 1.0f));

		NightAudio::Play(this, Config, TEXT("ZombieVoice"), GetEye(), 1.2f, 1.25f, GetOwner());
	}

	if (TurnTime < Config->TurnWarning || IsGrabbed())
	{
		return false;
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s turned"), *GetNameSafe(GetOwner()));

	Dismount();
	Die();

	return true;
}

'''+old)
old='	PistolRoot->SetVisibility(bArmed && '; assert s.count(old)==1
s=s.replace(old,'	PistolRoot->SetVisibility(bArmed && !bHandsEmpty && ')
old='	ShotgunRoot->SetVisibility(bArmed && '; assert s.count(old)==1
s=s.replace(old,'	ShotgunRoot->SetVisibility(bArmed && !bHandsEmpty && ')
old='	Anim->SetUpper(!bSprinting || IsReloading());\n'; assert s.count(old)==1
s=s.replace(old,'''	// Hands at the sides, as in the excursion.
	if (bHandsEmpty)
	{
		Anim->SetUpper(false);

		return;
	}

'''+old)
open(c,'wb').write((s.replace('\n','\r\n') if crlf else s).encode())

sub(P+'NightHUD.h',[('private:\n\n	enum class EAlign','protected:\n\n	enum class EAlign'),
('	void DrawCrosshair();','	// How wide Text would be.\n	float Measure(const FText& What, float Size, bool bBold = false) const;\n\n	FText KeyName(const TCHAR* Keyboard, const TCHAR* Gamepad) const;\n\n	UPROPERTY(Transient) TObjectPtr<ANightPlayerController> Player;\n\n	float Unit = 1.0f;\n	float Wide = 1920.0f;\n\nprivate:\n\n	void DrawCrosshair();')])
raw=open(P+'NightHUD.h','rb').read(); crlf=b'\r\n' in raw; s=raw.decode('utf-8-sig').replace('\r\n','\n')
k=s.index('private:\n\n	void DrawCrosshair')
tail=s[k:]
for old in ('	FText KeyName(const TCHAR* Keyboard, const TCHAR* Gamepad) const;\n','	UPROPERTY(Transient) TObjectPtr<ANightPlayerController> Player;\n','	float Unit = 1.0f;\n','	float Wide = 1920.0f;\n'):
    assert tail.count(old)==1,old; tail=tail.replace(old,'')
s=s[:k]+tail
open(P+'NightHUD.h','wb').write((s.replace('\n','\r\n') if crlf else s).encode())
sub(C+'NightHUD.cpp',[('void ANightHUD::Box(float X,','''float ANightHUD::Measure(const FText& What, float Size, bool bBold) const
{
	const FSlateFontInfo Font(Typeface, FMath::Max(7.0f, Size * Unit * 0.75f), bBold ? TEXT("Bold") : TEXT("Regular"));

	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(What, Font).X / Unit;
}

void ANightHUD::Box(float X,'''),
('"{0} to play the night again      {1} to quit"), KeyName(TEXT("Enter"), TEXT("A")), KeyName(','"{0} {2}      {1} to quit"), KeyName(TEXT("Enter"), TEXT("A")), KeyName('),
('KeyName(TEXT("Delete"), TEXT("Back"))),\n		X, Y + 40.0f','KeyName(TEXT("Delete"), TEXT("Back")), Mode->GetConfirmText()),\n		X, Y + 40.0f'),
('		if (Each->IsAlive() && Each->IsBitten())\n		{\n			Text(LOCTEXT("StateBitten", "Bitten")','		if (Each->IsTurning())\n		{\n			// Nobody has to guess: the one beside them has to know in time.\n			Text(LOCTEXT("StateTurning", "TURNING"), Margin + 306.0f, Y + 26.0f, 17.0f, Alarm, EAlign::Right, true);\n		}\n		else if (Each->IsAlive() && Each->IsBitten())\n		{\n			Text(LOCTEXT("StateBitten", "Bitten")'),
])
sub(P+'NightPlayerController.h',[(f'	void {n}',f'	virtual void {n}') for n in ('Input_Trigger(bool bHeld);','Input_Aim(bool bHeld);','Input_Reload();','Input_Swap();','Input_Interact(bool bHeld);','Input_Order(bool bHeld);','Input_Pause();','Input_Confirm();')]+[
('private:\n\n	void BuildActions();','protected:\n\n	virtual bool CanPlay() const;\n\n	// The prompts name the keys of the device last touched.\n	void NoteDevice(const FInputKeyEventArgs& Params);\n\nprivate:\n\n	void BuildActions();'),
('	bool CanPlay() const;\n\n	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputMappingContext> ExplorationContext;','	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputMappingContext> ExplorationContext;')])
sub(C+'NightPlayerController.cpp',[
('bool ANightPlayerController::InputKey(const FInputKeyEventArgs& Params)\n{\n	// The prompts name the keys of the device last touched.\n','void ANightPlayerController::NoteDevice(const FInputKeyEventArgs& Params)\n{\n'),
('	return Super::InputKey(Params);\n}','}\n\nbool ANightPlayerController::InputKey(const FInputKeyEventArgs& Params)\n{\n	NoteDevice(Params);\n\n	return Super::InputKey(Params);\n}'),
('	Add(TEXT("Three"), { EKeys::Three, EKeys::Gamepad_DPad_Right });\n','	Add(TEXT("Three"), { EKeys::Three, EKeys::Gamepad_DPad_Right });\n	Add(TEXT("Four"), { EKeys::Four, EKeys::Gamepad_DPad_Down });\n	Add(TEXT("Five"), { EKeys::Five });\n	Add(TEXT("Six"), { EKeys::Six });\n'),
('	Pressed(TEXT("Three"), [this]() { Input_Survivor(2); });\n','	Pressed(TEXT("Three"), [this]() { Input_Survivor(2); });\n	Pressed(TEXT("Four"), [this]() { Input_Survivor(3); });\n	Pressed(TEXT("Five"), [this]() { Input_Survivor(4); });\n	Pressed(TEXT("Six"), [this]() { Input_Survivor(5); });\n'),
])
