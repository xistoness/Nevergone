// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Night/NightNav.h"
#include "Night/NightRules.h"
#include "Night/NightTypes.h"
#include "NightZombie.generated.h"

class ANightBarrier;
class ANightGameMode;
class UNightConfig;
class UNightSurvivorComponent;
class UNightZombieAnimInstance;
class UWeaponDefinition;

UENUM()
enum class ENightZombieState : uint8
{
	// On its way to a barrier, a gap or somebody.
	Moving,

	// Tearing at a barrier.
	Attacking,

	// A Leaper about to jump, in everybody's sight.
	Crouching,

	Leaping,

	Grabbing,

	// A Brute with its arms up, and what comes after the blow.
	Winding,

	Recovering,

	// Thrown back for a moment.
	Staggered,

	Dead,
};

// ---------------------------------------------------------------------------
// ANightZombie
//
// One body of the horde. No AI controller, no perception: every one of them
// already knows where the shelter is, so it only picks a target by the rule of
// its type (NightRules) and walks there.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ANightZombie : public ACharacter
{
	GENERATED_BODY()

public:

	ANightZombie();

	virtual void Tick(float DeltaSeconds) override;

	void Setup(ANightGameMode* InMode, ENightZombieType InType, FRandomStream& Random);

	// How the ray of a shot meets this body. False when it misses.
	bool TraceShot(const FVector& Origin, const FVector& Direction, float Length, float& OutDistance, bool& bOutHead) const;

	void TakeShot(float Damage, const FVector& Direction, bool bHead, const UWeaponDefinition& Weapon, const FVector& Where);

	// Damage with no weapon behind it. Cause says who gets the kill.
	void TakeRawDamage(float Damage, FName Cause, const FVector& Direction = FVector::ZeroVector);

	void Slow(float Scale, float Seconds);

	// Shot by somebody: a Brute after people may turn to them.
	void Notice(UNightSurvivorComponent* By);

	// The way somewhere opened or closed: it chooses again at once.
	void Reconsider();

	// Crouching to jump, and for less than this long.
	bool IsWarning(float Within) const { return State == ENightZombieState::Crouching && StateTime < Within; }

	// Thrown off by a charge that did not kill it. Only a Brute is this heavy.
	void Daze(const FVector& Direction);

	// Whether that point is under the blow this Brute is raising now. Margin
	// widens it.
	bool IsBlowOver(const FVector& Point, float Margin = 0.0f) const;

	// Takes hold of somebody within reach. False when they cannot be held now.
	bool Grab(UNightSurvivorComponent& Person);

	// Called by the victim when the grab ends with this zombie alive.
	void ReleaseGrab(ENightGrabEnd End);

	// Moved to another arrival, because it got nowhere here.
	void Relocate(const FVector& Where);

	bool IsAlive() const { return State != ENightZombieState::Dead; }

	ENightZombieType GetType() const { return Type; }

	ENightZombieState GetState() const { return State; }

	ANightBarrier* GetTargetBarrier() const { return TargetBarrier.Get(); }

	UNightSurvivorComponent* GetTargetPerson() const { return TargetPerson.Get(); }

	FVector GetHeadLocation() const;

	FVector GetChestLocation() const;

	FVector GetFeet() const;

	float GetHealth() const { return Health; }

	// After people for good: the post this Brute was at has fallen.
	bool IsHunting() const { return bHunting; }

	// A Common that goes on at the posts that stand, whatever fell elsewhere.
	bool Insists() const { return bInsists; }

	// Longest time it got no nearer to its target, for the report.
	float LongestIdle = 0.0f;

	// It was one of the group, and is already inside.
	bool bWasOneOfUs = false;

	int32 Wave = 0;

private:

	void Think();

	// What a Brute does next: its own post until it falls, then people for as
	// long as there is a way to any, then another post.
	void ThinkBrute(ENightZone Zone, UNightSurvivorComponent* Before);

	// A Common that insists, with a breach open: the least pressed post until it
	// falls, unless somebody is at arm's length. Once indoors it insists no more. False when it does as the others do.
	bool ThinkInsist(ENightZone Zone, const UNightSurvivorComponent* Before);

	// The nearest person for a Brute with nothing left to break and no way to
	// anybody.
	UNightSurvivorComponent* PickVictim() const;

	// Who a hunting Brute goes for: who drew it, or the nearest by the way.
	UNightSurvivorComponent* FindVictim(UNightSurvivorComponent* Before);

	// Keeps the attackers' count of both barriers right.
	void SetTargetBarrier(ANightBarrier* Barrier);

	// Raises its arms at somebody close enough, and brings them down on
	// whoever is still there.
	bool TryWindUp();

	void Strike();

	void Move(float DeltaSeconds);

	void AttackBarrier(float DeltaSeconds);

	void TickCrouch(float DeltaSeconds);

	void BeginLeap(const ANightBarrier& Over);

	void TickLeap(float DeltaSeconds);

	bool TryGrab();

	void SetState(ENightZombieState NewState);

	void UpdateStuck(float DeltaSeconds);

	void UpdateVoice(float DeltaSeconds);

	void Die(const FVector& Direction, FName Cause);

	// The point the current target asks it to stand on.
	bool GetGoal(FVector& OutGoal) const;

	UNightZombieAnimInstance* GetAnim() const;

	const FNightZombieSpec& GetSpec() const;

	UPROPERTY(Transient) TObjectPtr<ANightGameMode> Mode;

	UPROPERTY(Transient) TObjectPtr<const UNightConfig> Config;

	TWeakObjectPtr<ANightBarrier> TargetBarrier;

	TWeakObjectPtr<UNightSurvivorComponent> TargetPerson;

	// Place in the line at the target barrier.
	int32 Slot = 0;

	// Who drew a Brute, and for how much longer.
	TWeakObjectPtr<UNightSurvivorComponent> Drawn;

	float DrawnLeft = 0.0f;

	// Whoever a leap is meant for, and how high it goes.
	TWeakObjectPtr<UNightSurvivorComponent> LeapPrey;

	float LeapTop = 0.0f;

	FNightMover Mover;

	ENightZombieType Type = ENightZombieType::Common;

	ENightZombieState State = ENightZombieState::Moving;

	float Health = 100.0f;

	float Speed = 300.0f;

	float StateTime = 0.0f;

	float ThinkIn = 0.0f;

	// Until it looks again for somebody nearer.
	float PreyIn = 0.0f;

	float NextHit = 0.0f;

	float NextVoice = 0.0f;

	float NextStep = 0.0f;

	float SlowScale = 1.0f;

	float SlowLeft = 0.0f;

	float StaggerLeft = 0.0f;

	FVector LeapFrom = FVector::ZeroVector;

	FVector LeapTo = FVector::ZeroVector;

	// Whether it is getting anywhere.
	FNightProgress Progress;

	bool bInsists = false;

	// The post it chose to insist on, kept while somebody draws it away.
	TWeakObjectPtr<ANightBarrier> OwnPost;

	bool bHunting = false;

	bool bBeenInside = false;

	// Hunting, how long it has walked with a way to nobody.
	float NobodyFor = 0.0f;

	// How long there has been no way to anybody, or to its post.
	float NoWay = 0.0f;
};
