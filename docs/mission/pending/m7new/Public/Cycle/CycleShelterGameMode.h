// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "Night/NightGameMode.h"
#include "CycleShelterGameMode.generated.h"

class ACycleProps;
class UCycleSubsystem;
enum class ECycleScreen : uint8;
struct FCycleUse;

// ---------------------------------------------------------------------------
// ACycleShelterGameMode
//
// The shelter with no horde in it: the night's own level, people, barricades
// and defences, under the light of day. In the morning people are about and
// the task board decides the day; before the night they are at their posts
// and the player gets everything ready on foot. It shows what UCycleSubsystem
// holds and changes it only through it.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ACycleShelterGameMode : public ANightGameMode
{
	GENERATED_BODY()

public:

	ACycleShelterGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual float GetDawn() const override;

	bool IsMorning() const;

	// What the player is shown on arriving.
	ECycleScreen GetFirstScreen() const;

	TMap<FName, FText> GetPostNames() const;

	// What this person could use from where they are.
	FCycleUse FindUse(const UNightSurvivorComponent& Person) const;

	// Mounts or takes down. False when it could not.
	bool Work(const FCycleUse& Use);

	ACycleProps* GetProps() const { return Props; }

	const TMap<int32, TObjectPtr<UNightSurvivorComponent>>& GetPeople() const { return People; }

protected:

	virtual FNightSetup MakeSetup() const override;
	virtual void DressLevel() override;

private:

	UCycleSubsystem* GetCycle() const;

	// The campaign's state, or a stand-in behind the title screen.
	const FCycleState& GetState() const;

	// Everything on show, as the campaign says.
	void Refresh();

	UPROPERTY(Transient) TObjectPtr<ACycleProps> Props;

	// By survivor id.
	UPROPERTY(Transient) TMap<int32, TObjectPtr<UNightSurvivorComponent>> People;

	FCycleState StandIn;

	bool bBotPlayed = false;
};
