// Copyright Xyzto Works

#include "Night/NightGameMode.h"

#include "Audio/AudioSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Night/NightAlly.h"
#include "Night/NightAudio.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightEffects.h"
#include "Night/NightHUD.h"
#include "Night/NightNav.h"
#include "Night/NightPlayerController.h"
#include "Night/NightRules.h"
#include "Night/NightShelter.h"
#include "Night/NightSky.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"
#include "Nevergone.h"
#include "Weapons/WeaponDefinition.h"

#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"

namespace
{
	// A night that lasts this long, in game seconds, is broken.
	constexpr float NeverEnding = 2700.0f;

	constexpr float UseReach = 170.0f;

	// A post with no zombie this close, and none on its way, is left alone.
	constexpr float QuietRange = 1000.0f;

	template <typename T>
	void GatherActors(UWorld* World, TArray<TObjectPtr<T>>& Out)
	{
		for (TActorIterator<T> It(World); It; ++It)
		{
			Out.Add(*It);
		}

		// The same order in every run, for the same seed to give the same night.
		Out.Sort([](const T& A, const T& B) { return A.GetFName().LexicalLess(B.GetFName()); });
	}
}

ANightGameMode::ANightGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	DefaultPawnClass = nullptr;

	PlayerControllerClass = ANightPlayerController::StaticClass();

	HUDClass = ANightHUD::StaticClass();

	ConfigAsset = UNightConfig::DefaultAsset();
}

ANightGameMode* ANightGameMode::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;

	return World ? World->GetAuthGameMode<ANightGameMode>() : nullptr;
}

void ANightGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	CommandLine = FNightCommandLine::Read();

	const int32 Seed = CommandLine.Seed != 0 ? CommandLine.Seed : FMath::Rand();

	Random.Initialize(Seed);

	Report = FNightReport();
	Report.Scenario = CommandLine.Scenario;
	Report.Seed = Seed;

	Config = ConfigAsset.LoadSynchronous();

	if (!Config)
	{
		UE_LOG(LogNevergone, Error, TEXT("[NightGameMode] %s is missing; run Scripts/night/build_assets.py"), *ConfigAsset.ToString());

		Config = NewObject<UNightConfig>(this);
	}

	InsistShare = Config->InsistShare;

	bAlliesActive = CommandLine.Scenario != TEXT("NoFire");

	Setup = MakeSetup();

	Report.Night = FMath::Max(1, Setup.Night);

	bWaves = Setup.bWaves;

	Waves = NightRules::PlanNight(Config->Growth, Report.Night, CommandLine.Horde);

	TurnAtShare = Random.FRandRange(Config->TurnEarliestShare, Config->TurnLatestShare);
}

void ANightGameMode::Prepare(FNightSetup& Made, const FNightPrep& Prep) const
{
	const ENightProfile Profiles[] = { ENightProfile::Strength, ENightProfile::Dexterity, ENightProfile::Skill };
	const FText Names[] = { INVTEXT("Ruth"), INVTEXT("Owen"), INVTEXT("Theo") };

	for (int32 Index = Made.People.Num(); Index < Prep.People; ++Index)
	{
		FNightPerson& Person = Made.People.AddDefaulted_GetRef();

		// Good at nothing in particular, in one of the three bodies.
		Person.Profile = Profiles[Index % UE_ARRAY_COUNT(Profiles)];
		Person.Spec.Name = Names[Index % UE_ARRAY_COUNT(Names)];
		Person.Spec.Mesh = Config->GetProfile(Person.Profile).Mesh;
	}

	TArray<FName> Weapons;

	for (const TPair<FName, int32>& Each : Prep.Weapons)
	{
		for (int32 Count = 0; Count < Each.Value; ++Count)
		{
			Weapons.Add(Each.Key);
		}
	}

	for (int32 Index = 0; Index < Made.People.Num(); ++Index)
	{
		Made.People[Index].Weapon = Weapons.IsValidIndex(Index) ? Weapons[Index] : NAME_None;
		Made.People[Index].bSafeguard = Index < Prep.Safeguards;
	}

	Made.Ammo = Prep.Ammo;
	Made.Material = Prep.Material;
	Made.Safeguards = FMath::Max(0, Prep.Safeguards - Made.People.Num());

	for (TActorIterator<ANightBarrier> It(GetWorld()); It; ++It)
	{
		Made.Barriers.Add(It->GetFName(), It->Kind == ENightBarrierKind::Perimeter ? Prep.Perimeter : Prep.Posts);
	}

	Made.bChosenDefences = true;

	for (const FName Defence : Prep.Defences)
	{
		Made.Defences.Add(Defence, Config->TrapUses);
	}
}

