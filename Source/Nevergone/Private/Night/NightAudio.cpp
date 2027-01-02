// Copyright Xyzto Works

#include "Night/NightAudio.h"

#include "Audio/AudioSubsystem.h"
#include "Night/NightConfig.h"

#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	UAudioSubsystem* GetAudio(const UObject* Context)
	{
		const UWorld* World = Context ? Context->GetWorld() : nullptr;

		const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;

		return Instance ? Instance->GetSubsystem<UAudioSubsystem>() : nullptr;
	}
}

void NightAudio::Play(const UObject* Context, const UNightConfig* Config, FName Name, const FVector& Location,
	float Volume, float Pitch, AActor* Emitter)
{
	Play(Context, Config ? Config->Sound(Name) : nullptr, Location, Volume, Pitch, Emitter);
}

void NightAudio::Play(const UObject* Context, USoundBase* Sound, const FVector& Location, float Volume, float Pitch, AActor* Emitter)
{
	UAudioSubsystem* Audio = GetAudio(Context);

	if (Audio && Sound)
	{
		Audio->PlaySFXAtLocation(Sound, Location, Volume, Pitch, Emitter);
	}
}

UAudioComponent* NightAudio::PlayAttached(const UNightConfig* Config, FName Name, USceneComponent* To, float Volume, float Pitch)
{
	UAudioSubsystem* Audio = GetAudio(To);

	USoundBase* Sound = Config ? Config->Sound(Name) : nullptr;

	return Audio && Sound && To ? Audio->PlaySFXAttached(Sound, To, Volume, Pitch) : nullptr;
}

void NightAudio::PlayInterface(const UObject* Context, const UNightConfig* Config, FName Name)
{
	UAudioSubsystem* Audio = GetAudio(Context);

	USoundBase* Sound = Config ? Config->Sound(Name) : nullptr;

	if (Audio && Sound)
	{
		Audio->PlayUISound(Sound);
	}
}
