// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Night/NightRules.h"
#include "Night/NightTypes.h"
#include "NightSurvivorComponent.generated.h"

class ACharacterBase;
class ANightBarrier;
class ANightGameMode;
class ANightPost;
class ANightTurret;
class ANightZombie;
class UExplorationModeComponent;
class UNightConfig;
class UNightSurvivorAnimInstance;
class USpotLightComponent;
class UStaticMeshComponent;

// ---------------------------------------------------------------------------
// UNightSurvivorComponent
//
// What one person can do during the night, added at runtime to the same body
// the excursion uses. It never decides anything: the player's controller, the
// bot and the ally brain all drive it through the same few commands.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UNightSurvivorComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNightSurvivorComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void Setup(ANightGameMode* InMode, const FNightPerson& InWho);

	// --- Commands ---

	void SetTrigger(bool bHeld);

	void SetAiming(bool bHeld) { bAiming = bHeld; }

	// Where a shot fired now would go.
	void SetAimRay(const FVector& Origin, const FVector& Direction);

	void Reload();

	void SelectWeapon(ENightWeapon Weapon);

	void SwapWeapon();

	void SetRepairing(bool bHeld) { bWantsRepair = bHeld; }

	// Takes or leaves the fixed gun, fires a detonator or puts on a safeguard
	// from the depot. False when there is nothing here to use.
	bool Interact();

	void Dismount();

	// Out of the way of a lens that looks from the fixed gun; the shadow stays.
	// Leaving the gun, for whatever reason, undoes it.
	void SetUnseen(bool bUnseen);

	// Lets go of every held command, as when the control passes on.
	void ReleaseCommands();

	// --- Grab ---

	// False when this person cannot be grabbed now.
	bool TryBeginGrab(ANightZombie* Zombie);

	void EndGrab(ENightGrabEnd End);

	bool IsGrabbed() const { return Grabber != nullptr; }

	// A Brute's blow: down with it, or dead when already there. No safeguard
	// helps against one.
	void TakeBlow(const ANightZombie& From);

	// A charge went off this near.
	void TakeBlast(ENightBlast Blast);

	bool IsDown() const { return DownLeft > 0.0f && !bDead; }

	ANightZombie* GetGrabber() const { return Grabber; }

	float GetGrabLeft() const { return GrabLeft; }

	// --- State ---

	bool IsAlive() const { return !bDead; }

	bool IsBitten() const { return bBitten; }

	// Up, free and still a person: only then can anybody drive this body.
	bool CanAct() const { return !bDead && !IsGrabbed() && !IsDown() && !IsTurning(); }

	int32 GetId() const { return Who.Id; }

	// Died of the infection, and rose.
	bool HasTurned() const { return bTurned; }

	int32 GetLoadedOf(ENightWeapon Weapon) const { return Loaded[static_cast<int32>(Weapon)]; }

	bool HasShotgun() const { return Who.bShotgun; }
	void SetShotgun(bool bHas);

	bool HasSafeguard() const { return Who.bSafeguard; }
	void SetSafeguard(bool bHas) { Who.bSafeguard = bHas; }
	// The last one put on came out of the depot during the night.
	bool TookSafeguard() const { return bTookSafeguard; }

	// Holds no post of their own.
	bool IsOnPatrol() const { return Who.bPatrol; }
	void SetPatrol(bool bOn) { Who.bPatrol = bOn; }

	// By day: nothing in the hands and nothing to shoot with.
	void SetHandsEmpty(bool bEmpty) { bHandsEmpty = bEmpty; }

	bool IsDueToTurn() const { return Who.bTurns; }
	void SetDueToTurn(bool bDue) { Who.bTurns = bDue; }

	// Showing it already: no longer in control of themself.
	bool IsTurning() const { return TurnTime > 0.0f && !bDead; }

	// True when it is over and the one on the ground is no longer a person.
	bool UpdateTurning(float DeltaTime);

	bool IsAiming() const { return bAiming; }

	bool IsReloading() const { return ReloadLeft > 0.0f; }

	bool IsRepairing() const { return RepairTarget != nullptr; }

	ANightBarrier* GetRepairTarget() const { return RepairTarget; }

	float GetRepairShare() const;

	ENightWeapon GetWeapon() const;

	int32 GetLoaded() const { return Loaded[static_cast<int32>(GetWeapon())]; }

	ANightTurret* GetMounted() const { return Mounted; }

	ENightProfile GetProfile() const { return Who.Profile; }

	const FNightProfileSpec& GetProfileSpec() const { return Who.Spec; }

	const UNightConfig* GetConfig() const { return Config; }

	ANightGameMode* GetMode() const { return Mode; }

	ACharacterBase* GetBody() const;

	FVector GetFeet() const;

	FVector GetEye() const;

	FVector GetMuzzle() const;

	const FVector& GetAimDirection() const { return AimDirection; }

	// The barrier in reach that repairing would work on, or null.
	ANightBarrier* FindRepairable() const;

	bool WasJustFired(float Within) const;

	// Aim error on top of the weapon's, in degrees. The player has none.
	float ExtraSpread = 0.0f;

	// The post this person defends when nobody controls them.
	UPROPERTY(Transient) TObjectPtr<ANightPost> Post;

