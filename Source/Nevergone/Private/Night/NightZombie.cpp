// Copyright Xyzto Works

#include "Night/NightZombie.h"

#include "Night/NightAnim.h"
#include "Night/NightAudio.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightEffects.h"
#include "Night/NightGameMode.h"
#include "Night/NightRules.h"
#include "Night/NightShelter.h"
#include "Night/NightSurvivorComponent.h"
#include "Nevergone.h"
#include "Weapons/WeaponDefinition.h"
#include "Weapons/WeaponRules.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	// How much nearer to its target it has to get to count as getting anywhere.
	constexpr float ProgressDistance = 70.0f;

	// A barrier that has just fallen is still in the navmesh for a moment: a
	// zombie gives up on a way only after this long without one.
	constexpr float NoWaySeconds = 2.0f;

	// Bodies this close push each other apart.
	constexpr float PersonalSpace = 85.0f;

	constexpr float StaggerSeconds = 0.35f;

	constexpr float ReleaseStaggerSeconds = 1.6f;
}

ANightZombie::ANightZombie()
{
	PrimaryActorTick.bCanEverTick = true;

	AutoPossessAI = EAutoPossessAI::Disabled;

	AIControllerClass = nullptr;

	UCapsuleComponent* Capsule = GetCapsuleComponent();

	// Walks through its own kind: a crowd held apart by steering never jams in
	// a gap the way colliding capsules do.
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Capsule->SetCanEverAffectNavigation(false);

	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));

	UCharacterMovementComponent* Movement = GetCharacterMovement();

	Movement->bRunPhysicsWithNoController = true;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 420.0f, 0.0f);
	Movement->MaxAcceleration = 1600.0f;
	Movement->bUseRVOAvoidance = false;
}

const FNightZombieSpec& ANightZombie::GetSpec() const
{
	return Config->GetZombie(Type);
}

UNightZombieAnimInstance* ANightZombie::GetAnim() const
{
	return Cast<UNightZombieAnimInstance>(GetMesh()->GetAnimInstance());
}

void ANightZombie::Setup(ANightGameMode* InMode, ENightZombieType InType, FRandomStream& Random)
{
	Mode = InMode;
	Config = Mode->GetConfig();
	Type = InType;

	const FNightZombieSpec& Spec = GetSpec();

	Health = Spec.Health;
	Speed = Spec.Speed * (1.0f + Random.FRandRange(-Spec.SpeedVariation, Spec.SpeedVariation));
	NextVoice = Random.FRandRange(0.5f, 5.0f);
	ThinkIn = Random.FRandRange(0.0f, 0.25f);
	bInsists = Type == ENightZombieType::Common && Random.FRand() < Mode->GetInsistShare();

	// Paths are made for a body this wide, and the way into a post is 248 cm
	// high: a bigger one hangs on every corner and never fits under the lintel.
	// What the shots and the eyes meet is still as big as the spec says.
	constexpr float WidestOnPath = 42.0f;
	constexpr float TallestOnPath = 110.0f;

	GetCapsuleComponent()->SetCapsuleSize(FMath::Min(Spec.Radius, WidestOnPath), FMath::Min(Spec.HalfHeight, TallestOnPath));

	USkeletalMeshComponent* Body = GetMesh();

	Body->SetSkeletalMesh(Config->ZombieMesh);
	Body->SetAnimInstanceClass(UNightZombieAnimInstance::StaticClass());
	Body->SetRelativeScale3D(Spec.MeshScale);

	// The mesh is a centimetre tall until it is animated. Posed only when seen,
	// it could be too small to be seen, and stay an invisible zombie.
	if (FApp::CanEverRender())
	{
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f));

	const FName Skin = Type == ENightZombieType::Brute ? FName(TEXT("BruteSkin")) : Type == ENightZombieType::Leaper ? FName(TEXT("LeaperSkin")) : FName();

	if (!Skin.IsNone())
	{
		Body->SetOverlayMaterial(Config->Material(Skin));
	}

	if (Type == ENightZombieType::Brute)
	{
		NightEffects::DressBrute(*this, *Config);
	}

	if (UNightZombieAnimInstance* Anim = GetAnim())
	{
		const bool bCrawls = Type == ENightZombieType::Leaper;

		Anim->Play(Config->Anim(bCrawls ? TEXT("ZombieRunningCrawl") : TEXT("ZombieRun")), true, 1.0f, true, Random.FRand() * 0.6f);
	}
}

