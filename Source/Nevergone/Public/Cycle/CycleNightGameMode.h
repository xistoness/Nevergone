// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightGameMode.h"
#include "CycleNightGameMode.generated.h"

// ---------------------------------------------------------------------------
// ACycleNightGameMode
//
// The night of a campaign: the same night, begun with what the campaign has
// and handing back what is left of it. Without a campaign running it is the
// night by itself.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ACycleNightGameMode : public ANightGameMode
{
	GENERATED_BODY()

public:

	virtual void Tick(float DeltaSeconds) override;

	// On to the dawn.
	virtual void RestartNight() override;

	virtual FText GetConfirmText() const override;

protected:

	virtual FNightSetup MakeSetup() const override;
	virtual void DressLevel() override;

private:

	// The result goes to the campaign, which saves it, as soon as the night is
	// over: quitting on its screen undoes nothing.
	void HandBack();

	bool bHandedBack = false;
};
