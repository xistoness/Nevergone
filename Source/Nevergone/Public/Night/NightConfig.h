// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Night/NightTypes.h"
#include "NightConfig.generated.h"

class UAnimSequence;
class UMaterialInterface;
class UStaticMesh;

// ---------------------------------------------------------------------------
// UNightConfig
//
// Every number and asset of the night. The numbers' values are the defaults
// here; Content/Night/Data/DA_Night, made by Scripts/night/build_assets.py,
// fills in the assets and may override any number without a rebuild.
// ---------------------------------------------------------------------------
UCLASS(BlueprintType)
class NEVERGONE_API UNightConfig : public UDataAsset
{
	GENERATED_BODY()

public:

	UNightConfig();

	const FNightWeaponSpec& GetWeapon(ENightWeapon Weapon) const;

	const FNightZombieSpec& GetZombie(ENightZombieType Type) const;

	const FNightProfileSpec& GetProfile(ENightProfile Profile) const;

	// --- Horde ---

	UPROPERTY(EditAnywhere, Category = "Horde") FNightGrowth Growth;

	UPROPERTY(EditAnywhere, Category = "Horde") int32 MaxAlive = 25;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float FirstWaveDelay = 20.0f;

	// A wave is over when this many of its zombies are left.
	UPROPERTY(EditAnywhere, Category = "Horde") int32 StragglersForLull = 2;

	// The next wave comes anyway this long after the last one of this arrived.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float WavePatience = 70.0f;

	UPROPERTY(EditAnywhere, Category = "Horde") FNightZombieSpec Common;

	UPROPERTY(EditAnywhere, Category = "Horde") FNightZombieSpec Brute;

	UPROPERTY(EditAnywhere, Category = "Horde") FNightZombieSpec Leaper;

	// Zombies that fit at one barrier; the others look for the next nearest.
	UPROPERTY(EditAnywhere, Category = "Horde") int32 AttackersPerBarrier = 5;

	// How far a zombie notices somebody it could grab.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float ChaseRange = 900.0f;

	// Without progress for this long, a zombie is moved to another arrival.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float StuckSeconds = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float LeapSeconds = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float LeapHeight = 240.0f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float CorpseSeconds = 14.0f;

	// --- Shelter ---

	UPROPERTY(EditAnywhere, Category = "Shelter") float PerimeterHealth = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Shelter") float PostHealth = 440.0f;

	// Below this share of its health a barrier creaks and shakes.
	UPROPERTY(EditAnywhere, Category = "Shelter") float CreakFraction = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Shelter") int32 StartMaterial = 12;

	UPROPERTY(EditAnywhere, Category = "Shelter") int32 StartShells = 40;

	UPROPERTY(EditAnywhere, Category = "Shelter") int32 StartSafeguards = 2;

	// One unit of material gives back this share of a barrier's health.
	UPROPERTY(EditAnywhere, Category = "Shelter") float RepairFraction = 0.34f;

	UPROPERTY(EditAnywhere, Category = "Shelter", meta = (Units = "s")) float RepairSeconds = 2.2f;

	UPROPERTY(EditAnywhere, Category = "Shelter") int32 RaiseMaterial = 2;

