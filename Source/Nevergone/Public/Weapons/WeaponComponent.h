// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapons/WeaponRules.h"
#include "WeaponComponent.generated.h"

class UNightConfig;
class UNightSurvivorAnimInstance;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UWeaponDefinition;

// ---------------------------------------------------------------------------
// IWeaponBearer
//
// What a weapon asks of whoever has it in hand: the night's person and the
// one out in the city answer differently.
// ---------------------------------------------------------------------------
class IWeaponBearer
{
public:

	virtual ~IWeaponBearer() = default;

	// Rounds left for it, out of the weapon. Never asked of one that has no end.
	virtual int32 GetAmmo(const UWeaponDefinition& Weapon) const = 0;

	// Takes up to that many, and says how many came.
	virtual int32 TakeAmmo(const UWeaponDefinition& Weapon, int32 Count) = 0;

	virtual FRandomStream& GetShotRandom() = 0;

	// One pellet on its way. bFirst: of the shot.
	virtual void SendPellet(const UWeaponDefinition& Weapon, const FVector& Origin, const FVector& Direction, const FVector& Muzzle, bool bFirst) = 0;

	// After the pellets. Kick: how far the view climbs, in degrees.
	virtual void OnShot(const UWeaponDefinition& Weapon, float Kick) = 0;

	// Of a weapon fixed at a post, which has its own belt. False: it does not fire.
	virtual bool SpendFixedRound() { return false; }

	virtual FVector ClampFixedAim(const FVector& Direction) const { return Direction; }

	virtual FVector GetShotMuzzle() const = 0;
};

// How good somebody is with what they hold.
struct FWeaponHandling
{
	float ReloadSpeed = 1.0f;

	float RecoilScale = 1.0f;

	// Of a fixed weapon only.
	float FixedSpreadScale = 1.0f;
};

// ---------------------------------------------------------------------------
// UWeaponComponent
//
// The weapons somebody carries and the one in the hand: holding, aiming,
// firing and loading it, with its parts, sound and animation. The same by
// day and by night. It decides nothing, and never ticks by itself: whoever
// has it says when, in the order that suits them.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	void Setup(IWeaponBearer& InBearer, USkeletalMeshComponent& InSkin, const UNightConfig& InConfig);

	// --- What they carry ---

	// Loaded as much as it can be, or empty. The first one is the one in the hand.
	void Give(const UWeaponDefinition& Weapon, bool bLoaded = true);

	void Remove(const UWeaponDefinition& Weapon);

	bool Has(const UWeaponDefinition* Weapon) const { return Find(Weapon) != nullptr; }

	int32 GetLoadedOf(const UWeaponDefinition* Weapon) const;

	// Takes the place of whatever is in the hand. Null: nothing does.
	void SetFixed(const UWeaponDefinition* Weapon) { Fixed = Weapon; }

	// The one that fires. Null with nothing carried.
	const UWeaponDefinition* GetWeapon() const { return Fixed ? Fixed.Get() : GetInHand(); }

	const UWeaponDefinition* GetInHand() const;

	// The next one they carry.
	const UWeaponDefinition* GetNext() const;

	int32 GetLoaded() const { return GetLoadedOf(GetInHand()); }

	// --- Commands ---

	void SetTrigger(bool bHeld);

	void SetAiming(bool bHeld) { bAiming = bHeld; }

	void SetAimRay(const FVector& Origin, const FVector& Direction);

	// False when it was already there, or they have none.
	bool Select(const UWeaponDefinition* Weapon);

	void Reload();

	void CancelReload() { ReloadLeft = 0.0f; }

	// --- Whoever has it calls these every frame ---

	// Time goes by. bParts: a magazine on its way out goes on, or is home.
	void Advance(float DeltaTime, bool bParts);

	void UpdateReload(float DeltaTime);

	// An empty weapon in the hand loads itself. Kept: what is not theirs to take.
	void LoadIfEmpty(int32 Kept);

	// Fires as many times as the trigger asks for.
	void UpdateTrigger();

	void Show(bool bVisible);

	// Holding it, up or down. Nothing while it fires or loads.
	void Pose(UNightSurvivorAnimInstance& Anim, bool bRaised) const;

	// Where the left hand goes, from the right one. Nothing to hold: lets go.
	void HoldWithLeft(UNightSurvivorAnimInstance& Anim) const;

	// --- State ---

	bool IsAiming() const { return bAiming; }

	bool IsTriggerHeld() const { return bTrigger; }

	bool IsReloading() const { return ReloadLeft > 0.0f; }

	bool IsReady() const { return Cadence.IsReady(); }

	float GetSinceShot() const { return SinceShot; }

	const FVector& GetAimOrigin() const { return AimOrigin; }

	const FVector& GetAimDirection() const { return AimDirection; }

	FWeaponHandling Handling;

	// Aim error on top of the weapon's, in degrees. The player has none.
	float ExtraSpread = 0.0f;

private:

	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;

		FTransform Home;
	};

	struct FCarried
	{
		// Kept alive by the config's own list.
		const UWeaponDefinition* Weapon = nullptr;

		TWeakObjectPtr<USceneComponent> Root;

		TWeakObjectPtr<UStaticMeshComponent> Body;

		TArray<FPiece> Parts;

		int32 Loaded = 0;

		// Since the last shot of this one.
		float SinceShot = 1000.0f;

		bool bCaseInside = false;
	};

	const FCarried* Find(const UWeaponDefinition* Weapon) const;
	FCarried* Find(const UWeaponDefinition* Weapon);

	void Build(FCarried& Carried) const;

	void MoveParts(FCarried& Carried, bool bParts) const;

	bool TryFire();

	UNightSurvivorAnimInstance* GetAnim() const;

	IWeaponBearer* Bearer = nullptr;

	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Skin;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	UPROPERTY(Transient) TObjectPtr<const UWeaponDefinition> Fixed;

	TArray<FCarried> Weapons;

	int32 InHand = INDEX_NONE;

	FVector AimOrigin = FVector::ZeroVector;

	FVector AimDirection = FVector::ForwardVector;

	bool bTrigger = false;

	// The trigger was let go since the last shot.
	bool bTriggerFresh = true;

	bool bAiming = false;

	FWeaponCadence Cadence;

	float ReloadLeft = 0.0f;

	// The whole of the reload under way.
	float ReloadTime = 1.0f;

	float SinceShot = 1000.0f;
};
