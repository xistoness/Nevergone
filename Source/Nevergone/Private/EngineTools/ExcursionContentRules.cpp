// Copyright Xyzto Works

#include "EngineTools/ExcursionContentRules.h"

#include "Actors/Door.h"
#include "EngineTools/CollisionChannels.h"

#include "Animation/AnimMontage.h"
#include "Components/BoxComponent.h"
#include "Components/MeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/CollisionProfile.h"
#include "GameFramework/Character.h"

ENoiseOcclusionFault ExcursionContentRules::CheckNoiseOcclusion(const FNoiseOcclusionSubject& Subject)
{
	if (!Subject.bBlocks)
	{
		return ENoiseOcclusionFault::None;
	}

	if (Subject.bOnCharacter)
	{
		return ENoiseOcclusionFault::Character;
	}

	// A door's box stands for the leaf, which is seen.
	if (Subject.bDoorBox)
	{
		return ENoiseOcclusionFault::None;
	}

	if (!Subject.bMesh)
	{
		return ENoiseOcclusionFault::NotAMesh;
	}

	return Subject.bSeen ? ENoiseOcclusionFault::None : ENoiseOcclusionFault::Unseen;
}

FNoiseOcclusionSubject ExcursionContentRules::DescribeNoiseOcclusion(const AActor& Actor, const UPrimitiveComponent& Component)
{
	FNoiseOcclusionSubject Subject;

	// Without collision geometry there is nothing for a trace to hit: a
	// screen-space widget, a debug draw component.
	Subject.bBlocks = Actor.GetActorEnableCollision() && CollisionEnabledHasQuery(Component.BodyInstance.GetCollisionEnabled(false)) &&
		Component.GetCollisionResponseToChannel(NevergoneCollision::NoiseOcclusion) == ECR_Block &&
		const_cast<UPrimitiveComponent&>(Component).GetBodySetup() != nullptr;

	Subject.bOnCharacter = Actor.IsA<ACharacter>();

	// A widget component is a mesh component to the engine, but nothing the
	// player sees as solid.
	Subject.bMesh = Component.IsA<UMeshComponent>() && !Component.IsA<UWidgetComponent>();

	const ADoor* Door = Cast<ADoor>(&Actor);

	Subject.bDoorBox = Door && (&Component == Door->GetCollisionBox() ||
		(Door->GetCollisionBox() && Component.GetFName() == Door->GetCollisionBox()->GetFName()));

	Subject.bSeen = Component.GetVisibleFlag() && !Component.bHiddenInGame && !Actor.IsHidden();

	return Subject;
}

FString ExcursionContentRules::ExplainNoiseOcclusion(const AActor& Actor, const UPrimitiveComponent& Component)
{
	const TCHAR* Why = nullptr;

	switch (CheckNoiseOcclusion(DescribeNoiseOcclusion(Actor, Component)))
	{
	case ENoiseOcclusionFault::Character:
		Why = TEXT("characters must not muffle noise");
		break;

	case ENoiseOcclusionFault::NotAMesh:
		Why = TEXT("only meshes may muffle noise");
		break;

	case ENoiseOcclusionFault::Unseen:
		Why = TEXT("a mesh the player never sees must not muffle noise");
		break;

	default:
		return FString();
	}

	// A template's name carries a suffix the Blueprint editor does not show.
	FString Name = Component.GetName();
	Name.RemoveFromEnd(TEXT("_GEN_VARIABLE"));

	const FName Profile = Component.GetCollisionProfileName();

	return FString::Printf(TEXT("%s (%s, collision profile %s%s) blocks NoiseOcclusion: %s"), *Name, *GetNameSafe(Component.GetClass()),
		*Profile.ToString(), Profile == UCollisionProfile::CustomCollisionProfileName ? TEXT(", set by hand on the component") : TEXT(""), Why);
}

TArray<FName> ExcursionContentRules::FindMissingSlots(const TArray<FName>& MontageSlots, const TArray<FName>& GraphSlots)
{
	return MontageSlots.FilterByPredicate([&GraphSlots](FName Slot) { return !GraphSlots.Contains(Slot); });
}

bool ExcursionContentRules::NeverEnds(const TArray<int32>& Next)
{
	int32 At = Next.IsEmpty() ? INDEX_NONE : 0;

	// More steps than sections: it has been somewhere twice.
	for (int32 Step = 0; Step < Next.Num() && Next.IsValidIndex(At); ++Step)
	{
		At = Next[At];
	}

	return Next.IsValidIndex(At);
}

bool ExcursionContentRules::NeverEnds(const UAnimMontage& Montage)
{
	TArray<int32> Next;

	for (const FCompositeSection& Section : Montage.CompositeSections)
	{
		Next.Add(Section.NextSectionName.IsNone() ? INDEX_NONE : Montage.GetSectionIndex(Section.NextSectionName));
	}

	return NeverEnds(Next);
}
