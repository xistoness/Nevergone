// Copyright Xyzto Works

#include "Night/NightBot.h"

#include "Characters/CharacterBase.h"
#include "Night/NightAlly.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightPlayerController.h"
#include "Night/NightShelter.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"

namespace
{
	// What makes it a person and not an aimbot.
	constexpr float TurnSpeed = 220.0f;

	constexpr float Reaction = 0.45f;

	constexpr float ErrorDegrees = 1.3f;

	constexpr float PullsPerSecond = 2.0f;

	// Until it takes in that its boards are gone.
	constexpr float NoticeSeconds = 2.0f;

	constexpr float SeeRange = 2600.0f;

	// Nobody is sent to nail boards with a zombie this close to them.
	constexpr float ClearRange = 1100.0f;
}

UNightBotComponent::UNightBotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

ANightPlayerController* UNightBotComponent::GetPlayer() const
{
	return CastChecked<ANightPlayerController>(GetOwner());
}

UNightSurvivorComponent* UNightBotComponent::GetPerson() const
{
	return GetPlayer()->GetControlled();
}

ANightGameMode* UNightBotComponent::GetMode() const
{
	return ANightGameMode::Get(this);
}

void UNightBotComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ANightGameMode* Mode = GetMode();

	if (!Mode || Mode->IsOver() || !GetPerson() || !GetPerson()->CanAct())
	{
		bHolding = false;

		return;
	}

	BodyIn -= DeltaTime;
	CommandIn -= DeltaTime;

	if (BodyIn <= 0.0f)
	{
		BodyIn = 0.5f;

		ChooseBody();
	}

	if (CommandIn <= 0.0f)
	{
		CommandIn = 2.0f;

		Command();
	}

	const UNightSurvivorComponent* Person = GetPerson();

	ANightPost* Post = Person->IsOnPatrol() ? Ground.Get() : Person->Post.Get();

	SinceLost = Post && !Post->IsStanding() ? SinceLost + DeltaTime : 0.0f;

	// Its post is gone, and it has seen so: to the nearest one that stands and
	// is free.
	if (!Post || SinceLost > NoticeSeconds)
	{
		float Best = UE_BIG_NUMBER;

		for (ANightPost* Each : Mode->GetPosts())
		{
			const UNightSurvivorComponent* There = Mode->FindOccupant(*Each);

			const float Distance = FVector::Dist2D(Each->GetStandPoint(), Person->GetFeet());

			if (Each->IsStanding() && (!There || There == Person) && Distance < Best)
			{
				Best = Distance;
				Post = Each;
			}
		}

		if (Person->IsOnPatrol())
		{
			Ground = Post;
		}
		else
		{
			GetPerson()->Post = Post;
		}
	}

	// A person sees those arms go up, and is a moment late, too.
	EscapeLeft -= DeltaTime;

	if (EscapeLeft <= -0.4f && Mode->FindWayOut(*Person, Escape))
	{
		EscapeLeft = 0.8f;
	}

	if (EscapeLeft > 0.0f)
	{
		WalkTo(Escape);
	}
	else if (Person->GetMounted() && Mode->IsInvaded())
	{
		// The fixed gun does not turn round.
		GetPlayer()->Input_Move(0.0f, -1.0f);
	}
	else if (Post && FVector::Dist2D(Person->GetFeet(), Post->GetStandPoint()) > 80.0f)
	{
		WalkTo(Post->GetStandPoint());
	}

	if (!Mend())
	{
		Fight(DeltaTime);
	}
}

float UNightBotComponent::Threat(const UNightSurvivorComponent& Person) const
{
	float Total = 0.0f;

	for (const ANightZombie* Zombie : GetMode()->GetZombies())
	{
		if (!Zombie->IsAlive())
		{
			continue;
		}

		const float Weight = Zombie->GetType() == ENightZombieType::Brute ? 3.0f : 1.0f;

		if (Zombie->GetTargetPerson() == &Person)
		{
			Total += 6.0f;
		}
		else if (Person.Post && Zombie->GetTargetBarrier() && Zombie->GetTargetBarrier() == Person.Post->Barrier)
		{
			Total += 2.0f * Weight;
		}
		else if (FVector::Dist2D(Zombie->GetFeet(), Person.GetFeet()) < 2300.0f && GetMode()->HasLineOfFire(Person.GetEye(), Zombie->GetChestLocation()))
		{
			Total += 0.7f * Weight;
		}
	}

	return Total;
}