private:

	bool TryFire();

	void UpdateReload(float DeltaTime);

	// An empty weapon in the hand loads itself.
	void LoadIfEmpty();

	void UpdateRepair(float DeltaTime);

	void UpdateGrab(float DeltaTime);

	void UpdateDown(float DeltaTime);

	void UpdateBody(float DeltaTime);

	void CancelReload();

	void Die();

	void GoDown(float Seconds);

	void BuildWeapons();

	// The pump goes back and home between shots, and the shell jumps out.
	void UpdatePump(float DeltaTime);

	// The same for the pistol's slide and its case, and the magazine out and
	// in during a reload.
	void UpdatePistol(float DeltaTime);

	UNightSurvivorAnimInstance* GetAnim() const;

	UPROPERTY(Transient) TObjectPtr<ANightGameMode> Mode;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	UPROPERTY(Transient) TObjectPtr<ANightZombie> Grabber;

	UPROPERTY(Transient) TObjectPtr<ANightBarrier> RepairTarget;

	UPROPERTY(Transient) TObjectPtr<ANightTurret> Mounted;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> PistolRoot;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> ShotgunRoot;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PistolBody;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PistolSlide;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PistolMagazine;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShotgunBody;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShotgunPump;

	UPROPERTY(Transient) TObjectPtr<USpotLightComponent> Torch;

	UPROPERTY(Transient) TObjectPtr<UExplorationModeComponent> Exploration;

	UPROPERTY(Transient) FNightPerson Who;

	bool bHandsEmpty = false;

	bool bTurned = false;

	float TurnTime = 0.0f;
	float NextGroan = 0.0f;

	ENightWeapon Carried = ENightWeapon::Pistol;

	int32 Loaded[3] = { 0, 0, 0 };

	FVector AimOrigin = FVector::ZeroVector;

	FVector AimDirection = FVector::ForwardVector;

	bool bTrigger = false;

	// The trigger was let go since the last shot.
	bool bTriggerFresh = true;

	bool bAiming = false;

	bool bWantsRepair = false;

	bool bDead = false;

	bool bBitten = false;

	FNightCadence Cadence;

	float ReloadLeft = 0.0f;

	// The whole of the reload under way.
	float ReloadTime = 1.0f;

	float RepairTime = 0.0f;

	float NextHammer = 0.0f;

	float GrabLeft = 0.0f;

	bool bTookSafeguard = false;

	// Until they get up.
	float DownLeft = 0.0f;

	float ImmuneLeft = 0.0f;

	float SinceShot = 1000.0f;

	// Since the last shot of the shotgun alone.
	float SincePump = 1000.0f;

	bool bShellInside = false;

	// And of the pistol alone.
	float SinceSlide = 1000.0f;

	bool bCaseInside = false;

	// The speed the exploration asked for, before this person's own pace.
	float BaseSpeed = 0.0f;

	float AppliedSpeed = -1.0f;
};
