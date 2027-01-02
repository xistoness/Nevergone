// Copyright Xyzto Works

#include "Cycle/CycleShelterGameMode.h"

#include "Characters/CharacterBase.h"
#include "Cycle/CycleBotSubsystem.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleHUD.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CycleNightLink.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleProps.h"
#include "Cycle/CycleSubsystem.h"
#include "Nevergone.h"
#include "Night/NightAlly.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightShelter.h"
#include "Night/NightSky.h"
#include "Night/NightSurvivorComponent.h"

#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "Cycle"

namespace
{
	constexpr float ShelterReach = 180.0f;
}

ACycleShelterGameMode::ACycleShelterGameMode()
{
	PlayerControllerClass = ACyclePlayerController::StaticClass();
	HUDClass = ACycleHUD::StaticClass();
}

UCycleSubsystem* ACycleShelterGameMode::GetCycle() const
{
	return UCycleSubsystem::Get(this);
}

const FCycleState& ACycleShelterGameMode::GetState() const
{
	const UCycleSubsystem* Cycle = GetCycle();

	return Cycle && Cycle->IsActive() && !Cycle->GetState().Group.IsEmpty() ? Cycle->GetState() : StandIn;
}

bool ACycleShelterGameMode::IsMorning() const
{
	return GetState().Phase == ECyclePhase::Morning;
}

float ACycleShelterGameMode::GetDawn() const
{
	return IsMorning() ? 1.0f : 0.86f;
}

FNightSetup ACycleShelterGameMode::MakeSetup() const
{
	FNightSetup Day = CycleNightLink::MakeSetup(GetState(), *UCycleConfig::Get(), *GetConfig());

	Day.bWaves = false;

	return Day;
}

void ACycleShelterGameMode::DressLevel()
{
	StandIn = CycleRules::NewCampaign(UCycleConfig::Get()->Numbers);

	Props = ACycleProps::Spawn(*GetWorld(), *UCycleConfig::Get());
}

void ACycleShelterGameMode::StartPlay()
{
	Super::StartPlay();

	for (UNightSurvivorComponent* Person : GetSurvivors())
	{
		People.Add(Person->GetId(), Person);
	}

	for (TActorIterator<ANightSky> It(GetWorld()); It; ++It)
	{
		// Morning comes from the east; the afternoon ends in the west.
		It->SetDay(IsMorning() ? 32.0f : 11.0f, IsMorning() ? -78.0f : 102.0f);
	}

	UCycleSubsystem* Cycle = GetCycle();

	if (!Cycle)
	{
		return;
	}

	if (IsMorning())
	{
		// About the shelter, hands empty.
		int32 Place = 0;

		for (UNightSurvivorComponent* Person : GetSurvivors())
		{
			Person->SetHandsEmpty(true);

			if (UNightAllyComponent* Brain = UNightAllyComponent::Of(Person))
			{
				Brain->SetComponentTickEnabled(false);
			}

			if (Props->GetPlaces().IsValidIndex(Place))
			{
				const FTransform& At = Props->GetPlaces()[Place++];

				Person->GetBody()->SetActorLocationAndRotation(At.GetLocation() + FVector(0.0, 0.0, 98.0), At.Rotator(), false, nullptr, ETeleportType::ResetPhysics);

				if (Person->GetBody()->IsPlayerControlled())
				{
					GetWorld()->GetFirstPlayerController()->SetControlRotation(At.Rotator());
				}
			}
		}
	}
	else if (Cycle->GetState().Phase == ECyclePhase::Preparation)
	{
		// The posts the night would give them, for the screens to show.
		for (const UNightSurvivorComponent* Person : GetSurvivors())
		{
			// With no room they patrol tonight, and may have one tomorrow.
			if (Person->Post)
			{
				Cycle->SetPost(Person->GetId(), Person->Post->GetFName());
			}
		}
	}

	Cycle->OnChanged.AddUObject(this, &ACycleShelterGameMode::Refresh);

	Refresh();
}

void ACycleShelterGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Once the level has settled.
	if (UCycleBotSubsystem* Bot = UCycleBotSubsystem::Get(this); Bot && !bBotPlayed && GetWorld()->GetTimeSeconds() > 1.0f)
	{
		bBotPlayed = true;

		Bot->PlayShelter(*this);
	}
}

void ACycleShelterGameMode::Refresh()
{
	const FCycleState& State = GetState();

	SetDepot(CycleNightLink::GetAmmo(State, *GetConfig()), State.Stock.Get(CycleItems::Material), State.Stock.Get(CycleItems::Safeguard));

	Props->Show(State, UCycleConfig::Get()->Numbers);

	CycleNightLink::ShowDefences(*this, State);

	for (const FCycleSurvivor& Each : State.Group)
	{
		UNightSurvivorComponent* Person = People.FindRef(Each.Id);

		if (!Person || State.Phase != ECyclePhase::Preparation)
		{
			continue;
		}

		Person->SetSecondWeapon(Each.Weapon);
		Person->SetSafeguard(Each.bSafeguard);
		Person->Post = nullptr;

		for (ANightPost* Post : GetPosts())
		{
			if (Post->GetFName() == Each.Post)
			{
				Person->Post = Post;
			}
		}

		Person->SetPatrol(!Person->Post);
	}
}