FVector ANightZombie::GetFeet() const
{
	return GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector ANightZombie::GetHeadLocation() const
{
	// The bone, while somebody is looking at it; the figures in the spec when
	// the pose is not being updated.
	if (GetMesh()->WasRecentlyRendered(0.2f))
	{
		static const FName HeadBone(TEXT("mixamorig_Head"));

		if (GetMesh()->GetBoneIndex(HeadBone) != INDEX_NONE)
		{
			return GetMesh()->GetBoneLocation(HeadBone) + FVector(0.0f, 0.0f, 6.0f);
		}
	}

	return GetFeet() + FVector(0.0f, 0.0f, GetSpec().HeadHeight) + GetActorForwardVector() * GetSpec().HeadForward;
}

FVector ANightZombie::GetChestLocation() const
{
	return GetFeet() + FVector(0.0f, 0.0f, GetSpec().HalfHeight * 1.25f);
}

bool ANightZombie::TraceShot(const FVector& Origin, const FVector& Direction, float Length, float& OutDistance, bool& bOutHead) const
{
	const FVector Head = GetHeadLocation();

	float HeadDistance = 0.0f;

	const float HeadRadius = GetSpec().HeadRadius;

	bOutHead = WeaponRules::RayHitsCapsule(Origin, Direction, Length, Head, Head + FVector(0.0f, 0.0f, 1.0f), HeadRadius, HeadDistance);

	if (bOutHead)
	{
		OutDistance = HeadDistance;

		return true;
	}

	const float Radius = GetSpec().Radius * 0.85f;
	const float Half = FMath::Max(1.0f, GetSpec().HalfHeight - Radius);

	const FVector Centre = GetFeet() + FVector(0.0f, 0.0f, GetSpec().HalfHeight);

	return WeaponRules::RayHitsCapsule(Origin, Direction, Length, Centre - FVector(0.0f, 0.0f, Half), Centre + FVector(0.0f, 0.0f, Half * 0.9f), Radius, OutDistance);
}

void ANightZombie::TakeShot(float Damage, const FVector& Direction, bool bHead, const UWeaponDefinition& Weapon, const FVector& Where)
{
	const float Push = Weapon.Spec.Push;

	if (!IsAlive())
	{
		return;
	}

	NightEffects::Blood(*this, *Config, Where, Direction, bHead);

	if (GetSpec().bStaggers && Push > 0.0f && State != ENightZombieState::Leaping && State != ENightZombieState::Crouching && State != ENightZombieState::Grabbing)
	{
		GetCharacterMovement()->Velocity += Direction.GetSafeNormal2D() * Push * 4.0f;

		StaggerLeft = StaggerSeconds;

		SetState(ENightZombieState::Staggered);
	}

	TakeRawDamage(Damage, Weapon.bAtPost ? TEXT("Turret") : TEXT("Shot"), Direction);
}

void ANightZombie::TakeRawDamage(float Damage, FName Cause, const FVector& Direction)
{
	if (!IsAlive())
	{
		return;
	}

	Health -= Damage;

	if (Health <= 0.0f)
	{
		Die(Direction, Cause);
	}
}

void ANightZombie::Slow(float Scale, float Seconds)
{
	SlowScale = Scale;
	SlowLeft = Seconds;
}

void ANightZombie::Notice(UNightSurvivorComponent* By)
{
	// Only while it is after people, and never twice in a row, unless to save
	// somebody on the ground.
	if (Type != ENightZombieType::Brute || !IsAlive() || !TargetPerson.IsValid() || (DrawnLeft > 0.0f && !TargetPerson->IsDown()) || !By || !By->CanAct()
		|| By == TargetPerson || FVector::Dist2D(By->GetFeet(), GetFeet()) > Config->BruteNoticeRange)
	{
		return;
	}

	// Off somebody on the ground at once; a blow at anybody else falls first.
	const bool bSpares = State == ENightZombieState::Winding && TargetPerson->IsDown();

	Drawn = By;
	DrawnLeft = Config->BruteNoticeSeconds;
	ThinkIn = 0.0f;

	if (bSpares)
	{
		SetState(ENightZombieState::Moving);
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightZombie] %s turns to %s"), *GetNameSafe(this), *GetNameSafe(By->GetOwner()));
}

void ANightZombie::Reconsider()
{
	ThinkIn = 0.0f;
	PreyIn = 0.0f;

	// The ways changed for everybody.
	Progress.Restart();
}

void ANightZombie::Daze(const FVector& Direction)
{
	if (Type != ENightZombieType::Brute || !IsAlive())
	{
		return;
	}

	// Its post stays its post.
	TargetPerson = nullptr;
	Drawn = nullptr;
	DrawnLeft = 0.0f;

	Mover.Reset();

	StaggerLeft = Config->BruteDazedSeconds;

	SetState(ENightZombieState::Staggered);

	LaunchCharacter(Direction.GetSafeNormal2D() * 850.0f + FVector(0.0f, 0.0f, 260.0f), true, true);
}

bool ANightZombie::IsBlowOver(const FVector& Point, float Margin) const
{
	return State == ENightZombieState::Winding
		&& NightRules::IsUnderBlow(GetFeet(), GetActorForwardVector(), Point, Config->BlowReach + Margin, Config->BlowHalfArc + Margin * 0.3f);
}

void ANightZombie::Die(const FVector& Direction, FName Cause)
{
	UNightSurvivorComponent* Victim = State == ENightZombieState::Grabbing ? TargetPerson.Get() : nullptr;

	SetState(ENightZombieState::Dead);

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->SetComponentTickEnabled(false);

	// A leaper dies in the air: it falls where it is.
	if (Mode)
	{
		FHitResult Ground;

		const FVector From = GetActorLocation();

		if (GetWorld()->LineTraceSingleByObjectType(Ground, From, From - FVector(0.0f, 0.0f, 600.0f), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			SetActorLocation(Ground.ImpactPoint + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
		}
	}

	if (UNightZombieAnimInstance* Anim = GetAnim())
	{
		Anim->Play(Config->Anim(Type == ENightZombieType::Brute ? TEXT("ZombieDying") : TEXT("ZombieDeath")), false,
			Type == ENightZombieType::Brute ? 1.1f : 1.6f, true);
	}

	NightAudio::Play(this, Config, TEXT("ZombieDeath"), GetActorLocation(), 0.7f, GetSpec().VoicePitch, this);

	SetLifeSpan(Config->CorpseSeconds);

	if (Victim)
	{
		Victim->EndGrab(ENightGrabEnd::Rescued);
	}

	Mode->NotifyZombieDied(this, Cause);
}

void ANightZombie::SetState(ENightZombieState NewState)
{
	if (State == NewState)
	{
		return;
	}

	const ENightZombieState Old = State;

	State = NewState;
	StateTime = 0.0f;

	// Being shot is no way of getting anywhere.
	if (Old != ENightZombieState::Staggered && State != ENightZombieState::Staggered)
	{
		Progress.Restart();
	}

	// The light of a crouch goes out with it.
	if (Old == ENightZombieState::Crouching)
	{
		GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		NightEffects::Glare(*this, 0.0f);
	}

	UNightZombieAnimInstance* Anim = GetAnim();

	if (!Anim)
	{
		return;
	}

	const bool bCrawls = Type == ENightZombieType::Leaper;

	switch (State)
	{
		case ENightZombieState::Moving:
			Anim->Play(Config->Anim(bCrawls ? TEXT("ZombieRunningCrawl") : TEXT("ZombieRun")), true);
			break;

		case ENightZombieState::Attacking:
			Anim->Play(Config->Anim(TEXT("ZombieAttack")), true, 2.57f / GetSpec().AttackInterval, true);
			// The first blow lands as the arm comes down.
			NextHit = GetSpec().AttackInterval * 0.45f;
			break;

		case ENightZombieState::Crouching:
			Anim->Play(Config->Anim(TEXT("ZombieRunningCrawl")), true, 0.0f);
			break;

		case ENightZombieState::Winding:
			// Its arms come down as the warning ends.
			Anim->Play(Config->Anim(TEXT("ZombieAttack")), false, 1.16f / Config->BlowWarning, true);
			break;

		case ENightZombieState::Leaping:
			Anim->Play(Config->Anim(TEXT("ZombieRunningCrawl")), true, 0.35f);
			break;

		case ENightZombieState::Grabbing:
			Anim->Play(Config->Anim(TEXT("ZombieNeckBite")), true, 1.2f, true);
			break;

		case ENightZombieState::Staggered:
			Anim->Play(Config->Anim(TEXT("ZombieIdle")), true, 1.5f);
			break;

		default:
			break;
	}
}

// ---------------------------------------------------------------------------
// Choosing
// ---------------------------------------------------------------------------

void ANightZombie::Think()
{
	const FVector Feet = GetFeet();

	const ENightZone Zone = Mode->GetShelter()->GetZone(Feet);

	UNightSurvivorComponent* Before = TargetPerson.Get();

	TargetPerson = nullptr;

	if (Type == ENightZombieType::Brute)
	{
		ThinkBrute(Zone, Before);
		return;
	}

	if (bInsists && ThinkInsist(Zone, Before))
	{
		return;
	}

	if (GetSpec().bGrabs)
	{
		if (Type == ENightZombieType::Leaper)
		{
			TargetPerson = Mode->FindLeaperPrey(*this);
		}
		else
		{
			// Whoever it can walk to comes before any barrier.
			const bool bStill = Before && Before->IsAlive() && Mode->IsOpen(Zone, Mode->GetShelter()->GetZone(Before->GetFeet()));

			if (PreyIn > 0.0f && (bStill || !Before))
			{
				TargetPerson = Before;
			}
			else
			{
				TargetPerson = Mode->FindPrey(*this, Before);

				// Each in its own time: a breach sets them all looking at once.
				PreyIn = Config->PreySeconds * FMath::FRandRange(0.7f, 1.3f);

				// Held or on the ground, and nobody else to go for: it stays by them.
				if (!TargetPerson.IsValid() && bStill && !Before->CanAct())
				{
					TargetPerson = Before;
				}
			}
		}

		// Once inside, the boards are no use to it.
		if (!TargetPerson.IsValid() && Zone == ENightZone::Interior)
		{
			TargetPerson = Mode->FindNearestLiving(Feet, nullptr);
		}

		if (TargetPerson.IsValid())
		{
			SetTargetBarrier(nullptr);
			return;
		}
	}

	const TArray<TObjectPtr<ANightBarrier>>& Barriers = Zone == ENightZone::Outside ? Mode->GetPerimeter() : Mode->GetPostBarriers();

	TArray<FNightBarrierOption, TInlineAllocator<16>> Options;

	for (const ANightBarrier* Barrier : Barriers)
	{
		FNightBarrierOption& Option = Options.AddDefaulted_GetRef();

		Option.Distance = Barrier->DistanceTo(Feet);
		Option.bStanding = Barrier->IsStanding();

		// Its own place in the line does not count against it.
		Option.Attackers = Barrier->Attackers - (Barrier == TargetBarrier ? 1 : 0);

		Option.bManned = Barrier->Post && Mode->FindOccupant(*Barrier->Post) != nullptr;
	}

	const int32 Index = Zone == ENightZone::Outside
		? NightRules::PickPerimeter(Options, Config->AttackersPerBarrier)
		: NightRules::PickPost(Options, Type, Config->AttackersPerBarrier);

	ANightBarrier* Picked = Index != INDEX_NONE ? Barriers[Index].Get() : nullptr;

	SetTargetBarrier(Picked);

	if (Picked)
	{
		return;
	}

	// No barrier left: whoever is alive, wherever they are.
	TargetPerson = Mode->FindNearestLiving(Feet, nullptr);
}

bool ANightZombie::ThinkInsist(ENightZone Zone, const UNightSurvivorComponent* Before)
{
	// The boards it was tearing at when the first post fell are its post too.
	const ANightBarrier* At = OwnPost.IsValid() ? OwnPost.Get() : State == ENightZombieState::Attacking ? TargetBarrier.Get() : nullptr;

	if (At && At->Kind == ENightBarrierKind::Post && !At->IsStanding())
	{
		bInsists = false;
		OwnPost = nullptr;

		return false;
	}

	// Drawn indoors it stays there: nobody turns back from a house with people.
	if (Zone == ENightZone::Interior)
	{
		bInsists = false;
		OwnPost = nullptr;

		return false;
	}

	if (!Mode->IsShelterBreached() || !Mode->IsOpen(Zone, ENightZone::Yard))
	{
		OwnPost = nullptr;

		return false;
	}

	// Whoever it is already after gets a little further before it lets go.
	if (UNightSurvivorComponent* Near = Mode->FindPreyWithin(*this, Config->InsistPreyRange * (Before ? 1.5f : 1.0f)))
	{
		TargetPerson = Near;

		SetTargetBarrier(nullptr);

		return true;
	}

	if (!OwnPost.IsValid() || NoWay > NoWaySeconds)
	{
		NoWay = 0.0f;

		OwnPost = Mode->FindLeastPressedPost(*this);
	}

	if (!OwnPost.IsValid())
	{
		return false;
	}

	SetTargetBarrier(OwnPost.Get());

	return true;
}

void ANightZombie::ThinkBrute(ENightZone Zone, UNightSurvivorComponent* Before)
{
	ANightBarrier* Own = TargetBarrier.Get();

	const bool bPost = Own && Own->Kind == ENightBarrierKind::Post;

	// Its own post, whoever broke it. Another one down is no business of its.
	if (!bHunting && ((bPost && !Own->IsStanding()) || (!Own && Zone == ENightZone::Interior)))
	{
		bHunting = true;
		NobodyFor = 0.0f;

		// Each one is told of once: with every post down and nobody in reach it
		// gives up and goes in again at each thought.
		if (!bBeenInside)
		{
			bBeenInside = true;

			++Mode->GetReport().BrutesInside;

			UE_LOG(LogNevergone, Log, TEXT("[NightZombie] %s goes in after people by %s"), *GetNameSafe(this), *GetNameSafe(Own));
		}
	}

	if (bHunting)
	{
		TargetPerson = FindVictim(Before);

		if (TargetPerson.IsValid())
		{
			NobodyFor = 0.0f;

			SetTargetBarrier(nullptr);

			if (TargetPerson != Before)
			{
				UE_LOG(LogNevergone, Log, TEXT("[NightZombie] %s goes for %s"), *GetNameSafe(this), *GetNameSafe(TargetPerson->GetOwner()));
			}

			return;
		}

		// Another zombie holds the only one it could reach: it waits for them.
		// With no way at all it goes on through the gap for a moment, until the
		// navmesh knows of it.
		if (Mode->HasWayToSomebody(*this))
		{
			NobodyFor = 0.0f;
			return;
		}

		if ((bPost && !Own->IsStanding()) && NobodyFor < NoWaySeconds)
		{
			return;
		}

		bHunting = false;

		SetTargetBarrier(nullptr);

		Own = nullptr;
	}

	if (Zone == ENightZone::Outside)
	{
		TArray<FNightBarrierOption, TInlineAllocator<16>> Options;

		for (const ANightBarrier* Barrier : Mode->GetPerimeter())
		{
			Options.Add({ Barrier->DistanceTo(GetFeet()), Barrier->IsStanding() });
		}

		// It does not mind the crowd.
		const int32 Index = NightRules::PickPerimeter(Options, MAX_int32);

		SetTargetBarrier(Options.IsValidIndex(Index) ? Mode->GetPerimeter()[Index].Get() : nullptr);
	}
	else if (!Own || Own->Kind != ENightBarrierKind::Post || NoWay > NoWaySeconds)
	{
		// Chosen once, by the way there and not in a straight line.
		NoWay = 0.0f;

		SetTargetBarrier(Mode->FindPostByWay(*this));

		if (TargetBarrier.IsValid())
		{
			UE_LOG(LogNevergone, Log, TEXT("[NightZombie] %s takes %s"), *GetNameSafe(this), *GetNameSafe(TargetBarrier.Get()));
		}
	}

	if (!TargetBarrier.IsValid())
	{
		// Nothing left to break.
		TargetPerson = FindVictim(Before);

		if (!TargetPerson.IsValid())
		{
			TargetPerson = Before;
			TargetPerson = PickVictim();
		}
	}
}

UNightSurvivorComponent* ANightZombie::FindVictim(UNightSurvivorComponent* Before)
{
	if (UNightSurvivorComponent* By = Drawn.Get(); By && DrawnLeft > 0.0f && By->IsAlive() && !By->IsGrabbed()
		&& FNightMover::CanReach(*this, By->GetFeet(), UNightNavFilter_Zombie::StaticClass()))
	{
		return By;
	}

	const ANightShelter& Shelter = *Mode->GetShelter();

	if (PreyIn > 0.0f && Before && Before->IsAlive() && !Before->IsGrabbed() && Mode->IsOpen(Shelter.GetZone(GetFeet()), Shelter.GetZone(Before->GetFeet())))
	{
		return Before;
	}

	PreyIn = Config->PreySeconds * FMath::FRandRange(0.7f, 1.3f);

	return Mode->FindPrey(*this, Before);
}

void ANightZombie::SetTargetBarrier(ANightBarrier* Barrier)
{
	if (Barrier == TargetBarrier)
	{
		return;
	}

	if (ANightBarrier* Old = TargetBarrier.Get())
	{
		--Old->Attackers;
	}

	TargetBarrier = Barrier;

	if (Barrier)
	{
		Slot = Barrier->Attackers++;
	}
}

UNightSurvivorComponent* ANightZombie::PickVictim() const
{
	if (DrawnLeft > 0.0f && Drawn.IsValid() && Drawn->IsAlive() && !Drawn->IsGrabbed())
	{
		return Drawn.Get();
	}

	UNightSurvivorComponent* Best = nullptr;

	float BestDistance = UE_BIG_NUMBER;

	for (UNightSurvivorComponent* Person : Mode->GetSurvivors())
	{
		if (!Person->IsAlive() || Person->IsGrabbed())
		{
			continue;
		}

		// It stays with the one it was after, unless another is much nearer.
		const float Distance = FVector::Dist2D(Person->GetFeet(), GetFeet()) * (Person == TargetPerson ? 0.6f : 1.0f);

		if (Distance < BestDistance)
		{
			Best = Person;
			BestDistance = Distance;
		}
	}

	return Best;
}

bool ANightZombie::GetGoal(FVector& OutGoal) const
{
	if (const UNightSurvivorComponent* Person = TargetPerson.Get())
	{
		OutGoal = Person->GetFeet();

		return true;
	}

	if (const ANightBarrier* Barrier = TargetBarrier.Get())
	{
		OutGoal = Barrier->IsStanding() ? Barrier->GetAttackPoint(Slot, GetCapsuleComponent()->GetScaledCapsuleRadius()) : Barrier->GetInnerPoint();

		return true;
	}

	return false;
}

// ---------------------------------------------------------------------------
// Doing
// ---------------------------------------------------------------------------

void ANightZombie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Mode || !IsAlive())
	{
		return;
	}

	StateTime += DeltaSeconds;

	SlowLeft = FMath::Max(0.0f, SlowLeft - DeltaSeconds);
	DrawnLeft = FMath::Max(0.0f, DrawnLeft - DeltaSeconds);

	GetCharacterMovement()->MaxWalkSpeed = Speed * (SlowLeft > 0.0f ? SlowScale : 1.0f);

	UpdateVoice(DeltaSeconds);

	switch (State)
	{
		case ENightZombieState::Crouching:
			TickCrouch(DeltaSeconds);
			return;

		case ENightZombieState::Leaping:
			TickLeap(DeltaSeconds);
			return;

		case ENightZombieState::Winding:
			// It follows them only at first: what comes down is where it was
			// already looking, and a few steps are enough to be out of it.
			if (const UNightSurvivorComponent* Victim = TargetPerson.Get(); Victim && StateTime < Config->BlowWarning * 0.35f)
			{
				const FRotator To(0.0f, (Victim->GetFeet() - GetFeet()).Rotation().Yaw, 0.0f);

				SetActorRotation(FMath::RInterpTo(GetActorRotation(), To, DeltaSeconds, 8.0f));
			}

			if (StateTime >= Config->BlowWarning)
			{
				Strike();
			}

			return;

		case ENightZombieState::Recovering:
			if (StateTime >= Config->BlowRecovery)
			{
				SetState(ENightZombieState::Moving);
			}

			return;

		case ENightZombieState::Grabbing:
			if (const UNightSurvivorComponent* Victim = TargetPerson.Get())
			{
				SetActorRotation((Victim->GetFeet() - GetFeet()).GetSafeNormal2D().Rotation());
			}
			return;

		case ENightZombieState::Staggered:
			StaggerLeft -= DeltaSeconds;

			if (StaggerLeft <= 0.0f)
			{
				SetState(ENightZombieState::Moving);
			}
			return;

		default:
			break;
	}

	if (Mode->IsOver())
	{
		return;
	}

	ThinkIn -= DeltaSeconds;
	PreyIn -= DeltaSeconds;

	if (ThinkIn <= 0.0f)
	{
		ThinkIn = 0.25f;

		Think();
	}

	if (GetSpec().bGrabs ? TryGrab() : TryWindUp())
	{
		return;
	}

	if (State == ENightZombieState::Attacking)
	{
		AttackBarrier(DeltaSeconds);
	}
	else
	{
		Move(DeltaSeconds);
	}

	UpdateStuck(DeltaSeconds);
}

void ANightZombie::Move(float DeltaSeconds)
{
	FVector Goal;

	if (!GetGoal(Goal))
	{
		return;
	}

	const FVector Feet = GetFeet();

	ANightBarrier* Barrier = TargetPerson.IsValid() ? nullptr : TargetBarrier.Get();

	if (Barrier && Barrier->IsStanding())
	{
		const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();

		const float Distance = Barrier->DistanceTo(Feet);

		// Over every one of them: it never stops to tear at boards.
		const bool bPerimeter = Barrier->Kind == ENightBarrierKind::Perimeter;

		if (Type == ENightZombieType::Leaper)
		{
			// Straight at the opening, never along the wall beside it.
			const FVector Local = GetFeet() - Barrier->GetActorLocation();

			const bool bFacing = bPerimeter || ((Local | Barrier->GetActorForwardVector()) > 0.0
				&& FMath::Abs(Local | Barrier->GetActorRightVector()) < Barrier->Width * 0.5f - 30.0f);

			if (bFacing && Distance < (bPerimeter ? 260.0f : Config->PostLeapDistance) && Mode->CanWarn(*this, *Barrier))
			{
				SetState(ENightZombieState::Crouching);

				GetCharacterMovement()->StopMovementImmediately();

				NightAudio::Play(this, Config, TEXT("LeaperScream"), GetActorLocation(), 1.4f, 1.2f, this);
				return;
			}
		}
		else if (Distance < Radius + 60.0f && FVector::Dist2D(Feet, Goal) < 130.0f)
		{
			SetState(ENightZombieState::Attacking);

			return;
		}
	}

	NobodyFor += DeltaSeconds;

	FVector Direction = FVector::ZeroVector;

	if (Mover.UpdatePath(*this, Goal, UNightNavFilter_Zombie::StaticClass()))
	{
		Direction = Mover.Steer(*this);

		NoWay = 0.0f;
	}
	else
	{
		NoWay += DeltaSeconds;
	}

	// Off the navmesh or at the last step: straight there.
	if (Direction.IsNearlyZero() && FVector::Dist2D(Feet, Goal) > 25.0f)
	{
		Direction = (Goal - Feet).GetSafeNormal2D();
	}

	FVector Apart = FVector::ZeroVector;

	for (const ANightZombie* Other : Mode->GetZombies())
	{
		if (Other == this || !Other->IsAlive())
		{
			continue;
		}

		const FVector Away = (GetActorLocation() - Other->GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);

		const float Distance = Away.Size();

		if (Distance < PersonalSpace && Distance > 1.0f)
		{
			Apart += Away / Distance * (1.0f - Distance / PersonalSpace);
		}
	}

	AddMovementInput((Direction + Apart * 0.7f).GetClampedToMaxSize(1.0f));

	// Feet matching the ground, as far as one run cycle allows.
	if (UNightZombieAnimInstance* Anim = GetAnim())
	{
		const float Stride = (Type == ENightZombieType::Leaper ? 420.0f : 330.0f) * GetSpec().MeshScale.Z;

		Anim->Current.Rate = FMath::Clamp(GetVelocity().Size2D() / Stride, 0.35f, 1.8f);
	}

	if (Type == ENightZombieType::Brute)
	{
		NextStep -= DeltaSeconds;

		if (NextStep <= 0.0f && GetVelocity().Size2D() > 50.0f)
		{
			NextStep = 0.75f;

			NightAudio::Play(this, Config, TEXT("BruteStep"), GetFeet(), 1.0f, 1.0f, this);
		}
	}
}

void ANightZombie::AttackBarrier(float DeltaSeconds)
{
	ANightBarrier* Barrier = TargetBarrier.Get();

	if (!Barrier || !Barrier->IsStanding() || TargetPerson.IsValid()
		|| Barrier->DistanceTo(GetFeet()) > GetCapsuleComponent()->GetScaledCapsuleRadius() + 110.0f)
	{
		SetState(ENightZombieState::Moving);

		return;
	}

	const FRotator Facing(0.0f, (-Barrier->GetActorForwardVector()).Rotation().Yaw, 0.0f);

	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 8.0f));

	NextHit -= DeltaSeconds;

	if (NextHit > 0.0f)
	{
		return;
	}

	NextHit += GetSpec().AttackInterval;

	Barrier->TakeHit(GetSpec().BarrierDamage, this);

	if (Type == ENightZombieType::Brute)
	{
		NightAudio::Play(this, Config, TEXT("BruteHit"), Barrier->GetActorLocation(), 1.3f, 1.0f, this);
	}
}

