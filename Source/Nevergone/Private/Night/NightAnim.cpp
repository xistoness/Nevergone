// Copyright Xyzto Works

#include "Night/NightAnim.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"

namespace
{
	constexpr float CrossfadeSeconds = 0.18f;

	void SampleTrack(const FNightAnimTrack& Track, FPoseContext& Out)
	{
		FAnimationPoseData Data(Out);

		Track.Sequence->GetAnimationPose(Data, FAnimExtractContext(double(Track.Time), false, {}, Track.bLoop));
	}

	// Pose = Pose blended towards Other by Alpha, for the bones Mask lets by.
	template <typename MaskType>
	void BlendInto(FCompactPose& Pose, const FCompactPose& Other, float Alpha, MaskType&& Mask)
	{
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			const float Weight = Alpha * Mask(Bone);

			if (Weight <= 0.0f)
			{
				continue;
			}

			FTransform Result;

			Result.Blend(Pose[Bone], Other[Bone], Weight);

			Pose[Bone] = Result;
		}
	}
}

void FNightAnimTrack::Advance(float DeltaSeconds)
{
	if (!Sequence)
	{
		return;
	}

	const float Length = Sequence->GetPlayLength();

	Time += DeltaSeconds * Rate;

	Time = bLoop && Length > 0.0f ? FMath::Fmod(Time, Length) : FMath::Min(Time, Length);
}

// --- Zombie ---

void UNightZombieAnimInstance::AddReferencedObjects(UObject* Object, FReferenceCollector& Collector)
{
	UNightZombieAnimInstance* This = CastChecked<UNightZombieAnimInstance>(Object);

	Collector.AddReferencedObject(This->Current.Sequence);
	Collector.AddReferencedObject(This->Previous.Sequence);

	Super::AddReferencedObjects(Object, Collector);
}

void UNightZombieAnimInstance::Play(UAnimSequence* Sequence, bool bLoop, float Rate, bool bRestart, float StartTime)
{
	if (!Sequence)
	{
		return;
	}

	if (Current.Sequence == Sequence && !bRestart)
	{
		Current.Rate = Rate;

		return;
	}

	Previous = Current;

	Blend = Previous.Sequence ? 0.0f : 1.0f;

	Current = { Sequence, StartTime, Rate, bLoop };
}

void UNightZombieAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	Current.Advance(DeltaSeconds);
	Previous.Advance(DeltaSeconds);

	Blend = FMath::Min(1.0f, Blend + DeltaSeconds / CrossfadeSeconds);
}

void FNightZombieAnimProxy::PreUpdate(UAnimInstance* Instance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);

	const UNightZombieAnimInstance* Source = CastChecked<UNightZombieAnimInstance>(Instance);

	Current = Source->Current;
	Previous = Source->Previous;
	Blend = Source->Blend;
}

bool FNightZombieAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Current.Sequence)
	{
		Output.ResetToRefPose();

		return true;
	}

	SampleTrack(Current, Output);

	if (Blend < 1.0f && Previous.Sequence)
	{
		FPoseContext Old(Output);

		SampleTrack(Previous, Old);

		BlendInto(Output.Pose, Old.Pose, 1.0f - Blend, [](FCompactPoseBoneIndex) { return 1.0f; });
	}

	Output.Pose.NormalizeRotations();

	return true;
}

// --- Survivor ---

void UNightSurvivorAnimInstance::AddReferencedObjects(UObject* Object, FReferenceCollector& Collector)
{
	UNightSurvivorAnimInstance* This = CastChecked<UNightSurvivorAnimInstance>(Object);

	Collector.AddReferencedObject(This->Upper.Sequence);
	Collector.AddReferencedObject(This->UpperPrevious.Sequence);
	Collector.AddReferencedObject(This->Full.Sequence);

	Super::AddReferencedObjects(Object, Collector);
}

void UNightSurvivorAnimInstance::PlayUpper(UAnimSequence* Sequence, bool bLoop, float Rate, bool bRestart)
{
	if (!Sequence || (Upper.Sequence == Sequence && !bRestart))
	{
		return;
	}

	UpperPrevious = Upper;

	UpperBlend = UpperPrevious.Sequence ? 0.0f : 1.0f;

	Upper = { Sequence, 0.0f, Rate, bLoop };
}

void UNightSurvivorAnimInstance::PlayFull(UAnimSequence* Sequence, bool bLoop, float Rate)
{
	if (Sequence && (Full.Sequence != Sequence || !bFull))
	{
		Full = { Sequence, 0.0f, Rate, bLoop };
	}

	bFull = Sequence != nullptr;
}

void UNightSurvivorAnimInstance::SetLeftHand(const TOptional<FTransform>& Where)
{
	bLeftHand = Where.IsSet();

	if (bLeftHand)
	{
		LeftHand = *Where;
	}
}

void UNightSurvivorAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	Upper.Advance(DeltaSeconds);
	UpperPrevious.Advance(DeltaSeconds);
	Full.Advance(DeltaSeconds);

	UpperBlend = FMath::Min(1.0f, UpperBlend + DeltaSeconds / CrossfadeSeconds);

	UpperAlpha = FMath::FInterpConstantTo(UpperAlpha, bUpper ? 1.0f : 0.0f, DeltaSeconds, 6.0f);
	LeftHandAlpha = FMath::FInterpConstantTo(LeftHandAlpha, bLeftHand ? 1.0f : 0.0f, DeltaSeconds, 6.0f);
	FullAlpha = FMath::FInterpConstantTo(FullAlpha, bFull ? 1.0f : 0.0f, DeltaSeconds, 6.0f);
}

