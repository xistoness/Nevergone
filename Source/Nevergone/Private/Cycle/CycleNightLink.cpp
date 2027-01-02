// Copyright Xyzto Works

#include "Cycle/CycleNightLink.h"

#include "Cycle/CycleConfig.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightSurvivorComponent.h"
#include "Weapons/WeaponDefinition.h"

FNightPerson CycleNightLink::MakePerson(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers, const UNightConfig& Night)
{
	const FNightProfileSpec Anybody;

	const auto Scale = [&Anybody](float FNightProfileSpec::* Field, const FNightProfileSpec& Specialist, int32 Attribute)
	{
		return Anybody.*Field * CycleRules::ScaleByAttribute(Attribute, Specialist.*Field / Anybody.*Field);
	};

	FNightPerson Person;

	Person.Id = Survivor.Id;

	// What they are best at names them; the fixed gun asks for who has Skill.
	Person.Profile = Survivor.Skill > Survivor.Strength && Survivor.Skill > Survivor.Dexterity ? ENightProfile::Skill
		: Survivor.Dexterity > Survivor.Strength ? ENightProfile::Dexterity : ENightProfile::Strength;

	const USkeletalMesh* Bodies[] = { Night.Strength.Mesh, Night.Dexterity.Mesh, Night.Skill.Mesh };

	FNightProfileSpec& Spec = Person.Spec;

	Spec.Name = FText::AsCultureInvariant(Survivor.Name);
	Spec.Trait = Night.GetProfile(Person.Profile).Trait;
	Spec.Mesh = const_cast<USkeletalMesh*>(Bodies[FMath::Abs(Survivor.Look) % UE_ARRAY_COUNT(Bodies)]);

	Spec.RecoilScale = Scale(&FNightProfileSpec::RecoilScale, Night.Strength, Survivor.Strength);
	Spec.RepairSpeed = Scale(&FNightProfileSpec::RepairSpeed, Night.Strength, Survivor.Strength);

	Spec.ReloadSpeed = Scale(&FNightProfileSpec::ReloadSpeed, Night.Dexterity, Survivor.Dexterity) * CycleRules::GetHandling(Survivor, Numbers);
	Spec.MoveSpeed = Scale(&FNightProfileSpec::MoveSpeed, Night.Dexterity, Survivor.Dexterity) * CycleRules::GetPace(Survivor, Numbers);
	Spec.Stamina = CycleRules::GetStamina(Survivor.Resistance, Numbers);
	Spec.AllySpread = Scale(&FNightProfileSpec::AllySpread, Night.Dexterity, Survivor.Dexterity);
	Spec.WalkSpreadScale = Scale(&FNightProfileSpec::WalkSpreadScale, Night.Dexterity, Survivor.Dexterity);
	Spec.SpotSeconds = Scale(&FNightProfileSpec::SpotSeconds, Night.Dexterity, Survivor.Dexterity);

	Spec.TurretSpreadScale = Scale(&FNightProfileSpec::TurretSpreadScale, Night.Skill, Survivor.Skill);
	Spec.TurretHeatClimb = Scale(&FNightProfileSpec::TurretHeatClimb, Night.Skill, Survivor.Skill);

	Person.Post = Survivor.Post;
	Person.bPatrol = Survivor.bPatrol;
	Person.Weapon = Survivor.Weapon;
	Person.bSafeguard = Survivor.bSafeguard;
	Person.bBitten = Survivor.bInfected;
	Person.bTurns = CycleRules::TurnsTonight(Survivor);

	return Person;
}

TMap<FName, int32> CycleNightLink::GetAmmo(const FCycleState& State, const UNightConfig& Night)
{
	TMap<FName, int32> Ammo;

	for (const UWeaponDefinition* Weapon : Night.Weapons)
	{
		if (!Weapon->Ammo.IsNone())
		{
			Ammo.Add(Weapon->Ammo, State.Stock.Get(Weapon->Ammo));
		}
	}

	return Ammo;
}

