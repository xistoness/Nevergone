// Copyright Xyzto Works


#include "GameInstance/MyGameInstance.h"

#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/LoadingScreenWidget.h"
#include "World/CharacterPreviewSubsystem.h"


void UMyGameInstance::Init()
{
	Super::Init();

	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
		this, &UMyGameInstance::HandlePostLoadMapWithWorld);
	
	UE_LOG(LogTemp, Verbose,
		TEXT("[MyGameInstance] Init: this=%s | class=%s | CharacterPreviewStudio=%s"),
		*GetName(), *GetClass()->GetName(),
		CharacterPreviewStudio ? *CharacterPreviewStudio->GetName() : TEXT("NULL"));

	GetSubsystem<UCharacterPreviewSubsystem>()->SetStudioClass(CharacterPreviewStudio);

	if (UAudioSubsystem* Audio = GetSubsystem<UAudioSubsystem>())
	{
		Audio->DefaultWorldAttenuation = DefaultWorldAttenuation;
		Audio->ZombieSoundClass = ZombieSoundClass;
		Audio->CoverSoundMix = CoverSoundMix;
		Audio->MasterSoundMix  = MasterSoundMix;
		Audio->UISoundMap      = UISoundMap;

		// Mirror the per-category USoundClass mapping authored in BP_MyGameInstance.
		// The AudioSubsystem uses this for SetCategoryVolume calls coming from the
		// Settings sliders.
		Audio->CategorySoundClasses = CategorySoundClasses;

		// Now that CategorySoundClasses is populated, push the persisted player
		// volumes onto the live SoundMix. The subsystem's own Initialize() runs
		// before this point and made an early no-op call (because the map was
		// still empty); this second call is the one that actually takes effect.
		Audio->ApplyAllVolumesFromSettings();

		UE_LOG(LogTemp, Log, TEXT("[MyGameInstance] Audio configuration passed to AudioSubsystem."));
	}
}

void UMyGameInstance::Shutdown()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);

	Super::Shutdown();
}

void UMyGameInstance::RequestLevelChange(FName TargetLevel, const FLevelTransitionContext& Context, const FString& Options)
{
	if (TransitionState != ELevelTransitionState::Idle)
	{
		UE_LOG(LogTemp, Warning, TEXT("RequestLevelChange ignored: already transitioning"));
		return;
	}

	PendingLevelTransition = Context;
	PendingLevelTransition.ToLevel = TargetLevel;

	BeginLevelTransition();

	UGameplayStatics::OpenLevel(this, TargetLevel, true, Options);
}

void UMyGameInstance::BeginLevelTransition()
{
	TransitionState = ELevelTransitionState::Transitioning;
	TransitionStart = FPlatformTime::Seconds();

	ShowLoadingScreen();
	SetInputLocked(true);
}

void UMyGameInstance::HandlePostLoadMapWithWorld(UWorld* LoadedWorld)
{
	if (!LoadedWorld) return;

	if (TransitionState == ELevelTransitionState::Transitioning)
	{
		EndLevelTransition(LoadedWorld);
	}
}

void UMyGameInstance::EndLevelTransition(UWorld* LoadedWorld)
{
	if (!LoadedWorld)
	{
		UE_LOG(LogTemp, Error, TEXT("[MyGameInstance] EndLevelTransition: LoadedWorld is null"));
		TransitionState = ELevelTransitionState::Idle;
		HideLoadingScreen();
		SetInputLocked(false);
		return;
	}

	HideLoadingScreen();
	SetInputLocked(false);
	TransitionState = ELevelTransitionState::Idle;

	LastTransitionSeconds = FPlatformTime::Seconds() - TransitionStart;

	UE_LOG(LogTemp, Log, TEXT("[MyGameInstance] %s in %.2f s"), *GetNameSafe(LoadedWorld), LastTransitionSeconds);
}

void UMyGameInstance::ShowLoadingScreen()
{
	if (LoadingWidgetInstance || !LoadingWidgetClass)
	{
		return;
	}

	LoadingWidgetInstance = CreateWidget< ULoadingScreenWidget>(this, LoadingWidgetClass);
	if (LoadingWidgetInstance)
	{
		LoadingWidgetInstance->Picture = PendingLevelTransition.Picture;
		LoadingWidgetInstance->AddToViewport(9999);
		LoadingWidgetInstance->OnLoadingStarted();
	}
}

void UMyGameInstance::HideLoadingScreen()
{
	if (!LoadingWidgetInstance)
	{
		return;
	}

	LoadingWidgetInstance->OnLoadingFinished();
	LoadingWidgetInstance->RemoveFromParent();
	LoadingWidgetInstance = nullptr;
}

void UMyGameInstance::SetInputLocked(bool bLocked)
{
	if (!GEngine)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	if (!PC)
	{
		return;
	}

	PC->SetIgnoreMoveInput(bLocked);
	PC->SetIgnoreLookInput(bLocked);

	// Optional: also hide mouse, depends on UX
	// PC->bShowMouseCursor = !bLocked;
}
