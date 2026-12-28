// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Night/NightTypes.h"
#include "NightEffects.generated.h"

class UNightConfig;
class UPointLightComponent;
class UStaticMeshComponent;

// ---------------------------------------------------------------------------
// ANightBurst
//
// A handful of small meshes thrown from a point, with an optional flash of
// light. The project has no particle systems for any of this.
// ---------------------------------------------------------------------------
UCLASS(NotPlaceable, Transient)
class NEVERGONE_API ANightBurst : public AActor
{
	GENERATED_BODY()

public:

	ANightBurst();

	virtual void Tick(float DeltaSeconds) override;

	struct FBit
	{
		TWeakObjectPtr<UStaticMeshComponent> Part;

		FVector Velocity = FVector::ZeroVector;

		// Scale at birth and at death.
		FVector From = FVector::OneVector;

		FVector To = FVector::ZeroVector;

		// Degrees per second, on itself.
		FRotator Spin = FRotator::ZeroRotator;
	};

	void Begin(float InLife, float InGravity);

	// Bits that get there stay there.
	void SetFloor(float InFloor) { Floor = InFloor; }

	void AddBit(UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Where, const FVector& Velocity, const FVector& EndScale,
		const FRotator& Spin = FRotator::ZeroRotator);

	void AddFlash(const FLinearColor& Colour, float Candelas, float Radius);

private:

	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Flash;

	TArray<FBit> Bits;

	float FlashPeak = 0.0f;

	float Life = 1.0f;

	float Age = 0.0f;

	float Gravity = 0.0f;

	float Floor = -UE_BIG_NUMBER;
};

// What the night shows for an instant. Nothing here decides anything, and
// nothing is spawned in a run without rendering.
namespace NightEffects
{
	void Muzzle(const AActor& Context, const UNightConfig& Config, const FVector& Where, const FVector& Direction, ENightWeapon Weapon);

	// An empty case thrown along the +X of where it comes out.
	void Eject(const AActor& Context, const UNightConfig& Config, FName Mesh, const FTransform& Port);

	void Tracer(const AActor& Context, const UNightConfig& Config, const FVector& From, const FVector& To);

	void Blood(const AActor& Context, const UNightConfig& Config, const FVector& Where, const FVector& Direction, bool bHead);

	void Impact(const AActor& Context, const UNightConfig& Config, const FVector& Where, const FVector& Normal);

	void Explosion(const AActor& Context, const UNightConfig& Config, const FVector& Where, float Radius);

	// Scrap plates over a brute, so that its outline is not a common's.
	void DressBrute(ACharacter& Body, const UNightConfig& Config);

	// A red light at the head of a Leaper about to jump. 0 puts it out.
	void Glare(ACharacter& Body, float Share);
}
