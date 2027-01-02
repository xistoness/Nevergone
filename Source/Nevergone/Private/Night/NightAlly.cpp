// Copyright Xyzto Works

#include "Night/NightAlly.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightShelter.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"
#include "Nevergone.h"
#include "Weapons/WeaponDefinition.h"

namespace
{
	// How far off the crosshair each thing can still be meant, in degrees.
	constexpr float FocusCone = 3.0f;

	constexpr float TriggerCone = 5.0f;

	constexpr float PlaceCone = 9.0f;

	// Pointing at the boards of a post this worn asks for a repair.
	constexpr float WornShare = 0.8f;

	// An ally lets the fixed gun cool from here on.
	constexpr float AllyHeatLimit = 0.85f;

	float AngleTo(const FVector& Origin, const FVector& Direction, const FVector& Point)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float((Point - Origin).GetSafeNormal() | Direction), -1.0f, 1.0f)));
	}
}

FNightOrderTarget NightOrders::Pick(const ANightGameMode& Mode, const FVector& Origin, const FVector& Direction)
{
	FNightOrderTarget Best;

	float BestAngle = 0.0f;

	auto Consider = [&](ENightOrder Kind, AActor* Actor, const FVector& Point, float Cone)
	{
		const float Angle = AngleTo(Origin, Direction, Point);

		if (Angle < Cone && (Best.Kind == ENightOrder::None || Angle < BestAngle))
		{
			Best = { Kind, Actor, Point };
			BestAngle = Angle;
		}
	};

	// A body in the crosshair is never confused with the boards behind it.
	for (ANightZombie* Zombie : Mode.GetZombies())
	{
		if (Zombie->IsAlive() && Mode.HasLineOfFire(Origin, Zombie->GetChestLocation()))
		{
			Consider(ENightOrder::Focus, Zombie, Zombie->GetChestLocation(), FocusCone);
		}
	}

	if (Best.IsValid())
	{
		return Best;
	}

	for (ANightExplosive* Explosive : Mode.GetExplosives())
	{
		if (Explosive->IsReady())
		{
			Consider(ENightOrder::Trigger, Explosive, Explosive->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f), TriggerCone);
			Consider(ENightOrder::Trigger, Explosive, Explosive->GetDetonatorPoint() + FVector(0.0f, 0.0f, 70.0f), TriggerCone);
		}
	}

	if (Best.IsValid())
	{
		return Best;
	}

	for (ANightBarrier* Barrier : Mode.GetPerimeter())
	{
		if (Barrier->CanBeRepaired())
		{
			Consider(ENightOrder::Repair, Barrier, Barrier->GetInnerPoint() + FVector(0.0f, 0.0f, 70.0f), PlaceCone);
			Consider(ENightOrder::Repair, Barrier, Barrier->GetActorLocation(), PlaceCone);
		}
	}

	for (ANightPost* Post : Mode.GetPosts())
	{
		ANightBarrier* Barrier = Post->Barrier;

		const bool bWorn = Barrier && Barrier->CanBeRepaired() && Barrier->GetHealthShare() < WornShare;

		if (bWorn)
		{
			Consider(ENightOrder::Repair, Barrier, Barrier->GetActorLocation() - FVector(0.0f, 0.0f, 70.0f), PlaceCone);
		}

		// Its lamp always means the post; the boards only while they are whole.
		Consider(ENightOrder::Move, Post, Post->GetSignPoint(), PlaceCone);

		if (!bWorn)
		{
			Consider(ENightOrder::Move, Post, Post->GetStandPoint() + FVector(0.0f, 0.0f, 80.0f), PlaceCone);
		}
	}

	return Best;
}

UNightSurvivorComponent* NightOrders::FindExecutor(const ANightGameMode& Mode, const FNightOrderTarget& Target, const UNightSurvivorComponent* Player)
{
	FVector Place = Target.Point;

	if (const ANightExplosive* Explosive = Cast<ANightExplosive>(Target.Actor.Get()))
	{
		Place = Explosive->GetDetonatorPoint();
	}

	return Mode.FindNearestLiving(Place, Player, true);
}

bool NightOrders::HasMaterialFor(const ANightGameMode& Mode, const FNightOrderTarget& Target)
{
	const ANightBarrier* Barrier = Target.Kind == ENightOrder::Repair ? Cast<ANightBarrier>(Target.Actor.Get()) : nullptr;

	return !Barrier || Mode.GetMaterial() >= Barrier->GetRepairMaterial();
}

