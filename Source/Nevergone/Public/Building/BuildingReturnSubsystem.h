// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "BuildingReturnSubsystem.generated.h"

class AContainerActor;

// ---------------------------------------------------------------------------
// UBuildingReturnSubsystem
//
// The way back that is not the way in (FBuildingPlan::Return). Once the player
// takes the main thing of the building, and a moment later, one thing changes:
// a zombie stands somewhere else on the way out, a passage falls in, or more of
// them come to one.
//
// Always a sound from the place, and then the change. Never on top of somebody:
// what comes or goes does it out of sight and far, and a ceiling waits for
// whoever is under it to be gone. There is always another way out: zombies come,
// and ceilings fall, only where the planner found the rest is reached without
// (IsCollapseSafe). While the moment is not good it waits for a better one.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UBuildingReturnSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	// With the building standing, its containers filled and its people in it.
	void Begin();

	// It happened. False also when nothing was to.
	bool IsDone() const { return Step == EStep::Done; }

	EBuildingReturn GetKind() const { return Kind; }

	// The passage it is about, or -1.
	int32 GetPassage() const { return Passage; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	enum class EStep : uint8 { None, Waiting, Delay, Looking, Warned, Done };

	void HandleTaken();

	// Finds where it would be good now, and gives the sign.
	bool Look();
	bool LookForMove();
	bool LookForPassage();

	// False when it is no longer good.
	bool Happen();

	// The way from the player to the way in.
	TArray<FVector> FindWayOut() const;

	// Far from the player and whoever follows, and out of the player's sight.
	bool IsUnseen(const FVector& Floor) const;
	bool IsClear(const FBox& Space) const;

	// What a zombie there sounds like when it stirs.
	void Groan(const FVector& Floor) const;

	EStep Step = EStep::None;
	EBuildingReturn Kind = EBuildingReturn::Nothing;

	TWeakObjectPtr<AContainerActor> Main;
	FDelegateHandle TakenHandle;
	int32 MainCount = 0;

	float Left = 0.0f;
	float Looked = 0.0f;

	int32 Passage = INDEX_NONE;
	FName Mover;
	FVector Spot = FVector::ZeroVector;
	float SpotYaw = 0.0f;
};
