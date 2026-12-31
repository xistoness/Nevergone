// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "Cycle/CycleRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "CyclePlaceSubsystem.generated.h"

struct FBuildingOrder;
struct FBuildingSurpriseOrder;

// ---------------------------------------------------------------------------
// UCyclePlaceSubsystem
//
// The place somebody was sent to, in the empty level of the excursion: asks
// UBuildingSubsystem for its building, puts what the place holds in the
// containers and lets the zombies in. All of it before the level begins play.
//
// With a campaign out, the plan is the one the campaign saved, and a building
// somebody died in is as they left it, with their body (FBuildingLeft). Opened on its
// own, it draws one for an average survivor, from the command line:
//   -BuildingVersion=Ring|Corridor|Hall|Shed|Workshop|Homes   or
//   -BuildingPlace=School|Pharmacy|PoliceStation|Market|Workshop|Houses
//   -BuildingSeed=<number>   -BuildingZombies=<number>
//   -BuildingReturn=Move|Collapse|Infest|Nothing   -BuildingLying=true|false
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

	// Whoever of the group lies there.
	const TArray<FCycleBody>& GetBodies() const { return Kept.Bodies; }

	static FName GetBodyName(const FCycleBody& Body);

	// The survivor who died is Dead: writes in the result how they leave the
	// building, for whoever goes back.
	void Keep(const APawn& Dead, FCycleExcursionResult& Result) const;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	// The place and who goes there, from the campaign or from the command line.
	// False when there is nowhere to go.
	bool Decide(FBuildingPlan& OutPlan, FBuildingOrder& OutOrder, FBuildingSurpriseOrder& OutSurprises);

	void Fill();

	// What was taken without the player comes out of the crates, the easy ones first.
	void TakeOut(const FCycleStock& Due);

	// What the plan has out to be taken. Only on the first visit: after
	// that it is wherever it was left.
	void PutLoose();

	void PutBodies();

	// What the campaign has of the place. Its bodies are placed once the building
	// stands.
	FCycleBuilding Kept;

	FCyclePlace Place;
	FCycleSurvivor Who;

	bool bReady = false;
};
