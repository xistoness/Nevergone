// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Night/NightTypes.h"
#include "NightConfig.generated.h"

class UAnimSequence;
class UMaterialInterface;
class UStaticMesh;
class UWeaponDefinition;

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

	// One of Weapons, by its Id. Null for none.
	const UWeaponDefinition* FindWeapon(FName Id) const;

	// Boxes of ammunition on the depot's bench for that much of each.
	int32 CountAmmoBoxes(const TMap<FName, int32>& Ammo) const;

	const FNightZombieSpec& GetZombie(ENightZombieType Type) const;

	const FNightProfileSpec& GetProfile(ENightProfile Profile) const;

	// --- Horde ---

	UPROPERTY(EditAnywhere, Category = "Horde") FNightGrowth Growth;

	UPROPERTY(EditAnywhere, Category = "Horde") int32 MaxAlive = 25;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float FirstWaveDelay = 20.0f;

	UPROPERTY(EditAnywhere, Category = "Horde") FNightZombieSpec Common;

	UPROPERTY(EditAnywhere, Category = "Horde") FNightZombieSpec Brute;

	UPROPERTY(EditAnywhere, Category = "Horde") FNightZombieSpec Leaper;

	// Zombies that fit at one barrier; the others look for the next nearest.
	UPROPERTY(EditAnywhere, Category = "Horde") int32 AttackersPerBarrier = 5;

	// Share of the Commons that go on tearing at the posts that stand after
	// another one fell. Rolled for each as it is spawned.
	UPROPERTY(EditAnywhere, Category = "Horde") float InsistShare = 0.4f;

	// Somebody in reach this close, along the way, comes before its post.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float InsistPreyRange = 250.0f;

	// How far a Leaper notices somebody it could grab.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float LeaperChaseRange = 900.0f;

	// How often a zombie on its way to somebody looks whether another is nearer.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float PreySeconds = 1.0f;

	// This long without getting any nearer to its target, walking or not, and a
	// zombie is moved to another arrival.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float StuckSeconds = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float LeapSeconds = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float LeapHeight = 240.0f;

	// How high it goes over the boards of a post, under the lintel.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float PostLeapHeight = 95.0f;

	// How long it crouches, in everybody's sight, before it jumps.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float LeapWarning = 0.9f;

	// From the boards of a post, where it crouches.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float PostLeapDistance = 330.0f;

	// A Brute's blow at a person: how long it raises its arms, how far they
	// reach, and half the angle they sweep.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float BlowWarning = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float BlowRecovery = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float BlowReach = 200.0f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "deg")) float BlowHalfArc = 55.0f;

	// Whoever shoots a Brute from this close draws it, and it minds nobody else
	// for as long as this.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "cm")) float BruteNoticeRange = 1200.0f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float BruteNoticeSeconds = 4.0f;

	// How long a charge that did not kill it leaves a Brute lost.
	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float BruteDazedSeconds = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Horde", meta = (Units = "s")) float CorpseSeconds = 14.0f;

	// --- Shelter ---

	UPROPERTY(EditAnywhere, Category = "Shelter") float PerimeterHealth = 420.0f;

	UPROPERTY(EditAnywhere, Category = "Shelter") float PostHealth = 440.0f;

	// Below this share of its health a barrier creaks and shakes.
	UPROPERTY(EditAnywhere, Category = "Shelter") float CreakFraction = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Shelter") int32 StartMaterial = 12;

	// Of the night by itself: one each, and the rest in the depot.
	UPROPERTY(EditAnywhere, Category = "Shelter") int32 StartSafeguards = 4;

	// What a campaign played well has on the eve of these nights, measured with
	// -CycleBot=Good. Only for opening one of them by itself (-NightPrep=Good).
	UPROPERTY(EditAnywhere, Category = "Shelter") TArray<FNightPrep> GoodPreps;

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

	// The same, for somebody already infected.
	UPROPERTY(EditAnywhere, Category = "People") float GrabDeathChanceInfected = 0.6f;

	// How long a Brute's blow leaves somebody on the ground. Another one there
	// kills.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float DownSeconds = 3.0f;

	// Nobody can be grabbed again this soon after getting loose.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float GrabImmunity = 3.0f;

	// How long an ally stays at a post whose boards fell. Long enough to be
	// grabbed there: the player has to get them out, or raise the boards.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float AllyHoldSeconds = 7.0f;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float AllyReaction = 0.55f;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyRange = 1900.0f;

	// The same behind the fixed gun, for whatever is not worth more than that. As
	// far as whoever tears at the perimeter in front of it, and little farther.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyTurretRange = 2000.0f;

	// An ally leaves a target it can still hit only for one this much nearer, or
	// for one that matters more.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyTargetGain = 600.0f;

	// Somebody whose infection runs out tonight turns at any moment between
	// these shares of the horde dead, and this long after the first sign.
	UPROPERTY(EditAnywhere, Category = "People") float TurnEarliestShare = 0.1f;

	UPROPERTY(EditAnywhere, Category = "People") float TurnLatestShare = 0.9f;

	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float TurnWarning = 5.0f;

	// Somebody on patrol stays at least this long where they went, and only
	// leaves for a post pressed this many times harder.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float PatrolSeconds = 6.0f;

	UPROPERTY(EditAnywhere, Category = "People") float PatrolMargin = 1.6f;

	// A zombie that could take hold of an ally this close makes it step away.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "cm")) float AllyDodgeRange = 260.0f;

	// How much better another spot has to be, for an ally to bother. A spot
	// with a clear line to the threat is worth 100 more than one without.
	UPROPERTY(EditAnywhere, Category = "People") float AllySpotGain = 25.0f;

	// An ally forgets a focus order after this long.
	UPROPERTY(EditAnywhere, Category = "People", meta = (Units = "s")) float FocusSeconds = 15.0f;

	// --- Weapons ---

	// Everything that can be carried, made out of Scripts/night/weapons.py.
	UPROPERTY(EditAnywhere, Category = "Weapons") TArray<TObjectPtr<UWeaponDefinition>> Weapons;

	// The one everybody has, by day and by night.
	UPROPERTY(EditAnywhere, Category = "Weapons") TObjectPtr<UWeaponDefinition> Sidearm;

	// The one on the tripod of a post.
	UPROPERTY(EditAnywhere, Category = "Weapons") TObjectPtr<UWeaponDefinition> FixedGun;

	// What everybody has besides, in a night opened by itself.
	UPROPERTY(EditAnywhere, Category = "Weapons") FName StartWeapon = TEXT("Shotgun");

	// The view is thrown up over this long, and is back a few times this after.
	UPROPERTY(EditAnywhere, Category = "Weapons", meta = (Units = "s")) float RecoilRise = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Weapons", meta = (Units = "s")) float RecoilReturn = 0.12f;

	UPROPERTY(EditAnywhere, Category = "Weapons") int32 TurretBelt = 180;

	// Heat per shot and lost per second; at 1 the gun stops until it cools.
	UPROPERTY(EditAnywhere, Category = "Weapons") float TurretHeatPerShot = 0.045f;

	UPROPERTY(EditAnywhere, Category = "Weapons") float TurretCoolPerSecond = 0.28f;

	// Half the arc the fixed gun covers, and how far down and up it points.
	UPROPERTY(EditAnywhere, Category = "Weapons", meta = (Units = "deg")) float TurretHalfArc = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Weapons", meta = (Units = "deg")) float TurretLowest = -22.0f;

	UPROPERTY(EditAnywhere, Category = "Weapons", meta = (Units = "deg")) float TurretHighest = 25.0f;

	// --- Defences ---

	UPROPERTY(EditAnywhere, Category = "Defences") float TrapDamage = 55.0f;

	UPROPERTY(EditAnywhere, Category = "Defences") float TrapSlow = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "s")) float TrapSlowSeconds = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Defences") int32 TrapUses = 12;

	UPROPERTY(EditAnywhere, Category = "Defences") float ExplosiveDamage = 750.0f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "cm")) float ExplosiveRadius = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "s")) float ExplosiveFuse = 0.6f;

	// What it does to people, from its centre and with no wall between: kills
	// this close, and knocks down this far.
	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "cm")) float ExplosiveKillRadius = 200.0f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "cm")) float ExplosiveDownRadius = 500.0f;

	UPROPERTY(EditAnywhere, Category = "Defences", meta = (Units = "s")) float ExplosiveDownSeconds = 3.0f;

	// --- Camera ---

	// Off the aim the lens is the excursion's own.

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "s")) float SwitchBlend = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "deg")) float AimFov = 62.0f;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "cm")) float AimArm = 78.0f;

	// Added to the offset of off the aim. Below zero, because the closer and
	// narrower lens alone already pushes the body to the edge of the screen.
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "cm")) float AimShoulder = -6.0f;

	// At the fixed gun, from the axis it turns on and in the way it looks: behind
	// the sight and over the shield. Aiming only narrows the lens.
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "cm")) FVector TurretLens = FVector(-35.0f, 0.0f, 42.0f);

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "deg")) float TurretFov = 85.0f;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "deg")) float TurretAimFov = 50.0f;

	UPROPERTY(EditAnywhere, Category = "Camera", meta = (Units = "s")) float TurretBlend = 0.3f;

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