void ANightZombie::TickCrouch(float DeltaSeconds)
{
	const ANightBarrier* Over = TargetBarrier.Get();

	if (!Over || !Over->IsStanding() || Mode->IsOver())
	{
		SetState(ENightZombieState::Moving);
		return;
	}

	const float Share = FMath::Min(1.0f, StateTime / Config->LeapWarning);

	// Rears up shaking, its eyes brighter all the time.
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.0f, (-Over->GetActorForwardVector()).Rotation().Yaw, 0.0f), DeltaSeconds, 10.0f));

	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f) + FRotator(0.0f, FMath::Sin(StateTime * 55.0f) * 5.0f * Share, -24.0f * Share));

	NightEffects::Glare(*this, Share);

	if (Share >= 1.0f)
	{
		BeginLeap(*Over);
	}
}

void ANightZombie::BeginLeap(const ANightBarrier& Over)
{
	LeapFrom = GetActorLocation();

	LeapPrey = Over.Kind == ENightBarrierKind::Post && Over.Post ? Mode->FindOccupant(*Over.Post) : nullptr;

	if (Over.Kind == ENightBarrierKind::Post)
	{
		// On whoever is behind the boards, or just past them.
		const FVector Feet = LeapPrey.IsValid() ? LeapPrey->GetFeet() + Over.GetActorForwardVector() * 60.0f : Over.GetInnerPoint();

		LeapTo = FVector(Feet.X, Feet.Y, (LeapPrey.IsValid() ? Feet.Z : GetFeet().Z + 2.0f) + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 1.0f);
		LeapTop = Config->PostLeapHeight;
	}
	else
	{
		// Straight across from where it is, a couple of metres inside.
		const FVector Along = Over.GetActorRightVector();
		const FVector Local = LeapFrom - Over.GetActorLocation();

		const float Side = FMath::Clamp(float(Local | Along), -Over.Width * 0.5f + 50.0f, Over.Width * 0.5f - 50.0f);

		LeapTo = Over.GetActorLocation() + Along * Side - Over.GetActorForwardVector() * 280.0f;
		LeapTo.Z = LeapFrom.Z;
		LeapTop = Config->LeapHeight;
	}

	SetTargetBarrier(nullptr);

	Mover.Reset();

	GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	SetState(ENightZombieState::Leaping);
}

