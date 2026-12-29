// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "NightTypes.generated.h"

class USkeletalMesh;
class USoundBase;

UENUM(BlueprintType)
enum class ENightZombieType : uint8
{
	// Goes for the nearest barrier, and grabs whoever is exposed. Some go on at
	// the posts that stand after another one fell (UNightConfig::InsistShare).
	Common,

	// Tough and slow. Ignores people and tears down the post it chose, then goes
	// in by it after them.
	Brute,

	// Jumps every barrier, a manned post's before any other.
	Leaper,
};

UENUM(BlueprintType)
enum class ENightWeapon : uint8
{
	Pistol,

	Shotgun,

	// The fixed gun of a post. Never carried.
	Turret,
};

UENUM(BlueprintType)
enum class ENightProfile : uint8
{
	Strength,

	Dexterity,

	Skill,
};

UENUM(BlueprintType)
enum class ENightOrder : uint8
{
	None,

	Focus,

	Repair,

	Move,

	Trigger,
};

// How an order is over.
UENUM(BlueprintType)
enum class ENightOrderEnd : uint8
{
	Done,

	// Given up for another, or for whoever took it being held or taken over.
	Cancelled,

	// It turned out there was no way.
	Impossible,
};

UENUM(BlueprintType)
enum class ENightBarrierKind : uint8
{
	// A stretch of the outer line. Once down it stays down for the night.
	Perimeter,

	// What stands between a post and the yard. Can be raised again.
	Post,
};

// What a charge going off does to a person.
UENUM(BlueprintType)
enum class ENightBlast : uint8
{
	None,

	Down,

	Killed,
};

// Where a point is, for the rule of who is exposed.
UENUM(BlueprintType)
enum class ENightZone : uint8
{
	Outside,

	Yard,

	Interior,
};

UENUM(BlueprintType)
enum class ENightGrabEnd : uint8
{
	// The safeguard broke instead of the person.
	Safeguard,

	// Somebody killed the attacker in time.
	Rescued,

	Bitten,

