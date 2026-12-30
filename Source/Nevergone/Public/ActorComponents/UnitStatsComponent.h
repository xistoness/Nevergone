// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interfaces/SaveParticipant.h"
#include "Types/UnitAttributeTypes.h"
#include "UnitStatsComponent.generated.h"

// The 8 base attributes distributed by the player on level-up.
// These are persisted and drive concrete stat calculations.
// Equipment bonuses and future modifiers will be separate fields.
USTRUCT(BlueprintType)
struct FUnitAttributes
{
    GENERATED_BODY()

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Constitution = 1;

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Strength = 1;

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Dexterity = 1;

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Knowledge = 1;

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Focus = 1;

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Technique = 1;

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Evasiveness = 1;

    UPROPERTY(SaveGame, EditDefaultsOnly, BlueprintReadOnly)
    int32 Speed = 1;
};

// GetAttributeValue — defined here (after FUnitAttributes) so the body can
// reference struct fields. EUnitAttribute is declared in UnitAttributeTypes.h.
inline int32 GetAttributeValue(const FUnitAttributes& Attrs, EUnitAttribute Attr)
{
    switch (Attr)
    {
    case EUnitAttribute::Constitution:  return Attrs.Constitution;
    case EUnitAttribute::Strength:      return Attrs.Strength;
    case EUnitAttribute::Dexterity:     return Attrs.Dexterity;
    case EUnitAttribute::Knowledge:     return Attrs.Knowledge;
    case EUnitAttribute::Focus:         return Attrs.Focus;
    case EUnitAttribute::Technique:     return Attrs.Technique;
    case EUnitAttribute::Evasiveness:   return Attrs.Evasiveness;
    case EUnitAttribute::Speed:         return Attrs.Speed;
    default:                            return 0;
    }
}

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class NEVERGONE_API UUnitStatsComponent : public UActorComponent, public ISaveParticipant
{
    GENERATED_BODY()

public:
    UUnitStatsComponent();

    // ===== Save =====
    virtual void WriteSaveData_Implementation(FActorSaveData& OutData) const override;
    virtual void ReadSaveData_Implementation(const FActorSaveData& InData) override;

    // The 8 base attributes invested by the player over level-ups.
    UPROPERTY(SaveGame)
    FUnitAttributes Attributes;

    // Attribute bonuses of the worn equipment.
    UPROPERTY(SaveGame)
    FUnitAttributes TemporaryAttributeBonuses;
};