FNightSetup ANightGameMode::MakeSetup() const
{
	FNightSetup Made;

	Made.Night = CommandLine.Night;
	Made.Material = Config->StartMaterial;
	Made.Safeguards = Config->StartSafeguards;

	for (const ENightProfile Profile : { ENightProfile::Strength, ENightProfile::Dexterity, ENightProfile::Skill })
	{
		FNightPerson& Person = Made.People.AddDefaulted_GetRef();

		Person.Profile = Profile;
		Person.Spec = Config->GetProfile(Profile);
		Person.bSafeguard = Made.Safeguards > 0;

		Person.Weapon = Config->StartWeapon;

		Made.Safeguards -= Person.bSafeguard ? 1 : 0;
	}

	if (const FNightPrep* Prep = CommandLine.bGoodPrep ? NightRules::FindPrep(Config->GoodPreps, Made.Night) : nullptr)
	{
		Prepare(Made, *Prep);
	}

	// One each, in the order they were asked for, and round again.
	for (int32 Index = 0; !CommandLine.Weapons.IsEmpty() && Index < Made.People.Num(); ++Index)
	{
		Made.People[Index].Weapon = CommandLine.Weapons[Index % CommandLine.Weapons.Num()];
	}

	for (const FNightPerson& Person : Made.People)
	{
		if (const UWeaponDefinition* Weapon = Config->FindWeapon(Person.Weapon); Weapon && !Weapon->Ammo.IsNone())
		{
			// What the preparation left of it goes first.
			Made.Ammo.FindOrAdd(Weapon->Ammo, Weapon->StartAmmo);
		}
	}

	return Made;
}

void ANightGameMode::StartPlay()
{
	GatherLevel();

	DressLevel();

	Super::StartPlay();

	SpawnSurvivors();

	Report.WavesTotal = Waves.Num();
	Report.ZombiesTotal = 0;

	for (const FNightWave& Wave : Waves)
	{
		Report.ZombiesTotal += Wave.Total();
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightGameMode] Night %d: %d zombies in %d waves"), Report.Night, Report.ZombiesTotal, Report.WavesTotal);

	WaveTimer = Config->FirstWaveDelay;

	// An accelerated night has no audio device to play it on.
	if (UAudioSubsystem* Audio = GetGameInstance()->GetSubsystem<UAudioSubsystem>(); Audio && GetWorld()->GetAudioDeviceRaw())
	{
		Audio->PlayMusic(Config->Sound(TEXT("Ambience")), EMusicState::Exploration, 1.0f, 3.0f);
	}
}

void ANightGameMode::GatherLevel()
{
	UWorld* World = GetWorld();

	TArray<TObjectPtr<ANightBarrier>> Barriers;

	GatherActors(World, Barriers);
	GatherActors(World, Posts);
	GatherActors(World, Arrivals);
	GatherActors(World, Explosives);
	GatherActors(World, Turrets);
	GatherActors(World, Traps);

	Ammo = Setup.Ammo;
	Material = Setup.Material;
	Safeguards = Setup.Safeguards;

	for (ANightPost* Post : Posts)
	{
		if (Post->Barrier)
		{
			Post->Barrier->Post = Post;
		}
	}

	for (ANightBarrier* Barrier : Barriers)
	{
		Barrier->Setup(Config, Setup.Barriers.Contains(Barrier->GetFName()) ? Setup.Barriers[Barrier->GetFName()] : 1.0f);

		const bool bPerimeter = Barrier->Kind == ENightBarrierKind::Perimeter;

		(bPerimeter ? Perimeter : PostBarriers).Add(Barrier);

		Barrier->OnFell.AddWeakLambda(this, [this, bPerimeter](ANightBarrier*)
		{
			(bPerimeter ? Report.PerimeterLost : Report.PostBarriersLost)++;

			UpdateBreaches();
		});

		Barrier->OnRaised.AddWeakLambda(this, [this](ANightBarrier*) { UpdateBreaches(); });
	}

	UpdateBreaches();

	for (ANightTrap* Trap : Traps)
	{
		Trap->Setup(Config);

		if (Setup.bChosenDefences)
		{
			Trap->SetMounted(Setup.Defences.FindRef(Trap->GetFName()));
		}
	}

	for (ANightExplosive* Explosive : Explosives)
	{
		Explosive->Setup(Config);

		if (Setup.bChosenDefences)
		{
			Explosive->SetMounted(Setup.Defences.FindRef(Explosive->GetFName()) > 0);
		}
	}

	for (ANightTurret* Turret : Turrets)
	{
		Turret->Setup(Config);
	}

	for (TActorIterator<ANightShelter> It(World); It; ++It)
	{
		Shelter = *It;
	}

	for (TActorIterator<ANightDepot> It(World); It; ++It)
	{
		Depot = *It;
	}

	for (TActorIterator<ANightSky> It(World); It; ++It)
	{
		Sky = *It;
	}

	if (!Shelter || Posts.IsEmpty() || Arrivals.IsEmpty())
	{
		UE_LOG(LogNevergone, Warning, TEXT("[NightGameMode] %s has no shelter to defend"), *GetNameSafe(World));

		bWaves = false;

		if (!Shelter)
		{
			Shelter = World->SpawnActor<ANightShelter>();
		}
	}
}

void ANightGameMode::UpdateBreaches()
{
	const auto IsDown = [](const ANightBarrier* Barrier) { return !Barrier->IsStanding(); };

	bPerimeterBreached = Perimeter.ContainsByPredicate(IsDown);
	bPostBreached = PostBarriers.ContainsByPredicate(IsDown);

	for (ANightZombie* Zombie : Zombies)
	{
		Zombie->Reconsider();
	}
}

