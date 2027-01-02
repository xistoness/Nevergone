// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Night/NightCommandLine.h"
#include "Night/NightReport.h"
#include "Night/NightTypes.h"
#include "NightGameMode.generated.h"

class ANightArrival;
class ANightBarrier;
class ANightDepot;
class ANightExplosive;
class ANightPost;
class ANightShelter;
class ANightSky;
class ANightTrap;
class ANightTurret;
class ANightZombie;
class UNightConfig;
class UNightSurvivorComponent;
class UWeaponDefinition;
struct FNightOrderTarget;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnNightPerson, UNightSurvivorComponent*);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnNightOver, const FNightReport&);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnNightOrderEnded, UNightSurvivorComponent*, const FNightOrderTarget&, ENightOrderEnd);

// ---------------------------------------------------------------------------
// ANightGameMode
//
// Runs one night: puts the people at their posts, sends the waves, keeps the
// shared depot and decides when it is over. Set as the game mode of the
// night's level; it knows nothing of the excursion's flow.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ANightGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ANightGameMode();

	static ANightGameMode* Get(const UObject* Context);

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	virtual void StartPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	virtual void RestartNight();

	// The night belongs to a campaign, which goes on after it.
	virtual bool IsCampaign() const { return false; }

	// --- What is in the level ---

	const UNightConfig* GetConfig() const { return Config; }

	const ANightShelter* GetShelter() const { return Shelter; }

	const TArray<TObjectPtr<ANightBarrier>>& GetPerimeter() const { return Perimeter; }

	const TArray<TObjectPtr<ANightBarrier>>& GetPostBarriers() const { return PostBarriers; }

	const TArray<TObjectPtr<ANightPost>>& GetPosts() const { return Posts; }

	const TArray<TObjectPtr<ANightArrival>>& GetArrivals() const { return Arrivals; }

	const TArray<TObjectPtr<ANightExplosive>>& GetExplosives() const { return Explosives; }

	const TArray<TObjectPtr<ANightTurret>>& GetTurrets() const { return Turrets; }

	const TArray<TObjectPtr<ANightTrap>>& GetTraps() const { return Traps; }

	// --- Horde ---

	const TArray<TObjectPtr<ANightZombie>>& GetZombies() const { return Zombies; }

	// Living ones this close, on the ground.
	int32 CountNear(const FVector& Point, float Within) const;

	int32 GetAlive() const;

	ANightZombie* SpawnZombie(ENightZombieType Type, const FVector& Feet);

	void NotifyZombieDied(ANightZombie* Zombie, FName Cause);

	void RepositionStuck(ANightZombie& Zombie);

	// Before the first wave, and in whatever breather there is between two.
	bool IsLull() const { return bLull; }

	// Share of the horde dead at which whoever is due begins to turn.
	void SetTurnAtShare(float Share) { TurnAtShare = Share; }

	// Share of the Commons that insist on the posts.
	void SetInsistShare(float Share) { InsistShare = Share; }

	float GetInsistShare() const { return InsistShare; }

	// Zombies of this wave still to come.
	int32 GetWaiting() const { return Queue.Num(); }

	int32 GetWave() const { return WaveIndex; }

	// Which night in the city this is, from 1 on.
	int32 GetNight() const { return Report.Night; }

	const FNightSetup& GetSetup() const { return Setup; }

	virtual float GetDawn() const;

	// No waves come by themselves: a test puts in what it needs.
	void SetWavesEnabled(bool bEnabled) { bWaves = bEnabled; }

	bool AreWavesEnabled() const { return bWaves; }

	// --- People ---

	const TArray<TObjectPtr<UNightSurvivorComponent>>& GetSurvivors() const { return Survivors; }

	UNightSurvivorComponent* FindOccupant(const ANightPost& Post) const;

	ANightPost* FindPostAt(const FVector& Feet) const;

	// Whether that zombie could get its hands on them: a way there, and no
	// standing boards between the two.
	bool IsExposed(const UNightSurvivorComponent& Person, const ANightZombie& To) const;

	// Whether one can walk from one zone to another, by the barriers that are
	// down. Kept from one fall or repair to the next, for everybody to share.
	bool IsOpen(ENightZone From, ENightZone To) const;

	// Whether there is a post down, and the shelter open by it.
	bool IsShelterBreached() const { return bPostBreached; }

	// Whether a Leaper may crouch to jump over those boards: not while another
	// has just begun to, or the two warnings would be one.
	bool CanWarn(const ANightZombie& Leaper, const ANightBarrier& Over) const;

	// Whether any zombie is in the shelter.
	bool IsInvaded() const;

	// Whether a Brute's blow is about to fall there, and where to step to.
	bool FindWayOut(const UNightSurvivorComponent& Person, FVector& OutGoal) const;

	// How hard each post is pressed right now, in the order of GetPosts.
	TArray<float> GetPressure() const;

	// The nearest person this zombie can walk to, along the way there. Stays
	// with Current unless another is much nearer. A Brute goes for whoever is on
	// the ground too.
	UNightSurvivorComponent* FindPrey(const ANightZombie& Zombie, const UNightSurvivorComponent* Current) const;

	// Whether there is a way to anybody alive, held by another zombie or not.
	bool HasWayToSomebody(const ANightZombie& Zombie) const;

	// The standing post with the shortest way there, among all of them. The
	// nearest in a straight line when there is a way to none. Null with every
	// post down.
	ANightBarrier* FindPostByWay(const ANightZombie& Zombie) const;

	// The standing post with the fewest zombies at it that this one can walk to,
	// the shortest way first among those alike. Null with none.
	ANightBarrier* FindLeastPressedPost(const ANightZombie& Zombie) const;

	// The nearest person this zombie could get its hands on within that long a way.
	UNightSurvivorComponent* FindPreyWithin(const ANightZombie& Zombie, float Range) const;

	// The nearest person within a Leaper's reach.
	UNightSurvivorComponent* FindLeaperPrey(const ANightZombie& Zombie) const;

	UNightSurvivorComponent* FindNearestLiving(const FVector& Point, const UNightSurvivorComponent* Except, bool bAbleOnly = false) const;

	// Held, knocked down or turning: they need help, and nobody can drive them.
	void NotifyHelpless(UNightSurvivorComponent* Person);

	void NotifyGrabEnded(UNightSurvivorComponent* Person, ENightGrabEnd End);

	// Off in the scenario where nobody shoots.
	bool AreAlliesActive() const { return bAlliesActive; }

	void SetAlliesActive(bool bActive) { bAlliesActive = bActive; }

	// --- Depot ---

	// By UWeaponDefinition::Ammo, here and below.
	int32 GetAmmo(FName Kind) const { return Ammo.FindRef(Kind); }

	const TMap<FName, int32>& GetAmmo() const { return Ammo; }

	int32 GetMaterial() const { return Material; }

	int32 GetSafeguards() const { return Safeguards; }

	// Takes up to Count and says how many it gave.
	int32 TakeAmmo(FName Kind, int32 Count);

	void SpendMaterial(int32 Count);

	bool UseSafeguard();

	// Beside the depot, with one left there and none on.
	bool CanTakeSafeguard(const UNightSurvivorComponent& Person) const;

	void SetDepot(const TMap<FName, int32>& InAmmo, int32 InMaterial, int32 InSafeguards);

	// --- Shots and defences ---

	// What a shot this way meets first, a zombie or a wall, or where its range ends.
	FVector FindAimPoint(const FVector& Origin, const FVector& Direction, float Range) const;

	// One pellet through the world. Returns how many bodies it hit.
	int32 FireRay(const FVector& Origin, const FVector& Direction, const FVector& Muzzle, const UWeaponDefinition& Weapon, bool bTracer, UNightSurvivorComponent* By = nullptr);

	// Whether nothing solid stands between two points.
	bool HasLineOfFire(const FVector& From, const FVector& To) const;

	ANightTurret* FindTurretInReach(const FVector& Feet) const;

	ANightExplosive* FindDetonatorInReach(const FVector& Feet) const;

	// --- End ---

	bool IsOver() const { return Report.Outcome != ENightOutcome::None; }

	FNightReport& GetReport() { return Report; }

	const FNightReport& GetReport() const { return Report; }

	FRandomStream& GetRandom() { return Random; }

	const FNightCommandLine& GetCommandLine() const { return CommandLine; }

	FOnNightPerson OnHelpless;

	FOnNightPerson OnPersonDied;

	FOnNightOrderEnded OnOrderEnded;

	FOnNightOver OnOver;

