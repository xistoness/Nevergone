// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WeaponDefinition.generated.h"

class UAnimSequence;
class USoundBase;
class UStaticMesh;

// The numbers of a shot.
USTRUCT(BlueprintType)
struct NEVERGONE_API FWeaponSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) float Damage = 34.0f;

	UPROPERTY(EditAnywhere) int32 Pellets = 1;

	UPROPERTY(EditAnywhere) float HeadMultiplier = 3.0f;

	// How much of the damage a brute takes from this weapon.
	UPROPERTY(EditAnywhere) float BruteMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float HipSpread = 2.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float AimSpread = 0.4f;

	UPROPERTY(EditAnywhere) float ShotsPerSecond = 4.0f;

	UPROPERTY(EditAnywhere) int32 Magazine = 12;

	UPROPERTY(EditAnywhere, meta = (Units = "s")) float ReloadSeconds = 1.6f;

	// Pitch the view climbs per shot.
	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float Recoil = 0.6f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float Range = 6000.0f;

	// Past this distance the damage falls, down to a quarter at Range.
	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float FalloffStart = 3000.0f;

	// How far a hit pushes a common zombie back.
	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float Push = 0.0f;

	// How many bodies one pellet goes through.
	UPROPERTY(EditAnywhere) int32 MaxTargets = 1;

	// The trigger can be held.
	UPROPERTY(EditAnywhere) bool bAutomatic = false;

	// Never runs dry. False: rounds come from a depot.
	UPROPERTY(EditAnywhere) bool bInfiniteAmmo = true;
};

// What moves a part of a weapon.
UENUM(BlueprintType)
enum class EWeaponMotion : uint8
{
	Still,

	// Back at once with the shot, and home.
	Slide,

	// Back after the recoil, and home before the next shot.
	Pump,

	// As the pump, but it turns before it goes back and after it is home.
	Bolt,

	// Out and in during a reload, and unseen while it is out.
	Magazine,
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FWeaponPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) TObjectPtr<UStaticMesh> Mesh;

	// Of the body, where the part goes. None: the same origin.
	UPROPERTY(EditAnywhere) FName Socket;

	UPROPERTY(EditAnywhere) EWeaponMotion Motion = EWeaponMotion::Still;

	// Where it is at the end of the way.
	UPROPERTY(EditAnywhere) FVector Way = FVector::ZeroVector;

	// Of a bolt, before it goes back.
	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float Roll = 0.0f;
};

// What somebody the player does not drive changes to this weapon for. Nothing
// here and nobody does.
USTRUCT(BlueprintType)
struct NEVERGONE_API FWeaponTactics
{
	GENERATED_BODY()

	// A Brute between these two distances. Zero: never.
	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float BruteFrom = 0.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float BruteTo = 0.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float LeaperFrom = 0.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float LeaperTo = 0.0f;

	// This many zombies within that distance, the target among them. Zero: never.
	UPROPERTY(EditAnywhere) int32 Crowd = 0;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float CrowdRange = 0.0f;
};

// ---------------------------------------------------------------------------
// UWeaponDefinition
//
// Everything a weapon is: a new one that works like those there are is a new
// asset, on the list of UNightConfig, and no code. Made by
// Scripts/night/build_assets.py, out of Scripts/night/weapons.py.
// ---------------------------------------------------------------------------
UCLASS(BlueprintType)
class NEVERGONE_API UWeaponDefinition : public UDataAsset
{
	GENERATED_BODY()

public:

	// What a saved campaign knows it by. Never changed.
	UPROPERTY(EditAnywhere, Category = "Weapon") FName Id;

	UPROPERTY(EditAnywhere, Category = "Weapon") FText Name;

	UPROPERTY(EditAnywhere, Category = "Weapon") FWeaponSpec Spec;

	// --- Where it is used ---

	UPROPERTY(EditAnywhere, Category = "Use") bool bByDay = false;

	UPROPERTY(EditAnywhere, Category = "Use") bool bByNight = true;

	// Fixed at a post, and never carried.
	UPROPERTY(EditAnywhere, Category = "Use") bool bAtPost = false;

	// --- Ammunition ---

	// The thing of the depot it is loaded from. None for one that never runs dry.
	UPROPERTY(EditAnywhere, Category = "Ammunition") FName Ammo;

	UPROPERTY(EditAnywhere, Category = "Ammunition") FText AmmoName;

	// Of a night opened by itself, when somebody has the weapon.
	UPROPERTY(EditAnywhere, Category = "Ammunition") int32 StartAmmo = 0;

	// The others leave this much for the player.
	UPROPERTY(EditAnywhere, Category = "Ammunition") int32 AllyReserve = 0;

	// What one box on the depot's bench stands for.
	UPROPERTY(EditAnywhere, Category = "Ammunition") int32 AmmoPerBox = 5;

	// --- Body ---

	// Barrel along +X, up is +Z, the origin in the palm. Sockets Muzzle and Eject.
	UPROPERTY(EditAnywhere, Category = "Body") TObjectPtr<UStaticMesh> Body;

	UPROPERTY(EditAnywhere, Category = "Body") TArray<FWeaponPart> Parts;

	// From the bone of the right hand.
	UPROPERTY(EditAnywhere, Category = "Body") FTransform Grip;

	// Thrown out to the right at Eject.
	UPROPERTY(EditAnywhere, Category = "Body") TObjectPtr<UStaticMesh> Case;

	// Which way of a part throws it out.
	UPROPERTY(EditAnywhere, Category = "Body") EWeaponMotion EjectWith = EWeaponMotion::Slide;

	// A long flash, as of a weapon that fires a lot at once.
	UPROPERTY(EditAnywhere, Category = "Body") bool bBigFlash = false;

	// The left hand goes to where the weapon is held.
	UPROPERTY(EditAnywhere, Category = "Body") bool bLeftHandHeld = false;

	// Where its wrist is and how the hand is turned, from the weapon's origin.
	UPROPERTY(EditAnywhere, Category = "Body", meta = (EditCondition = "bLeftHandHeld")) FTransform LeftHandHold;

	// The part it moves with. INDEX_NONE: the body.
	UPROPERTY(EditAnywhere, Category = "Body", meta = (EditCondition = "bLeftHandHeld")) int32 LeftHandPart = INDEX_NONE;

	// --- Animation, over whatever the legs do ---

	UPROPERTY(EditAnywhere, Category = "Animation") TObjectPtr<UAnimSequence> Hold;

	// Zero holds its first pose.
	UPROPERTY(EditAnywhere, Category = "Animation") float HoldRate = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Animation") TObjectPtr<UAnimSequence> Aim;

	UPROPERTY(EditAnywhere, Category = "Animation") TObjectPtr<UAnimSequence> Fire;

	UPROPERTY(EditAnywhere, Category = "Animation") float FireRate = 1.3f;

	// Stretched to the time the reload takes.
	UPROPERTY(EditAnywhere, Category = "Animation") TObjectPtr<UAnimSequence> Reload;

	// --- Sound ---

	UPROPERTY(EditAnywhere, Category = "Sound") TObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditAnywhere, Category = "Sound") TObjectPtr<USoundBase> ReloadSound;

	// --- In the hands of others, at night ---

	UPROPERTY(EditAnywhere, Category = "Others") FWeaponTactics Ally;

	// Of the robot that plays instead of a person.
	UPROPERTY(EditAnywhere, Category = "Others") FWeaponTactics Robot;

	// Share of the weapon's rate an ally keeps up.
	UPROPERTY(EditAnywhere, Category = "Others") float AllyPace = 0.8f;
};