void ANightGameMode::SpawnSurvivors()
{
	UClass* BodyClass = Config->SurvivorClass.LoadSynchronous();

	TArray<ANightPost*> Free(Posts);

	int32 Loose = 0;

	for (int32 Index = 0; BodyClass && Index < Setup.People.Num(); ++Index)
	{
		const FNightPerson& Who = Setup.People[Index];

		ANightPost* const* Asked = Free.FindByPredicate([&Who](const ANightPost* Each) { return Each->GetFName() == Who.Post; });

		ANightPost* Post = Asked ? *Asked : nullptr;

		// The one who is good with the fixed gun starts beside it.
		if (!Post && !Who.bPatrol && Who.Profile == ENightProfile::Skill)
		{
			ANightPost* const* Gun = Free.FindByPredicate([](const ANightPost* Each) { return Each->Turret != nullptr; });

			Post = Gun ? *Gun : nullptr;
		}

		// One somebody else did not ask for, before any.
		for (int32 Pass = 0; Pass < 2 && !Post && !Who.bPatrol; ++Pass)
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

		// On patrol, by choice or for want of a post: beside the stock.
		const FVector Where = Post ? Post->GetStandPoint() : FVector(-190.0f, Loose++ * 110.0f, 0.0f);

		FActorSpawnParameters Params;

		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		ACharacterBase* Body = GetWorld()->SpawnActor<ACharacterBase>(BodyClass, Where + FVector(0.0f, 0.0f, 98.0f),
			Post ? Post->GetActorRotation() : FRotator::ZeroRotator, Params);

		if (!Body)
		{
			UE_LOG(LogNevergone, Error, TEXT("[NightGameMode] Could not spawn %s"), *GetNameSafe(BodyClass));

			continue;
		}

		UNightSurvivorComponent* Person = NewObject<UNightSurvivorComponent>(Body, TEXT("NightSurvivor"));

		Person->RegisterComponent();
		Person->Setup(this, Who);
		Person->Post = Post;
		Person->SetPatrol(Post == nullptr);

		UNightAllyComponent* Brain = NewObject<UNightAllyComponent>(Body, TEXT("NightAlly"));

		Brain->RegisterComponent();
		Brain->Setup(Person);

		Survivors.Add(Person);
	}

	if (ANightPlayerController* Player = Cast<ANightPlayerController>(GetWorld()->GetFirstPlayerController()); Player && !Survivors.IsEmpty())
	{
		Player->TakeControl(Survivors[0], true);
	}
}

void ANightGameMode::RestartNight()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

// ---------------------------------------------------------------------------
// Horde
// ---------------------------------------------------------------------------

int32 ANightGameMode::GetAlive() const
{
	int32 Alive = 0;

	for (const ANightZombie* Zombie : Zombies)
	{
		Alive += Zombie->IsAlive() ? 1 : 0;
	}

	return Alive;
}

void ANightGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (QuitIn > 0.0f)
	{
		QuitIn -= DeltaSeconds;

		if (QuitIn <= 0.0f)
		{
			FPlatformMisc::RequestExit(false);
		}
	}

	if (IsOver())
	{
		return;
	}

	Report.Seconds += DeltaSeconds;

	if (const double Now = FPlatformTime::Seconds(); LastFrameAt > 0.0)
	{
		FrameMs.Add(float((Now - LastFrameAt) * 1000.0));

		LastFrameAt = Now;
	}
	else
	{
		LastFrameAt = Now;
	}

	if (CommandLine.Scenario == TEXT("Fake"))
	{
		// Ten pretend minutes, to prove the harness without a night in it.
		if (Report.Seconds >= 600.0f)
		{
			EndNight(ENightOutcome::Victory);
		}

		return;
	}

	for (ANightBarrier* Barrier : Perimeter)
	{
		Barrier->Attackers = 0;
	}

	for (ANightBarrier* Barrier : PostBarriers)
	{
		Barrier->Attackers = 0;
	}

	for (const ANightZombie* Zombie : Zombies)
	{
		if (ANightBarrier* Barrier = Zombie->IsAlive() ? Zombie->GetTargetBarrier() : nullptr)
		{
			++Barrier->Attackers;
		}

		Report.LongestIdle = FMath::Max(Report.LongestIdle, Zombie->LongestIdle);
	}

	if (bWaves)
	{
		UpdateWaves(DeltaSeconds);
	}

	UpdateTurning(DeltaSeconds);

	UpdateQuiet(DeltaSeconds);

	CheckEnd();

	if (!IsOver() && !CommandLine.ReportPath.IsEmpty() && Report.Seconds > NeverEnding)
	{
		UE_LOG(LogNevergone, Error, TEXT("[NightGameMode] The night never ended: wave %d, %d alive, %d waiting"),
			WaveIndex, GetAlive(), Queue.Num());

		EndNight(ENightOutcome::Defeat);
	}
}

