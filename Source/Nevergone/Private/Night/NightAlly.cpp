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

namespace
{
	// How far off the crosshair each thing can still be meant, in degrees.
	constexpr float FocusCone = 3.0f;

	constexpr float TriggerCone = 5.0f;

	constexpr float PlaceCone = 9.0f;

	// Pointing at the boards of a post this worn asks for a repair.
	constexpr float WornShare = 0.8f;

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

UNightSurvivorComponent* NightOrders::Give(ANightGameMode& Mode, const FNightOrderTarget& Target, const UNightSurvivorComponent* Player)
{
	if (!Target.IsValid())
	{
		return nullptr;
	}

	FVector Place = Target.Point;

	if (const ANightExplosive* Explosive = Cast<ANightExplosive>(Target.Actor.Get()))
	{
		Place = Explosive->GetDetonatorPoint();
	}

	UNightSurvivorComponent* Who = Mode.FindNearestLiving(Place, Player, true);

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
	Order = InTarget;
	OrderTime = 0.0f;

	Mover.Reset();

	if (Order.Kind == ENightOrder::Move)
	{
		ANightPost* Post = Cast<ANightPost>(Order.Actor.Get());

		// The two change places instead of sharing one.
		for (UNightSurvivorComponent* Other : GetMode()->GetSurvivors())
		{
			if (Other != Person && Other->IsAlive() && Other->Post == Post)
			{
				Other->Post = Person->Post;
			}
		}

		Person->Post = Post;
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightAllyComponent] %s takes order %s on %s"), *GetNameSafe(GetOwner()),
		*UEnum::GetValueAsString(Order.Kind), *GetNameSafe(Order.Actor.Get()));
}

void UNightAllyComponent::ClearOrder()
{
	Order = FNightOrderTarget();

	Person->SetRepairing(false);
}

