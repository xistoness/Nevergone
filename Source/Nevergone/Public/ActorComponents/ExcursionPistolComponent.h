// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Characters/PlayerControllers/LookInput.h"
#include "Components/ActorComponent.h"
#include "Weapons/WeaponComponent.h"
#include "ExcursionPistolComponent.generated.h"

class ACharacterBase;
class AExplorationEnemyCharacter;
class FInterfacePen;
class UExcursionCoverComponent;
class UNightConfig;
class UNightSurvivorAnimInstance;

// ---------------------------------------------------------------------------
// UExcursionPistolComponent
//
// The pistol by day. Everybody who goes out has it, and nothing of it is in the
// backpack. It is the night's own weapon (UNightConfig::Sidearm in a
// UWeaponComponent), with the same numbers; what is only of the day is here:
// drawing and putting it away, aiming out of cover, what a shot does to the
// enemies of the excursion, and its price (UBuildingHordeSubsystem).
//
// On the player's body alone, put there by AExplorationPlayerController. Input
// comes through UExplorationModeComponent, which decides what goes along with
// what; put away, it changes nothing.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UExcursionPistolComponent : public UActorComponent, public IWeaponBearer
{
	GENERATED_BODY()

public:

	UExcursionPistolComponent();

	// Without the night's config there is no pistol, and false.
	bool Setup(const FWeaponHandling& Handling);

	// --- Input ---

	void SetDrawn(bool bInDrawn);
	void SetTrigger(bool bHeld);

	// In cover it peeks, where there is something to peek from.
	void SetAiming(bool bHeld);

	void Reload();

	// Nothing is held any more. The pistol stays where it is.
	void LetGo();

	// --- State ---

	bool IsDrawn() const { return bDrawn; }

	// The button is held, and nothing keeps the pistol down.
	bool IsAiming() const;

	// The button alone: no other aim begins meanwhile.
	bool IsAimHeld() const { return bAimHeld; }

	bool IsReloading() const { return Weapon && Weapon->IsReloading(); }
	int32 GetLoaded() const { return Weapon ? Weapon->GetLoaded() : 0; }
	const UWeaponComponent* GetWeapon() const { return Weapon; }

	// It can go off: not hidden behind a cover, nor with both hands busy.
	bool CanFire() const;

	// --- Of the controller ---

	// What the player turned the view by, and how much it kicks this frame.
	void CorrectRecoil(const FVector2D& Turn) { Recoil.Correct(Turn); }
	FVector2D TakeRecoil(float DeltaTime, double Pitch);

	// The cross and what is in the magazine.
	void Draw(FInterfacePen& Pen) const;

	// For who has no camera: fires once along that ray, when it can.
	bool FireAt(const FVector& Point);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- IWeaponBearer ---

	virtual int32 GetAmmo(const UWeaponDefinition&) const override { return 0; }
	virtual int32 TakeAmmo(const UWeaponDefinition&, int32) override { return 0; }
	virtual FRandomStream& GetShotRandom() override { return Random; }
	virtual void SendPellet(const UWeaponDefinition& Kind, const FVector& Origin, const FVector& Direction, const FVector& Muzzle, bool bFirst) override;
	virtual void OnShot(const UWeaponDefinition& Kind, float Kick) override;
	virtual FVector GetShotMuzzle() const override;

private:

	ACharacterBase* GetBody() const;
	UExcursionCoverComponent* GetCover() const;
	UNightSurvivorAnimInstance* GetAnim() const;

	// Something else plays on the body: a throw, a strike, being caught.
	bool IsBodyBusy() const;

	FVector GetEye() const;

	// From the camera to what it looks at, and from the hand to there.
	void UpdateAimRay();

	void UpdateBody(float DeltaTime);

	void UpdateCamera(float DeltaTime);

	UPROPERTY(Transient) TObjectPtr<UWeaponComponent> Weapon;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	FRandomStream Random;

	FLookRecoil Recoil;

	bool bDrawn = false;

	bool bAimHeld = false;

	// The aim button began the peek there is.
	bool bPeeking = false;

	// The camera is still on its way from the pistol's place or to it.
	bool bCameraMoved = false;

	float OwnArm = 0.0f;
	float OwnFov = 0.0f;
	float Shoulder = 0.0f;

	// What the movement had before the aim slowed it.
	float BaseSpeed = 0.0f;
	float AppliedSpeed = 0.0f;
};
