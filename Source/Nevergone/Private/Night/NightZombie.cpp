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

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	// How far it has to get from its anchor to count as moving.
	constexpr float ProgressDistance = 70.0f;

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
	Anchor = GetActorLocation();

	// Paths are made for a body this wide: a wider one hangs on every corner.
	constexpr float WidestOnPath = 42.0f;

	GetCapsuleComponent()->SetCapsuleSize(FMath::Min(Spec.Radius, WidestOnPath), Spec.HalfHeight);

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
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, -Spec.HalfHeight + 3.0f));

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
	return GetFeet() + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.25f);
}

bool ANightZombie::TraceShot(const FVector& Origin, const FVector& Direction, float Length, float& OutDistance, bool& bOutHead) const
{
	const FVector Head = GetHeadLocation();

	float HeadDistance = 0.0f;

	const float HeadRadius = GetSpec().HeadRadius;

	bOutHead = NightRules::RayHitsCapsule(Origin, Direction, Length, Head, Head + FVector(0.0f, 0.0f, 1.0f), HeadRadius, HeadDistance);

	if (bOutHead)
	{
		OutDistance = HeadDistance;

		return true;
	}

	const float Radius = GetSpec().Radius * 0.85f;
	const float Half = FMath::Max(1.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Radius);

	const FVector Centre = GetActorLocation();

	return NightRules::RayHitsCapsule(Origin, Direction, Length, Centre - FVector(0.0f, 0.0f, Half), Centre + FVector(0.0f, 0.0f, Half * 0.9f), Radius, OutDistance);
}

