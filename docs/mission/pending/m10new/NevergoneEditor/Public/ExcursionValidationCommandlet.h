// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "ExcursionValidationCommandlet.generated.h"

// ---------------------------------------------------------------------------
// UExcursionValidationCommandlet
//
// Validates the excursion's content without a window and without saving
// anything: -run=NevergoneEditor.ExcursionValidation. Exit code 1 when there
// is an error that is not in UExcursionValidationSettings::KnownFaults.
// Run by Scripts/validate.sh.
// ---------------------------------------------------------------------------
UCLASS()
class UExcursionValidationCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:

	UExcursionValidationCommandlet();

	virtual int32 Main(const FString& Params) override;
};
