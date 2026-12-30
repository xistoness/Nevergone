// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "UnitAttributeTypes.generated.h"

// ---------------------------------------------------------------------------
// EUnitAttribute
//
// One of the five attributes of a survivor, the same the campaign gives them.
// Defined here (separate from UnitStatsComponent.h) so dialogue condition
// types can reference it without pulling in the full stats component header,
// which would create a circular dependency.
//
// GetAttributeValue(const FUnitAttributes&, EUnitAttribute) is defined inline
// in UnitStatsComponent.h, immediately after FUnitAttributes, because the
// function body requires the struct to be fully defined.
// ---------------------------------------------------------------------------

UENUM(BlueprintType)
enum class EUnitAttribute : uint8
{
    Strength        UMETA(DisplayName = "Strength"),
    Dexterity       UMETA(DisplayName = "Dexterity"),
    Intelligence    UMETA(DisplayName = "Intelligence"),
    Skill           UMETA(DisplayName = "Skill"),
    Resistance      UMETA(DisplayName = "Resistance"),
};