void ANightZombie::TickLeap(float DeltaSeconds)
{
	const float Alpha = FMath::Min(1.0f, StateTime / Config->LeapSeconds);

	FVector Location = FMath::Lerp(LeapFrom, LeapTo, Alpha);

	Location.Z += FMath::Sin(Alpha * UE_PI) * LeapTop;

	SetActorLocationAndRotation(Location, FRotator(FMath::Lerp(25.0f, -25.0f, Alpha), (LeapTo - LeapFrom).Rotation().Yaw, 0.0f));

	if (Alpha >= 1.0f)
	{
		SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));

		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		GetCharacterMovement()->Velocity = FVector::ZeroVector;

		SetState(ENightZombieState::Moving);

		ThinkIn = 0.0f;

		// Straight into its hands, unless they stepped away in time.
		if (UNightSurvivorComponent* Prey = LeapPrey.Get(); Prey && FVector::Dist2D(Prey->GetFeet(), GetFeet()) < Config->GrabReach * 1.2f)
		{
			Grab(*Prey);
		}

		LeapPrey = nullptr;
	}
}

bool ANightZombie::TryWindUp()
{
	const UNightSurvivorComponent* Person = TargetPerson.Get();

	if (!Person || State != ENightZombieState::Moving || FVector::Dist2D(Person->GetFeet(), GetFeet()) > Config->BlowReach * 0.75f
		|| !Mode->IsExposed(*Person, *this)
		|| !Mode->HasLineOfFire(GetChestLocation(), Person->GetFeet() + FVector(0.0f, 0.0f, 60.0f)))
	{
		return false;
	}

	GetCharacterMovement()->StopMovementImmediately();

	SetState(ENightZombieState::Winding);

	NightAudio::Play(this, Config, TEXT("BruteVoice"), GetHeadLocation(), 1.8f, 0.8f, this);

	return true;
}

