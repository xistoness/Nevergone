// Copyright Xyzto Works

#include "Building/BuildingBody.h"

#include "Building/BuildingConfig.h"
#include "Cycle/CycleConfig.h"
#include "Data/ContainerDefinition.h"
#include "Nevergone.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace
{
	// Where a hand goes, over the floor.
	constexpr double HandHeight = 30.0;

	// From the middle of the body to past its head or its feet.
	constexpr double BodyReach = 105.0;

	// From the middle to past an elbow.
	constexpr double BodyWidth = 45.0;

	const FName MiddleBone = TEXT("pelvis");
	const FName HeadBone = TEXT("head");
}

ABuildingBody::ABuildingBody()
{
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

void ABuildingBody::SetUp(const UBuildingConfig& Config, int32 Of, const FText& Name, const FVector& Floor, float Yaw)
{
	Definition = UCycleConfig::Get()->Container.LoadSynchronous();
	Called = Name;

	SetActorLocationAndRotation(Floor + FVector(0.0, 0.0, HandHeight), FRotator(0.0, Yaw, 0.0));

	USkeletalMesh* Mesh = Config.Bodies.IsEmpty() ? nullptr : Config.Bodies[FMath::Abs(Of) % Config.Bodies.Num()].LoadSynchronous();
	UAnimSequenceBase* Fall = Config.Fall.LoadSynchronous();

	if (!Mesh || !Fall)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingBody] %s has no body to lie there with"), *GetNameSafe(this));
		return;
	}

	Body->SetSkeletalMesh(Mesh);

	// The end of the fall, and nothing after it.
	Body->PlayAnimation(Fall, false);
	Body->SetPosition(Fall->GetPlayLength(), false);
	Body->SetPlayRate(0.0f);
	Body->TickAnimation(0.0f, false);
	Body->RefreshBoneTransforms();

	const FTransform Bones = Body->GetComponentTransform();
	const FVector Middle = Bones.InverseTransformPosition(Body->GetBoneLocation(MiddleBone));
	const FVector Head = Bones.InverseTransformPosition(Body->GetBoneLocation(HeadBone));

	Body->SetRelativeLocation(FVector(-Middle.X, -Middle.Y, -HandHeight));

	// Along its own length, whichever way the fall leaves it.
	const double Along = FVector(Head - Middle).ToOrientationRotator().Yaw;

	// The nearest floor with room for all of it, and with nothing between there and
	// where they fell. A tight place takes what room there is.
	const FVector Fell = GetActorLocation();

	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);

	for (const double Share : { 1.0, 0.8, 0.6 })
	{
		const FCollisionShape Room = FCollisionShape::MakeBox(FVector(BodyReach * Share, BodyWidth * Share, HandHeight * 0.5));

		for (const double Away : { 0.0, 50.0, 100.0, 150.0 })
		{
			for (int32 Around = 0; Around < (Away > 0.0 ? 8 : 1); ++Around)
			{
				const FVector There = Fell + FRotator(0.0, Yaw + Around * 45.0, 0.0).Vector() * Away;

				if (Away > 0.0 && GetWorld()->LineTraceTestByChannel(Fell, There, ECC_Pawn, Query))
				{
					continue;
				}

				for (const double Turn : { 0.0, 45.0, -45.0, 90.0, -90.0, 135.0, -135.0, 180.0 })
				{
					if (!GetWorld()->OverlapBlockingTestByChannel(There, FRotator(0.0, Yaw + Turn + Along, 0.0).Quaternion(), ECC_Pawn, Room, Query))
					{
						SetActorLocationAndRotation(There, FRotator(0.0, Yaw + Turn, 0.0));
						return;
					}
				}
			}
		}
	}
}