UNightSurvivorComponent* NightOrders::Give(ANightGameMode& Mode, const FNightOrderTarget& Target, const UNightSurvivorComponent* Player)
{
	if (!Target.IsValid() || !HasMaterialFor(Mode, Target))
	{
		return nullptr;
	}

	UNightSurvivorComponent* Who = FindExecutor(Mode, Target, Player);

	UNightAllyComponent* Brain = UNightAllyComponent::Of(Who);

	if (!Brain)
	{
		return nullptr;
	}

	Brain->TakeOrder(Target);

	Mode.GetReport().Orders++;

	return Who;
}

// ---------------------------------------------------------------------------

UNightAllyComponent::UNightAllyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

UNightAllyComponent* UNightAllyComponent::Of(const UNightSurvivorComponent* Person)
{
	return Person ? Person->GetOwner()->FindComponentByClass<UNightAllyComponent>() : nullptr;
}

void UNightAllyComponent::Setup(UNightSurvivorComponent* InPerson)
{
	Person = InPerson;
}

ANightGameMode* UNightAllyComponent::GetMode() const
{
	return Person->GetMode();
}

void UNightAllyComponent::TakeOrder(const FNightOrderTarget& InTarget)
{
	EndOrder(ENightOrderEnd::Cancelled);

	Order = InTarget;
	OrderTime = 0.0f;
	NoPath = 0.0f;

	Mover.Reset();

	if (Order.Kind == ENightOrder::Move)
	{
		ANightPost* Post = Cast<ANightPost>(Order.Actor.Get());

		// The two change places instead of sharing one.
		for (UNightSurvivorComponent* Other : GetMode()->GetSurvivors())
		{
			if (Other != Person && Other->IsAlive() && Other->Post == Post)
			{
				// It was on its way there too: that is over.
				if (UNightAllyComponent* Brain = Of(Other); Brain && Brain->Order.Kind == ENightOrder::Move)
				{
					Brain->EndOrder(ENightOrderEnd::Cancelled);
				}

				Other->Post = Person->Post;
				Other->SetPatrol(Person->Post == nullptr);
			}
		}

		Person->Post = Post;
		Person->SetPatrol(Post == nullptr);
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightAllyComponent] %s takes order %s on %s"), *GetNameSafe(GetOwner()),
		*UEnum::GetValueAsString(Order.Kind), *GetNameSafe(Order.Actor.Get()));
}

void UNightAllyComponent::EndOrder(ENightOrderEnd End)
{
	if (Order.Kind == ENightOrder::None)
	{
		return;
	}

	const FNightOrderTarget Ended = Order;

	Order = FNightOrderTarget();

	Person->SetRepairing(false);

	UE_LOG(LogNevergone, Log, TEXT("[NightAllyComponent] %s ends order %s: %s"), *GetNameSafe(GetOwner()),
		*UEnum::GetValueAsString(Ended.Kind), *UEnum::GetValueAsString(End));

	GetMode()->OnOrderEnded.Broadcast(Person, Ended, End);
}

void UNightAllyComponent::SettleAt()
{
	ANightPost* Here = GetMode()->FindPostAt(Person->GetFeet());

	// Whoever patrols goes on patrolling from there.
	if (!Here || Here == Person->Post || Person->IsOnPatrol())
	{
		return;
	}

	for (UNightSurvivorComponent* Other : GetMode()->GetSurvivors())
	{
		if (Other != Person && Other->IsAlive() && Other->Post == Here)
		{
			return;
		}
	}

	Person->Post = Here;
}

void UNightAllyComponent::SetSprint(bool bOn)
{
	if (bSprinting == bOn)
	{
		return;
	}

	bSprinting = bOn;

	if (UExplorationModeComponent* Exploration = GetOwner()->FindComponentByClass<UExplorationModeComponent>())
	{
		bOn ? Exploration->Input_SprintPressed() : Exploration->Input_SprintReleased();
	}
}

