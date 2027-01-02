// Copyright Xyzto Works

#include "Night/NightConfig.h"

#include "Nevergone.h"
#include "Weapons/WeaponDefinition.h"
#include "Weapons/WeaponRules.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "Night"

namespace
{
	template <typename T>
	T* FindOrWarn(const TMap<FName, TObjectPtr<T>>& Map, FName Name, const TCHAR* What)
	{
		if (const TObjectPtr<T>* Found = Map.Find(Name); Found && *Found)
		{
			return *Found;
		}

		static TSet<FString> Warned;

		const FString Key = FString::Printf(TEXT("%s.%s"), What, *Name.ToString());

		if (!Warned.Contains(Key))
		{
			Warned.Add(Key);

			UE_LOG(LogNevergone, Warning, TEXT("[NightConfig] No %s; run Scripts/night/build_assets.py"), *Key);
		}

		return nullptr;
	}
}

UNightConfig::UNightConfig()
{
	const TArray<FName> Mounted = { TEXT("Trap_South"), TEXT("Charge_East"), TEXT("Charge_South") };

	const TMap<FName, int32> Armed = { { TEXT("Shotgun"), 2 } };
	const FName Shells(TEXT("Shells"));

	GoodPreps.Add({ 6, 6, Armed, { { Shells, 58 } }, 5, 4, 0.63f, 0.3f, Mounted });
	GoodPreps.Add({ 7, 6, Armed, { { Shells, 45 } }, 5, 3, 0.28f, 0.2f, Mounted });
	GoodPreps.Add({ 8, 6, Armed, { { Shells, 24 } }, 4, 3, 0.05f, 0.2f, Mounted });

	Common.Health = 130.0f;

	Brute.Health = 1000.0f;
	Brute.Speed = 170.0f;
	Brute.SpeedVariation = 0.05f;
	Brute.BarrierDamage = 95.0f;
	Brute.AttackInterval = 2.4f;
	Brute.bGrabs = false;
	Brute.MeshScale = FVector(1.75f, 1.75f, 1.45f);
	Brute.Radius = 60.0f;
	Brute.HalfHeight = 125.0f;
	Brute.HeadHeight = 232.0f;
	Brute.HeadForward = 30.0f;
	Brute.HeadRadius = 22.0f;
	Brute.bStaggers = false;
	Brute.VoicePitch = 0.6f;

	Leaper.Health = 70.0f;
	Leaper.Speed = 650.0f;
	Leaper.BarrierDamage = 14.0f;
	Leaper.AttackInterval = 1.0f;
	Leaper.MeshScale = FVector(0.95f, 0.85f, 1.0f);
	Leaper.Radius = 38.0f;
	Leaper.HalfHeight = 55.0f;
	Leaper.HeadHeight = 62.0f;
	Leaper.HeadForward = 55.0f;
	Leaper.HeadRadius = 17.0f;
	Leaper.VoicePitch = 1.5f;

	Strength.Name = LOCTEXT("NameStrength", "Marcus");
	Strength.Trait = LOCTEXT("TraitStrength", "Strength");
	Strength.RecoilScale = 0.55f;
	Strength.RepairSpeed = 1.7f;
	Strength.TurretSpreadScale = 1.2f;

	Dexterity.Name = LOCTEXT("NameDexterity", "Nolan");
	Dexterity.Trait = LOCTEXT("TraitDexterity", "Dexterity");
	Dexterity.ReloadSpeed = 1.45f;
	Dexterity.MoveSpeed = 1.15f;
	Dexterity.AllySpread = 1.7f;
	Dexterity.WalkSpreadScale = 1.35f;
	Dexterity.SpotSeconds = 2.8f;
	Dexterity.TurretSpreadScale = 1.2f;

	Skill.Name = LOCTEXT("NameSkill", "Elias");
	Skill.Trait = LOCTEXT("TraitSkill", "Skill");
	Skill.TurretSpreadScale = 0.55f;
	Skill.TurretHeatClimb = 0.5f;
}

const UWeaponDefinition* UNightConfig::FindWeapon(FName Id) const
{
	const TObjectPtr<UWeaponDefinition>* Found = Id.IsNone() ? nullptr
		: Weapons.FindByPredicate([Id](const UWeaponDefinition* Each) { return Each && Each->Id == Id; });

	return Found ? Found->Get() : nullptr;
}

int32 UNightConfig::CountAmmoBoxes(const TMap<FName, int32>& Ammo) const
{
	int32 Boxes = 0;

	for (const TPair<FName, int32>& Each : Ammo)
	{
		const TObjectPtr<UWeaponDefinition>* Found = Weapons.FindByPredicate([&Each](const UWeaponDefinition* Weapon) { return Weapon && Weapon->Ammo == Each.Key; });

		Boxes += Found ? WeaponRules::CountBoxes(Each.Value, (*Found)->AmmoPerBox) : 0;
	}

	return Boxes;
}

const FNightZombieSpec& UNightConfig::GetZombie(ENightZombieType Type) const
{
	switch (Type)
	{
		case ENightZombieType::Brute: return Brute;
		case ENightZombieType::Leaper: return Leaper;
		default: return Common;
	}
}

const FNightProfileSpec& UNightConfig::GetProfile(ENightProfile Profile) const
{
	switch (Profile)
	{
		case ENightProfile::Dexterity: return Dexterity;
		case ENightProfile::Skill: return Skill;
		default: return Strength;
	}
}

const TSoftObjectPtr<UNightConfig>& UNightConfig::DefaultAsset()
{
	static const TSoftObjectPtr<UNightConfig> Asset(FSoftObjectPath(TEXT("/Game/Night/Data/DA_Night.DA_Night")));

	return Asset;
}

UAnimSequence* UNightConfig::Anim(FName Name) const { return FindOrWarn(Anims, Name, TEXT("Anim")); }

USoundBase* UNightConfig::Sound(FName Name) const { return FindOrWarn(Sounds, Name, TEXT("Sound")); }

UMaterialInterface* UNightConfig::Material(FName Name) const { return FindOrWarn(Materials, Name, TEXT("Material")); }

UStaticMesh* UNightConfig::Mesh(FName Name) const { return FindOrWarn(Meshes, Name, TEXT("Mesh")); }

#undef LOCTEXT_NAMESPACE
