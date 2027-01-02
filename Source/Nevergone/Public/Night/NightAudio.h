// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class UNightConfig;
class USceneComponent;
class USoundBase;

// The night's sounds by their name in UNightConfig, through UAudioSubsystem.
namespace NightAudio
{
	void Play(const UObject* Context, const UNightConfig* Config, FName Name, const FVector& Location,
		float Volume = 1.0f, float Pitch = 1.0f, AActor* Emitter = nullptr);

	// One that is not in UNightConfig, as a weapon's. Nothing for a null one.
	void Play(const UObject* Context, USoundBase* Sound, const FVector& Location,
		float Volume = 1.0f, float Pitch = 1.0f, AActor* Emitter = nullptr);

	UAudioComponent* PlayAttached(const UNightConfig* Config, FName Name, USceneComponent* To,
		float Volume = 1.0f, float Pitch = 1.0f);

	void PlayInterface(const UObject* Context, const UNightConfig* Config, FName Name);
}
