// Copyright Xyzto Works

#include "Night/NightConfig.h"

#include "Nevergone.h"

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
	FNightWave Wave(int32 Common, int32 Brute, int32 Leaper, float Interval, float Lull, int32 Sides)
	{
		FNightWave Out;

		Out.Common = Common;
		Out.Brute = Brute;
		Out.Leaper = Leaper;
		Out.SpawnInterval = Interval;
		Out.LullSeconds = Lull;
		Out.Sides = Sides;

		return Out;
	}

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
	Waves =
	{
		Wave(9, 0, 0, 2.4f, 24.0f, 1),
		Wave(13, 0, 1, 1.6f, 27.0f, 1),
		Wave(15, 1, 2, 1.4f, 30.0f, 2),
		Wave(17, 1, 3, 1.1f, 33.0f, 2),
		Wave(18, 2, 3, 0.9f, 36.0f, 3),
		Wave(19, 4, 4, 0.7f, 30.0f, 4),
		// The last ones, one here and one there, already in the light.
		Wave(8, 0, 0, 7.0f, 0.0f, 4),
	};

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
	Leaper.Speed = 560.0f;
	Leaper.BarrierDamage = 14.0f;
	Leaper.AttackInterval = 1.0f;
	Leaper.MeshScale = FVector(0.95f, 0.85f, 1.0f);
	Leaper.Radius = 38.0f;
	Leaper.HalfHeight = 55.0f;
	Leaper.HeadHeight = 62.0f;
	Leaper.HeadForward = 55.0f;
	Leaper.HeadRadius = 17.0f;
	Leaper.VoicePitch = 1.5f;

	// One to the head is enough for a Common; four to the body.
	Pistol.HeadMultiplier = 4.0f;
	Pistol.BruteMultiplier = 0.45f;

	Shotgun.Damage = 17.0f;
	Shotgun.Pellets = 9;
	Shotgun.HeadMultiplier = 1.6f;
	Shotgun.HipSpread = 4.2f;
	Shotgun.AimSpread = 2.8f;
	Shotgun.ShotsPerSecond = 1.1f;
	Shotgun.Magazine = 5;
	Shotgun.ReloadSeconds = 2.8f;
	Shotgun.Recoil = 2.6f;
	Shotgun.Range = 2600.0f;
	Shotgun.FalloffStart = 800.0f;
	Shotgun.Push = 110.0f;
	Shotgun.MaxTargets = 2;
	Shotgun.bInfiniteAmmo = false;

	Turret.Damage = 30.0f;
	Turret.HeadMultiplier = 1.8f;
	Turret.HipSpread = 1.7f;
	Turret.AimSpread = 1.2f;
	Turret.ShotsPerSecond = 9.0f;
	Turret.Magazine = 0;
	Turret.Recoil = 0.12f;
	Turret.FalloffStart = 4000.0f;
	Turret.Push = 25.0f;
	Turret.MaxTargets = 2;
	Turret.bAutomatic = true;
	Turret.bInfiniteAmmo = false;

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
	Dexterity.TurretSpreadScale = 1.2f;

	Skill.Name = LOCTEXT("NameSkill", "Elias");
	Skill.Trait = LOCTEXT("TraitSkill", "Skill");
	Skill.TurretSpreadScale = 0.55f;
	Skill.TurretHeatScale = 0.6f;
}

const FNightWeaponSpec& UNightConfig::GetWeapon(ENightWeapon Weapon) const
{
	switch (Weapon)
	{
		case ENightWeapon::Shotgun: return Shotgun;
		case ENightWeapon::Turret: return Turret;
		default: return Pistol;
	}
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

int32 UNightConfig::GetZombieTotal() const
{
	int32 Total = 0;

	for (const FNightWave& Each : Waves)
	{
		Total += Each.Total();
	}

	return Total;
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
