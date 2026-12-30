// Copyright Xyzto Works

#include "Building/BuildingConfig.h"

#include "Actors/Door.h"
#include "Actors/ExcursionExit.h"
#include "Cycle/CycleConfig.h"
#include "Nevergone.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

const UBuildingConfig* UBuildingConfig::Get()
{
	const UBuildingConfig* Config = UCycleConfig::Get()->Building.LoadSynchronous();

	if (!Config)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingConfig] No building config in %s: run Scripts/building/build_data.py"), *GetNameSafe(UCycleConfig::Get()));
	}

	return Config;
}