void UNightBotComponent::ChooseBody()
{
	ANightGameMode* Mode = GetMode();

	UNightSurvivorComponent* Current = GetPerson();

	// Somebody is being held: whoever sees the attacker best.
	for (const UNightSurvivorComponent* Held : Mode->GetSurvivors())
	{
		if (!Held->IsGrabbed())
		{
			continue;
		}

		const FVector Chest = Held->GetGrabber()->GetChestLocation();

		if (Mode->HasLineOfFire(Current->GetEye(), Chest))
		{
			return;
		}

		for (int32 Index = 0; Index < Mode->GetSurvivors().Num(); ++Index)
		{
			const UNightSurvivorComponent* Each = Mode->GetSurvivors()[Index];

			if (Each->CanAct() && Mode->HasLineOfFire(Each->GetEye(), Chest))
			{
				GetPlayer()->Input_Survivor(Index);

				return;
			}
		}
	}

	if (GetPlayer()->GetSinceSwitch() < 4.0f)
	{
		return;
	}

	int32 Best = INDEX_NONE;

	float BestThreat = Threat(*Current) + 2.5f;

	for (int32 Index = 0; Index < Mode->GetSurvivors().Num(); ++Index)
	{
		const UNightSurvivorComponent* Each = Mode->GetSurvivors()[Index];

		const float Its = Each != Current && Each->CanAct() ? Threat(*Each) : -1.0f;

		if (Its > BestThreat)
		{
			Best = Index;
			BestThreat = Its;
		}
	}

	if (Best != INDEX_NONE)
	{
		GetPlayer()->Input_Trigger(false);
		GetPlayer()->Input_Interact(false);

		bHolding = false;

		GetPlayer()->Input_Survivor(Best);
	}
}

void UNightBotComponent::Command()
{
	ANightGameMode* Mode = GetMode();

	auto Order = [&](ENightOrder Kind, AActor* Actor, const FVector& Point)
	{
		NightOrders::Give(*Mode, { Kind, Actor, Point }, GetPerson());
	};

	for (ANightExplosive* Explosive : Mode->GetExplosives())
	{
		int32 Near = 0;

		for (const ANightZombie* Zombie : Mode->GetZombies())
		{
			const bool bNear = Zombie->IsAlive()
				&& FVector::Dist2D(Zombie->GetFeet(), Explosive->GetActorLocation()) < Mode->GetConfig()->ExplosiveRadius * 0.7f;

			Near += bNear ? (Zombie->GetType() == ENightZombieType::Brute ? 3 : 1) : 0;
		}

		if (Explosive->IsReady() && Near >= 5 && !Explosive->IsAnybodyNear())
		{
			Order(ENightOrder::Trigger, Explosive, Explosive->GetActorLocation());

			return;
		}
	}

	// A worn post barrier, with nothing at it right now.
	for (ANightPost* Post : Mode->GetPosts())
	{
		ANightBarrier* Barrier = Post->Barrier;

		const auto IsUpon = [Barrier](const ANightZombie* Zombie) { return Zombie->IsAlive() && Barrier->DistanceTo(Zombie->GetFeet()) < ClearRange; };

		if (Barrier && Barrier->CanBeRepaired() && Barrier->GetHealthShare() < 0.6f && !Mode->IsInvaded() && !Mode->GetZombies().ContainsByPredicate(IsUpon)
			&& Mode->GetMaterial() >= Barrier->GetRepairMaterial() && Barrier != GetPerson()->FindRepairable())
		{
			const bool bAsked = Mode->GetSurvivors().ContainsByPredicate([&](const UNightSurvivorComponent* Each)
			{
				const UNightAllyComponent* Brain = UNightAllyComponent::Of(Each);

				return Brain->GetOrder() == ENightOrder::Repair;
			});

			if (!bAsked)
			{
				Order(ENightOrder::Repair, Barrier, Barrier->GetActorLocation());

				return;
			}
		}
	}
}

bool UNightBotComponent::Mend()
{
	const UNightSurvivorComponent* Person = GetPerson();

	const ANightBarrier* Barrier = Person->FindRepairable();

	const bool bWanted = Barrier && !Person->GetMounted() && GetMode()->GetMaterial() >= Barrier->GetRepairMaterial()
		&& Barrier->GetHealthShare() < 0.7f && Threat(*Person) < 1.5f;

	if (bWanted != bHolding)
	{
		GetPlayer()->Input_Trigger(false);
		GetPlayer()->Input_Interact(bWanted);

		bHolding = bWanted;
	}

	return bWanted;
}

void UNightBotComponent::WalkTo(const FVector& Goal)
{
	const ACharacterBase* Body = GetPerson()->GetBody();

	if (!Mover.UpdatePath(*Body, Goal, UNightNavFilter_Survivor::StaticClass()))
	{
		return;
	}

	const FVector Local = FRotator(0.0f, GetPlayer()->GetControlRotation().Yaw, 0.0f).UnrotateVector(Mover.Steer(*Body));

	GetPlayer()->Input_Move(Local.Y, Local.X);
}

