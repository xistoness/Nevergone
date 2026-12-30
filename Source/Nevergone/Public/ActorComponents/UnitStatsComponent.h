// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/UnitAttributeTypes.h"
#include "UnitStatsComponent.generated.h"

// The attributes of a survivor on an excursion, in excursion points: twice
// the points of the campaign (FCycleNumbers::ExcursionAttributeScale). The
// defaults are the average survivor, for a level opened by itself.
USTRUCT(BlueprintType)
struct FUnitAttributes
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 Strength = 4;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 Dexterity = 4;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 Intelligence = 4;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 Skill = 4;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 Resistance = 4;
};

// GetAttributeValue — defined here (after FUnitAttributes) so the body can
// reference struct fields. EUnitAttribute is declared in UnitAttributeTypes.h.
inline int32 GetAttributeValue(const FUnitAttributes& Attrs, EUnitAttribute Attr)
{
    switch (Attr)
    {
    case EUnitAttribute::Strength:      return Attrs.Strength;
    case EUnitAttribute::Dexterity:     return Attrs.Dexterity;
    case EUnitAttribute::Intelligence:  return Attrs.Intelligence;
    case EUnitAttribute::Skill:         return Attrs.Skill;
    case EUnitAttribute::Resistance:    return Attrs.Resistance;
    default:                            return 0;
    }
}

// Who the body is: the attributes CycleExcursionLink::ApplySurvivor writes
// and the capture, the backpack and the dialogues read.
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class NEVERGONE_API UUnitStatsComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UUnitStatsComponent();

    UPROPERTY()
    FUnitAttributes Attributes;
};