FNightSetup CycleNightLink::MakeSetup(const FCycleState& State, const UCycleConfig& Config, const UNightConfig& Night)
{
	FNightSetup Setup;

	Setup.Night = State.Day;

	for (const FCycleSurvivor& Survivor : State.Group)
	{
		Setup.People.Add(MakePerson(Survivor, Config.Numbers, Night));
	}

	Setup.Ammo = GetAmmo(State, Night);
	Setup.Material = State.Stock.Get(CycleItems::Material);
	Setup.Safeguards = State.Stock.Get(CycleItems::Safeguard);

	for (const FCycleBarrier& Barrier : State.Barriers)
	{
		Setup.Barriers.Add(Barrier.Id, Barrier.Integrity);
	}

	Setup.bChosenDefences = true;

	for (const FCycleMounted& Mounted : State.Mounted)
	{
		Setup.Defences.Add(Mounted.Point, Mounted.UsesLeft);
	}

	return Setup;
}

FCycleNightResult CycleNightLink::ReadResult(const ANightGameMode& Mode)
{
	FCycleNightResult Result;

	Result.AmmoLeft = Mode.GetAmmo();
	Result.MaterialLeft = Mode.GetMaterial();
	Result.SafeguardsLeft = Mode.GetSafeguards();

	for (const FNightPerson& Before : Mode.GetSetup().People)
	{
		const TObjectPtr<UNightSurvivorComponent>* Found = Mode.GetSurvivors().FindByPredicate([&Before](const UNightSurvivorComponent* Each) { return Each->GetId() == Before.Id; });

		if (!Found)
		{
			continue;
		}

		const UNightSurvivorComponent& Person = **Found;

		if (Person.HasSafeguard())
		{
			Result.Safeguarded.Add(Before.Id);

			if (Person.TookSafeguard())
			{
				Result.Replaced.Add(Before.Id);
			}
		}

		// Dying with the last of them, halfway through it, is the same.
		if (Person.HasTurned() || Person.IsTurning())
		{
			Result.Turned.Add(Before.Id);
		}
		else if (!Person.IsAlive())
		{
			Result.Dead.Add(Before.Id);
		}
		else if (Person.IsBitten() && !Before.bBitten)
		{
			Result.Bitten.Add(Before.Id);
		}

		// What is loaded goes back to the box, whoever held it.
		for (const UWeaponDefinition* Weapon : Mode.GetConfig()->Weapons)
		{
			if (!Weapon->Ammo.IsNone())
			{
				Result.AmmoLeft.FindOrAdd(Weapon->Ammo) += Person.GetLoadedOf(Weapon);
			}
		}
	}

	const auto Keep = [&Result](const TArray<TObjectPtr<ANightBarrier>>& Barriers, bool bPost)
	{
		for (const ANightBarrier* Barrier : Barriers)
		{
			FCycleBarrier& Kept = Result.Barriers.AddDefaulted_GetRef();
			Kept.Id = Barrier->GetFName();
			Kept.bPost = bPost;
			Kept.Integrity = Barrier->GetHealthShare();
		}
	};

	Keep(Mode.GetPostBarriers(), true);
	Keep(Mode.GetPerimeter(), false);

	const auto KeepMounted = [&Result](const AActor* Actor, ECycleMount Kind, int32 Uses)
	{
		if (Uses > 0)
		{
			FCycleMounted& Kept = Result.Mounted.AddDefaulted_GetRef();
			Kept.Point = Actor->GetFName();
			Kept.Kind = Kind;
			Kept.UsesLeft = Uses;
		}
	};

	for (const ANightTrap* Trap : Mode.GetTraps())
	{
		KeepMounted(Trap, ECycleMount::Trap, Trap->IsMounted() ? Trap->GetUsesLeft() : 0);
	}

	for (const ANightExplosive* Charge : Mode.GetExplosives())
	{
		KeepMounted(Charge, ECycleMount::Charge, Charge->IsReady() ? 1 : 0);
	}

	return Result;
}

void CycleNightLink::ShowDefences(const ANightGameMode& Mode, const FCycleState& State)
{
	const auto Uses = [&State](const AActor* Actor)
	{
		const FCycleMounted* Mounted = State.FindMounted(Actor->GetFName());

		return Mounted ? Mounted->UsesLeft : 0;
	};

	for (ANightTrap* Trap : Mode.GetTraps())
	{
		Trap->SetMounted(Uses(Trap));
	}

	for (ANightExplosive* Charge : Mode.GetExplosives())
	{
		Charge->SetMounted(Uses(Charge) > 0);
	}
}
