// Copyright Xyzto Works

#include "Night/NightReport.h"

#include "Nevergone.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

bool FNightReport::Save(const FString& Path) const
{
	FString Text;

	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, Text) || !FFileHelper::SaveStringToFile(Text, *Path))
	{
		UE_LOG(LogNevergone, Error, TEXT("[NightReport] Could not write %s"), *Path);

		return false;
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightReport] Wrote %s"), *Path);

	return true;
}
