// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightPlayerController.h"
#include "CyclePlayerController.generated.h"

class UCycleMenu;
class ACycleShelterGameMode;

// What the interact button does here.
UENUM()
enum class ECycleUse : uint8
{
	None,
	Board,
	Person,
	Mount,
	Unmount,
};

struct FCycleUse
{
	ECycleUse Kind = ECycleUse::None;

	FText Text;

	// Off when the material does not reach.
	bool bAllowed = true;

	// The survivor of Person.
	int32 Survivor = 0;

	// The trap or the charge of Mount and Unmount.
	TWeakObjectPtr<AActor> Actor;
};

// ---------------------------------------------------------------------------
// ACyclePlayerController
//
// Walks the shelter by day with the night's own controls, minus the shooting,
// and opens its screens.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ACyclePlayerController : public ANightPlayerController
{
	GENERATED_BODY()

public:

	ACyclePlayerController();

	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

	virtual void Input_Trigger(bool bHeld) override {}
	virtual void Input_Aim(bool bHeld) override {}
	virtual void Input_Reload() override {}
	virtual void Input_Swap() override {}
	virtual void Input_Order(bool bHeld) override {}
	virtual void Input_Interact(bool bHeld) override;

	UCycleMenu* GetMenu() const;

	const FCycleUse& GetUse() const { return Use; }

private:

	ACycleShelterGameMode* GetShelterMode() const;

	FCycleUse Use;
};