void ANightZombie::Strike()
{
	NightAudio::Play(this, Config, TEXT("BruteHit"), GetFeet() + GetActorForwardVector() * 120.0f, 1.4f, 0.9f, this);

	for (UNightSurvivorComponent* Person : TArray<TObjectPtr<UNightSurvivorComponent>>(Mode->GetSurvivors()))
	{
		// Never through whole boards: it passes standing posts on its way in.
		if (Person->IsAlive() && IsBlowOver(Person->GetFeet()) && Mode->IsExposed(*Person, *this)
			&& Mode->HasLineOfFire(GetChestLocation(), Person->GetFeet() + FVector(0.0f, 0.0f, 60.0f)))
		{
			Person->TakeBlow(*this);
		}
	}

	SetState(ENightZombieState::Recovering);
}

bool ANightZombie::TryGrab()
{
	UNightSurvivorComponent* Person = TargetPerson.Get();

	if (!Person || FVector::Dist2D(Person->GetFeet(), GetFeet()) > Config->GrabReach
		|| FMath::Abs(Person->GetFeet().Z - GetFeet().Z) > 120.0f || !Mode->IsExposed(*Person, *this)
		// Never through a wall, thin as they are.
		|| !Mode->HasLineOfFire(GetFeet() + FVector(0.0f, 0.0f, 90.0f), Person->GetFeet() + FVector(0.0f, 0.0f, 90.0f)))
	{
		return false;
	}

	return Grab(*Person);
}

