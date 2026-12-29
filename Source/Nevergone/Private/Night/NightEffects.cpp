// Copyright Xyzto Works

#include "Night/NightEffects.h"

#include "Night/NightConfig.h"

#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

ANightBurst::ANightBurst()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ANightBurst::Begin(float InLife, float InGravity)
{
	Life = InLife;
	Gravity = InGravity;
}

void ANightBurst::AddBit(UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Where, const FVector& Velocity, const FVector& EndScale,
	const FRotator& Spin)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);

	// Before the mesh: giving a component one enters it in the navmesh there and
	// then, and what is not registered yet is never taken out. Every tracer of
	// the night stayed there as a wall nobody saw.
	Part->SetCanEverAffectNavigation(false);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetStaticMesh(Mesh);
	Part->SetCastShadow(false);

	// Without one the mesh wears its own.
	if (Material)
	{
		Part->SetMaterial(0, Material);
	}

	Part->SetWorldTransform(Where);
	Part->RegisterComponent();

	Bits.Add({ Part, Velocity, Where.GetScale3D(), EndScale, Spin });
}

void ANightBurst::AddFlash(const FLinearColor& Colour, float Candelas, float Radius)
{
	Flash = NewObject<UPointLightComponent>(this);
	Flash->SetupAttachment(GetRootComponent());
	Flash->SetIntensityUnits(ELightUnits::Candelas);
	Flash->SetIntensity(Candelas);
	Flash->SetAttenuationRadius(Radius);
	Flash->SetLightColor(Colour);
	Flash->SetCastShadows(false);
	Flash->RegisterComponent();

	FlashPeak = Candelas;
}

void ANightBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;

	if (Age >= Life)
	{
		Destroy();

		return;
	}

	const float Alpha = Age / Life;

	for (FBit& Bit : Bits)
	{
		if (UStaticMeshComponent* Part = Bit.Part.Get())
		{
			Bit.Velocity.Z -= Gravity * DeltaSeconds;

			Part->AddWorldOffset(Bit.Velocity * DeltaSeconds);
			Part->SetWorldScale3D(FMath::Lerp(Bit.From, Bit.To, Alpha));

			if (!Bit.Spin.IsZero())
			{
				Part->AddLocalRotation(Bit.Spin * DeltaSeconds);
			}

			if (FVector At = Part->GetComponentLocation(); At.Z < Floor)
			{
				At.Z = Floor;

				Part->SetWorldLocationAndRotation(At, FRotator(0.0f, Part->GetComponentRotation().Yaw, 0.0f));

				Bit.Velocity = FVector::ZeroVector;
				Bit.Spin = FRotator::ZeroRotator;
			}
		}
	}

	if (Flash)
	{
		// The light is gone well before the bits are.
		Flash->SetIntensity(FlashPeak * FMath::Square(FMath::Max(0.0f, 1.0f - Alpha * 2.5f)));
	}
}

namespace
{
	ANightBurst* SpawnBurst(const AActor& Context, const FVector& Where, float Life, float Gravity)
	{
		if (!FApp::CanEverRender())
		{
			return nullptr;
		}

		ANightBurst* Burst = Context.GetWorld()->SpawnActor<ANightBurst>(Where, FRotator::ZeroRotator);

		if (Burst)
		{
			Burst->Begin(Life, Gravity);
		}

		return Burst;
	}
}

void NightEffects::Muzzle(const AActor& Context, const UNightConfig& Config, const FVector& Where, const FVector& Direction, ENightWeapon Weapon)
{
	const bool bBig = Weapon == ENightWeapon::Shotgun;

	ANightBurst* Burst = SpawnBurst(Context, Where, bBig ? 0.1f : 0.07f, 0.0f);

	if (!Burst)
	{
		return;
	}

	const float Size = bBig ? 0.2f : 0.11f;

	Burst->AddFlash(FLinearColor(1.0f, 0.65f, 0.25f), bBig ? 260.0f : 110.0f, bBig ? 1100.0f : 800.0f);

	Burst->AddBit(Config.Mesh(TEXT("Sphere")), Config.Material(TEXT("Fire")), FTransform(Direction.Rotation(), Where + Direction * 12.0f,
		FVector(Size * 2.2f, Size * 0.6f, Size * 0.6f)), Direction * 200.0f, FVector(Size * 0.4f, 0.01f, 0.01f));
}

