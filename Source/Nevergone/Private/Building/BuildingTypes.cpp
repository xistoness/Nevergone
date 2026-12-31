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

bool FBuildingPlan::IsAtTheWayIn(const FVector3f& Point) const
{
	constexpr float Close = 1000.0f;

	const int32 First = FindRoom(FVector2f(Start.X, Start.Y));

	return FVector3f::Dist2D(Point, Start) < Close || (First != INDEX_NONE && FindRoom(FVector2f(Point.X, Point.Y)) == First);
}

TArray<uint8> FBuildingPlan::Pack() const
{
	return BuildingBytes::Pack(*StaticStruct(), this);
}

FBuildingPlan FBuildingPlan::Unpack(const TArray<uint8>& Packed)
{
	FBuildingPlan Plan;

	BuildingBytes::Unpack(*StaticStruct(), &Plan, Packed);

	return Plan;
}

TArray<uint8> BuildingBytes::Pack(const UScriptStruct& Type, const void* Value)
{
	TArray<uint8> Packed;

	FArchiveSaveCompressedProxy Squeezer(Packed, NAME_Zlib, COMPRESS_BiasSize);
	FObjectAndNameAsStringProxyArchive Archive(Squeezer, false);

	const_cast<UScriptStruct&>(Type).SerializeItem(Archive, const_cast<void*>(Value), nullptr);

	Squeezer.Flush();

	return Packed;
}

void BuildingBytes::Unpack(const UScriptStruct& Type, void* Value, const TArray<uint8>& Packed)
{
	if (!Packed.IsEmpty())
	{
		FArchiveLoadCompressedProxy Expander(Packed, NAME_Zlib);
		FObjectAndNameAsStringProxyArchive Archive(Expander, true);

		const_cast<UScriptStruct&>(Type).SerializeItem(Archive, Value, nullptr);
	}
}
