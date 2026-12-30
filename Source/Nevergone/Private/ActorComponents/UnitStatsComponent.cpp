// Copyright Xyzto Works

#include "ActorComponents/UnitStatsComponent.h"

#include "Data/ActorSaveData.h"
#include "GameInstance/SaveKeys.h"

UUnitStatsComponent::UUnitStatsComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

// ---------------------------------------------------------------------------
// Save / Load
// ---------------------------------------------------------------------------

void UUnitStatsComponent::WriteSaveData_Implementation(FActorSaveData& OutData) const
{
    FSavePayload Payload;
    FMemoryWriter Writer(Payload.Data, true);
    FArchive& Ar = Writer;

    FUnitAttributes TempAttrs = Attributes;
    FUnitAttributes TempBonuses = TemporaryAttributeBonuses;

    Ar << TempAttrs.Constitution;
    Ar << TempAttrs.Strength;
    Ar << TempAttrs.Dexterity;
    Ar << TempAttrs.Knowledge;
    Ar << TempAttrs.Focus;
    Ar << TempAttrs.Technique;
    Ar << TempAttrs.Evasiveness;
    Ar << TempAttrs.Speed;
    Ar << TempBonuses.Constitution;
    Ar << TempBonuses.Strength;
    Ar << TempBonuses.Dexterity;
    Ar << TempBonuses.Knowledge;
    Ar << TempBonuses.Focus;
    Ar << TempBonuses.Technique;
    Ar << TempBonuses.Evasiveness;
    Ar << TempBonuses.Speed;

    OutData.CustomDataMap.Add(SaveKeys::UnitStats, MoveTemp(Payload));
}

void UUnitStatsComponent::ReadSaveData_Implementation(const FActorSaveData& InData)
{
    const FSavePayload* Payload = InData.CustomDataMap.Find(SaveKeys::UnitStats);
    if (!Payload)
    {
        return;
    }

    FMemoryReader Reader(Payload->Data, true);
    FArchive& Ar = Reader;

    Ar << Attributes.Constitution;
    Ar << Attributes.Strength;
    Ar << Attributes.Dexterity;
    Ar << Attributes.Knowledge;
    Ar << Attributes.Focus;
    Ar << Attributes.Technique;
    Ar << Attributes.Evasiveness;
    Ar << Attributes.Speed;

    Ar << TemporaryAttributeBonuses.Constitution;
    Ar << TemporaryAttributeBonuses.Strength;
    Ar << TemporaryAttributeBonuses.Dexterity;
    Ar << TemporaryAttributeBonuses.Knowledge;
    Ar << TemporaryAttributeBonuses.Focus;
    Ar << TemporaryAttributeBonuses.Technique;
    Ar << TemporaryAttributeBonuses.Evasiveness;
    Ar << TemporaryAttributeBonuses.Speed;
}
