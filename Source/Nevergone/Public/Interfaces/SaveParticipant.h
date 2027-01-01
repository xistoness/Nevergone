// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SaveParticipant.generated.h"

UINTERFACE(MinimalAPI)
class USaveParticipant : public UInterface
{
	GENERATED_BODY()
};

class NEVERGONE_API ISaveParticipant
{
	GENERATED_BODY()

public:
	// The world is ready and nothing has begun play yet.
	UFUNCTION(BlueprintNativeEvent, Category="Save")
	void OnPostRestore();
};
