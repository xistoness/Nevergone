// Copyright Xyzto Works

#include "Night/NightSky.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"

ANightSky::ANightSky()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(GetRootComponent());
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetRelativeRotation(FRotator(-48.0f, 35.0f, 0.0f));
	Moon->SetLightColor(FLinearColor(0.55f, 0.7f, 1.0f));
	Moon->SetAtmosphereSunLight(false);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(GetRootComponent());
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetLightColor(FLinearColor(1.0f, 0.82f, 0.62f));

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(GetRootComponent());

	Ambient = CreateDefaultSubobject<USkyLightComponent>(TEXT("Ambient"));
	Ambient->SetupAttachment(GetRootComponent());
	Ambient->SetMobility(EComponentMobility::Movable);
	Ambient->bRealTimeCapture = true;
	Ambient->bLowerHemisphereIsBlack = false;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(GetRootComponent());

	Lens = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Lens"));
	Lens->SetupAttachment(GetRootComponent());
	Lens->bUnbound = true;
}

void ANightSky::BeginPlay()
{
	Super::BeginPlay();

	Apply();
}

void ANightSky::SetDawn(float InTarget, bool bAtOnce)
{
	Target = FMath::Clamp(InTarget, 0.0f, 1.0f);

	if (bAtOnce)
	{
		Dawn = Target;

		Apply();
	}
}

void ANightSky::SetDay(float Height, float Yaw)
{
	DayHeight = Height;
	DayYaw = Yaw;

	SetDawn(1.0f, true);
}

void ANightSky::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!FMath::IsNearlyEqual(Dawn, Target, 0.0005f))
	{
		Dawn = FMath::FInterpConstantTo(Dawn, Target, DeltaSeconds, 0.05f);

		Apply();
	}
}

void ANightSky::Apply()
{
	// The sun comes up from well below the horizon, over the east.
	Sun->SetRelativeRotation(FRotator(FMath::Lerp(9.0f, -13.0f, Dawn), -78.0f, 0.0f));
	Sun->SetIntensity(FMath::Lerp(0.0f, 7.0f, FMath::Square(Dawn)));

	Moon->SetIntensity(FMath::Lerp(0.32f, 0.0f, FMath::Min(1.0f, Dawn * 1.3f)));

	Ambient->SetIntensity(FMath::Lerp(1.0f, 1.2f, Dawn));

	// A dark night still needs a floor of light to be played in.
	const FLinearColor Dark(0.010f, 0.016f, 0.030f);
	const FLinearColor Light(0.30f, 0.26f, 0.24f);

	Fog->SetFogDensity(FMath::Lerp(0.045f, 0.02f, Dawn));
	Fog->SetFogHeightFalloff(0.12f);
	Fog->SetFogInscatteringColor(FMath::Lerp(Dark, Light, FMath::Square(Dawn)));

	FPostProcessSettings& Look = Lens->Settings;

	// Turning fast between posts has to stay readable.
	Look.bOverride_MotionBlurAmount = true;
	Look.MotionBlurAmount = 0.0f;

	// One fixed exposure through the night: what changes is the light itself.
	Look.bOverride_AutoExposureMethod = true;
	Look.AutoExposureMethod = AEM_Manual;
	Look.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Look.AutoExposureApplyPhysicalCameraExposure = false;
	Look.bOverride_AutoExposureBias = true;
	Look.AutoExposureBias = FMath::Lerp(2.6f, 0.0f, FMath::Square(Dawn));

	Look.bOverride_AmbientCubemapIntensity = false;

	Look.bOverride_VignetteIntensity = true;
	Look.VignetteIntensity = FMath::Lerp(0.65f, 0.3f, Dawn);

	Look.bOverride_ColorSaturation = true;
	Look.ColorSaturation = FVector4(1.0f, 1.0f, 1.0f, FMath::Lerp(0.8f, 1.0f, Dawn));

	Look.bOverride_FilmGrainIntensity = true;
	Look.FilmGrainIntensity = FMath::Lerp(0.25f, 0.05f, Dawn);

	Look.bOverride_BloomIntensity = true;
	Look.BloomIntensity = 0.5f;

	if (DayHeight > 0.0f)
	{
		Sun->SetRelativeRotation(FRotator(-DayHeight, DayYaw, 0.0f));
		Sun->SetIntensity(9.0f);

		Ambient->SetIntensity(2.4f);

		// Eyes used to the indoors.
		Look.AutoExposureBias = 0.9f;
	}
}
