// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Night/NightNav.h"
#include "NightBot.generated.h"

class ANightGameMode;
class ANightPlayerController;
class ANightPost;
class ANightZombie;
class UNightSurvivorComponent;

// ---------------------------------------------------------------------------
// UNightBotComponent
//
// Plays the night through ANightPlayerController's own Input_ functions, with
// a person's limits: it turns at a finite speed, reacts late and misses. It
// proves that the night works and how hard it is, not that it is any fun.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UNightBotComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNightBotComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	void ChooseBody();

	void Command();

	void Fight(float DeltaTime);

	bool Mend();

	void WalkTo(const FVector& Goal);

	// Turns the view towards a point. The angle left, in degrees.
	float LookAt(const FVector& Point, float DeltaTime);

	// How badly a person's place needs the player.
	float Threat(const UNightSurvivorComponent& Person) const;

	ANightZombie* PickTarget() const;

	ANightPlayerController* GetPlayer() const;

	UNightSurvivorComponent* GetPerson() const;

	ANightGameMode* GetMode() const;

	TWeakObjectPtr<ANightZombie> Target;

	// Where it fights from while the one it plays is on patrol.
	TWeakObjectPtr<ANightPost> Ground;

	// Out from under a Brute's blow.
	FVector Escape = FVector::ZeroVector;

	float EscapeLeft = 0.0f;

	FNightMover Mover;

	FRotator Error = FRotator::ZeroRotator;

	float ErrorIn = 0.0f;

	float ThinkIn = 0.0f;

	float BodyIn = 0.0f;

	float CommandIn = 0.0f;

	float OnTarget = 0.0f;

	float NextPull = 0.0f;

	float SinceLost = 0.0f;

	bool bHolding = false;
};
