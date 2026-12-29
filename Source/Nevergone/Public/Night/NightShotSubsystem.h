// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightScenes.h"
#include "Subsystems/WorldSubsystem.h"
#include "NightShotSubsystem.generated.h"

class ACameraActor;

// ---------------------------------------------------------------------------
// UNightShotSubsystem
//
// Photographs a level for Scripts/shot.sh: with -NightShots=<folder> it waits
// for the level to settle, looks through every camera actor whose tags start
// with "Shot." (and match -NightShotSet, when given), saves one PNG each and
// quits. A set called Scene_<name> is an arranged scene of NightScenes instead.
// With -NightShotSeconds it also looks that long and logs what a frame costs.
// Without the flag it is never created.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UNightShotSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	virtual void Tick(float DeltaTime) override;

	virtual TStatId GetStatId() const override;

	// Seconds before the first photograph: shaders, streaming, navmesh.
	static constexpr float SettleSeconds = 8.0f;

	// Seconds each camera is looked through before its photograph, so that
	// exposure and temporal effects converge.
	static constexpr float PerShotSeconds = 1.5f;

private:

	void Look(const FNightFrame& Frame);

	void Begin();

	// With -NightShotSeconds: what the frames cost while one camera looked.
	void ReportFrames(const FString& Name);

	TArray<float> FrameMs;

	TArray<float> GpuMs;

	double LastFrame = 0.0;

	TArray<FNightFrame> Frames;

	UPROPERTY(Transient) TObjectPtr<ACameraActor> Lens;

	FString Folder;

	int32 Index = INDEX_NONE;

	float Wait = SettleSeconds;

	// How long the current frame has waited for its moment.
	float Waited = 0.0f;

	bool bBegun = false;

	bool bRequested = false;
};