ANightZombie* UNightBotComponent::PickTarget() const
{
	const UNightSurvivorComponent* Person = GetPerson();

	const FVector Eye = Person->GetEye();

	ANightZombie* Best = nullptr;

	float BestScore = UE_BIG_NUMBER;

	for (ANightZombie* Zombie : GetMode()->GetZombies())
	{
		if (!Zombie->IsAlive())
		{
			continue;
		}

		float Score = FVector::Dist(Eye, Zombie->GetActorLocation());

		if (Zombie->GetState() == ENightZombieState::Grabbing)
		{
			Score -= 20000.0f;
		}
		else if (Score > SeeRange)
		{
			continue;
		}
		else if (Zombie->GetTargetPerson() && Zombie->GetTargetPerson()->IsDown())
		{
			Score -= 15000.0f;
		}
		// Already in here with everybody.
		else if (GetMode()->GetShelter()->GetZone(Zombie->GetFeet()) == ENightZone::Interior)
		{
			Score -= 10000.0f;
		}
		else if (Zombie->GetState() == ENightZombieState::Crouching)
		{
			Score -= 6000.0f;
		}
		else if (Zombie->GetTargetPerson() == Person)
		{
			Score -= 5000.0f;
		}
		else if (Person->Post && Zombie->GetTargetBarrier() && Zombie->GetTargetBarrier() == Person->Post->Barrier)
		{
			Score -= 2000.0f;
		}

		// Staying on the same one beats a slightly nearer one.
		Score -= Zombie == Target.Get() ? 300.0f : 0.0f;

		if (Score < BestScore && (GetMode()->HasLineOfFire(Eye, Zombie->GetChestLocation()) || GetMode()->HasLineOfFire(Eye, Zombie->GetHeadLocation())))
		{
			Best = Zombie;
			BestScore = Score;
		}
	}

	return Best;
}

float UNightBotComponent::LookAt(const FVector& Point, float DeltaTime)
{
	FVector Origin;
	FVector Direction;

	GetPlayer()->GetAimRay(Origin, Direction);

	const FRotator Wanted = (Point - Origin).Rotation() + Error;

	const FRotator Now = GetPlayer()->GetControlRotation();

	const FRotator Next = FMath::RInterpConstantTo(Now, Wanted, DeltaTime, TurnSpeed);

	GetPlayer()->SetControlRotation(Next);

	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(Next.Vector() | Wanted.Vector()), -1.0f, 1.0f)));
}

void UNightBotComponent::Fight(float DeltaTime)
{
	ANightPlayerController* Player = GetPlayer();

	UNightSurvivorComponent* Person = GetPerson();

	const UNightConfig* Config = Person->GetConfig();

	NextPull -= DeltaTime;
	ThinkIn -= DeltaTime;
	ErrorIn -= DeltaTime;

	if (ErrorIn <= 0.0f)
	{
		ErrorIn = 0.35f;

		FRandomStream& Random = GetMode()->GetRandom();

		Error = FRotator(Random.FRandRange(-ErrorDegrees, ErrorDegrees), Random.FRandRange(-ErrorDegrees, ErrorDegrees), 0.0f);
	}

	if (ThinkIn <= 0.0f || !Target.IsValid() || !Target->IsAlive())
	{
		ThinkIn = 0.25f;

		ANightZombie* Picked = PickTarget();

		if (Picked != Target.Get())
		{
			Target = Picked;

			OnTarget = 0.0f;
		}
	}

	ANightZombie* Zombie = Target.Get();

	Player->Input_Aim(Zombie != nullptr);

	if (!Zombie)
	{
		Player->Input_Trigger(false);

		if (Person->Post)
		{
			LookAt(Person->Post->GetStandPoint() + Person->Post->GetActorForwardVector() * 1500.0f + FVector(0.0f, 0.0f, 110.0f), DeltaTime);
		}

		if (Person->GetWeapon() != ENightWeapon::Turret && Person->GetLoaded() < Config->GetWeapon(Person->GetWeapon()).Magazine * 0.7f)
		{
			Player->Input_Reload();
		}

		return;
	}

	OnTarget += DeltaTime;

	int32 AtHand = 0;

	for (const ANightZombie* Other : GetMode()->GetZombies())
	{
		AtHand += Other->IsAlive() && FVector::Dist2D(Other->GetFeet(), Person->GetFeet()) < 480.0f ? 1 : 0;
	}

	const float Distance = FVector::Dist2D(Zombie->GetFeet(), Person->GetFeet());

	const bool bShells = GetMode()->GetShells() + (Person->GetWeapon() == ENightWeapon::Shotgun ? Person->GetLoaded() : 1) > 0;

	const bool bShotgun = bShells && ((Zombie->GetType() == ENightZombieType::Brute && Distance < 1300.0f) || (AtHand >= 3 && Distance < 480.0f));

	if (Person->GetWeapon() != ENightWeapon::Turret && (Person->GetWeapon() == ENightWeapon::Shotgun) != bShotgun && !Person->IsReloading())
	{
		Player->Input_Swap();
	}

	// The head when it is near or already standing at the boards.
	const bool bHead = Distance < 1500.0f && Person->GetWeapon() == ENightWeapon::Pistol;

	const float Off = LookAt(bHead ? Zombie->GetHeadLocation() : Zombie->GetChestLocation(), DeltaTime);

	const bool bPull = OnTarget > Reaction && Off < 1.0f;

	if (Config->GetWeapon(Person->GetWeapon()).bAutomatic)
	{
		Player->Input_Trigger(bPull);

		return;
	}

	Player->Input_Trigger(false);

	if (bPull && NextPull <= 0.0f)
	{
		Player->Input_Trigger(true);

		NextPull = 1.0f / PullsPerSecond;
	}
}