protected:

	// What the night begins with. By itself: the three of UNightConfig, one at
	// each post, and everything whole.
	virtual FNightSetup MakeSetup() const;

	// With this instead of what the night by itself begins with.
	void Prepare(FNightSetup& Made, const FNightPrep& Prep) const;

	// The level is gathered and nobody is in it yet.
	virtual void DressLevel() {}

private:

	// Whoever is due becomes one of them, after a warning.
	void UpdateTurning(float DeltaSeconds);

	void GatherLevel();

	// A barrier fell or was raised: what is open now, and every zombie thinks
	// again.
	void UpdateBreaches();

	void SpawnSurvivors();

	void UpdateWaves(float DeltaSeconds);

	void BeginWave();

	void SpawnNext();

	void CheckEnd();

	void EndNight(ENightOutcome Outcome);

	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UNightConfig> ConfigAsset;

	UPROPERTY(Transient) TObjectPtr<UNightConfig> Config;

	UPROPERTY(Transient) TObjectPtr<ANightShelter> Shelter;

	UPROPERTY(Transient) TObjectPtr<ANightSky> Sky;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightBarrier>> Perimeter;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightBarrier>> PostBarriers;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightPost>> Posts;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightArrival>> Arrivals;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightExplosive>> Explosives;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightTurret>> Turrets;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightTrap>> Traps;

	UPROPERTY(Transient) TObjectPtr<ANightDepot> Depot;

	bool bPerimeterBreached = false;

	bool bPostBreached = false;

	// Share of the horde dead at which whoever is due begins to turn.
	float TurnAtShare = 1.0f;

	float InsistShare = 0.0f;

	UPROPERTY(Transient) TArray<TObjectPtr<ANightZombie>> Zombies;

	UPROPERTY(Transient) TArray<TObjectPtr<UNightSurvivorComponent>> Survivors;

	FNightCommandLine CommandLine;

	UPROPERTY(Transient) FNightSetup Setup;

	FNightReport Report;

	// How long each post that stands has had nobody at it since the first one
	// fell.
	void UpdateQuiet(float DeltaSeconds);

	TArray<float> Quiet;

	// Real milliseconds of every frame of the night.
	TArray<float> FrameMs;

	double LastFrameAt = 0.0;

	FRandomStream Random;

	TArray<ENightZombieType> Queue;

	TArray<int32> WaveSides;

	// All of tonight's.
	TArray<FNightWave> Waves;

	int32 WaveIndex = INDEX_NONE;

	float WaveTimer = 0.0f;

	// Real seconds since the night was over, before the program quits.
	float QuitIn = -1.0f;

	TMap<FName, int32> Ammo;

	int32 Material = 0;

	int32 Safeguards = 0;

	bool bLull = true;

	bool bWaves = true;

	bool bAlliesActive = true;
};
