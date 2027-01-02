// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "NightReport.generated.h"

// How a night ended. None while it runs.
UENUM(BlueprintType)
enum class ENightOutcome : uint8
{
	None,

	Victory,

	Defeat,
};

// ---------------------------------------------------------------------------
// FNightReport
//
// Everything a finished night says about itself: the result screen shows part
// of it and Scripts/night-check.sh reads the JSON.
// ---------------------------------------------------------------------------
USTRUCT(BlueprintType)
struct NEVERGONE_API FNightReport
{
	GENERATED_BODY()

	UPROPERTY() FString Scenario;

	UPROPERTY() int32 Seed = 0;

	UPROPERTY() int32 Night = 1;

	UPROPERTY() ENightOutcome Outcome = ENightOutcome::None;

	// Game time the night lasted.
	UPROPERTY() float Seconds = 0.0f;

	UPROPERTY() int32 WavesStarted = 0;

	UPROPERTY() int32 WavesTotal = 0;

	UPROPERTY() int32 ZombiesTotal = 0;

	UPROPERTY() int32 KillsCommon = 0;

	UPROPERTY() int32 KillsBrute = 0;

	UPROPERTY() int32 KillsLeaper = 0;

	UPROPERTY() int32 PerimeterLost = 0;

	UPROPERTY() int32 PostBarriersLost = 0;

	UPROPERTY() int32 Grabs = 0;

	UPROPERTY() int32 SafeguardsUsed = 0;

	UPROPERTY() int32 Rescues = 0;

	UPROPERTY() int32 Bites = 0;

	UPROPERTY() int32 Deaths = 0;

	// People a Brute knocked down.
	UPROPERTY() int32 Downs = 0;

	// Times somebody on patrol changed posts.
	UPROPERTY() int32 PatrolMoves = 0;

	// By UWeaponDefinition::Ammo.
	UPROPERTY() TMap<FName, int32> AmmoLeft;

	UPROPERTY() int32 MaterialLeft = 0;

	UPROPERTY() int32 Repairs = 0;

	UPROPERTY() int32 Orders = 0;

	UPROPERTY() int32 TrapKills = 0;

	// Zombies that stepped on one, dead or not.
	UPROPERTY() int32 TrapHits = 0;

	UPROPERTY() int32 ExplosiveKills = 0;

	UPROPERTY() int32 TurretKills = 0;

	// Zombies moved because they stopped getting anywhere.
	UPROPERTY() int32 Repositioned = 0;

	// Brutes that went in after people by the post they were at.
	UPROPERTY() int32 BrutesInside = 0;

	// From the first post lost on: time added up over every post that stands,
	// the part of it with no zombie near or on its way, and the longest a post
	// went without one.
	UPROPERTY() float PostSeconds = 0.0f;

	UPROPERTY() float QuietPostSeconds = 0.0f;

	UPROPERTY() float LongestQuietPost = 0.0f;

	// The longest a zombie went without getting any nearer to its target.
	UPROPERTY() float LongestIdle = 0.0f;

	// The longest an ally with no order was off the ground of its own post,
	// the way there from another one included.
	UPROPERTY() float LongestAllyAway = 0.0f;

	// The longest an ally wanted to walk and did not move.
	UPROPERTY() float LongestAllyStuck = 0.0f;

	// The longest an ally at a fixed gun held its fire with somebody to shoot
	// at, rounds in the belt and the gun cool enough. The first reaction and the
	// time it spends cooling do not count.
	UPROPERTY() float LongestGunSilence = 0.0f;

	// Times an ally went to another spot of its post.
	UPROPERTY() int32 AllySteps = 0;

	UPROPERTY() int32 MaxAlive = 0;

	// Real time per frame, for the night played with rendering.
	UPROPERTY() float FrameMsAverage = 0.0f;

	// Ninety-nine frames in a hundred are faster than this.
	UPROPERTY() float FrameMsP99 = 0.0f;

	int32 Kills() const { return KillsCommon + KillsBrute + KillsLeaper; }

	// Writes the report as JSON. False, with an Error in the log, if it fails.
	bool Save(const FString& Path) const;
};