bool ANightZombie::Grab(UNightSurvivorComponent& Person)
{
	TargetPerson = &Person;

	if (!Person.TryBeginGrab(this))
	{
		return false;
	}

	// A safeguard may already have thrown it back.
	if (State != ENightZombieState::Staggered && IsAlive())
	{
		GetCharacterMovement()->StopMovementImmediately();

		SetState(ENightZombieState::Grabbing);
	}

	return true;
}

void ANightZombie::ReleaseGrab(ENightGrabEnd End)
{
	if (!IsAlive())
	{
		return;
	}

	TargetPerson = nullptr;

	StaggerLeft = End == ENightGrabEnd::Killed ? 3.0f : ReleaseStaggerSeconds;

	SetState(ENightZombieState::Staggered);

	if (End != ENightGrabEnd::Killed)
	{
		GetCharacterMovement()->Velocity = -GetActorForwardVector() * 500.0f;
	}
}

void ANightZombie::Relocate(const FVector& Where)
{
	SetTargetBarrier(nullptr);

	Mover.Reset();

	SetActorLocation(Where + FVector(0.0f, 0.0f, GetSpec().HalfHeight + 5.0f), false, nullptr, ETeleportType::TeleportPhysics);

	SetState(ENightZombieState::Moving);

	Progress.Restart();
}