void ANightZombie::TakeShot(float Damage, const FVector& Direction, bool bHead, float Push, ENightWeapon Weapon, const FVector& Where)
{
	if (!IsAlive())
	{
		return;
	}

	NightEffects::Blood(*this, *Config, Where, Direction, bHead);

	if (GetSpec().bStaggers && Push > 0.0f && State != ENightZombieState::Leaping && State != ENightZombieState::Grabbing)
	{
		GetCharacterMovement()->Velocity += Direction.GetSafeNormal2D() * Push * 4.0f;

		StaggerLeft = StaggerSeconds;

		SetState(ENightZombieState::Staggered);
	}

	TakeRawDamage(Damage, Weapon == ENightWeapon::Turret ? TEXT("Turret") : TEXT("Shot"), Direction);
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

	State = NewState;
	StateTime = 0.0f;
	Idle = 0.0f;
	Anchor = GetActorLocation();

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

	// Somebody within reach of its hands comes before any barrier.
	TargetPerson = nullptr;

	if (GetSpec().bGrabs)
	{
		TargetPerson = Mode->FindPrey(*this, Config->ChaseRange);

		if (TargetPerson.IsValid())
		{
			TargetBarrier = nullptr;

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
		? NightRules::PickPerimeter(Options, Type == ENightZombieType::Brute ? MAX_int32 : Config->AttackersPerBarrier)
		: NightRules::PickPost(Options, Type, Config->AttackersPerBarrier);

	ANightBarrier* Picked = Index != INDEX_NONE ? Barriers[Index].Get() : nullptr;

	if (Picked != TargetBarrier)
	{
		if (ANightBarrier* Old = TargetBarrier.Get())
		{
			--Old->Attackers;
		}

		TargetBarrier = Picked;

		if (Picked)
		{
			Slot = Picked->Attackers++;
		}
	}

	// No barrier left. The Brute has no use for people: it tramples from post
	// to post, and breaks whatever they raise again.
	if (!Picked && Type == ENightZombieType::Brute)
	{
		Roam();

		return;
	}

	// The others: whoever is alive, wherever they are.
	if (!Picked)
	{
		TargetPerson = Mode->FindNearestLiving(Feet, nullptr);
	}
}

void ANightZombie::Roam()
{
	const TArray<TObjectPtr<ANightBarrier>>& Posts = Mode->GetPostBarriers();

	if (!Roaming.IsValid() || FVector::Dist2D(Roaming->GetInnerPoint(), GetFeet()) < 250.0f)
	{
		Roaming = Posts.IsEmpty() ? nullptr : Posts[Mode->GetRandom().RandHelper(Posts.Num())].Get();
	}

	TargetBarrier = Roaming;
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

	GetCharacterMovement()->MaxWalkSpeed = Speed * (SlowLeft > 0.0f ? SlowScale : 1.0f);

	UpdateVoice(DeltaSeconds);

	switch (State)
	{
		case ENightZombieState::Leaping:
			TickLeap(DeltaSeconds);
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

	if (ThinkIn <= 0.0f)
	{
		ThinkIn = 0.25f;

		Think();
	}

	if (TryGrab())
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

		if (Type == ENightZombieType::Leaper && Barrier->Kind == ENightBarrierKind::Perimeter)
		{
			if (Distance < 260.0f)
			{
				BeginLeap(*Barrier);

				return;
			}
		}
		else if (Distance < Radius + 60.0f && FVector::Dist2D(Feet, Goal) < 130.0f)
		{
			SetState(ENightZombieState::Attacking);

			return;
		}
	}

	FVector Direction = FVector::ZeroVector;

	if (Mover.UpdatePath(*this, Goal, UNightNavFilter_Zombie::StaticClass()))
	{
		Direction = Mover.Steer(*this);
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

void ANightZombie::BeginLeap(const ANightBarrier& Over)
{
	LeapFrom = GetActorLocation();

	// Straight across from where it is, a couple of metres inside.
	const FVector Along = Over.GetActorRightVector();

	const FVector Local = LeapFrom - Over.GetActorLocation();

	const float Side = FMath::Clamp(float(Local | Along), -Over.Width * 0.5f + 50.0f, Over.Width * 0.5f - 50.0f);

	LeapTo = Over.GetActorLocation() + Along * Side - Over.GetActorForwardVector() * 280.0f;

	LeapTo.Z = LeapFrom.Z;

	if (ANightBarrier* Barrier = TargetBarrier.Get())
	{
		--Barrier->Attackers;

		TargetBarrier = nullptr;
	}

	Mover.Reset();

	GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	SetState(ENightZombieState::Leaping);

	NightAudio::Play(this, Config, TEXT("LeaperScream"), LeapFrom, 1.2f, 1.0f, this);
}

void ANightZombie::TickLeap(float DeltaSeconds)
{
	const float Alpha = FMath::Min(1.0f, StateTime / Config->LeapSeconds);

	FVector Location = FMath::Lerp(LeapFrom, LeapTo, Alpha);

	Location.Z += FMath::Sin(Alpha * UE_PI) * Config->LeapHeight;

	SetActorLocationAndRotation(Location, FRotator(FMath::Lerp(25.0f, -25.0f, Alpha), (LeapTo - LeapFrom).Rotation().Yaw, 0.0f));

	if (Alpha >= 1.0f)
	{
		SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));

		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		GetCharacterMovement()->Velocity = FVector::ZeroVector;

		SetState(ENightZombieState::Moving);

		ThinkIn = 0.0f;
	}
}

bool ANightZombie::TryGrab()
{
	UNightSurvivorComponent* Person = TargetPerson.Get();

	if (!Person || FVector::Dist2D(Person->GetFeet(), GetFeet()) > Config->GrabReach
		|| FMath::Abs(Person->GetFeet().Z - GetFeet().Z) > 120.0f || !Mode->IsExposed(*Person, *this))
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
	if (ANightBarrier* Barrier = TargetBarrier.Get())
	{
		--Barrier->Attackers;

		TargetBarrier = nullptr;
	}

	Mover.Reset();

	SetActorLocation(Where + FVector(0.0f, 0.0f, GetSpec().HalfHeight + 5.0f), false, nullptr, ETeleportType::TeleportPhysics);

	SetState(ENightZombieState::Moving);

	Idle = 0.0f;
	Anchor = GetActorLocation();
}

void ANightZombie::UpdateStuck(float DeltaSeconds)
{
	// Hitting something is not being stuck.
	if (State != ENightZombieState::Moving || FVector::DistSquared2D(GetActorLocation(), Anchor) > FMath::Square(ProgressDistance))
	{
		Anchor = GetActorLocation();
		Idle = 0.0f;

		return;
	}

	Idle += DeltaSeconds;

	LongestIdle = FMath::Max(LongestIdle, Idle);

	if (Idle > Config->StuckSeconds)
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