	Killed,
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FNightWeaponSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) float Damage = 34.0f;

	UPROPERTY(EditAnywhere) int32 Pellets = 1;

	UPROPERTY(EditAnywhere) float HeadMultiplier = 3.0f;

	// How much of the damage a brute takes from this weapon.
	UPROPERTY(EditAnywhere) float BruteMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float HipSpread = 2.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float AimSpread = 0.4f;

	UPROPERTY(EditAnywhere) float ShotsPerSecond = 4.0f;

	UPROPERTY(EditAnywhere) int32 Magazine = 12;

	UPROPERTY(EditAnywhere, meta = (Units = "s")) float ReloadSeconds = 1.6f;

	// Pitch the view climbs per shot.
	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float Recoil = 0.6f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float Range = 6000.0f;

	// Past this distance the damage falls, down to a quarter at Range.
	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float FalloffStart = 3000.0f;

	// How far a hit pushes a common zombie back.
	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float Push = 0.0f;

	// How many bodies one pellet goes through.
	UPROPERTY(EditAnywhere) int32 MaxTargets = 1;

	// The trigger can be held.
	UPROPERTY(EditAnywhere) bool bAutomatic = false;

	// Never runs dry. False: rounds come from the shared depot.
	UPROPERTY(EditAnywhere) bool bInfiniteAmmo = true;

	UPROPERTY(EditAnywhere) TObjectPtr<USoundBase> FireSound;

	UPROPERTY(EditAnywhere) TObjectPtr<USoundBase> ReloadSound;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FNightZombieSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) float Health = 100.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm/s")) float Speed = 330.0f;

	// Random share added to or taken from the speed of each one.
	UPROPERTY(EditAnywhere) float SpeedVariation = 0.15f;

	UPROPERTY(EditAnywhere) float BarrierDamage = 12.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "s")) float AttackInterval = 1.4f;

	UPROPERTY(EditAnywhere) bool bGrabs = true;

	UPROPERTY(EditAnywhere) FVector MeshScale = FVector::OneVector;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float Radius = 34.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float HalfHeight = 88.0f;

	// Height of the head above the feet, to tell a headshot.
	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float HeadHeight = 160.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float HeadForward = 18.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "cm")) float HeadRadius = 15.0f;

	// Whether a hit stops it for a moment.
	UPROPERTY(EditAnywhere) bool bStaggers = true;

	// Pitch of its voice.
	UPROPERTY(EditAnywhere) float VoicePitch = 1.0f;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FNightProfileSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FText Name;

	UPROPERTY(EditAnywhere) FText Trait;

	UPROPERTY(EditAnywhere) TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere) float RecoilScale = 1.0f;

	UPROPERTY(EditAnywhere) float RepairSpeed = 1.0f;

	UPROPERTY(EditAnywhere) float ReloadSpeed = 1.0f;

	UPROPERTY(EditAnywhere) float MoveSpeed = 1.0f;

	UPROPERTY(EditAnywhere) float Stamina = 110.0f;

	// Aim error while an ally, in degrees.
	UPROPERTY(EditAnywhere, meta = (Units = "deg")) float AllySpread = 2.6f;

	// How many times worse an ally shoots on its feet's way somewhere.
	UPROPERTY(EditAnywhere) float WalkSpreadScale = 1.9f;

	// The least an ally stays at one spot of its post before a better one.
	UPROPERTY(EditAnywhere, meta = (Units = "s")) float SpotSeconds = 4.5f;

	UPROPERTY(EditAnywhere) float TurretSpreadScale = 1.0f;

	// Share of the fixed gun's climb towards overheating under fire: at half,
	// it takes twice as long to get there.
	UPROPERTY(EditAnywhere) float TurretHeatClimb = 1.0f;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FNightWave
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Common = 8;

	UPROPERTY(EditAnywhere) int32 Brute = 0;

	UPROPERTY(EditAnywhere) int32 Leaper = 0;

	// How many times two of the leapers come together.
	UPROPERTY(EditAnywhere) int32 LeaperPairs = 0;

	UPROPERTY(EditAnywhere, meta = (Units = "s")) float SpawnInterval = 3.0f;

	// From its last zombie to the next wave.
	UPROPERTY(EditAnywhere, meta = (Units = "s")) float LullSeconds = 0.0f;

	// How many sides it comes from at once.
	UPROPERTY(EditAnywhere) int32 Sides = 1;

	int32 Total() const { return Common + Brute + Leaper; }
};

// How the nights grow the longer a group stays in the same city. What says
// "a night" is added once for each one after the first.
USTRUCT(BlueprintType)
struct NEVERGONE_API FNightGrowth
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) float Waves = 4.0f;

	UPROPERTY(EditAnywhere) float WavesANight = 1.0f;

	// Between two waves there is a lull: more waves than this only make a
	// night longer, once it takes all it may.
	UPROPERTY(EditAnywhere) int32 MostWaves = 11;

	// Night by night, and so many more for each one past the end of the list.
	// The second is still a light one: the pressure tightens from the third on.
	UPROPERTY(EditAnywhere) TArray<int32> Zombies = { 48, 54, 86, 126, 136, 230, 198, 198 };

	UPROPERTY(EditAnywhere) int32 ZombiesANight = 6;

	// Share of the zombies that are of each special kind. The first night has
	// no brutes: people meet one new thing at a time.
	UPROPERTY(EditAnywhere) float BruteShare = 0.0f;

	UPROPERTY(EditAnywhere) float BruteShareANight = 0.0167f;

	// Night by night, as every list here: past its end, the last one.
	UPROPERTY(EditAnywhere) TArray<float> LeaperShares = { 0.04f, 0.05f, 0.10f, 0.13f, 0.16f, 0.18f, 0.2f, 0.2f };

	// From this night on some of the leapers come two at a time, in the middle
	// of a wave: this share of them.
	UPROPERTY(EditAnywhere) int32 LeaperPairsFrom = 3;

	UPROPERTY(EditAnywhere) float LeaperPairShare = 0.5f;

	// No kind of special zombie is ever more than this.
	UPROPERTY(EditAnywhere) float MostShare = 0.2f;

	// Sides attacked at once at the worst of the night.
	UPROPERTY(EditAnywhere) float Sides = 2.0f;

	UPROPERTY(EditAnywhere) float SidesANight = 0.5f;

	// Seconds between two zombies: when the night begins, and at its worst.
	// These set how long a night takes. A longer night has room for more of them.
	UPROPERTY(EditAnywhere) TArray<float> Intervals = { 3.4f, 3.4f, 3.2f, 3.2f, 3.6f, 2.62f, 3.0f, 3.0f };

	UPROPERTY(EditAnywhere) TArray<float> WorstIntervals = { 2.4f, 2.3f, 1.9f, 1.85f, 2.8f, 1.6f, 2.08f, 2.08f };

	// Past the end of those lists, so much of the last one for each night: more
	// of them in the same time, because no night should take longer than this.
	UPROPERTY(EditAnywhere) float IntervalANight = 0.97f;

	// A breather after the first wave, and after the worst one. None: a wave
	// begins as soon as the one before is all out.
	UPROPERTY(EditAnywhere, meta = (Units = "s")) float Lull = 0.0f;

	UPROPERTY(EditAnywhere, meta = (Units = "s")) float WorstLull = 0.0f;

	// The last ones come one here and one there, already in the light.
	UPROPERTY(EditAnywhere) float LastShare = 0.07f;

	UPROPERTY(EditAnywhere, meta = (Units = "s")) float LastInterval = 6.0f;
};