void ANightZombie::UpdateStuck(float DeltaSeconds)
{
	// Around somebody another one holds, it is there already.
	const UNightSurvivorComponent* Prey = TargetPerson.Get();
	const bool bWaits = Prey && Prey->IsGrabbed() && FVector::DistSquared2D(Prey->GetFeet(), GetFeet()) < FMath::Square(300.0f);

	// Nor is hitting something being stuck.
	if (bWaits || State != ENightZombieState::Moving)
	{
		Progress.Restart();

		return;
	}

	const UObject* Target = Prey ? static_cast<const UObject*>(Prey) : TargetBarrier.Get();

	const uint32 Name = Target ? Target->GetUniqueID() : 0;

	Progress.Shift(Name, Mover.TakeShift());

	if (float Left = 0.0f; Target && Mover.GetLeft(*this, Left))
	{
		Progress.Walk(Name, Left, ProgressDistance, Config->StuckSeconds, DeltaSeconds);
	}
	else
	{
		Progress.Wait(DeltaSeconds);
	}

	LongestIdle = FMath::Max(LongestIdle, Progress.Idle);

	if (Progress.Idle > Config->StuckSeconds)
	{
		FVector Goal = FVector::ZeroVector;

		GetGoal(Goal);

		UE_LOG(LogNevergone, Log, TEXT("[NightZombie] %s (%s) is stuck on its way to %s, for %s or %s, walking at %s"), *GetNameSafe(this),
			*UEnum::GetValueAsString(Type), *Goal.ToCompactString(), *GetNameSafe(TargetBarrier.Get()),
			TargetPerson.IsValid() ? *GetNameSafe(TargetPerson->GetOwner()) : TEXT("nobody"), *GetVelocity().ToCompactString());

		Mode->RepositionStuck(*this);
	}
}

void ANightZombie::UpdateVoice(float DeltaSeconds)
{
	NextVoice -= DeltaSeconds;

	if (NextVoice > 0.0f)
	{
		return;
	}

	NextVoice = FMath::FRandRange(5.0f, 11.0f);

	const FName Name = Type == ENightZombieType::Brute ? TEXT("BruteVoice") : State == ENightZombieState::Attacking ? TEXT("ZombieAngry") : TEXT("ZombieVoice");

	NightAudio::Play(this, Config, Name, GetActorLocation(), 0.8f, GetSpec().VoicePitch * FMath::FRandRange(0.9f, 1.1f), this);
}
