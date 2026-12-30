// Copyright Epic Games, Inc. All Rights Reserved.

#include "Nevergone.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE( FDefaultGameModuleImpl, Nevergone, "Nevergone" );

DEFINE_LOG_CATEGORY(LogNevergone);

// ---------------------------------------------------------------------------
// Native Gameplay Tag definitions
// UE_DEFINE_GAMEPLAY_TAG registers the tag with the GameplayTagsManager
// during module startup — before any CDO is constructed — so that
// RequestGameplayTag() in constructors and static initializers is safe.
// The string here must exactly match what is used in RequestGameplayTag()
// calls throughout the project.
// ---------------------------------------------------------------------------

// Noise categories
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_Footstep,			"Noise.Footstep")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_Door,				"Noise.Door")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_PropFall,			"Noise.PropFall")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_Distraction,		"Noise.Distraction")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_Panting,			"Noise.Panting")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_CoverEntry,		"Noise.CoverEntry")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_Strike,			"Noise.Strike")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_Scream,			"Noise.Scream")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_DoorKnock,			"Noise.DoorKnock")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_DoorBreak,			"Noise.DoorBreak")
UE_DEFINE_GAMEPLAY_TAG(TAG_Noise_Device,			"Noise.Device")

// Item roles
UE_DEFINE_GAMEPLAY_TAG(TAG_Item_Safeguard,			"Item.Safeguard")
UE_DEFINE_GAMEPLAY_TAG(TAG_Item_Distraction,		"Item.Distraction")
UE_DEFINE_GAMEPLAY_TAG(TAG_Item_ScentBait,			"Item.ScentBait")
