// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Night/NightTypes.h"
#include "NightBarrier.generated.h"

class ANightPost;
class UBoxComponent;
class UNightConfig;
class UStaticMeshComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnNightBarrierChanged, class ANightBarrier*);

// ---------------------------------------------------------------------------
// ANightBarrier
//
// Boards across an opening. Its forward (+X) looks at the horde. The damage is
// read on the boards themselves: they hang loose and fall one by one, and the
// whole thing shakes and creaks when it is about to go. Bodies are blocked
// while it stands; bullets go through the gaps.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ANightBarrier : public AActor
{
	GENERATED_BODY()

public:

	ANightBarrier();

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;

	void Setup(const UNightConfig* InConfig);

	void TakeHit(float Damage, const AActor* From);

	// One unit of repair: some health back, or the whole thing raised again
	// when it is down. False when there is nothing to repair here.
	bool Repair();

	bool IsStanding() const { return Health > 0.0f; }

	// Down for good: a stretch of perimeter never comes back in the same night.
	bool CanBeRepaired() const;

	float GetHealthShare() const { return MaxHealth > 0.0f ? Health / MaxHealth : 0.0f; }

	// Seconds and material one unit of repair takes now.
	float GetRepairSeconds() const;

	int32 GetRepairMaterial() const;

	bool IsAboutToFall() const;

	// A spot in front of the boards for attacker number Slot.
	FVector GetAttackPoint(int32 Slot, float BodyRadius) const;

	// Just past the opening, on the shelter's side.
	FVector GetInnerPoint() const;

	// Distance from a point to the opening, along the ground.
	float DistanceTo(const FVector& Point) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") ENightBarrierKind Kind = ENightBarrierKind::Perimeter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night", meta = (Units = "cm")) float Width = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night", meta = (Units = "cm")) float Height = 125.0f;

	UPROPERTY(Transient) TObjectPtr<ANightPost> Post;

	// Zombies on their way to it or hitting it, counted by the game mode.
	int32 Attackers = 0;

	// How many times it came down this night.
	int32 TimesLost = 0;

	FOnNightBarrierChanged OnFell;

private:

	void Layout();

	void RefreshBoards();

	// Whoever stands where the boards go back up ends outside, not inside them.
	void PushOut() const;

	void SetBlocking(bool bBlocking);

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UBoxComponent> Blocker;

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Boards;

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Stakes;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	// Where each board sits when whole, and lying on the ground.
	TArray<FTransform> WholePose;

	TArray<FTransform> FallenPose;

	float MaxHealth = 100.0f;

	float Health = 100.0f;

	// Left of the shake after a hit.
	float Shake = 0.0f;

	float NextCreak = 0.0f;
};
