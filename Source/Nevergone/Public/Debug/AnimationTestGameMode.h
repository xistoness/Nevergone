// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Night/NightScenes.h"
#include "AnimationTestGameMode.generated.h"

class ACameraActor;
class ASkeletalMeshActor;
class UAnimSequence;
class USkeletalMesh;

// ---------------------------------------------------------------------------
// FAnimationTestEntry
// ---------------------------------------------------------------------------

// One animation, on the body being tested and on the one it is compared with.
USTRUCT(BlueprintType)
struct NEVERGONE_API FAnimationTestEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	TObjectPtr<UAnimSequence> Animation;

	// What the other body plays; nothing: the same.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	TObjectPtr<UAnimSequence> Other;

	// The bodies go where the animation's root goes, instead of staying.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	bool bTravels = false;

	// Stays on the last frame for a moment before it starts again.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry")
	bool bHolds = false;

	// How far in front the other stands, face to face, in cm; zero: at its side.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Entry", meta=(ClampMin="0.0"))
	float Facing = 0.0f;
};

// ---------------------------------------------------------------------------
// UAnimationTestList
// ---------------------------------------------------------------------------

UCLASS(BlueprintType)
class NEVERGONE_API UAnimationTestList : public UDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	TObjectPtr<USkeletalMesh> Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	TObjectPtr<USkeletalMesh> OtherBody;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="List")
	TArray<FAnimationTestEntry> Entries;
};

// ---------------------------------------------------------------------------
// AAnimationTestGameMode
// ---------------------------------------------------------------------------

// Two bodies side by side playing the same animations at the same time, one
// after the other (jogar-animacoes.bat). Not part of the game.
UCLASS()
class NEVERGONE_API AAnimationTestGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AAnimationTestGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// Another animation of the list, from its start.
	void Step(int32 By);

	// Three moments of each animation, from the front and from the side.
	void BuildFrames(TArray<FNightFrame>& OutFrames);

	FString Describe() const;

protected:

	UPROPERTY(EditDefaultsOnly, Category="Animation Test")
	TSoftObjectPtr<UAnimationTestList> ListAsset;

private:

	void Pose();
	void TurnCamera(float DeltaTime);

	UPROPERTY()
	TObjectPtr<UAnimationTestList> List;

	UPROPERTY()
	TObjectPtr<ASkeletalMeshActor> Body;

	UPROPERTY()
	TObjectPtr<ASkeletalMeshActor> OtherBody;

	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;

	int32 Index = 0;

	float Seconds = 0.0f;

	float CameraYaw = 0.0f;
	float CameraDistance = 320.0f;

	bool bPaused = false;
	bool bCameraStill = false;
};

// ---------------------------------------------------------------------------
// AAnimationTestHUD
// ---------------------------------------------------------------------------

UCLASS()
class NEVERGONE_API AAnimationTestHUD : public AHUD
{
	GENERATED_BODY()

public:

	virtual void DrawHUD() override;
};
