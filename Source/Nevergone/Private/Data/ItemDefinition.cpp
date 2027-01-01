// Copyright Xyzto Works

#include "Data/ItemDefinition.h"
#include "Nevergone.h"

bool UItemDefinition::IsThrowable() const
{
	return ItemTags.HasTag(TAG_Item_Distraction) || ItemTags.HasTag(TAG_Item_ScentBait);
}