void ANightGameMode::UpdateQuiet(float DeltaSeconds)
{
	if (!Report.PostBarriersLost)
	{
		return;
	}

	Quiet.SetNumZeroed(PostBarriers.Num());

	for (int32 Index = 0; Index < PostBarriers.Num(); ++Index)
	{
		const ANightBarrier* Barrier = PostBarriers[Index];

		if (!Barrier->IsStanding())
		{
			Quiet[Index] = 0.0f;

			continue;
		}

		const bool bPressed = Zombies.ContainsByPredicate([&](const ANightZombie* Zombie)
		{
			return Zombie->IsAlive() && (Zombie->GetTargetBarrier() == Barrier
				|| (Barrier->DistanceTo(Zombie->GetFeet()) < QuietRange && Shelter->GetZone(Zombie->GetFeet()) != ENightZone::Interior));
		});

		Quiet[Index] = bPressed ? 0.0f : Quiet[Index] + DeltaSeconds;

		Report.PostSeconds += DeltaSeconds;
		Report.QuietPostSeconds += bPressed ? 0.0f : DeltaSeconds;
		Report.LongestQuietPost = FMath::Max(Report.LongestQuietPost, Quiet[Index]);
	}
}

void ANightGameMode::UpdateWaves(float DeltaSeconds)
{
	WaveTimer -= DeltaSeconds;

	if (bLull)
	{
		if (WaveTimer <= 0.0f && Waves.IsValidIndex(WaveIndex + 1))
		{
			BeginWave();
		}

		return;
	}

	const FNightWave& Wave = Waves[WaveIndex];

	if (!Queue.IsEmpty())
	{
		if (WaveTimer <= 0.0f && GetAlive() < Config->MaxAlive)
		{
			WaveTimer = Wave.SpawnInterval * Random.FRandRange(0.6f, 1.4f);

			SpawnNext();
		}

		return;
	}

	if (Waves.IsValidIndex(WaveIndex + 1))
	{
		// On top of the time between two zombies, which goes on as it was.
		bLull = true;

		WaveTimer += Wave.LullSeconds;
	}
}

