// Copyright Xyzto Works

#include "World/FlagsSubsystem.h"

bool UFlagsSubsystem::HasFlag(FName Flag) const
{
    const bool* Value = Flags.Find(Flag);
    return Value && *Value;
}

void UFlagsSubsystem::SetFlag(FName Flag)
{
    UE_LOG(LogTemp, Log, TEXT("[FlagsSubsystem] SetFlag: %s"), *Flag.ToString());
    Flags.Add(Flag, true);
}

void UFlagsSubsystem::ClearFlag(FName Flag)
{
    UE_LOG(LogTemp, Log, TEXT("[FlagsSubsystem] ClearFlag: %s"), *Flag.ToString());
    Flags.Add(Flag, false);
}

void UFlagsSubsystem::Reset()
{
    Flags.Empty();

    UE_LOG(LogTemp, Log, TEXT("[FlagsSubsystem] Reset: all flags cleared."));
}
