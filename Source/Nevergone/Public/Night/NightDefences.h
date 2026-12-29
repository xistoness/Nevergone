// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Night/NightTypes.h"
#include "NightDefences.generated.h"

class ANightZombie;
class UCameraComponent;
class UNightConfig;
class UNightSurvivorComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

// Stakes on the ground, their points towards +X. Cut and slow whatever crosses
// them, by themselves, until every one of them is broken.
UCLASS()
class NEVERGONE_API ANightTrap : public AActor
{
	GENERATED_BODY()

public:

	ANightTrap();

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;

	void Setup(const UNightConfig* InConfig);

	int32 GetUsesLeft() const { return UsesLeft; }

	// With no uses it is not there at all.
	void SetMounted(int32 Uses);

	bool IsMounted() const { return !IsHidden(); }

	// Takes uses off it, as crossings do.
	void Wear(int32 Uses);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") FVector2D HalfSize = FVector2D(70.0f, 200.0f);

private:

	void Refresh();

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Frames;

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Spikes;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	// Who already paid for this crossing.
	TSet<TWeakObjectPtr<ANightZombie>> Inside;

	int32 UsesLeft = 0;
};

// Drums outside the wall and a detonator inside it. Goes off once, and leaves
// what is left of them.
UCLASS()
class NEVERGONE_API ANightExplosive : public AActor
{
	GENERATED_BODY()

public:

	ANightExplosive();

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;

	void Setup(const UNightConfig* InConfig);

	// Without it there are no drums outside and nothing to set off inside.
	void SetMounted(bool bMounted);

	bool IsMounted() const { return !IsHidden(); }

	// False when it has gone off or is about to.
	bool Trigger();

	bool IsReady() const { return !bSpent && FuseLeft < 0.0f && IsMounted(); }

	bool IsSpent() const { return bSpent; }

	// What going off now would do to them.
	ENightBlast WouldDo(const UNightSurvivorComponent& Person) const;

	// Whether it would hurt any of the group. Nobody sets it off on their own
	// then: only by the player's order, or hand.
	bool IsAnybodyNear() const;

	FVector GetDetonatorPoint() const { return DetonatorPoint; }

	// Where somebody stands to use the detonator, in the world.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") FVector DetonatorPoint = FVector::ZeroVector;

	// Where the detonator's front looks: into the shelter.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") float DetonatorYaw = 0.0f;

private:

	void Dress(const UNightConfig& From);

	// Both lenses and their lights.
	void SetLit(bool bLit);

	void Explode();

	FVector GetCentre() const { return GetActorLocation() + FVector(0.0f, 0.0f, 60.0f); }

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Barrels;

	// Box, battery and straps around the drum nearest the shelter.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Pack;

	// What is left of each drum, and the lid one of them threw.
	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Husks;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Lid;

	// The detonator, at its point.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Lever;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> PanelLamp;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> PackLamp;

	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> LampMaterials;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UPointLightComponent> PanelLight;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UPointLightComponent> BarrelLight;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	float FuseLeft = -1.0f;

	// Left of the lever's swing, 0 at rest to 1 thrown.
	float Thrown = 0.0f;

	bool bSpent = false;
};

// The fixed gun of a post: a narrow arc, a finite belt, and it overheats.
UCLASS()
class NEVERGONE_API ANightTurret : public AActor
{
	GENERATED_BODY()

public:

	ANightTurret();

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;

	void Setup(const UNightConfig* InConfig);

	bool Mount(UNightSurvivorComponent* Who);

	void Dismount();

	UNightSurvivorComponent* GetGunner() const { return Gunner; }

	// Takes a round off the belt and heats the gun. False when it cannot fire.
	bool SpendRound(float HeatClimb);

	int32 GetBelt() const { return Belt; }

	float GetHeat() const { return Heat; }

	bool IsOverheated() const { return bOverheated; }

	// The nearest direction the gun can point to.
	FVector ClampAim(const FVector& Direction) const;

	// Whether a direction is inside its arc.
	bool Covers(const FVector& Point) const;

	void PointAt(const FVector& Direction);

	// The barrel at a point, from the axis it turns on.
	void PointAtSpot(const FVector& Point);

	// The nearest view to this one the gun can follow.
	FRotator ClampView(const FRotator& View) const;

	// Puts the lens of whoever is at it over the gun, looking that way.
	void SetLens(const FRotator& View, bool bAiming, float DeltaTime);

	const UCameraComponent* GetLens() const { return Lens; }

	FVector GetMuzzle() const;

	// Where the gunner stands.
	FVector GetGunnerPoint() const;

private:

	void Dress(const UNightConfig& From);

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Tripod;

	// Turns to the sides only.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Yoke;

	// On the yoke, up and down only.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Gun;

	// On the gun: slides back with each shot and glows with the heat.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Barrel;

	// The player's eyes while they are at it: this actor is the view target then.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UCameraComponent> Lens;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BarrelMaterial;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	UPROPERTY(Transient) TObjectPtr<UNightSurvivorComponent> Gunner;

	int32 Belt = 0;

	float Heat = 0.0f;

	// Left of the last shot's recoil, 1 to 0.
	float Kick = 0.0f;

	bool bOverheated = false;

	// When the last round left, in the world's time.
	double LastShot = -1.0;
};