void FNightSurvivorAnimProxy::PreUpdate(UAnimInstance* Instance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);

	const UNightSurvivorAnimInstance* Source = CastChecked<UNightSurvivorAnimInstance>(Instance);

	Upper = Source->Upper;
	UpperPrevious = Source->UpperPrevious;
	UpperBlend = Source->UpperBlend;
	UpperAlpha = Source->UpperAlpha;
	Full = Source->Full;
	FullAlpha = Source->FullAlpha;
	AimPitch = Source->AimPitch;
	AimYaw = Source->AimYaw;
	LeftHand = Source->LeftHand;
	LeftHandAlpha = Source->LeftHandAlpha;
}

void FNightSurvivorAnimProxy::ReachWithLeft(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();

	const auto Bone = [&Bones](const TCHAR* Name)
	{
		const int32 Mesh = Bones.GetPoseBoneIndexForBoneName(Name);

		return Mesh != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh)) : FCompactPoseBoneIndex(INDEX_NONE);
	};

	const FCompactPoseBoneIndex Right = Bone(TEXT("hand_r"));
	const FCompactPoseBoneIndex Left = Bone(TEXT("hand_l"));

	if (Right == INDEX_NONE || Left == INDEX_NONE)
	{
		return;
	}

	const FCompactPoseBoneIndex Elbow = Bones.GetParentBoneIndex(Left);
	const FCompactPoseBoneIndex Arm = Bones.GetParentBoneIndex(Elbow);

	FCSPose<FCompactPose> Whole;

	Whole.InitPose(Output.Pose);

	FTransform UpperArm = Whole.GetComponentSpaceTransform(Arm);
	FTransform LowerArm = Whole.GetComponentSpaceTransform(Elbow);
	FTransform Hand = Whole.GetComponentSpaceTransform(Left);

	const FTransform Held = LeftHand * Whole.GetComponentSpaceTransform(Right);
	const float Share = LeftHandAlpha * UpperAlpha;

	const FVector Goal = FMath::Lerp(Hand.GetLocation(), Held.GetLocation(), Share);

	// The elbow keeps to the side the animation has it on.
	AnimationCore::SolveTwoBoneIK(UpperArm, LowerArm, Hand, LowerArm.GetLocation(), Goal, false, 1.0, 1.0);

	// The palm on the weapon, however the arm comes to it.
	Hand.SetRotation(FQuat::Slerp(Hand.GetRotation(), Held.GetRotation(), Share));

	Output.Pose[Arm] = UpperArm.GetRelativeTransform(Whole.GetComponentSpaceTransform(Bones.GetParentBoneIndex(Arm)));
	Output.Pose[Elbow] = LowerArm.GetRelativeTransform(UpperArm);
	Output.Pose[Left] = Hand.GetRelativeTransform(LowerArm);
}

bool FNightSurvivorAnimProxy::Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode)
{
	// The exploration's own graph first.
	EvaluateAnimationNode_WithRoot(Output, InRootNode);

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();

	const int32 SpineMesh = Bones.GetPoseBoneIndexForBoneName(TEXT("spine_01"));

	const FCompactPoseBoneIndex Spine = SpineMesh != INDEX_NONE
		? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineMesh)) : FCompactPoseBoneIndex(INDEX_NONE);

	if (UpperAlpha > 0.0f && Upper.Sequence && Spine != INDEX_NONE)
	{
		FPoseContext Hold(Output);

		SampleTrack(Upper, Hold);

		if (UpperBlend < 1.0f && UpperPrevious.Sequence)
		{
			FPoseContext Old(Output);

			SampleTrack(UpperPrevious, Old);

			BlendInto(Hold.Pose, Old.Pose, 1.0f - UpperBlend, [](FCompactPoseBoneIndex) { return 1.0f; });
		}

		// Component rotation of a bone's parent, for both poses.
		auto ParentRotation = [&](const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
		{
			FQuat Rotation = FQuat::Identity;

			for (FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone); Parent != INDEX_NONE; Parent = Bones.GetParentBoneIndex(Parent))
			{
				Rotation = Pose[Parent].GetRotation() * Rotation;
			}

			return Rotation;
		};

		// The torso keeps the direction the weapon's pose gives it, whatever
		// the legs do to the pelvis, and leans with the aim. The mesh's right
		// is -X and it looks along +Y.
		const FQuat Lean = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(AimPitch))
			* FQuat(FVector::UpVector, FMath::DegreesToRadians(AimYaw));

		const FQuat Wanted = Lean * ParentRotation(Hold.Pose, Spine) * Hold.Pose[Spine].GetRotation();

		Hold.Pose[Spine].SetRotation(ParentRotation(Output.Pose, Spine).Inverse() * Wanted);

		TArray<bool, TInlineAllocator<256>> bUpperBody;

		bUpperBody.SetNumZeroed(Output.Pose.GetNumBones());

		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone);

			bUpperBody[Bone.GetInt()] = Bone == Spine || (Parent != INDEX_NONE && bUpperBody[Parent.GetInt()]);
		}

		BlendInto(Output.Pose, Hold.Pose, UpperAlpha, [&](FCompactPoseBoneIndex Bone) { return bUpperBody[Bone.GetInt()] ? 1.0f : 0.0f; });
	}

	if (UpperAlpha * LeftHandAlpha > 0.0f)
	{
		ReachWithLeft(Output);
	}

	if (FullAlpha > 0.0f && Full.Sequence)
	{
		FPoseContext Whole(Output);

		SampleTrack(Full, Whole);

		BlendInto(Output.Pose, Whole.Pose, FullAlpha, [](FCompactPoseBoneIndex) { return 1.0f; });
	}

	Output.Pose.NormalizeRotations();

	return true;
}
