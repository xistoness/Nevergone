// Copyright Xyzto Works

#include "Building/BuildingTypes.h"

#include "Serialization/ArchiveLoadCompressedProxy.h"
#include "Serialization/ArchiveSaveCompressedProxy.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

int32 FBuildingPlan::FindRoom(const FVector2f& Point) const
{
	return Rooms.IndexOfByPredicate([&Point](const FBuildingRoom& Each)
	{
		return Each.Areas.ContainsByPredicate([&Point](const FBox2f& Area) { return Area.IsInsideOrOn(Point); });
	});
}

TArray<uint8> FBuildingPlan::Pack() const
{
	TArray<uint8> Packed;

	FArchiveSaveCompressedProxy Squeezer(Packed, NAME_Zlib, COMPRESS_BiasSize);
	FObjectAndNameAsStringProxyArchive Archive(Squeezer, false);

	StaticStruct()->SerializeItem(Archive, const_cast<FBuildingPlan*>(this), nullptr);

	Squeezer.Flush();

	return Packed;
}

FBuildingPlan FBuildingPlan::Unpack(const TArray<uint8>& Packed)
{
	FBuildingPlan Plan;

	if (!Packed.IsEmpty())
	{
		FArchiveLoadCompressedProxy Expander(Packed, NAME_Zlib);
		FObjectAndNameAsStringProxyArchive Archive(Expander, true);

		StaticStruct()->SerializeItem(Archive, &Plan, nullptr);
	}

	return Plan;
}