void ANightGameMode::UpdateTurning(float DeltaSeconds)
{
	const float Killed = float(Report.Kills()) / FMath::Max(1, Report.ZombiesTotal);

	for (UNightSurvivorComponent* Person : TArray<TObjectPtr<UNightSurvivorComponent>>(Survivors))
	{
		if (!Person->IsAlive() || !Person->IsDueToTurn())
		{
			continue;
		}

		int32 Others = 0;

		for (const UNightSurvivorComponent* Each : Survivors)
		{
			Others += Each != Person && Each->IsAlive() && !Each->IsTurning() ? 1 : 0;
		}

		if (NightRules::MayTurn(Person->IsTurning(), Killed, TurnAtShare, Others) && Person->UpdateTurning(DeltaSeconds))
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

void ANightGameMode::BeginWave()
{
	++WaveIndex;

	bLull = false;

	WaveTimer = 0.0f;

	Report.WavesStarted = WaveIndex + 1;

	const FNightWave& Wave = Waves[WaveIndex];

	Queue = NightRules::BuildWave(Wave, Random);

	TArray<int32> Sides;

	for (const ANightArrival* Arrival : Arrivals)
	{
		Sides.AddUnique(Arrival->Side);
	}

	WaveSides.Reset();

	while (WaveSides.Num() < Wave.Sides && !Sides.IsEmpty())
	{
		const int32 Pick = Random.RandHelper(Sides.Num());

		WaveSides.Add(Sides[Pick]);

		Sides.RemoveAt(Pick);
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightGameMode] Wave %d of %d: %d zombies from %d sides, at %.0f s"),
		WaveIndex + 1, Waves.Num(), Queue.Num(), WaveSides.Num(), Report.Seconds);

	// The howl comes from where they do.
	for (const ANightArrival* Arrival : Arrivals)
	{
		if (WaveSides.Contains(Arrival->Side))
		{
			NightAudio::Play(this, Config, TEXT("WaveHowl"), Arrival->GetActorLocation() * 0.6f, 1.6f, 0.8f);

			break;
		}
	}
}

void ANightGameMode::SpawnNext()
{
	TArray<ANightArrival*> Options;

	for (ANightArrival* Arrival : Arrivals)
	{
		if (WaveSides.Contains(Arrival->Side))
		{
			Options.Add(Arrival);
		}
	}

	const ANightArrival* Arrival = Options[Random.RandHelper(Options.Num())];

	const FVector Offset(Random.FRandRange(-250.0f, 250.0f), Random.FRandRange(-250.0f, 250.0f), 0.0f);

	const ENightZombieType Type = Queue[0];

	Queue.RemoveAt(0);

	SpawnZombie(Type, Arrival->GetActorLocation() + Offset);

	// Two leapers in a row come as one: together, from the same side.
	if (Type == ENightZombieType::Leaper && Waves[WaveIndex].LeaperPairs > 0 && !Queue.IsEmpty() && Queue[0] == Type)
	{
		Queue.RemoveAt(0);

		SpawnZombie(Type, Arrival->GetActorLocation() - Offset);
	}
}

ANightZombie* ANightGameMode::SpawnZombie(ENightZombieType Type, const FVector& Feet)
{
	FActorSpawnParameters Params;

	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector Where = Feet + FVector(0.0f, 0.0f, Config->GetZombie(Type).HalfHeight + 4.0f);

	const FRotator Facing((-Feet).GetSafeNormal2D().Rotation());

	ANightZombie* Zombie = GetWorld()->SpawnActor<ANightZombie>(Where, Facing, Params);

	if (Zombie)
	{
		Zombie->Setup(this, Type, Random);
		Zombie->Wave = WaveIndex;

		Zombies.Add(Zombie);

		Report.MaxAlive = FMath::Max(Report.MaxAlive, GetAlive());
	}

	return Zombie;
}

void ANightGameMode::NotifyZombieDied(ANightZombie* Zombie, FName Cause)
{
	Zombies.Remove(Zombie);

	switch (Zombie->GetType())
	{
		case ENightZombieType::Common: Report.KillsCommon++; break;
		case ENightZombieType::Brute: Report.KillsBrute++; break;
		case ENightZombieType::Leaper: Report.KillsLeaper++; break;
	}

	Report.TrapKills += Cause == TEXT("Trap") ? 1 : 0;
	Report.ExplosiveKills += Cause == TEXT("Explosive") ? 1 : 0;
	Report.TurretKills += Cause == TEXT("Turret") ? 1 : 0;

	Report.LongestIdle = FMath::Max(Report.LongestIdle, Zombie->LongestIdle);

	if (Sky)
	{
		Sky->SetDawn(NightRules::DawnAlpha(float(Report.Kills()) / FMath::Max(1, Report.ZombiesTotal)));
	}
}

void ANightGameMode::RepositionStuck(ANightZombie& Zombie)
{
	if (Arrivals.IsEmpty())
	{
		return;
	}

	const FVector From = Zombie.GetFeet();

	Report.Repositioned++;

	Zombie.Relocate(Arrivals[Random.RandHelper(Arrivals.Num())]->GetActorLocation());

	UE_LOG(LogNevergone, Log, TEXT("[NightGameMode] %s got nowhere at %s and was moved to %s"),
		*GetNameSafe(&Zombie), *From.ToCompactString(), *Zombie.GetFeet().ToCompactString());
}

float ANightGameMode::GetDawn() const
{
	return Sky ? Sky->GetDawn() : 0.0f;
}

// ---------------------------------------------------------------------------
// People
// ---------------------------------------------------------------------------

ANightPost* ANightGameMode::FindPostAt(const FVector& Feet) const
{
	for (ANightPost* Post : Posts)
	{
		if (Post->Contains(Feet))
		{
			return Post;
		}
	}

	return nullptr;
}

UNightSurvivorComponent* ANightGameMode::FindOccupant(const ANightPost& Post) const
{
	for (UNightSurvivorComponent* Person : Survivors)
	{
		if (Person->IsAlive() && Post.Contains(Person->GetFeet()))
		{
			return Person;
		}
	}

	return nullptr;
}

bool ANightGameMode::FindWayOut(const UNightSurvivorComponent& Person, FVector& OutGoal) const
{
	const FVector Feet = Person.GetFeet();

	const TObjectPtr<ANightZombie>* Over = Zombies.FindByPredicate([&Feet](const ANightZombie* Zombie) { return Zombie->IsBlowOver(Feet, 60.0f); });

	if (!Over)
	{
		return false;
	}

	const FVector From = (*Over)->GetFeet();

	float Best = -UE_BIG_NUMBER;

	constexpr int32 Ways = 12;

	for (int32 Way = 0; Way < Ways; ++Way)
	{
		const FVector Goal = Feet + FRotator(0.0f, 360.0f * Way / Ways, 0.0f).Vector() * 330.0f;

		// Out of the blow, and as little as possible past the one giving it.
		const float Score = FVector::Dist2D(Goal, From) - 0.5f * FMath::Max(0.0f, 200.0f - FMath::PointDistToSegment(FVector(From.X, From.Y, 0.0f), FVector(Feet.X, Feet.Y, 0.0f), FVector(Goal.X, Goal.Y, 0.0f)));

		float Length = 0.0f;

		if (Score > Best && HasLineOfFire(Feet + FVector(0.0f, 0.0f, 60.0f), Goal + FVector(0.0f, 0.0f, 60.0f))
			&& FNightMover::CanReach(*Person.GetBody(), Goal, UNightNavFilter_Survivor::StaticClass(), &Length) && Length < 460.0f)
		{
			Best = Score;
			OutGoal = Goal;
		}
	}

	return Best > -UE_BIG_NUMBER;
}

TArray<float> ANightGameMode::GetPressure() const
{
	TArray<float> Pressure;

	for (const ANightPost* Post : Posts)
	{
		float& Total = Pressure.Add_GetRef(Post->Barrier ? 1.0f - Post->Barrier->GetHealthShare() : 0.0f);

		const FVector At = Post->GetStandPoint();

		for (const ANightZombie* Zombie : Zombies)
		{
			if (!Zombie->IsAlive())
			{
				continue;
			}

			const float Weight = Zombie->GetType() == ENightZombieType::Common ? 1.0f : 3.0f;
			const float Distance = FVector::Dist2D(Zombie->GetFeet(), At);

			Total += Zombie->GetTargetBarrier() && Zombie->GetTargetBarrier() == Post->Barrier ? 2.0f * Weight : Distance < 1500.0f
				&& ((Zombie->GetFeet() - At) | Post->GetActorForwardVector()) > 0.0f ? 0.5f * Weight : 0.0f;
		}
	}

	return Pressure;
}

bool ANightGameMode::IsExposed(const UNightSurvivorComponent& Person, const ANightZombie& To) const
{
	const FVector From = To.GetFeet();
	const FVector Feet = Person.GetFeet();

	// A Leaper goes over the boards, not round by the breach: from out there it
	// has only who is at a fallen post, or anybody once no post stands.
	if (To.GetType() == ENightZombieType::Leaper)
	{
		const ANightPost* At = FindPostAt(Feet);

		return Shelter->GetZone(Feet) != ENightZone::Interior || Shelter->GetZone(From) == ENightZone::Interior
			|| (At ? !At->IsStanding() : !PostBarriers.ContainsByPredicate([](const ANightBarrier* Barrier) { return Barrier->IsStanding(); }));
	}

	const auto Stops = [&](const ANightBarrier* Barrier) { return Barrier->IsStanding() && Barrier->IsBetween(From, Feet); };

	return IsOpen(Shelter->GetZone(From), Shelter->GetZone(Feet)) && !PostBarriers.ContainsByPredicate(Stops) && !Perimeter.ContainsByPredicate(Stops);
}

bool ANightGameMode::IsOpen(ENightZone From, ENightZone To) const
{
	return NightRules::IsOpen(From, To, bPerimeterBreached, bPostBreached);
}

bool ANightGameMode::CanWarn(const ANightZombie& Leaper, const ANightBarrier& Over) const
{
	return !Zombies.ContainsByPredicate([&](const ANightZombie* Other)
	{
		return Other != &Leaper && Other->GetTargetBarrier() == &Over && Other->IsWarning(Config->LeapWarning * 0.6f);
	});
}

bool ANightGameMode::IsInvaded() const
{
	return Zombies.ContainsByPredicate([this](const ANightZombie* Zombie) { return Zombie->IsAlive() && Shelter->GetZone(Zombie->GetFeet()) == ENightZone::Interior; });
}

UNightSurvivorComponent* ANightGameMode::FindPrey(const ANightZombie& Zombie, const UNightSurvivorComponent* Current) const
{
	const ENightZone From = Shelter->GetZone(Zombie.GetFeet());

	const bool bBrute = Zombie.GetType() == ENightZombieType::Brute;

	UNightSurvivorComponent* Best = nullptr;
	UNightSurvivorComponent* Kept = nullptr;

	float BestLength = UE_BIG_NUMBER;
	float KeptLength = UE_BIG_NUMBER;

	for (UNightSurvivorComponent* Person : Survivors)
	{
		float Length = 0.0f;

		// The navmesh is asked only for how long the way is, and only when there
		// is one.
		if (!(bBrute ? Person->IsAlive() && !Person->IsGrabbed() : Person->CanAct()) || !IsOpen(From, Shelter->GetZone(Person->GetFeet()))
			|| !FNightMover::CanReach(Zombie, Person->GetFeet(), UNightNavFilter_Zombie::StaticClass(), &Length))
		{
			continue;
		}

		if (Person == Current)
		{
			Kept = Person;
			KeptLength = Length;
		}

		if (Length < BestLength)
		{
			Best = Person;
			BestLength = Length;
		}
	}

	return Kept && !NightRules::ShouldChangePrey(KeptLength, BestLength) ? Kept : Best;
}

bool ANightGameMode::HasWayToSomebody(const ANightZombie& Zombie) const
{
	const ENightZone From = Shelter->GetZone(Zombie.GetFeet());

	return Survivors.ContainsByPredicate([&](const UNightSurvivorComponent* Person)
	{
		return Person->IsAlive() && IsOpen(From, Shelter->GetZone(Person->GetFeet()))
			&& FNightMover::CanReach(Zombie, Person->GetFeet(), UNightNavFilter_Zombie::StaticClass());
	});
}

ANightBarrier* ANightGameMode::FindPostByWay(const ANightZombie& Zombie) const
{
	ANightBarrier* Best = nullptr;

	float BestLength = UE_BIG_NUMBER;

	for (ANightBarrier* Barrier : PostBarriers)
	{
		if (!Barrier->IsStanding())
		{
			continue;
		}

		float Length = 0.0f;

		// Any way there is beats none.
		if (!FNightMover::CanReach(Zombie, Barrier->GetAttackPoint(0, Zombie.GetSimpleCollisionRadius()), UNightNavFilter_Zombie::StaticClass(), &Length))
		{
			Length = 1.0e6f + Barrier->DistanceTo(Zombie.GetFeet());
		}

		if (Length < BestLength)
		{
			Best = Barrier;
			BestLength = Length;
		}
	}

	return Best;
}

ANightBarrier* ANightGameMode::FindLeastPressedPost(const ANightZombie& Zombie) const
{
	TArray<FNightBarrierOption, TInlineAllocator<16>> Options;

	for (const ANightBarrier* Barrier : PostBarriers)
	{
		FNightBarrierOption& Option = Options.AddDefaulted_GetRef();

		// Its own place in the line does not count against it.
		Option.Attackers = Barrier->Attackers - (Barrier == Zombie.GetTargetBarrier() ? 1 : 0);

		Option.bStanding = Barrier->IsStanding()
			&& FNightMover::CanReach(Zombie, Barrier->GetAttackPoint(0, Zombie.GetSimpleCollisionRadius()), UNightNavFilter_Zombie::StaticClass(), &Option.Distance);
	}

	const int32 Index = NightRules::PickLeastPressed(Options);

	return Index != INDEX_NONE ? PostBarriers[Index].Get() : nullptr;
}

UNightSurvivorComponent* ANightGameMode::FindPreyWithin(const ANightZombie& Zombie, float Range) const
{
	UNightSurvivorComponent* Best = nullptr;

	float Least = Range;

	for (UNightSurvivorComponent* Person : Survivors)
	{
		float Length = 0.0f;

		if (FVector::Dist2D(Person->GetFeet(), Zombie.GetFeet()) < Least && Person->CanAct() && IsExposed(*Person, Zombie)
			&& FNightMover::CanReach(Zombie, Person->GetFeet(), UNightNavFilter_Zombie::StaticClass(), &Length) && Length < Least)
		{
			Best = Person;
			Least = Length;
		}
	}

	return Best;
}

UNightSurvivorComponent* ANightGameMode::FindLeaperPrey(const ANightZombie& Zombie) const
{
	const float Range = Config->LeaperChaseRange;

	UNightSurvivorComponent* Best = nullptr;

	float BestDistance = Range;

	for (UNightSurvivorComponent* Person : Survivors)
	{
		const float Distance = FVector::Dist2D(Person->GetFeet(), Zombie.GetFeet());

		if (Distance >= BestDistance || !Person->CanAct() || !IsExposed(*Person, Zombie))
		{
			continue;
		}

		float Length = 0.0f;

		// Behind a wall is not in reach, however close.
		if (Distance > Config->GrabReach
			&& (!FNightMover::CanReach(Zombie, Person->GetFeet(), UNightNavFilter_Zombie::StaticClass(), &Length) || Length > Range * 1.4f))
		{
			continue;
		}

		Best = Person;
		BestDistance = Distance;
	}

	return Best;
}

UNightSurvivorComponent* ANightGameMode::FindNearestLiving(const FVector& Point, const UNightSurvivorComponent* Except, bool bAbleOnly) const
{
	UNightSurvivorComponent* Best = nullptr;

	float BestDistance = UE_BIG_NUMBER;

	for (UNightSurvivorComponent* Person : Survivors)
	{
		const float Distance = FVector::DistSquared2D(Person->GetFeet(), Point);

		if (Person != Except && Person->IsAlive() && (!bAbleOnly || Person->CanAct()) && Distance < BestDistance)
		{
			Best = Person;
			BestDistance = Distance;
		}
	}

	return Best;
}

void ANightGameMode::NotifyHelpless(UNightSurvivorComponent* Person)
{
	OnHelpless.Broadcast(Person);
}

void ANightGameMode::NotifyGrabEnded(UNightSurvivorComponent* Person, ENightGrabEnd End)
{
	if (End == ENightGrabEnd::Killed)
	{
		OnPersonDied.Broadcast(Person);
	}
}

// ---------------------------------------------------------------------------
// Depot
// ---------------------------------------------------------------------------

int32 ANightGameMode::CountNear(const FVector& Point, float Within) const
{
	int32 Count = 0;

	for (const ANightZombie* Each : Zombies)
	{
		Count += Each->IsAlive() && FVector::Dist2D(Each->GetFeet(), Point) < Within ? 1 : 0;
	}

	return Count;
}

int32 ANightGameMode::TakeAmmo(FName Kind, int32 Count)
{
	int32* Left = Ammo.Find(Kind);

	const int32 Given = Left ? FMath::Clamp(Count, 0, *Left) : 0;

	if (Given > 0)
	{
		*Left -= Given;
	}

	return Given;
}

void ANightGameMode::SpendMaterial(int32 Count)
{
	Material = FMath::Max(0, Material - Count);

	Report.Repairs++;
}

bool ANightGameMode::UseSafeguard()
{
	if (Safeguards <= 0)
	{
		return false;
	}

	--Safeguards;

	return true;
}

bool ANightGameMode::CanTakeSafeguard(const UNightSurvivorComponent& Person) const
{
	return Depot && Safeguards > 0 && !Person.HasSafeguard() && FVector::DistSquared2D(Depot->GetActorLocation(), Person.GetFeet()) < FMath::Square(UseReach);
}

void ANightGameMode::SetDepot(const TMap<FName, int32>& InAmmo, int32 InMaterial, int32 InSafeguards)
{
	Ammo = InAmmo;
	Material = InMaterial;
	Safeguards = InSafeguards;
}

// ---------------------------------------------------------------------------
// Shots
// ---------------------------------------------------------------------------

bool ANightGameMode::HasLineOfFire(const FVector& From, const FVector& To) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NightLineOfFire), false);

	return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Params);
}