	UPROPERTY(EditAnywhere, Category = "Shelter", meta = (Units = "s")) float RaiseSeconds = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Shelter") float RaiseFraction = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Shelter", meta = (Units = "cm")) float RepairReach = 230.0f;

	// --- People ---

	UPROPERTY(EditAnywhere, Category = "People") FNightProfileSpec Strength;

	UPROPERTY(EditAnywhere, Category = "People") FNightProfileSpec Dexterity;

	UPROPERTY(EditAnywhere, Category = "People") FNightProfileSpec Skill;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float GrabReach = 115.0f;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float GrabWindow = 2.0f;

	// Chance that an unanswered grab kills instead of biting.
	UPROPERTY(EditAnywhere, Category = "People") float GrabDeathChance = 0.35f;

	// Nobody can be grabbed again this soon after getting loose.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float GrabImmunity = 3.0f;

	// How long an ally stays at a post whose boards fell. Long enough to be
	// grabbed there: the player has to get them out, or raise the boards.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float AllyHoldSeconds = 7.0f;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float AllyReaction = 0.55f;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyRange = 1900.0f;

	// Share of the pistol's rate an ally keeps up.
	UPROPERTY(EditAnywhere, Category = "People") float AllyFireRate = 0.36f;

	// Somebody whose infection runs out tonight turns past this share of the
	// horde, after this long of showing it.
	UPROPERTY(EditAnywhere, Category = "People") float TurnAtKilledShare = 0.4f;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float TurnWarning = 14.0f;

	// A zombie that could take hold of an ally this close makes it step away.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyDodgeRange = 260.0f;

	// How much better another spot has to be, for an ally to bother. A spot
	// with a clear line to the threat is worth 100 more than one without.
	UPROPERTY(EditAnywhere, Category = "People") float AllySpotGain = 25.0f;

	// Allies leave this many shells for the player.
	UPROPERTY(EditAnywhere, Category = "People") int32 AllyShellReserve = 16;

	// An ally forgets a focus order after this long.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float FocusSeconds = 15.0f;

	// --- Weapons ---

	UPROPERTY(EditAnywhere, Category = "Weapons") FNightWeaponSpec Pistol;

	UPROPERTY(EditAnywhere, Category = "Weapons") FNightWeaponSpec Shotgun;

	UPROPERTY(EditAnywhere, Category = "Weapons") FNightWeaponSpec Turret;

	UPROPERTY(EditAnywhere, Category = "Weapons") int32 TurretBelt = 180;

	// Heat per shot and lost per second; at 1 the gun stops until it cools.
	UPROPERTY(EditAnywhere, Category = "Weapons") float TurretHeatPerShot = 0.045f;

	UPROPERTY(EditAnywhere, Category = "Weapons") float TurretCoolPerSecond = 0.28f;

	// Half the arc the fixed gun covers.
	UPROPERTY(EditAnywhere, Category = "Weapons", meta = (Units = "deg")) float TurretHalfArc = 55.0f;

	// --- Defences ---

	UPROPERTY(EditAnywhere, Category = "Defences") float TrapDamage = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Defences") float TrapSlow = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "s")) float TrapSlowSeconds = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Defences") int32 TrapUses = 12;

	UPROPERTY(EditAnywhere, Category = "Defences") float ExplosiveDamage = 750.0f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "cm")) float ExplosiveRadius = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "s")) float ExplosiveFuse = 0.6f;

	// --- Camera ---

	// Off the aim the lens is the excursion's own.

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "s")) float SwitchBlend = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "deg")) float AimFov = 62.0f;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "cm")) float AimArm = 78.0f;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "cm")) float AimShoulder = 24.0f;

	// --- Assets ---

	UPROPERTY(EditAnywhere, Category = "Assets") TSoftClassPtr<ACharacter> SurvivorClass;

	UPROPERTY(EditAnywhere, Category = "Assets") TSubclassOf<UAnimInstance> SurvivorAnim;

	UPROPERTY(EditAnywhere, Category = "Assets") TObjectPtr<USkeletalMesh> ZombieMesh;

	UPROPERTY(EditAnywhere, Category = "Assets") TMap<FName, TObjectPtr<UAnimSequence>> Anims;

	UPROPERTY(EditAnywhere, Category = "Assets") TMap<FName, TObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditAnywhere, Category = "Assets") TMap<FName, TObjectPtr<UMaterialInterface>> Materials;

	UPROPERTY(EditAnywhere, Category = "Assets") TMap<FName, TObjectPtr<UStaticMesh>> Meshes;

	// The night's own data asset.
	static const TSoftObjectPtr<UNightConfig>& DefaultAsset();

	// Null, with one Warning per name, when the asset is missing.
	UAnimSequence* Anim(FName Name) const;

	USoundBase* Sound(FName Name) const;

	UMaterialInterface* Material(FName Name) const;

	UStaticMesh* Mesh(FName Name) const;
};