bool UNightAllyComponent::WalkTo(const FVector& Goal, float Within, bool bHurry)
{
	ACharacterBase* Body = Person->GetBody();

	const float Distance = FVector::Dist2D(Person->GetFeet(), Goal);

	if (Distance < Within)
	{
		SetSprint(false);

		return true;
	}

	Person->Dismount();

	FVector Direction = FVector::ZeroVector;

	if (Mover.UpdatePath(*Body, Goal, UNightNavFilter_Survivor::StaticClass()))
	{
		Direction = Mover.Steer(*Body);

		NoPath = 0.0f;
	}
	else
	{
		NoPath += GetWorld()->GetDeltaSeconds();
	}

	if (Direction.IsNearlyZero() && Distance < 250.0f)
	{
		Direction = (Goal - Person->GetFeet()).GetSafeNormal2D();
	}

	Body->AddMovementInput(Direction);

	SetSprint(bHurry || Distance > 350.0f);

	bWalking = true;

	return false;
}

void UNightAllyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Person || !GetMode())
	{
		return;
	}

	const bool bWasInCharge = bInCharge;

	bInCharge = Person->CanAct() && !Person->GetBody()->IsPlayerControlled() && GetMode()->AreAlliesActive() && !GetMode()->IsOver();

	if (!bInCharge)
	{
		if (bWasInCharge)
		{
			SetSprint(false);

			// The body goes to somebody else, or to nobody: the order with it.
			EndOrder(ENightOrderEnd::Cancelled);

			Person->ReleaseCommands();
		}

		bGunHasShot = false;

		return;
	}

	bWalking = false;

	bEscaping = UpdateEscape(DeltaTime);

	const bool bBusy = bEscaping || UpdateOrder(DeltaTime);

	if (!bBusy && Person->IsOnPatrol())
	{
		UpdatePatrol(DeltaTime);
	}
	else if (!bBusy)
	{
		UpdatePost(DeltaTime);
	}

	const FNightProfileSpec& Spec = Person->GetProfileSpec();

	Person->SetExtraSpread(Spec.AllySpread * (Person->GetMounted() ? 0.6f : bWalking ? Spec.WalkSpreadScale : 1.0f));

	UpdateFight(DeltaTime);

	Watch(DeltaTime);
	WatchGun(DeltaTime);
}