FVector ANightGameMode::FindAimPoint(const FVector& Origin, const FVector& Direction, float Range) const
{
	FHitResult Wall;

	float Length = GetWorld()->LineTraceSingleByChannel(Wall, Origin, Origin + Direction * Range, ECC_Visibility,
		FCollisionQueryParams(SCENE_QUERY_STAT(NightAimPoint), false)) ? Wall.Distance : Range;

	for (const ANightZombie* Zombie : Zombies)
	{
		float Distance = 0.0f;

		bool bHead = false;

		if (Zombie->IsAlive() && Zombie->TraceShot(Origin, Direction, Length, Distance, bHead))
		{
			Length = FMath::Min(Length, Distance);
		}
	}

	return Origin + Direction * Length;
}

int32 ANightGameMode::FireRay(const FVector& Origin, const FVector& Direction, const FVector& Muzzle, const UWeaponDefinition& Weapon, bool bTracer, UNightSurvivorComponent* By)
{
	const FWeaponSpec& Spec = Weapon.Spec;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(NightShot), false);

	FHitResult Wall;

	const bool bWall = GetWorld()->LineTraceSingleByChannel(Wall, Origin, Origin + Direction * Spec.Range, ECC_Visibility, Params);

	const float Length = bWall ? Wall.Distance : Spec.Range;

	struct FBody
	{
		ANightZombie* Zombie;

		float Distance;

		bool bHead;
	};

	TArray<FBody, TInlineAllocator<16>> Bodies;

	for (ANightZombie* Zombie : Zombies)
	{
		float Distance = 0.0f;

		bool bHead = false;

		if (Zombie->IsAlive() && Zombie->TraceShot(Origin, Direction, Length, Distance, bHead))
		{
			Bodies.Add({ Zombie, Distance, bHead });
		}
	}

	Bodies.Sort([](const FBody& A, const FBody& B) { return A.Distance < B.Distance; });

	const int32 Hits = FMath::Min(Bodies.Num(), Spec.MaxTargets);

	for (int32 Index = 0; Index < Hits; ++Index)
	{
		const FBody& Body = Bodies[Index];

		Body.Zombie->TakeShot(NightRules::ShotDamage(Spec, Body.Zombie->GetType(), Body.Distance, Body.bHead), Direction, Body.bHead,
			Weapon, Origin + Direction * Body.Distance);

		Body.Zombie->Notice(By);
	}

	const bool bStopped = Hits >= Spec.MaxTargets;

	if (bWall && !bStopped)
	{
		NightEffects::Impact(*this, *Config, Wall.ImpactPoint, Wall.ImpactNormal);
	}

	if (bTracer)
	{
		NightEffects::Tracer(*this, *Config, Muzzle, Origin + Direction * (bStopped ? Bodies[Hits - 1].Distance : Length));
	}

	return Hits;
}

