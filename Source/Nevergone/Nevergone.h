// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/** Main log category used across the project */
NEVERGONE_API DECLARE_LOG_CATEGORY_EXTERN(LogNevergone, Log, All);

// ---------------------------------------------------------------------------
// Native Gameplay Tags
// They are available project-wide and guaranteed to exist
// before any CDO or static initializer calls RequestGameplayTag().
// ---------------------------------------------------------------------------

// Noise categories. Forwarded to AI hearing as the stimulus tag.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_Footstep)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_Door)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_PropFall)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_Distraction)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_Panting)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_CoverEntry)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_Strike)
// Place noises: heard whoever made them, they point enemies at a place.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_Scream)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_DoorKnock)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_DoorBreak)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Noise_Device)

// Item roles
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Item_Safeguard)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Item_Distraction)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Item_ScentBait)