void UNightAllyComponent::SettleAt()
{
	ANightPost* Here = GetMode()->FindPostAt(Person->GetFeet());

	if (!Here || Here == Person->Post)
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

bool UNightAllyComponent::WalkTo(const FVector& Goal, float Within)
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
	}

	if (Direction.IsNearlyZero() && Distance < 250.0f)
	{
		Direction = (Goal - Person->GetFeet()).GetSafeNormal2D();
	}

	Body->AddMovementInput(Direction);

	SetSprint(Distance > 350.0f);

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
			Order = FNightOrderTarget();

			Person->ReleaseCommands();
		}

		return;
	}

	Person->ExtraSpread = Person->GetProfileSpec().AllySpread * (Person->GetMounted() ? 0.6f : 1.0f);

	const bool bBusy = UpdateOrder(DeltaTime);

	if (!bBusy)
	{
		UpdatePost(DeltaTime);
	}

	UpdateFight(DeltaTime);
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

	const FVector Place = Turret ? Turret->GetGunnerPoint() : Person->Post->GetStandPoint();

	if (WalkTo(Place, 55.0f) && Turret && !Person->GetMounted() && Turret->GetBelt() > 0 && Person->Post->IsStanding())
	{
		Person->Interact();
	}
	else if (Person->GetMounted() && Turret && (Turret->GetBelt() <= 0 || !Person->Post->IsStanding()))
	{
		Person->Dismount();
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

	// Nobody hammers on or walks to a lever for ever.
	if (!Actor || OrderTime > 45.0f)
	{
		ClearOrder();

		return false;
	}

	switch (Order.Kind)
	{
		case ENightOrder::Focus:
		{
			const ANightZombie* Zombie = Cast<ANightZombie>(Actor);

			if (!Zombie || !Zombie->IsAlive() || OrderTime > Person->GetConfig()->FocusSeconds)
			{
				ClearOrder();
			}

			// Shoots it from wherever its post is.
			return false;
		}

		case ENightOrder::Repair:
		{
			ANightBarrier* Barrier = Cast<ANightBarrier>(Actor);

			if (!Barrier || !Barrier->CanBeRepaired() || GetMode()->GetMaterial() < Barrier->GetRepairMaterial())
			{
				ClearOrder();

				return false;
			}

			if (Barrier->DistanceTo(Person->GetFeet()) < Person->GetConfig()->RepairReach - 40.0f || WalkTo(Barrier->GetInnerPoint(), 60.0f))
			{
				SetSprint(false);

				Person->SetRepairing(true);
			}

			return true;
		}

		case ENightOrder::Move:
			if (!Person->Post || FVector::Dist2D(Person->GetFeet(), Person->Post->GetStandPoint()) < 90.0f || OrderTime > 20.0f)
			{
				ClearOrder();
			}

			// UpdatePost does the walking: the post is already its own.
			return false;

		case ENightOrder::Trigger:
		{
			ANightExplosive* Explosive = Cast<ANightExplosive>(Actor);

			if (!Explosive || !Explosive->IsReady())
			{
				ClearOrder();

				return false;
			}

			if (WalkTo(Explosive->GetDetonatorPoint(), 130.0f))
			{
				Explosive->Trigger();

				ClearOrder();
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

ANightZombie* UNightAllyComponent::PickTarget() const
{
	const ANightGameMode* Mode = GetMode();

	const UNightConfig* Config = Person->GetConfig();

	ANightZombie* Best = nullptr;

	float BestScore = UE_BIG_NUMBER;

	for (ANightZombie* Zombie : Mode->GetZombies())
	{
		if (!Zombie->IsAlive())
		{
			continue;
		}

		const float Distance = FVector::Dist(Zombie->GetActorLocation(), Person->GetEye());

		float Score = Distance;

		// Whoever is being held comes before everything, at any distance.
		const bool bHolding = Zombie->GetState() == ENightZombieState::Grabbing;

		if (bHolding)
		{
			Score -= 20000.0f;
		}
		else if (Order.Kind == ENightOrder::Focus && Order.Actor == Zombie)
		{
			Score -= 10000.0f;
		}
		else if (Distance > Config->AllyRange)
		{
			continue;
		}
		else if (Zombie->GetTargetPerson() == Person)
		{
			Score -= 4000.0f;
		}
		else if (Person->Post && Zombie->GetTargetBarrier() && Zombie->GetTargetBarrier() == Person->Post->Barrier)
		{
			Score -= 2500.0f;
		}

		if (Score < BestScore && CanHit(*Zombie))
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

		ANightZombie* Picked = PickTarget();

		if (Picked != Target.Get())
		{
			Target = Picked;

			OnTarget = 0.0f;
		}
	}

	ANightZombie* Zombie = Target.Get();

	Person->SetTrigger(false);
	Person->SetAiming(Zombie != nullptr);

	if (!Zombie)
	{
		// Looks out of its post, and tops up while it can.
		const FVector Out = Person->Post ? Person->Post->GetActorForwardVector() : Body->GetActorForwardVector();

		Person->SetAimRay(Person->GetEye(), Out);

		if (Body->GetVelocity().Size2D() < 20.0f)
		{
			Body->SetActorRotation(FMath::RInterpTo(Body->GetActorRotation(), Out.Rotation(), DeltaTime, 5.0f));
		}

		if (Person->GetLoaded() < Config->GetWeapon(Person->GetWeapon()).Magazine / 2)
		{
			Person->Reload();
		}

		return;
	}

	OnTarget += DeltaTime;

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

		// Short bursts, and the belt is not for a lone common far away.
		const bool bWorth = Zombie->GetType() == ENightZombieType::Brute || FVector::Dist2D(Zombie->GetFeet(), Person->GetFeet()) < 1700.0f;

		const bool bBurst = FMath::Fmod(OnTarget, 1.3f) < 0.6f;

		Person->SetTrigger(OnTarget > Config->AllyReaction && bWorth && bBurst && Turret->GetHeat() < 0.85f);

		return;
	}

	// Shells only for what a pistol does not answer, and never the last ones.
	const float Distance = FVector::Dist2D(Zombie->GetFeet(), Person->GetFeet());

	int32 AtHand = 0;

	for (const ANightZombie* Other : GetMode()->GetZombies())
	{
		AtHand += Other->IsAlive() && FVector::Dist2D(Other->GetFeet(), Person->GetFeet()) < 420.0f ? 1 : 0;
	}

	const bool bHardTarget = (Zombie->GetType() == ENightZombieType::Brute && Distance < 900.0f) || (AtHand >= 4 && Distance < 420.0f);

	const bool bShells = GetMode()->GetShells() > Config->AllyShellReserve;

	Person->SelectWeapon(bHardTarget && (bShells || (Person->GetWeapon() == ENightWeapon::Shotgun && Person->GetLoaded() > 0))
		? ENightWeapon::Shotgun : ENightWeapon::Pistol);

	if (OnTarget < Config->AllyReaction || !Pull.IsReady())
	{
		return;
	}

	if (Person->GetWeapon() == ENightWeapon::Shotgun && Person->GetLoaded() <= 0 && !bShells)
	{
		return;
	}

	Person->SetTrigger(true);

	const FNightWeaponSpec& Spec = Config->GetWeapon(Person->GetWeapon());

	Pull.Fired(1.0f / (Spec.ShotsPerSecond * (Person->GetWeapon() == ENightWeapon::Pistol ? Config->AllyFireRate : 0.8f)));
}