void NightEffects::Eject(const AActor& Context, const UNightConfig& Config, FName Mesh, const FTransform& Port)
{
	const FVector Where = Port.GetLocation();

	ANightBurst* Burst = SpawnBurst(Context, Where, 2.5f, 980.0f);

	if (!Burst)
	{
		return;
	}

	FHitResult Ground;

	if (Context.GetWorld()->LineTraceSingleByObjectType(Ground, Where, Where - FVector(0.0f, 0.0f, 400.0f), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		Burst->SetFloor(Ground.ImpactPoint.Z + 1.0f);
	}

	const FVector Out = Port.GetUnitAxis(EAxis::X) * FMath::FRandRange(120.0f, 190.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(90.0f, 150.0f));

	// It lies along the barrel, a quarter turn from the way out.
	const FRotator Along = (Port.GetRotation() * FRotator(0.0f, -90.0f, 0.0f).Quaternion()).Rotator();

	Burst->AddBit(Config.Mesh(Mesh), nullptr, FTransform(Along, Where), Out, FVector::OneVector,
		FRotator(FMath::FRandRange(400.0f, 900.0f), FMath::FRandRange(-300.0f, 300.0f), 0.0f));
}

void NightEffects::Tracer(const AActor& Context, const UNightConfig& Config, const FVector& From, const FVector& To)
{
	ANightBurst* Burst = SpawnBurst(Context, From, 0.06f, 0.0f);

	if (!Burst)
	{
		return;
	}

	const FVector Along = To - From;

	const float Length = float(Along.Size());

	Burst->AddBit(Config.Mesh(TEXT("Cube")), Config.Material(TEXT("Fire")), FTransform(Along.Rotation(), From + Along * 0.5f,
		FVector(Length / 100.0f, 0.012f, 0.012f)), FVector::ZeroVector, FVector(Length / 100.0f, 0.002f, 0.002f));
}

void NightEffects::Blood(const AActor& Context, const UNightConfig& Config, const FVector& Where, const FVector& Direction, bool bHead)
{
	ANightBurst* Burst = SpawnBurst(Context, Where, 0.55f, 900.0f);

	if (!Burst)
	{
		return;
	}

	const int32 Count = bHead ? 11 : 6;

	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Way = FMath::VRandCone(Direction, 0.7f) * FMath::FRandRange(120.0f, bHead ? 420.0f : 300.0f) + FVector(0.0f, 0.0f, 130.0f);

		Burst->AddBit(Config.Mesh(TEXT("Sphere")), Config.Material(TEXT("Blood")), FTransform(FRotator::ZeroRotator, Where,
			FVector(FMath::FRandRange(0.03f, bHead ? 0.1f : 0.06f))), Way, FVector(0.01f));
	}

	FHitResult Ground;

	const FVector Behind = Where + Direction.GetSafeNormal2D() * FMath::FRandRange(20.0f, 120.0f);

	if (Context.GetWorld()->LineTraceSingleByObjectType(Ground, Behind, Behind - FVector(0.0f, 0.0f, 400.0f), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		const float Size = FMath::FRandRange(35.0f, bHead ? 95.0f : 60.0f);

		if (UDecalComponent* Stain = UGameplayStatics::SpawnDecalAtLocation(&Context, Config.Material(TEXT("BloodStain")), FVector(18.0f, Size, Size),
			Ground.ImpactPoint, FRotator(-90.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), 40.0f))
		{
			Stain->SetFadeScreenSize(0.004f);
		}
	}
}

void NightEffects::Impact(const AActor& Context, const UNightConfig& Config, const FVector& Where, const FVector& Normal)
{
	ANightBurst* Burst = SpawnBurst(Context, Where, 0.35f, 700.0f);

	if (!Burst)
	{
		return;
	}

	for (int32 Index = 0; Index < 4; ++Index)
	{
		Burst->AddBit(Config.Mesh(TEXT("Cube")), Config.Material(TEXT("Dust")), FTransform(FMath::VRand().Rotation(), Where,
			FVector(FMath::FRandRange(0.02f, 0.05f))), FMath::VRandCone(Normal, 0.8f) * FMath::FRandRange(80.0f, 260.0f), FVector(0.005f));
	}
}

void NightEffects::Explosion(const AActor& Context, const UNightConfig& Config, const FVector& Where, float Radius)
{
	ANightBurst* Fire = SpawnBurst(Context, Where, 0.55f, -150.0f);

	if (!Fire)
	{
		return;
	}

	Fire->AddFlash(FLinearColor(1.0f, 0.5f, 0.15f), 6000.0f, Radius * 4.0f);

	for (int32 Index = 0; Index < 14; ++Index)
	{
		const FVector Way = FMath::VRandCone(FVector::UpVector, 1.5f);

		Fire->AddBit(Config.Mesh(TEXT("Sphere")), Config.Material(TEXT("Fire")), FTransform(FRotator::ZeroRotator, Where + Way * 60.0f,
			FVector(FMath::FRandRange(1.0f, 2.4f))), Way * FMath::FRandRange(300.0f, 900.0f), FVector(0.05f));
	}

	if (ANightBurst* Debris = SpawnBurst(Context, Where, 1.6f, 980.0f))
	{
		for (int32 Index = 0; Index < 18; ++Index)
		{
			Debris->AddBit(Config.Mesh(TEXT("Cube")), Config.Material(TEXT("Metal")), FTransform(FMath::VRand().Rotation(), Where,
				FVector(FMath::FRandRange(0.06f, 0.22f), 0.1f, 0.03f)), FMath::VRandCone(FVector::UpVector, 1.1f) * FMath::FRandRange(400.0f, 1200.0f), FVector(0.04f));
		}
	}

	UGameplayStatics::SpawnDecalAtLocation(&Context, Config.Material(TEXT("Scorch")), FVector(60.0f, Radius * 0.5f, Radius * 0.5f),
		Where - FVector(0.0f, 0.0f, 60.0f), FRotator(-90.0f, 0.0f, 0.0f), 0.0f);
}

void NightEffects::DressBrute(ACharacter& Body, const UNightConfig& Config)
{
	if (!FApp::CanEverRender())
	{
		return;
	}

	auto Add = [&](FName Bone, const FTransform& Where)
	{
		UStaticMeshComponent* Plate = NewObject<UStaticMeshComponent>(&Body);

		// In this order: see ANightBurst::AddBit.
		Plate->SetCanEverAffectNavigation(false);
		Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plate->SetStaticMesh(Config.Mesh(TEXT("Cube")));
		Plate->SetMaterial(0, Config.Material(TEXT("Metal")));
		Plate->SetupAttachment(Body.GetMesh(), Bone);
		Plate->SetUsingAbsoluteScale(true);
		Plate->SetRelativeTransform(Where);
		Plate->RegisterComponent();
	};

	Add(TEXT("mixamorig_Spine2"), FTransform(FRotator(0.0f, 0.0f, 8.0f), FVector(0.0f, 6.0f, 22.0f), FVector(0.75f, 0.6f, 0.05f)));
	Add(TEXT("mixamorig_Spine2"), FTransform(FRotator(0.0f, 0.0f, -6.0f), FVector(0.0f, 6.0f, -22.0f), FVector(0.85f, 0.75f, 0.05f)));
	Add(TEXT("mixamorig_LeftArm"), FTransform(FRotator(12.0f, 0.0f, 0.0f), FVector(0.0f, 6.0f, 0.0f), FVector(0.42f, 0.42f, 0.36f)));
	Add(TEXT("mixamorig_RightArm"), FTransform(FRotator(-10.0f, 0.0f, 0.0f), FVector(0.0f, 6.0f, 0.0f), FVector(0.46f, 0.4f, 0.34f)));
}

void NightEffects::Glare(ACharacter& Body, float Share)
{
	if (!FApp::CanEverRender())
	{
		return;
	}

	static const FName Tag(TEXT("NightGlare"));

	UPointLightComponent* Light = Cast<UPointLightComponent>(Body.FindComponentByTag(UPointLightComponent::StaticClass(), Tag));

	if (!Light)
	{
		if (Share <= 0.0f)
		{
			return;
		}

		Light = NewObject<UPointLightComponent>(&Body);
		Light->ComponentTags.Add(Tag);
		Light->SetupAttachment(Body.GetRootComponent());
		Light->SetRelativeLocation(FVector(60.0f, 0.0f, 25.0f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetLightColor(FLinearColor(1.0f, 0.08f, 0.02f));
		Light->SetAttenuationRadius(420.0f);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
	}

	Light->SetIntensity(60.0f * Share * Share);
}
