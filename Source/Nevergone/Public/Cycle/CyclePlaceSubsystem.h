// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CyclePlaceSubsystem.generated.h"

class ARecastNavMesh;
struct FCyclePlace;
struct FCycleSurvivor;

// ---------------------------------------------------------------------------
// UCyclePlaceSubsystem
//
// Makes the one building there is into the place the campaign's survivor was
// sent to: containers with everything FCyclePlace::Holds between them, and as
// many zombies as it has. Where they stand comes from the place and the day,
// so opening the building again finds it the same.
//
// Without a campaign out, the level is what was placed in it.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UCyclePlaceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	// Containers and zombies are where they belong.
	bool IsReady() const { return bReady; }

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	// Waits for the paths of the level.
	void Try();

	void Fill(const FCyclePlace& Place, const FCycleSurvivor& Who, const ARecastNavMesh& Paths, const FVector& Start);

	void PutContainers(const FCyclePlace& Place, const FCycleSurvivor& Who, const ARecastNavMesh& Paths, const TArray<uint64>& Floor, const FVector& Start, FRandomStream& Random);

	void PutZombies(const FCyclePlace& Place, const ARecastNavMesh& Paths, const TArray<uint64>& Floor, const FVector& Start, FRandomStream& Random);

	FTimerHandle Timer;

	int32 Tries = 0;

	bool bReady = false;
};
