// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class UDialogueData;
struct FCycleSurvivor;

// What people say in the shelter: one short conversation for each state they
// can be in, for UDialogueSubsystem to run.
namespace CycleTalk
{
	NEVERGONE_API UDialogueData* Make(UObject* Outer, const FCycleSurvivor& Who);
}
