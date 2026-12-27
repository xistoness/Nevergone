// Copyright Xyzto Works

#include "Types/ItemWearRules.h"

TArray<int32> ItemWearRules::Take(TArray<int32>& StackWear, int32 Count)
{
	const int32 Taken = FMath::Clamp(Count, 0, StackWear.Num());

	TArray<int32> Units(StackWear.GetData(), Taken);

	StackWear.RemoveAt(0, Taken);

	return Units;
}

void ItemWearRules::Give(TArray<int32>& StackWear, const TArray<int32>& Units)
{
	for (const int32 Wear : Units)
	{
		if (Wear > 0)
		{
			StackWear.Add(Wear);
		}
	}

	StackWear.Sort(TGreater<int32>());
}

bool ItemWearRules::Strike(TArray<int32>& StackWear, int32 StrikesToBreak, int32& OutStrikesLeft)
{
	const int32 Wear = (StackWear.IsEmpty() ? 0 : StackWear[0]) + 1;

	OutStrikesLeft = FMath::Max(0, StrikesToBreak - Wear);

	if (!StackWear.IsEmpty())
	{
		StackWear.RemoveAt(0);
	}

	if (OutStrikesLeft == 0)
	{
		return true;
	}

	StackWear.Insert(Wear, 0);

	return false;
}

float ItemWearRules::GetWornFraction(const TArray<int32>& StackWear, int32 StrikesToBreak)
{
	return StackWear.IsEmpty() ? 0.0f : FMath::Clamp(float(StackWear[0]) / FMath::Max(1, StrikesToBreak), 0.0f, 1.0f);
}
