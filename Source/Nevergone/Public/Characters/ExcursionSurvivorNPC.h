// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Characters/DialogueNPC.h"
#include "Types/FollowerOrderTypes.h"
#include "ExcursionSurvivorNPC.generated.h"

class AExcursionSurvivorNPC;
class UAnimMontage;

// Where the survivor stands in the rescue. The pawn owns it so any system
// (enemy perception, the excursion exit, the AnimInstance) can read it
// without knowing the controller exists.
UENUM(BlueprintType)
enum class EExcursionSurvivorState : uint8
{
	// Found, not talked into leaving yet. Enemies ignore the survivor.
	Unrecruited,

	// Recruited and following the player-controlled survivor.
	Following,

	// Recruited and told to hold position.
	Waiting,

	// Recruited and carrying out an order (go there, go and use that). Ends
	// in Following after something to do, in Waiting after an order to be
	// somewhere, done or not. It waits after something to do as well when a
	// door on the way back keeps it (FollowerOrderRules::ShouldFollowAfterOrder).
	Ordered,

	// Caught by an enemy, or died with the player. No longer a survivor
	// body: enemies ignore it and the excursion does not count it.
	Dead,
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnExcursionSurvivorStateChanged,
	AExcursionSurvivorNPC* /*Survivor*/, EExcursionSurvivorState /*NewState*/);

// A new order, also when it replaces one still being carried out.
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnExcursionSurvivorOrderGiven,
	AExcursionSurvivorNPC* /*Survivor*/, const FFollowerOrder& /*Order*/);

// ---------------------------------------------------------------------------
// AExcursionSurvivorNPC
//
// A survivor found inside the building. Talks through the regular dialogue
// flow, and a choice carrying the FollowPlayer effect recruits them. Once
// recruited, interacting again toggles between following and waiting
// without opening a dialogue, and the player can order them around
// (UExcursionCommandComponent).
//
// Inherits ACharacterBase through ADialogueNPC on purpose: the survivor gets
// the same UExplorationModeComponent as the player, so speeds, crouched
// height, stamina and panting all come from one place.
// AExcursionSurvivorController drives that component through
// IExplorationInputReceiver, the same door the player controller uses.
//
// Nothing here is saved: an excursion is a single session.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API AExcursionSurvivorNPC : public ADialogueNPC
{
	GENERATED_BODY()

public:

	AExcursionSurvivorNPC();

	// --- IInteractable ---
	virtual void Interact_Implementation(AActor* Interactor) override;

	// Starts following. Called by the dialogue FollowPlayer effect. Does
	// nothing once the survivor is already recruited.
	void Recruit();

	// Following <-> Waiting. In the middle of an order, drops it and follows.
	// Ignored before recruitment.
	void ToggleFollow();

	// Drops whatever it was told to do and follows. Ignored before
	// recruitment.
	void FollowAgain();

	// Carries out Order, replacing the one in progress. Ignored before
	// recruitment.
	void GiveOrder(const FFollowerOrder& Order);

	// The order is over, done or not: follows again, or waits where it
	// stands. Called by the controller.
	void FinishOrder(bool bFollow);

	// Called by UExcursionEncounterSubsystem when an enemy catches the
	// survivor or the player dies. Leaves exploration mode, so the body
	// stops breathing hard and making noise.
	void MarkDead();

	// Starts or stops the montage of holding a door shut. Called by the door
	// that this survivor holds.
	void SetHoldingDoor(bool bHolding);

	bool IsHoldingDoor() const { return bHoldingDoor; }

	EExcursionSurvivorState GetSurvivorState() const { return SurvivorState; }

	const FText& GetDisplayName() const { return DisplayName; }

	// Recruited and alive: following, waiting or carrying out an order. A
	// state missing here is invisible to the enemies.
	static bool IsRecruitedState(EExcursionSurvivorState State)
	{
		return State == EExcursionSurvivorState::Following ||
			State == EExcursionSurvivorState::Waiting ||
			State == EExcursionSurvivorState::Ordered;
	}

	bool IsRecruited() const { return IsRecruitedState(SurvivorState); }

	FOnExcursionSurvivorStateChanged OnSurvivorStateChanged;

	FOnExcursionSurvivorOrderGiven OnOrderGiven;

	// --- Survivor bodies ---
	//
	// The survivors enemies hunt: the one the player controls and every
	// recruited survivor. Checking player control instead of a class keeps
	// this right when the player takes another survivor. Enemy
	// perception and knockable props both ask here, so the two never
	// disagree on who counts.

	static bool IsSurvivorBody(const AActor* Actor);

	// Every survivor body in the world, for checks that poll instead of
	// receiving events (smell).
	static void GatherSurvivorBodies(const UWorld* World, TArray<AActor*>& OutBodies);

	// Whether another survivor's body stands at this place, or too close to it
	// for one more.
	bool IsPlaceTaken(const FVector& Place) const;

	const UAnimMontage* GetHoldDoorMontage() const { return HoldDoorMontage; }

protected:

	virtual void BeginPlay() override;

	// Name shown on the excursion result when this survivor is rescued.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survivor")
	FText DisplayName;

	// Played while this survivor holds a door shut, until it lets go. Loop it
	// in the montage itself (a looping section); none plays nothing.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survivor|Animation")
	TObjectPtr<UAnimMontage> HoldDoorMontage;

private:

	void SetSurvivorState(EExcursionSurvivorState NewState);

	UPROPERTY(VisibleInstanceOnly, Category = "Survivor")
	EExcursionSurvivorState SurvivorState = EExcursionSurvivorState::Unrecruited;

	bool bHoldingDoor = false;
};
