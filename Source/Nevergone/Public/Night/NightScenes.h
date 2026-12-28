// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

// One photograph: what to arrange, how long or until when to wait, and from
// where to look. With no Eye it is what the player sees, HUD included.
struct FNightFrame
{
	FString Name;

	// Seconds between arranging and photographing.
	float Wait = 1.5f;

	TFunction<void()> Before;

	// Asked before Before: the frame waits for it, up to Patience seconds.
	TFunction<bool()> When;

	float Patience = 900.0f;

	TOptional<FVector> Eye;

	FVector Look = FVector::ZeroVector;

	float Fov = 80.0f;

	// With the widgets on screen too.
	bool bWidgets = false;
};

// ---------------------------------------------------------------------------
// NightScenes
//
// Small arranged moments of the night, photographed to be judged by eye:
// Scripts/shot.sh "" Scene_<name>
// ---------------------------------------------------------------------------
namespace NightScenes
{
	NEVERGONE_API TArray<FNightFrame> Build(UWorld& World, const FString& Scene);
}
