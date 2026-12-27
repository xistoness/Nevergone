// Copyright Xyzto Works

#include "Types/StrikeRules.h"

EStrikeRefusal StrikeRules::GetRefusal(const FStrikeSituation& Situation)
{
	if (Situation.bInCapture) { return EStrikeRefusal::InCapture; }
	if (Situation.bInputSuspended) { return EStrikeRefusal::InputSuspended; }
	if (Situation.bInCover) { return EStrikeRefusal::InCover; }
	if (Situation.bAiming) { return EStrikeRefusal::Aiming; }
	if (Situation.bRingOpen) { return EStrikeRefusal::RingOpen; }
	if (Situation.bInAir) { return EStrikeRefusal::InAir; }
	if (Situation.bRecovering) { return EStrikeRefusal::Recovering; }
	if (!Situation.bHasItem) { return EStrikeRefusal::NoItem; }
	if (Situation.Stamina < Situation.StaminaCost) { return EStrikeRefusal::NoStamina; }

	return EStrikeRefusal::None;
}

int32 StrikeRules::PickTarget(TConstArrayView<FStrikeCandidate> Candidates, float Reach, float MinFrontDot)
{
	int32 Best = INDEX_NONE;

	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const FStrikeCandidate& Candidate = Candidates[Index];

		if (!Candidate.bCanBeStruck || !Candidate.bLineFree ||
			Candidate.Distance > Reach || Candidate.FrontDot < MinFrontDot)
		{
			continue;
		}

		if (Best == INDEX_NONE || Candidate.Distance < Candidates[Best].Distance)
		{
			Best = Index;
		}
	}

	return Best;
}