void UNightAllyComponent::UpdatePost(float DeltaTime)
{
	const ANightGameMode* Mode = GetMode();

	SinceLost = Person->Post && !Person->Post->IsStanding() ? SinceLost + DeltaTime : 0.0f;

	// A lost post is held a little longer, and then left for the nearest one
	// that stands with nobody in it.
	if (!Person->Post || SinceLost > Person->GetConfig()->AllyHoldSeconds)
	{
		ANightPost* Best = nullptr;

		float BestDistance = UE_BIG_NUMBER;

		for (ANightPost* Post : Mode->GetPosts())
		{
			const bool bTaken = Mode->GetSurvivors().ContainsByPredicate([&](const UNightSurvivorComponent* Other)
			{
				return Other != Person && Other->IsAlive() && Other->Post == Post;
			});

			const float Distance = FVector::Dist2D(Post->GetStandPoint(), Person->GetFeet());

			if (Post->IsStanding() && !bTaken && Distance < BestDistance)
			{
				Best = Post;
				BestDistance = Distance;
			}
		}

		if (Best)
		{
			UE_LOG(LogNevergone, Log, TEXT("[NightAllyComponent] %s falls back to %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Best));

			Person->Post = Best;
		}
	}

	if (!Person->Post)
	{
		return;
	}

	ANightTurret* Turret = Person->Post->Turret;

	// Behind the gun there is one place to be, while it has something to fire. It
	// does not turn round to whoever is already in here.
	if (!Turret || Turret->GetBelt() <= 0 || Mode->IsInvaded())
	{
		Person->Dismount();

		UpdateSpot(DeltaTime);

		WalkTo(Person->Post->GetStandPoint() + Person->Post->GetActorQuat().RotateVector(Spot), 40.0f, bDanger);

		return;
	}

	if (WalkTo(Turret->GetGunnerPoint(), 55.0f) && !Person->GetMounted() && Person->Post->IsStanding())
	{
		Person->Interact();
	}
	else if (Person->GetMounted() && !Person->Post->IsStanding())
	{
		Person->Dismount();
	}
}

ANightPost* UNightAllyComponent::GetGround() const
{
	return Person->IsOnPatrol() ? Patrolled.Get() : Person->Post.Get();
}

bool UNightAllyComponent::UpdateEscape(float DeltaTime)
{
	EscapeIn -= DeltaTime;

	if (EscapeIn > 0.0f)
	{
		// On the way out already.
		return bEscaping && !WalkTo(Escape, 40.0f, true);
	}

	if (!GetMode()->FindWayOut(*Person, Escape))
	{
		return false;
	}

	EscapeIn = 0.7f;

	Person->SetRepairing(false);

	Mover.Reset();
	WalkTo(Escape, 40.0f, true);

	return true;
}

void UNightAllyComponent::UpdatePatrol(float DeltaTime)
{
	const ANightGameMode* Mode = GetMode();
	const UNightConfig* Config = Person->GetConfig();

	// Somebody needs help and there is no shot from here: towards them.
	for (const UNightSurvivorComponent* Other : Mode->GetSurvivors())
	{
		const ANightZombie* Holder = Other != Person ? Other->GetGrabber() : nullptr;

		if (Holder && !Mode->HasLineOfFire(Person->GetEye(), Holder->GetChestLocation()))
		{
			WalkTo(Other->GetFeet(), 200.0f, true);
			return;
		}
	}

	PatrolTime += DeltaTime;
	PatrolIn -= DeltaTime;

	if (PatrolIn <= 0.0f || !Patrolled.IsValid())
	{
		PatrolIn = 0.5f;

		TArray<float> Pressure = Mode->GetPressure();

		// They come in by the boards on the ground: there at once, and nowhere
		// else until those are up again.
		const bool bBreach = Mode->IsShelterBreached();

		for (int32 Index = 0; bBreach && Index < Pressure.Num(); ++Index)
		{
			Pressure[Index] = Mode->GetPosts()[Index]->IsStanding() ? -1.0f : Pressure[Index];
		}

		const bool bElsewhere = bBreach && Patrolled.IsValid() && Patrolled->IsStanding();

		const int32 Current = bElsewhere ? INDEX_NONE : Mode->GetPosts().IndexOfByKey(Patrolled.Get());
		const int32 Best = NightRules::PickPatrol(Pressure, Current, PatrolTime, Config->PatrolSeconds, Config->PatrolMargin);

		if (Mode->GetPosts().IsValidIndex(Best) && Best != Current)
		{
			Patrolled = Mode->GetPosts()[Best];
			PatrolTime = 0.0f;

			GetMode()->GetReport().PatrolMoves++;

			UE_LOG(LogNevergone, Log, TEXT("[NightAllyComponent] %s patrols to %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Patrolled.Get()));
		}
	}

	if (ANightPost* Ground = Patrolled.Get())
	{
		UpdateSpot(DeltaTime);
		WalkTo(Ground->GetStandPoint() + Ground->GetActorQuat().RotateVector(Spot), 40.0f, bDanger);
	}
}

bool UNightAllyComponent::IsInDanger() const
{
	const UNightConfig* Config = Person->GetConfig();

	const FVector Feet = Person->GetFeet();

	for (const ANightZombie* Zombie : GetMode()->GetZombies())
	{
		if (!Zombie->IsAlive() || Zombie->GetType() == ENightZombieType::Brute || Zombie->GetState() == ENightZombieState::Grabbing)
		{
			continue;
		}

		const float Distance = FVector::Dist2D(Zombie->GetFeet(), Feet);

		// Boards between the two are enough, but not for who jumps.
		const bool bLeaper = Zombie->GetType() == ENightZombieType::Leaper;

		if (Distance < Config->AllyDodgeRange * (bLeaper ? 1.5f : 1.0f)
			&& ((bLeaper && (Zombie->GetState() == ENightZombieState::Leaping || Zombie->GetState() == ENightZombieState::Crouching)) || GetMode()->IsExposed(*Person, *Zombie)))
		{
			return true;
		}
	}

	return false;
}

FNightSpot UNightAllyComponent::Look(const FVector& Feet, const ANightZombie* Threat) const
{
	const FVector Eye = Feet + (Person->GetEye() - Person->GetFeet());

	// As wide as somebody's shoulders, and a little more.
	constexpr float Shoulders = 60.0f;

	auto Between = [](const FVector& From, const FVector& To, const FVector& Point)
	{
		return FMath::PointDistToSegment(FVector(Point.X, Point.Y, 0.0f), FVector(From.X, From.Y, 0.0f), FVector(To.X, To.Y, 0.0f)) < Shoulders;
	};

	FNightSpot Out;

	Out.Walk = FVector::Dist2D(Feet, Person->GetFeet());

	if (Threat)
	{
		Out.bClearLine = GetMode()->HasLineOfFire(Eye, Threat->GetChestLocation()) || GetMode()->HasLineOfFire(Eye, Threat->GetHeadLocation());
	}

	for (const UNightSurvivorComponent* Other : GetMode()->GetSurvivors())
	{
		if (Other == Person || !Other->IsAlive())
		{
			continue;
		}

		const FVector There = Other->GetFeet();

		Out.Company = FMath::Min(Out.Company, FVector::Dist2D(There, Feet));

		Out.bInTheWay |= Between(There + Other->GetAimDirection() * Shoulders, There + Other->GetAimDirection() * 900.0f, Feet)
			|| (Threat && Between(Feet, Threat->GetFeet(), There));
	}

	for (const ANightZombie* Zombie : GetMode()->GetZombies())
	{
		if (Zombie->IsAlive() && (Zombie->GetType() != ENightZombieType::Brute || Zombie->GetTargetPerson()))
		{
			Out.Threat = FMath::Min(Out.Threat, FVector::Dist2D(Zombie->GetFeet(), Feet));
		}
	}

	return Out;
}

void UNightAllyComponent::UpdateSpot(float DeltaTime)
{
	ANightPost& Post = *GetGround();

	if (SpotOf != &Post)
	{
		SpotOf = &Post;

		// Whoever patrols leaves the middle to the one whose post it is.
		// Two of them there take a side each.
		const int32 Place = GetMode()->GetSurvivors().IndexOfByKey(Person);

		Spot = Person->IsOnPatrol() ? FVector(-60.0f - 60.0f * (Place / 2), Place % 2 ? 110.0f : -110.0f, 0.0f) : FVector::ZeroVector;
		SpotTime = 0.0f;
	}

	if (!Post.Contains(Person->GetFeet()))
	{
		bDanger = false;

		return;
	}

	SpotTime += DeltaTime;
	LookIn -= DeltaTime;

	if (LookIn > 0.0f)
	{
		return;
	}

	LookIn = 0.4f;

	bDanger = IsInDanger();

	const FNightProfileSpec& Spec = Person->GetProfileSpec();

	// Seen from here or not: not seeing it is the best reason to move.
	const ANightZombie* Threat = PickTarget(false);

	if (!bDanger && (!Threat || SpotTime < Spec.SpotSeconds))
	{
		return;
	}

	// From the boards to well behind them, and from one side to the other, all
	// of it on the post's own ground.
	const float Reach = Post.Radius - 30.0f;

	const FVector Stand = Post.GetStandPoint();

	const float Now = NightRules::SpotScore(Look(Stand + Post.GetActorQuat().RotateVector(Spot), Threat));

	TArray<TPair<float, FVector>> Options;

	for (const float Forward : { 20.0f, -50.0f, -110.0f, -165.0f })
	{
		for (const float Side : { -155.0f, -80.0f, 0.0f, 80.0f, 155.0f })
		{
			const FVector Offset(Forward, Side, 0.0f);

			if (Offset.Size2D() <= Reach && FVector::Dist2D(Offset, Spot) > 50.0f)
			{
				Options.Emplace(NightRules::SpotScore(Look(Stand + Post.GetActorQuat().RotateVector(Offset), Threat)), Offset);
			}
		}
	}

	Options.StableSort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key > B.Key; });

	// Each one tried is a path looked for.
	Options.SetNum(FMath::Min(Options.Num(), 4));

	for (const TPair<float, FVector>& Option : Options)
	{
		if (!NightRules::ShouldChangeSpot(Now, Option.Key, SpotTime, Spec.SpotSeconds, Person->GetConfig()->AllySpotGain, bDanger))
		{
			return;
		}

		// On this side of the wall, and a short walk: not round through a door.
		const FVector Goal = Stand + Post.GetActorQuat().RotateVector(Option.Value);

		const float Straight = FVector::Dist2D(Goal, Person->GetFeet());

		float Length = 0.0f;

		if (GetMode()->HasLineOfFire(Stand + FVector(0.0f, 0.0f, 60.0f), Goal + FVector(0.0f, 0.0f, 60.0f))
			&& FNightMover::CanReach(*Person->GetBody(), Goal, UNightNavFilter_Survivor::StaticClass(), &Length) && Length < Straight * 1.4f + 60.0f)
		{
			Spot = Option.Value;
			SpotTime = 0.0f;

			GetMode()->GetReport().AllySteps++;

			return;
		}
	}
}

void UNightAllyComponent::Watch(float DeltaTime)
{
	FNightReport& Report = GetMode()->GetReport();

	const bool bAway = Order.Kind == ENightOrder::None && !bEscaping && !Person->IsOnPatrol() && Person->Post && !Person->Post->Contains(Person->GetFeet());

	Away = bAway ? Away + DeltaTime : 0.0f;

	Report.LongestAllyAway = FMath::Max(Report.LongestAllyAway, Away);

	if (!bWalking || FVector::Dist2D(Person->GetFeet(), StuckAt) > 30.0f)
	{
		StuckAt = Person->GetFeet();

		Stuck = 0.0f;
	}

	Stuck += bWalking ? DeltaTime : 0.0f;

	Report.LongestAllyStuck = FMath::Max(Report.LongestAllyStuck, Stuck);

	// Something it cannot walk round: its own place will do.
	if (Stuck > 3.0f)
	{
		Spot = FVector::ZeroVector;
		SpotTime = 0.0f;
		Stuck = 0.0f;

		Mover.Reset();
	}
}

bool UNightAllyComponent::UpdateOrder(float DeltaTime)
{
	if (Order.Kind == ENightOrder::None)
	{
		return false;
	}

	OrderTime += DeltaTime;

	AActor* Actor = Order.Actor.Get();

	// Nobody hammers on, walks to a lever for ever or stands there with no way
	// to go. A zombie that is gone is dead.
	if (!Actor || OrderTime > 45.0f || NoPath > 2.5f)
	{
		EndOrder(!Actor && Order.Kind == ENightOrder::Focus ? ENightOrderEnd::Done : ENightOrderEnd::Impossible);

		return false;
	}

	switch (Order.Kind)
	{
		case ENightOrder::Focus:
		{
			const ANightZombie* Zombie = Cast<ANightZombie>(Actor);

			if (!Zombie || !Zombie->IsAlive())
			{
				EndOrder(ENightOrderEnd::Done);
			}
			else if (OrderTime > Person->GetConfig()->FocusSeconds)
			{
				EndOrder(ENightOrderEnd::Impossible);
			}

			// Shoots it from wherever its post is.
			return false;
		}

		case ENightOrder::Repair:
		{
			ANightBarrier* Barrier = Cast<ANightBarrier>(Actor);

			if (!Barrier || !Barrier->CanBeRepaired() || GetMode()->GetMaterial() < Barrier->GetRepairMaterial())
			{
				// Whole again, or down for good, or nothing left to nail on.
				EndOrder(Barrier && Barrier->IsStanding() && !Barrier->CanBeRepaired() ? ENightOrderEnd::Done : ENightOrderEnd::Impossible);

				return false;
			}

			// The hammer waits while there are zombies in here, unless it is to
			// close the way they come in by.
			if (Barrier->IsStanding() && GetMode()->IsInvaded())
			{
				return false;
			}

			if (Barrier->DistanceTo(Person->GetFeet()) < Person->GetConfig()->RepairReach - 40.0f || WalkTo(Barrier->GetInnerPoint(), 60.0f))
			{
				SetSprint(false);

				// The hands come off the gun: its own boards are in reach from it.
				Person->Dismount();
				Person->SetRepairing(true);
			}

			return true;
		}

		case ENightOrder::Move:
			if (Person->Post != Actor)
			{
				// Lost on the way: it fell back to another one.
				EndOrder(ENightOrderEnd::Impossible);
			}
			else if (Person->Post->Contains(Person->GetFeet()))
			{
				EndOrder(ENightOrderEnd::Done);
			}
			else if (OrderTime > 20.0f)
			{
				EndOrder(ENightOrderEnd::Impossible);
			}

			// UpdatePost does the walking: the post is already its own.
			return false;

		case ENightOrder::Trigger:
		{
			ANightExplosive* Explosive = Cast<ANightExplosive>(Actor);

			// Somebody else was faster.
			if (!Explosive || !Explosive->IsReady())
			{
				EndOrder(ENightOrderEnd::Cancelled);

				return false;
			}

			if (WalkTo(Explosive->GetDetonatorPoint(), 130.0f))
			{
				Explosive->Trigger();

				EndOrder(ENightOrderEnd::Done);
			}

			return true;
		}

		default:
			return false;
	}
}

bool UNightAllyComponent::CanHit(const ANightZombie& Zombie) const
{
	if (const ANightTurret* Turret = Person->GetMounted(); Turret && !Turret->Covers(Zombie.GetActorLocation()))
	{
		return false;
	}

	const FVector Eye = Person->GetEye();

	return GetMode()->HasLineOfFire(Eye, Zombie.GetChestLocation()) || GetMode()->HasLineOfFire(Eye, Zombie.GetHeadLocation());
}

bool UNightAllyComponent::IsWorthTheBelt(const ANightZombie& Zombie) const
{
	// Whoever holds a friend and whoever the player pointed at, however far.
	return Zombie.GetState() == ENightZombieState::Grabbing || Zombie.GetType() == ENightZombieType::Brute
		|| (Order.Kind == ENightOrder::Focus && Order.Actor == &Zombie)
		|| FVector::Dist2D(Zombie.GetFeet(), Person->GetFeet()) < Person->GetConfig()->AllyTurretRange;
}

void UNightAllyComponent::WatchGun(float DeltaTime)
{
	const ANightTurret* Turret = Person->GetMounted();

	GunLookIn -= DeltaTime;

	if (GunLookIn <= 0.0f || !Turret)
	{
		GunLookIn = 0.1f;

		const bool bHadShot = bGunHasShot;

		bGunHasShot = Turret && GetMode()->GetZombies().ContainsByPredicate([&](const ANightZombie* Zombie)
		{
			return Zombie->IsAlive() && IsWorthTheBelt(*Zombie) && CanHit(*Zombie);
		});

		if (bGunHasShot && !bHadShot)
		{
			GunSilence = -Person->GetConfig()->AllyReaction;
		}
	}

	if (!bGunHasShot)
	{
		return;
	}

	if (Person->IsRepairing() || Turret->GetBelt() <= 0 || Turret->IsOverheated() || Turret->GetHeat() >= AllyHeatLimit || Person->WasJustFired(UE_KINDA_SMALL_NUMBER))
	{
		GunSilence = FMath::Min(GunSilence, 0.0f);

		return;
	}

	GunSilence += DeltaTime;

	FNightReport& Report = GetMode()->GetReport();

	Report.LongestGunSilence = FMath::Max(Report.LongestGunSilence, GunSilence);
}

ANightZombie* UNightAllyComponent::PickTarget(bool bInSight) const
{
	const ANightGameMode* Mode = GetMode();

	const UNightConfig* Config = Person->GetConfig();

	// Behind the fixed gun, only what the gun would be fired at.
	const bool bGun = bInSight && Person->GetMounted();

	ANightZombie* Best = nullptr;

	float BestScore = UE_BIG_NUMBER;

	for (ANightZombie* Zombie : Mode->GetZombies())
	{
		if (!Zombie->IsAlive() || (bGun && !IsWorthTheBelt(*Zombie)))
		{
			continue;
		}

		const float Distance = FVector::Dist(Zombie->GetActorLocation(), Person->GetEye());

		float Score = Distance;

		// Whoever is being held comes before everything, at any distance.
		const bool bHolding = Zombie->GetState() == ENightZombieState::Grabbing;

		// In here with everybody is worse than anything out there.
		if (Mode->GetShelter()->GetZone(Zombie->GetFeet()) == ENightZone::Interior)
		{
			Score -= 25000.0f;
		}

		if (bHolding)
		{
			Score -= 60000.0f;
		}
		// And so does a Brute over somebody on the ground: a shot may draw it.
		else if (Zombie->GetTargetPerson() && Zombie->GetTargetPerson()->IsDown() && Distance < Config->BruteNoticeRange)
		{
			Score -= 15000.0f;
		}
		else if (Order.Kind == ENightOrder::Focus && Order.Actor == Zombie)
		{
			Score -= 10000.0f;
		}
		// The fixed gun has a range of its own: see IsWorthTheBelt.
		else if (!bGun && Distance > Config->AllyRange)
		{
			continue;
		}
		// A Leaper before anything else: about to jump, or already in here.
		// Keeping the target of now never holds against one.
		else if (Zombie->GetType() == ENightZombieType::Leaper)
		{
			Score -= Zombie->GetTargetPerson() || Zombie->GetState() != ENightZombieState::Moving ? 7000.0f : 5000.0f;
			Score -= Zombie == Target.Get() ? 0.0f : Config->AllyTargetGain;
		}
		else if (Zombie->GetTargetPerson() == Person)
		{
			Score -= 4000.0f;
		}
		else if (const ANightPost* Ground = GetGround(); Ground && Zombie->GetTargetBarrier() && Zombie->GetTargetBarrier() == Ground->Barrier)
		{
			Score -= 2500.0f;
		}

		// The one it is shooting at already, unless another is a good deal better.
		if (bInSight && Zombie == Target.Get())
		{
			Score -= Config->AllyTargetGain;
		}

		if (Score < BestScore && (!bInSight || CanHit(*Zombie)))
		{
			Best = Zombie;
			BestScore = Score;
		}
	}

	return Best;
}

void UNightAllyComponent::UpdateFight(float DeltaTime)
{
	const UNightConfig* Config = Person->GetConfig();

	ACharacterBase* Body = Person->GetBody();

	Pull.Advance(DeltaTime, Target.IsValid());
	ThinkIn -= DeltaTime;

	if (Person->IsRepairing())
	{
		Person->SetTrigger(false);

		return;
	}

	if (ThinkIn <= 0.0f || !Target.IsValid() || !Target->IsAlive())
	{
		ThinkIn = 0.3f;

		Target = PickTarget(true);
	}

	ANightZombie* Zombie = Target.Get();

	Person->SetTrigger(false);
	Person->SetAiming(Zombie != nullptr);

	if (!Zombie)
	{
		Engaged = 0.0f;

		// Looks out of its post, and tops up while it can.
		const FVector Out = GetGround() ? GetGround()->GetActorForwardVector() : Body->GetActorForwardVector();

		Person->SetAimRay(Person->GetEye(), Out);

		if (Body->GetVelocity().Size2D() < 20.0f)
		{
			Body->SetActorRotation(FMath::RInterpTo(Body->GetActorRotation(), Out.Rotation(), DeltaTime, 5.0f));
		}

		if (Person->GetLoaded() < Person->GetWeapon()->Spec.Magazine / 2)
		{
			Person->Reload();
		}

		return;
	}

	Engaged += DeltaTime;

	const FVector Eye = Person->GetEye();

	// The chest; the head only of somebody holding a friend, right there.
	FVector Point = Zombie->GetChestLocation();

	if (!GetMode()->HasLineOfFire(Eye, Point))
	{
		Point = Zombie->GetHeadLocation();
	}

	const FVector Direction = (Point - Eye).GetSafeNormal();

	Person->SetAimRay(Eye, Direction);

	const FRotator Facing(0.0f, Direction.Rotation().Yaw, 0.0f);

	Body->SetActorRotation(FMath::RInterpTo(Body->GetActorRotation(), Facing, DeltaTime, 9.0f));

	if (ANightTurret* Turret = Person->GetMounted())
	{
		Turret->PointAt(Direction);

		Person->SetTrigger(NightRules::IsInBurst(Engaged - Config->AllyReaction) && Turret->GetHeat() < AllyHeatLimit && !Turret->IsOverheated());

		return;
	}

	// Rounds that run out only for what a pistol does not answer, and never the last ones.
	const float Distance = FVector::Dist2D(Zombie->GetFeet(), Person->GetFeet());

	const auto HasRounds = [this](const UWeaponDefinition& Weapon) { return GetMode()->GetAmmo(Weapon.Ammo) > Weapon.AllyReserve; };

	const UWeaponDefinition* Wanted = Config->Sidearm;

	if (const UWeaponDefinition* Other = Person->GetSecondWeapon())
	{
		const int32 AtHand = GetMode()->CountNear(Person->GetFeet(), Other->Ally.CrowdRange);

		if (WeaponRules::IsWorthIt(Other->Ally, Zombie->GetType() == ENightZombieType::Brute, Zombie->GetType() == ENightZombieType::Leaper, Distance, AtHand)
			&& (HasRounds(*Other) || (Person->GetWeapon() == Other && Person->GetLoaded() > 0)))
		{
			Wanted = Other;
		}
	}

	Person->SelectWeapon(Wanted);

	const UWeaponDefinition* Weapon = Person->GetWeapon();

	if (!Weapon || Engaged < Config->AllyReaction || !Pull.IsReady())
	{
		return;
	}

	if (!Weapon->Spec.bInfiniteAmmo && Person->GetLoaded() <= 0 && !HasRounds(*Weapon))
	{
		return;
	}

	Person->SetTrigger(true);

	Pull.Fired(1.0f / (Weapon->Spec.ShotsPerSecond * Weapon->AllyPace));
}