ANightTurret* ANightGameMode::FindTurretInReach(const FVector& Feet) const
{
	for (ANightTurret* Turret : Turrets)
	{
		if (!Turret->GetGunner() && FVector::DistSquared2D(Turret->GetGunnerPoint(), Feet) < FMath::Square(UseReach))
		{
			return Turret;
		}
	}

	return nullptr;
}

ANightExplosive* ANightGameMode::FindDetonatorInReach(const FVector& Feet) const
{
	for (ANightExplosive* Explosive : Explosives)
	{
		if (Explosive->IsReady() && FVector::DistSquared2D(Explosive->GetDetonatorPoint(), Feet) < FMath::Square(UseReach))
		{
			return Explosive;
		}
	}

	return nullptr;
}

// ---------------------------------------------------------------------------
// End
// ---------------------------------------------------------------------------

void ANightGameMode::CheckEnd()
{
	// Whoever is turning is lost already, and has yet to be put down.
	const bool bAnyAlive = Survivors.ContainsByPredicate([](const UNightSurvivorComponent* Person) { return Person->IsAlive() && !Person->IsTurning(); });
	const bool bAnyTurning = Survivors.ContainsByPredicate([](const UNightSurvivorComponent* Person) { return Person->IsTurning(); });

	if (!Survivors.IsEmpty() && !bAnyAlive)
	{
		EndNight(ENightOutcome::Defeat);
	}
	else if (bWaves && !bAnyTurning && Report.Kills() >= Report.ZombiesTotal)
	{
		EndNight(ENightOutcome::Victory);
	}
}

void ANightGameMode::EndNight(ENightOutcome Outcome)
{
	Report.Outcome = Outcome;
	Report.AmmoLeft = Ammo;
	Report.MaterialLeft = Material;

	if (!FrameMs.IsEmpty())
	{
		double Sum = 0.0;

		for (const float Ms : FrameMs) { Sum += Ms; }

		FrameMs.Sort();

		Report.FrameMsAverage = float(Sum / FrameMs.Num());
		Report.FrameMsP99 = FrameMs[FrameMs.Num() * 99 / 100];
	}

	if (Outcome == ENightOutcome::Victory && Sky)
	{
		Sky->SetDawn(1.0f);
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightGameMode] Night over: %s after %.0f s, %d of %d killed, %d deaths"),
		*UEnum::GetValueAsString(Outcome), Report.Seconds, Report.Kills(), Report.ZombiesTotal, Report.Deaths);

	NightAudio::PlayInterface(this, Config, Outcome == ENightOutcome::Victory ? TEXT("Victory") : TEXT("Defeat"));

	OnOver.Broadcast(Report);

	if (!CommandLine.ReportPath.IsEmpty())
	{
		Report.Save(CommandLine.ReportPath);

		QuitIn = 1.0f;
	}
}
