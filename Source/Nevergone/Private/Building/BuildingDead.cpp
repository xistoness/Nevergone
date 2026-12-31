// Copyright Xyzto Works

#include "Building/BuildingDead.h"

#include "Building/BuildingConfig.h"
#include "Nevergone.h"

#include "Animation/AnimSequence.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"

ABuildingDead::ABuildingDead()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);

	// Without a pose the mesh of the zombie is 1 cm tall.
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

void ABuildingDead::SetUp(const USkeletalMeshComponent& Of, const FBuildingPose& Pose)
{
	UAnimSequenceBase* Animation = Pose.Animation.LoadSynchronous();

	if (!Of.GetSkeletalMeshAsset() || !Animation)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingDead] %s has no body to lie there with"), *GetNameSafe(this));
		return;
	}

	Body->SetSkeletalMesh(Of.GetSkeletalMeshAsset());
	Body->SetRelativeTransform(Of.GetRelativeTransform());

	for (int32 Index = 0; Index < Of.GetNumMaterials(); ++Index)
	{
		Body->SetMaterial(Index, Of.GetMaterial(Index));
	}

#if WITH_EDITOR
	// Out of a cooked game it is still being compressed the first time, and would
	// leave the mesh at its 1 cm.
	if (UAnimSequence* Sequence = Cast<UAnimSequence>(Animation))
	{
		Sequence->WaitOnExistingCompression();
	}
#endif

	Body->PlayAnimation(Animation, false);
	Body->SetPosition(FMath::Min(Pose.At, Animation->GetPlayLength()), false);
	Body->SetPlayRate(0.0f);
	Body->TickAnimation(0.0f, false);
	Body->RefreshBoneTransforms();

	// Its middle over the actor. The mesh stands on the floor of its capsule: here
	// the actor is the floor.
	FBox Bones(ForceInit);

	for (int32 Bone = 0; Bone < Body->GetNumBones(); ++Bone)
	{
		Bones += GetActorTransform().InverseTransformPosition(Body->GetBoneLocation(Body->GetBoneName(Bone)));
	}

	const FVector Middle = Bones.GetCenter();

	const FVector Now = Body->GetRelativeLocation();
	const FVector Moved(-Middle.X, -Middle.Y, -Now.Z);

	Body->SetRelativeLocation(Now + Moved);

	// What the mesh says of its size is a third of a body: it would be gone with
	// an arm of it still in view.
	const FBoxSphereBounds Said = Body->Bounds;
	const FBox Whole = Bones.ShiftBy(Moved).TransformBy(GetActorTransform());

	Body->SetBoundsScale((FVector::Dist(Said.Origin, Whole.GetCenter()) + Whole.GetExtent().Size()) / FMath::Max(Said.SphereRadius, 1.0));
	Body->InvalidateCachedBounds();
	Body->UpdateBounds();

	// It lies as it is.
	Body->SetComponentTickEnabled(false);
}
