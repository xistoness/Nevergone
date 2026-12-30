// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Audio/AudioCategory.h"
#include "Audio/AudioSubsystem.h"
#include "Engine/GameInstance.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundMix.h"
#include "Types/LevelTypes.h"
#include "MyGameInstance.generated.h"

class ACharacterPreviewStudio;
class USoundClass;
class USoundAttenuation;
class ULoadingScreenWidget;


UENUM()
enum class ELevelTransitionState : uint8
{
	Idle,
	Transitioning
};


UCLASS()
class NEVERGONE_API UMyGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	
	// Level Transition
	void RequestLevelChange(FName TargetLevel, const FLevelTransitionContext& Context, const FString& Options = FString());

	// From the last request to the level's first moment of play, in seconds.
	double GetLastTransitionSeconds() const { return LastTransitionSeconds; }

	/**
	 * Attenuation for world sounds (SFX at a location or attached) whose asset
	 * has none of its own, so no world sound plays at the same volume at any
	 * distance. UI sounds and music never get it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Audio|SFX|Defaults")
	TObjectPtr<USoundAttenuation> DefaultWorldAttenuation;

	/**
	 * Sound class of everything an exploration enemy emits, whatever its assets
	 * say. A child of the SFX category's class, so the effects volume still
	 * applies to it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Audio|SFX|Defaults")
	TObjectPtr<USoundClass> ZombieSoundClass;

	/**
	 * Mix on while the player is in cover: raises ZombieSoundClass and lowers the
	 * SFX class (without its children). Duration negative, so it lasts until the
	 * player leaves; its fade times are the transition.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Mixing")
	TObjectPtr<USoundMix> CoverSoundMix;

	/** Active Sound Mix used for per-category volume control. */
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Mixing")
	TObjectPtr<USoundMix> MasterSoundMix;

	/**
	 * USoundClass asset for each player-facing audio category.
	 * Authored once in BP_MyGameInstance Class Defaults; mirrored to
	 * UAudioSubsystem at Init time. Without these mappings, the volume
	 * sliders in the Settings tab will not affect the live mix.
	 *
	 * Recommended layout:
	 *   Master         → SC_Master  (parent of all the others)
	 *   Music          → SC_Music   (child of SC_Master)
	 *   SFX            → SC_SFX     (child of SC_Master)
	 *   UI             → SC_UI      (child of SC_Master)
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Mixing")
	TMap<ENevergoneAudioCategory, TObjectPtr<USoundClass>> CategorySoundClasses;

	/** Per-event UI sound map. Assign assets once — widgets call PlayUISoundEvent() by enum. */
	UPROPERTY(EditDefaultsOnly, Category = "Audio|UI")
	TMap<EUISoundEvent, TObjectPtr<USoundBase>> UISoundMap;

	UPROPERTY(EditAnywhere, Category = "Preview")
	TSubclassOf<ACharacterPreviewStudio> CharacterPreviewStudio;

	// -----------------------------------------------------------------------
	// Localization
	// -----------------------------------------------------------------------
	// Read by ULocalizationSubsystem during its Initialize() to know which
	// cultures the project ships with. Assigned here (and not on the
	// subsystem) because UGameInstanceSubsystem UPROPERTY defaults are not
	// editable via Class Defaults.
	//
	// Use ICU/Unreal codes: "en", "pt-BR", "es", "fr", "ja", etc.
	// To add a new language later, add the code here AND ship a compiled
	// .locres for it via the Localization Dashboard.

	/** Cultures that ship compiled .locres files. Edit in the BP class defaults of UMyGameInstance. */
	UPROPERTY(EditDefaultsOnly, Category = "Localization")
	TArray<FString> SupportedCultures = { TEXT("en"), TEXT("pt-BR") };

	/**
	 * Culture used when the persisted preference and the OS culture both fail
	 * to match anything in SupportedCultures. Should always be one of the
	 * codes listed above — typically the project's native authoring language.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Localization")
	FString FallbackCulture = TEXT("en");

protected:
	
	virtual void Init() override;
	virtual void Shutdown() override;
	
	// LEVEL TRANSITION // 
	// Called right before leaving the current map
	void BeginLevelTransition();

	// Called after a new map is loaded (PostLoadMapWithWorld)
	void EndLevelTransition(UWorld* LoadedWorld);

	// Delegate callback
	void HandlePostLoadMapWithWorld(UWorld* LoadedWorld);

	// UI helpers
	void ShowLoadingScreen();
	void HideLoadingScreen();

	// Input helpers
	void SetInputLocked(bool bLocked);

	
private:

	// LEVEL TRANSITION // 
	
	UPROPERTY()
	ULoadingScreenWidget* LoadingWidgetInstance = nullptr;

	UPROPERTY(EditDefaultsOnly, Category="Loading")
	TSubclassOf<ULoadingScreenWidget> LoadingWidgetClass;

	ELevelTransitionState TransitionState = ELevelTransitionState::Idle;

	double TransitionStart = 0.0;
	double LastTransitionSeconds = 0.0;

	// Keep your existing pending context
	FLevelTransitionContext PendingLevelTransition;
};
