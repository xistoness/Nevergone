// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class AActor;
class UAnimMontage;
class UPrimitiveComponent;

// What is wrong with a component that muffles noise.
enum class ENoiseOcclusionFault : uint8
{
	None,

	// Characters never muffle noise.
	Character,

	// Only meshes do, and a door's own box.
	NotAMesh,

	// Nor does a mesh nobody sees: what muffles is what the player can see.
	Unseen,
};

// What the rule needs to know about a component.
struct FNoiseOcclusionSubject
{
	// Has geometry, answers traces and blocks NoiseOcclusion.
	bool bBlocks = false;

	bool bOnCharacter = false;
	bool bMesh = false;
	bool bDoorBox = false;
	bool bSeen = true;
};

// ---------------------------------------------------------------------------
// ExcursionContentRules
//
// What the excursion asks of its content, as rules over plain data. The smoke
// test reads them on the running level and the editor's validators on the
// assets, so the two never disagree.
// ---------------------------------------------------------------------------
namespace ExcursionContentRules
{
	NEVERGONE_API ENoiseOcclusionFault CheckNoiseOcclusion(const FNoiseOcclusionSubject& Subject);

	// Actor is the component's owner, or the class default object it is a
	// template of.
	NEVERGONE_API FNoiseOcclusionSubject DescribeNoiseOcclusion(const AActor& Actor, const UPrimitiveComponent& Component);

	// The whole check in words, empty when nothing is wrong.
	NEVERGONE_API FString ExplainNoiseOcclusion(const AActor& Actor, const UPrimitiveComponent& Component);

	// Slots of the montage missing from the ones an anim graph plays.
	NEVERGONE_API TArray<FName> FindMissingSlots(const TArray<FName>& MontageSlots, const TArray<FName>& GraphSlots);

	// Next[i] is the section after section i, INDEX_NONE at the end. True when
	// playing from the first never ends.
	NEVERGONE_API bool NeverEnds(const TArray<int32>& Next);

	NEVERGONE_API bool NeverEnds(const UAnimMontage& Montage);
}