ECycleScreen ACycleShelterGameMode::GetFirstScreen() const
{
	const UCycleSubsystem* Cycle = GetCycle();

	if (!Cycle || !Cycle->IsActive())
	{
		return ECycleScreen::Title;
	}

	const FCycleState& State = Cycle->GetState();

	return State.Phase == ECyclePhase::Over ? ECycleScreen::Over : State.Lines.IsEmpty() ? ECycleScreen::None : ECycleScreen::Summary;
}

TMap<FName, FText> ACycleShelterGameMode::GetPostNames() const
{
	TMap<FName, FText> Names;

	for (const ANightPost* Post : GetPosts())
	{
		Names.Add(Post->GetFName(), Post->DisplayName);
	}

	return Names;
}

// ---------------------------------------------------------------------------
// What is in reach
// ---------------------------------------------------------------------------

FCycleUse ACycleShelterGameMode::FindUse(const UNightSurvivorComponent& Person) const
{
	const FCycleState& State = GetState();

	const FCycleNumbers& Numbers = UCycleConfig::Get()->Numbers;

	const FVector Feet = Person.GetFeet();

	FCycleUse Best;

	double BestDistance = ShelterReach;

	const auto Offer = [&](const FVector& Point, FCycleUse Use, double Reach = ShelterReach)
	{
		const double Distance = FVector::Dist2D(Point, Feet);

		if (Distance < BestDistance && Distance < Reach)
		{
			BestDistance = Distance;
			Best = MoveTemp(Use);
		}
	};

	FCycleUse Board;
	Board.Kind = ECycleUse::Board;
	Board.Text = IsMorning() ? LOCTEXT("UseBoard", "Task board") : LOCTEXT("UseNight", "Begin the night");
	Offer(Props->GetBoardFront(), Board);

	for (const TPair<int32, TObjectPtr<UNightSurvivorComponent>>& Each : People)
	{
		if (const FCycleSurvivor* Who = Each.Value != &Person ? State.Find(Each.Key) : nullptr)
		{
			FCycleUse Talk;
			Talk.Kind = ECycleUse::Person;
			Talk.Survivor = Who->Id;
			Talk.Text = FText::Format(LOCTEXT("UsePerson", "Talk to {0}"), FText::FromString(Who->Name));
			Offer(Each.Value->GetFeet(), Talk);
		}
	}

	if (State.Phase != ECyclePhase::Preparation)
	{
		return Best;
	}

	const auto OfferDefence = [&](AActor* Actor, ECycleMount Kind, const FVector& Point)
	{
		FCycleUse Use;
		Use.Actor = Actor;

		const int32 Cost = CycleRules::MountCost(Kind, Numbers);
		const bool bTrap = Kind == ECycleMount::Trap;

		if (State.FindMounted(Actor->GetFName()))
		{
			Use.Kind = ECycleUse::Unmount;
			Use.Text = bTrap ? LOCTEXT("TakeTrap", "Take the trap down") : LOCTEXT("TakeCharge", "Take the charge down");
		}
		else
		{
			Use.Kind = ECycleUse::Mount;
			Use.bAllowed = State.Stock.Get(CycleItems::Material) >= Cost;
			Use.Text = FText::Format(bTrap ? LOCTEXT("MountTrap", "Mount a stake trap ({0} material)") : LOCTEXT("MountCharge", "Mount an explosive charge ({0} material)"),
				FText::AsNumber(Cost));
		}

		Offer(Point, Use);
	};

	for (ANightTrap* Trap : GetTraps())
	{
		OfferDefence(Trap, ECycleMount::Trap, Trap->GetActorLocation());
	}

	for (ANightExplosive* Charge : GetExplosives())
	{
		// From outside, where the drums go, or from the lever that sets it off.
		OfferDefence(Charge, ECycleMount::Charge, Charge->GetActorLocation());
		OfferDefence(Charge, ECycleMount::Charge, Charge->GetDetonatorPoint());
	}

	return Best;
}

bool ACycleShelterGameMode::Work(const FCycleUse& Use)
{
	UCycleSubsystem* Cycle = GetCycle();

	const AActor* Actor = Use.Actor.Get();

	if (!Cycle || !Actor)
	{
		return false;
	}

	const bool bTrap = Actor->IsA<ANightTrap>();
	const int32 Uses = bTrap ? GetConfig()->TrapUses : 1;

	return Use.Kind == ECycleUse::Mount
		? Cycle->Mount(Actor->GetFName(), bTrap ? ECycleMount::Trap : ECycleMount::Charge, Uses)
		: Use.Kind == ECycleUse::Unmount && Cycle->Unmount(Actor->GetFName(), Uses);
}

#undef LOCTEXT_NAMESPACE
