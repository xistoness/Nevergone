// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Characters/AnimInstances/SurvivorAnimInstance.h"
#include "NightAnim.generated.h"

class UAnimSequence;

// One sequence being played by hand: which, where, how fast.
struct FNightAnimTrack
{
	TObjectPtr<UAnimSequence> Sequence = nullptr;

	float Time = 0.0f;

	float Rate = 1.0f;

	bool bLoop = true;

	void Advance(float DeltaSeconds);
};

// Crossfades between two sequences. No graph, no Blueprint.
USTRUCT()
struct FNightZombieAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FNightZombieAnimProxy() = default;

	explicit FNightZombieAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override;

	virtual bool Evaluate(FPoseContext& Output) override;

	FNightAnimTrack Current;

	FNightAnimTrack Previous;

	float Blend = 1.0f;
};

// The zombies' animation: whoever moves the zombie says what plays.
UCLASS(Transient, NotBlueprintable)
class NEVERGONE_API UNightZombieAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	// The same sequence again only changes the rate, unless bRestart.
	void Play(UAnimSequence* Sequence, bool bLoop, float Rate = 1.0f, bool bRestart = false, float StartTime = 0.0f);

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	FNightAnimTrack Current;

	FNightAnimTrack Previous;

	float Blend = 1.0f;

protected:

	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FNightZombieAnimProxy(this); }

	static void AddReferencedObjects(UObject* Object, FReferenceCollector& Collector);
};

// Adds the weapon to the exploration's own graph: the upper body holds it and
// follows the aim's pitch, over whatever the legs are doing.
USTRUCT()
struct FNightSurvivorAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FNightSurvivorAnimProxy() = default;

	explicit FNightSurvivorAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override;

	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override;

	FNightAnimTrack Upper;

	FNightAnimTrack UpperPrevious;

	float UpperBlend = 1.0f;

	float UpperAlpha = 0.0f;

	FNightAnimTrack Full;

	float FullAlpha = 0.0f;

	float AimPitch = 0.0f;

	float AimYaw = 0.0f;

	// Where the left wrist goes, from the right hand's bone.
	FVector LeftHand = FVector::ZeroVector;

	float LeftHandAlpha = 0.0f;

private:

	void ReachWithLeft(FPoseContext& Output) const;
};

// Parent of ABP_NightSurvivor, a copy of the exploration's AnimBP.
UCLASS()
class NEVERGONE_API UNightSurvivorAnimInstance : public USurvivorAnimInstance
{
	GENERATED_BODY()

public:

	void PlayUpper(UAnimSequence* Sequence, bool bLoop, float Rate = 1.0f, bool bRestart = false);

	void PlayFull(UAnimSequence* Sequence, bool bLoop, float Rate = 1.0f);

	void StopFull() { bFull = false; }

	void SetUpper(bool bOn) { bUpper = bOn; }

	void SetAim(float Pitch, float Yaw) { AimPitch = Pitch; AimYaw = Yaw; }

	// Where the left wrist goes, from the right hand's bone. Unset: where the
	// animation has it.
	void SetLeftHand(const TOptional<FVector>& Where);

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	FNightAnimTrack Upper;

	FNightAnimTrack UpperPrevious;

	FNightAnimTrack Full;

	float UpperBlend = 1.0f;

	float UpperAlpha = 0.0f;

	float FullAlpha = 0.0f;

	float AimPitch = 0.0f;

	float AimYaw = 0.0f;

	FVector LeftHand = FVector::ZeroVector;

	float LeftHandAlpha = 0.0f;

protected:

	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FNightSurvivorAnimProxy(this); }

	static void AddReferencedObjects(UObject* Object, FReferenceCollector& Collector);

private:

	bool bUpper = false;

	bool bLeftHand = false;

	bool bFull = false;
};
