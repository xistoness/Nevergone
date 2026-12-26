// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class UNightConfig;
class USceneComponent;

// The night's sounds by their name in UNightConfig, through UAudioSubsystem.
namespace NightAudio
{
	void Play(const UObject* Context, const UNightConfig* Config, FName Name, const FVector& Location,
		float Volume = 1.0f, float Pitch = 1.0f, AActor* Emitter = nullptr);

	UAudioComponent* PlayAttached(const UNightConfig* Config, FName Name, USceneComponent* To,
		float Volume = 1.0f, float Pitch = 1.0f);

	void PlayInterface(const UObject* Context, const UNightConfig* Config, FName Name);
}
