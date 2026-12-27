// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/StrikeRules.h"
#include "ExcursionStrikeComponent.generated.h"

class AExplorationEnemyCharacter;
class UAnimMontage;

// ---------------------------------------------------------------------------
// UExcursionStrikeComponent
//
// The survivor's strike with a melee item: shoves one enemy back and leaves
// it stunned for a moment. It never kills, and it does not undo a capture.
// Every strike costs stamina; one that lands also makes a noise and wears
// the item (Item.Safeguard, the most worn one carried), and an item worn out
// takes the protection against a capture with it.
//
// Driven by UExplorationModeComponent, which owns the stamina and says what
// else the survivor is doing. The decisions are in StrikeRules.
// ---------------------------------------------------------------------------
UCLASS(ClassGroup = (Excursion))
class NEVERGONE_API UExcursionStrikeComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UExcursionStrikeComponent();

	// Fills in what this component knows: the item, the cost, the capture and
	// the recovery. The caller fills in the rest.
	void Describe(FStrikeSituation& Situation) const;

	// Swings. The caller has already checked StrikeRules::GetRefusal and paid
	// the stamina.
	void Strike();

	float GetStaminaCost() const { return StaminaCost; }

	float GetReach() const { return Reach; }

protected:

	// All the numbers here are provisional.

	UPROPERTY(EditDefaultsOnly, Category = "Strike", meta = (ClampMin = "0.0"))
	float StaminaCost = 25.0f;

	// Centre to centre. Must be longer than the enemies' CatchDistance (100),
	// or the strike never comes in time.
	UPROPERTY(EditDefaultsOnly, Category = "Strike", meta = (ClampMin = "0.0", Units = "cm"))
	float Reach = 150.0f;

	// Half the angle in front of the survivor that the strike covers.
	UPROPERTY(EditDefaultsOnly, Category = "Strike", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float HalfAngle = 65.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Strike", meta = (ClampMin = "0.0", Units = "s"))
	float StunSeconds = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Strike", meta = (ClampMin = "0.0", Units = "cm"))
	float PushDistance = 90.0f;

	// Before the next strike.
	UPROPERTY(EditDefaultsOnly, Category = "Strike", meta = (ClampMin = "0.0", Units = "s"))
	float RecoverySeconds = 0.6f;

	// Optional: without it the rule works the same.
	UPROPERTY(EditDefaultsOnly, Category = "Strike")
	TObjectPtr<UAnimMontage> StrikeMontage = nullptr;

private:

	AExplorationEnemyCharacter* FindTarget() const;

	// One more strike on the item. Breaks it after its last one.
	void WearItem() const;

	double ReadyTime = 0.0;
};
