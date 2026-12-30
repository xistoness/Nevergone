// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "ContainerLook.generated.h"

class UStaticMesh;

// Something that comes with the body of a container and may move when it opens:
// a door, a lid, a drawer.
USTRUCT(BlueprintType)
struct NEVERGONE_API FContainerPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Container") TObjectPtr<UStaticMesh> Mesh;

	// The part it is on, by its place in the list, which comes before this one.
	// The body when it is -1.
	UPROPERTY(EditAnywhere, Category = "Container") int32 On = INDEX_NONE;

	// Where on it. None is its pivot.
	UPROPERTY(EditAnywhere, Category = "Container") FName Socket;

	UPROPERTY(EditAnywhere, Category = "Container") FVector Offset = FVector::ZeroVector;

	// What opening does to it, about its own pivot: a door and a lid turn, a
	// drawer slides. None of the two is a part that stays.
	UPROPERTY(EditAnywhere, Category = "Container") FRotator Turn = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, Category = "Container") FVector Slide = FVector::ZeroVector;

	bool Moves() const { return !Turn.IsNearlyZero() || !Slide.IsNearlyZero(); }
};

// ---------------------------------------------------------------------------
// FContainerLook
//
// What a container placed by code looks like. The pivot of the body is on the
// floor, with its front along +X.
// ---------------------------------------------------------------------------
USTRUCT(BlueprintType)
struct NEVERGONE_API FContainerLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Container") TObjectPtr<UStaticMesh> Body;

	UPROPERTY(EditAnywhere, Category = "Container") TArray<FContainerPart> Parts;

	// Hangs in the socket Lock, of the body or of a part, while it is locked.
	// Without the mesh or the socket, straps go around the body.
	UPROPERTY(EditAnywhere, Category = "Container") TObjectPtr<UStaticMesh> Padlock;
};