// One person of the night, before it begins.
USTRUCT()
struct NEVERGONE_API FNightPerson
{
	GENERATED_BODY()

	// Whoever sent them knows them by this. 0 for the night by itself.
	UPROPERTY() int32 Id = 0;

	UPROPERTY() ENightProfile Profile = ENightProfile::Strength;

	// Theirs alone: the profile's numbers, or better or worse ones.
	UPROPERTY() FNightProfileSpec Spec;

	// The name of the post's actor. None takes the first free one.
	UPROPERTY() FName Post;

	// Holds no post: goes wherever the pressure is.
	UPROPERTY() bool bPatrol = false;

	UPROPERTY() bool bShotgun = true;

	// Wears a safeguard, which breaks on the first grab.
	UPROPERTY() bool bSafeguard = false;

	UPROPERTY() bool bBitten = false;

	// Will not last the night: becomes one of them, among the others.
	UPROPERTY() bool bTurns = false;
};

// ---------------------------------------------------------------------------
// FNightPrep
//
// What a group has on the eve of a night, for a night opened by itself.
// ---------------------------------------------------------------------------
USTRUCT(BlueprintType)
struct NEVERGONE_API FNightPrep
{
	GENERATED_BODY()

	// From this night on.
	UPROPERTY(EditAnywhere) int32 Night = 1;

	// The three of the profiles first, then people good at nothing.
	UPROPERTY(EditAnywhere) int32 People = 3;

	UPROPERTY(EditAnywhere) int32 Shotguns = 3;

	UPROPERTY(EditAnywhere) int32 Shells = 0;

	UPROPERTY(EditAnywhere) int32 Material = 0;

	// Worn, and then in the depot.
	UPROPERTY(EditAnywhere) int32 Safeguards = 0;

	// Share of their health the barriers begin with.
	UPROPERTY(EditAnywhere) float Posts = 1.0f;

	UPROPERTY(EditAnywhere) float Perimeter = 1.0f;

	// The actors of the traps and charges that are mounted.
	UPROPERTY(EditAnywhere) TArray<FName> Defences;
};

// ---------------------------------------------------------------------------
// FNightSetup
//
// What a night begins with. The night by itself makes one out of UNightConfig;
// a campaign makes its own (ANightGameMode::MakeSetup).
// ---------------------------------------------------------------------------
USTRUCT()
struct NEVERGONE_API FNightSetup
{
	GENERATED_BODY()

	UPROPERTY() int32 Night = 1;

	UPROPERTY() TArray<FNightPerson> People;

	UPROPERTY() int32 Shells = 0;

	UPROPERTY() int32 Material = 0;

	UPROPERTY() int32 Safeguards = 0;

	// Share of its health each barrier begins with, by the actor's name. Whole
	// when it is not here.
	UPROPERTY() TMap<FName, float> Barriers;

	// With this on, only the traps and charges listed are there, each with that
	// many uses.
	UPROPERTY() bool bChosenDefences = false;

	UPROPERTY() TMap<FName, int32> Defences;

	UPROPERTY() bool bWaves = true;
};
