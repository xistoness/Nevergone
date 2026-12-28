// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightSky.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;

// ---------------------------------------------------------------------------
// ANightSky
//
// The only counter the night has: the sky brightens as the horde dies, and
// nothing else in the level lights it. SetDawn(0) is the dead of night,
// SetDawn(1) the sun just out.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ANightSky : public AActor
{
	GENERATED_BODY()

public:

	ANightSky();

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	// The sky eases towards it, so one kill is never a jump.
	void SetDawn(float InTarget, bool bAtOnce = false);

	float GetDawn() const { return Dawn; }

	// Past any night, for the shelter by day: the sun this high over the
	// horizon, in degrees, and coming from this side. It stays.
	void SetDay(float Height, float Yaw);

private:

	void Apply();

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<USkyLightComponent> Ambient;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UPostProcessComponent> Lens;

	float Dawn = 0.0f;

	float Target = 0.0f;

	// 0 while it is a night's sky.
	float DayHeight = 0.0f;

	float DayYaw = 0.0f;
};
