// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "Cycle/CycleRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "CyclePlaceSubsystem.generated.h"

struct FBuildingOrder;

// ---------------------------------------------------------------------------
// UCyclePlaceSubsystem
//
// The place somebody was sent to, in the empty level of the excursion: asks
// UBuildingSubsystem for its building, puts what the place holds in the
// containers and lets the zombies in. All of it before the level begins play.
//
// With a campaign out, the plan is the one the campaign saved. Opened on its
// own, it draws one for an average survivor, from the command line:
//   -BuildingVersion=Ring|Corridor|Hall|Shed|Workshop|Homes   or
//   -BuildingPlace=School|Pharmacy|PoliceStation|Market|Workshop|Houses
//   -BuildingSeed=<number>   -BuildingZombies=<number>
// Without them it is always the same building.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UCyclePlaceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	// The building stands, with everything that is in it.
	bool IsReady() const { return bReady; }

	const FCyclePlace& GetPlace() const { return Place; }

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	// The place and who goes there, from the campaign or from the command line.
	// False when there is nowhere to go.
	bool Decide(FBuildingPlan& OutPlan, FBuildingOrder& OutOrder);

	void Fill();

	FCyclePlace Place;
	FCycleSurvivor Who;

	bool bReady = false;
};
