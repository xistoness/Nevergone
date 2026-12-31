// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Actors/ContainerActor.h"
#include "BuildingBody.generated.h"

class UBuildingConfig;
class USkeletalMeshComponent;

// ---------------------------------------------------------------------------
// ABuildingBody
//
// Somebody of the group who died in the building, on the floor, with everything
// they had: searched like a container that never locks. It stops nobody.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ABuildingBody : public AContainerActor
{
	GENERATED_BODY()

public:

	ABuildingBody();

	// Lies down over Floor along Yaw, or as near to that as there is room for it.
	// Of is the Look of whoever it was.
	void SetUp(const UBuildingConfig& Config, int32 Of, const FText& Name, const FVector& Floor, float Yaw);

	virtual FText GetSourceDisplayName() const override { return Called; }

	const USkeletalMeshComponent* GetBody() const { return Body; }

private:

	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<USkeletalMeshComponent> Body;

	FText Called;
};
