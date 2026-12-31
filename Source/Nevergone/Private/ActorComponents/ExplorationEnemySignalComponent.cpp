// Copyright Xyzto Works


#include "ActorComponents/ExplorationEnemySignalComponent.h"

#include "Nevergone.h"
#include "Actors/Door.h"
#include "Audio/AudioSubsystem.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Data/ExplorationEnemyDefinition.h"
#include "Data/NoiseDefinition.h"
#include "World/ExcursionNoiseSubsystem.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"

namespace ExplorationEnemySignals
{
	// Wait before trying again when the investigation loop did not start.
	// Short enough that walking up to the enemy brings the sound in quickly.
	static constexpr float LoopRetryIntervalSeconds = 0.5f;

	// The one every montage of the zombie plays in.
	static const FName BodySlot = TEXT("DefaultSlot");
}

UExplorationEnemySignalComponent::UExplorationEnemySignalComponent()
{
	// Only the sound loop needs a tick, and only while it is wanted.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

EExplorationEnemySignalMoment UExplorationEnemySignalComponent::GetSignalMoment(EExplorationEnemyState OldState,
	EExplorationEnemyState NewState)
{
	if (OldState == NewState)
	{
		return EExplorationEnemySignalMoment::None;
	}

	switch (NewState)
	{
	case EExplorationEnemyState::Suspicious:
		return EExplorationEnemySignalMoment::Suspicion;

	case EExplorationEnemyState::Investigate:
		return EExplorationEnemySignalMoment::Investigation;

	case EExplorationEnemyState::Chase:
		return EExplorationEnemySignalMoment::Chase;

	case EExplorationEnemyState::Baited:
		return EExplorationEnemySignalMoment::Sniff;

	case EExplorationEnemyState::Patrol:
		// Giving up only after noticing something. The first patrol after
		// spawn, getting up and finishing a meal are not a give-up. Suspicion
		// never returns to patrol: it ends in a chase or an investigation.
		return OldState == EExplorationEnemyState::Investigate ||
			OldState == EExplorationEnemyState::Chase ||
			OldState == EExplorationEnemyState::Baited
			? EExplorationEnemySignalMoment::GiveUp
			: EExplorationEnemySignalMoment::None;

	default:
		return EExplorationEnemySignalMoment::None;
	}
}

EExplorationEnemySignalMoment UExplorationEnemySignalComponent::GetEatingSignalMoment(bool bEating)
{
	return bEating ? EExplorationEnemySignalMoment::Eat : EExplorationEnemySignalMoment::None;
}

void UExplorationEnemySignalComponent::BeginPlay()
{
	Super::BeginPlay();

	AExplorationEnemyCharacter* Enemy = GetEnemy();

	if (!Enemy)
	{
		UE_LOG(LogNevergone, Error,
			TEXT("[ExplorationEnemySignalComponent] %s is not on an AExplorationEnemyCharacter; no signals will play"),
			*GetNameSafe(GetOwner()));

		return;
	}

	StateChangedHandle = Enemy->OnStateChanged.AddUObject(this, &UExplorationEnemySignalComponent::HandleStateChanged);

	DoorSignalHandle = Enemy->OnDoorSignal.AddUObject(this, &UExplorationEnemySignalComponent::HandleDoorSignal);

	EatingChangedHandle = Enemy->OnEatingChanged.AddUObject(this, &UExplorationEnemySignalComponent::HandleEatingChanged);

	RisingHandle = Enemy->OnRising.AddUObject(this, &UExplorationEnemySignalComponent::HandleRising);
}

void UExplorationEnemySignalComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopSignalLoop();

	if (AExplorationEnemyCharacter* Enemy = GetEnemy())
	{
		Enemy->OnStateChanged.Remove(StateChangedHandle);
		Enemy->OnDoorSignal.Remove(DoorSignalHandle);
		Enemy->OnEatingChanged.Remove(EatingChangedHandle);
		Enemy->OnRising.Remove(RisingHandle);
	}

	StateChangedHandle.Reset();
	DoorSignalHandle.Reset();
	EatingChangedHandle.Reset();
	RisingHandle.Reset();

	Super::EndPlay(EndPlayReason);
}

void UExplorationEnemySignalComponent::HandleStateChanged(EExplorationEnemyState OldState,
	EExplorationEnemyState NewState)
{
	// The investigation loop. The eat loop stops with the eating flag,
	// which the controller clears before the state changes.
	if (OldState == EExplorationEnemyState::Investigate)
	{
		StopSignalLoop();
	}

	if (NewState == EExplorationEnemyState::Lying)
	{
		LieDown();
	}

	const UExplorationEnemyDefinition* Definition = GetDefinition();

	if (!Definition)
	{
		return;
	}

	switch (GetSignalMoment(OldState, NewState))
	{
	case EExplorationEnemySignalMoment::Suspicion:
		PlaySignal(Definition->SuspicionSignal, TEXT("suspicion"));
		break;

	case EExplorationEnemySignalMoment::Investigation:
		// The sound is the loop; only the montage plays once.
		PlayMontage(Definition->InvestigationSignal.Montage, TEXT("investigation"));
		StartSignalLoop(Definition->InvestigationSignal.Sound, TEXT("investigation"));
		break;

	case EExplorationEnemySignalMoment::Chase:
		PlayChaseSignal(Definition->ChaseSignal);
		break;

	case EExplorationEnemySignalMoment::GiveUp:
		PlaySignal(Definition->GiveUpSignal, TEXT("give-up"));
		break;

	case EExplorationEnemySignalMoment::Sniff:
		PlaySignal(Definition->SniffSignal, TEXT("sniff"));
		break;

	default:
		break;
	}
}

void UExplorationEnemySignalComponent::LieDown()
{
	AExplorationEnemyCharacter* Enemy = GetEnemy();
	UAnimInstance* Animation = Enemy && Enemy->GetMesh() ? Enemy->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequenceBase* Rest = Enemy ? Enemy->GetLying().Rest.LoadSynchronous() : nullptr;

	if (!Animation || !Rest)
	{
		UE_LOG(LogNevergone, Error, TEXT("[ExplorationEnemySignalComponent] %s has nothing to lie down with"), *GetNameSafe(Enemy));
		return;
	}

	// At once: nobody saw it fall.
	Animation->PlaySlotAnimationAsDynamicMontage(Rest, ExplorationEnemySignals::BodySlot, 0.0f, 0.2f, 1.0f, MAX_int32);

	StartSignalLoop(Enemy->GetLying().Breath.LoadSynchronous(), TEXT("breath"));
}

void UExplorationEnemySignalComponent::HandleRising()
{
	StopSignalLoop();

	AExplorationEnemyCharacter* Enemy = GetEnemy();
	UAnimInstance* Animation = Enemy && Enemy->GetMesh() ? Enemy->GetMesh()->GetAnimInstance() : nullptr;

	if (UAnimSequenceBase* Rise = Animation ? Enemy->GetLying().Rise.LoadSynchronous() : nullptr)
	{
		Animation->PlaySlotAnimationAsDynamicMontage(Rise, ExplorationEnemySignals::BodySlot, 0.2f, 0.25f, Enemy->GetLying().RiseRate);
	}

	// The one it has for something it noticed.
	if (const UExplorationEnemyDefinition* Definition = GetDefinition())
	{
		PlaySound(Definition->SuspicionSignal.Sound, TEXT("rising"));
	}
}

void UExplorationEnemySignalComponent::HandleEatingChanged(bool bEating)
{
	const UExplorationEnemyDefinition* Definition = GetDefinition();

	AExplorationEnemyCharacter* Enemy = GetEnemy();

	if (!Definition || !Enemy)
	{
		return;
	}

	if (GetEatingSignalMoment(bEating) == EExplorationEnemySignalMoment::Eat)
	{
		// The montage loops in its own sections; the sound loops here.
		PlayMontage(Definition->EatSignal.Montage, TEXT("eat"));
		StartSignalLoop(Definition->EatSignal.Sound, TEXT("eat"));

		return;
	}

	StopSignalLoop();

	if (UAnimMontage* Montage = Definition->EatSignal.Montage)
	{
		Enemy->StopAnimMontage(Montage);
	}
}

void UExplorationEnemySignalComponent::HandleDoorSignal(EExplorationEnemySignalMoment Moment, ADoor* Door)
{
	const UExplorationEnemyDefinition* Definition = GetDefinition();

	if (!Definition || !Door)
	{
		return;
	}

	switch (Moment)
	{
	case EExplorationEnemySignalMoment::DoorKnock:
		PlayDoorSignal(Definition->KnockSignal, Door, TEXT("knock"));
		break;

	case EExplorationEnemySignalMoment::DoorBreak:
		PlayDoorSignal(Definition->BreakSignal, Door, TEXT("break"));
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------
// One-shot signals
// ---------------------------------------------------------------------------

void UExplorationEnemySignalComponent::PlayDoorSignal(const FExplorationEnemyNoiseSignal& Signal, ADoor* Door,
	const TCHAR* MomentName)
{
	PlayMontage(Signal.Montage, MomentName);

	AExplorationEnemyCharacter* Enemy = GetEnemy();

	if (!Signal.Noise || !Enemy)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s has no %s noise"),
			*GetNameSafe(Enemy), MomentName);

		return;
	}

	// Sounds at the door, which is also its source: the door never muffles
	// it for a listener on the other side.
	if (UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(this))
	{
		Noise->EmitNoise(Signal.Noise, Door->GetNoiseLocation(), Enemy, nullptr, Door);

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s emitted %s noise %s at %s"),
			*GetNameSafe(Enemy), MomentName, *GetNameSafe(Signal.Noise), *GetNameSafe(Door));
	}
}

void UExplorationEnemySignalComponent::PlaySignal(const FExplorationEnemySignal& Signal, const TCHAR* MomentName)
{
	PlayMontage(Signal.Montage, MomentName);

	PlaySound(Signal.Sound, MomentName);
}

void UExplorationEnemySignalComponent::PlaySound(USoundBase* Sound, const TCHAR* MomentName)
{
	AExplorationEnemyCharacter* Enemy = GetEnemy();

	if (!Sound || !Enemy)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s has no %s sound"),
			*GetNameSafe(Enemy), MomentName);

		return;
	}

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	if (UAudioSubsystem* Audio = GameInstance ? GameInstance->GetSubsystem<UAudioSubsystem>() : nullptr)
	{
		Audio->PlaySFXAttached(Sound, Enemy->GetRootComponent());

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s played %s sound %s"),
			*GetNameSafe(Enemy), MomentName, *GetNameSafe(Sound));
	}
}

void UExplorationEnemySignalComponent::PlayChaseSignal(const FExplorationEnemyNoiseSignal& Signal)
{
	PlayMontage(Signal.Montage, TEXT("chase"));

	AExplorationEnemyCharacter* Enemy = GetEnemy();

	if (!Signal.Noise || !Enemy)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s has no chase scream noise"),
			*GetNameSafe(Enemy));

		return;
	}

	// The noise plays its own sound for the player and reports the scream to
	// every other enemy's hearing.
	if (UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(this))
	{
		Noise->EmitNoise(Signal.Noise, Enemy->GetActorLocation(), Enemy);

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s screamed %s"),
			*GetNameSafe(Enemy), *GetNameSafe(Signal.Noise));
	}
}

void UExplorationEnemySignalComponent::PlayMontage(UAnimMontage* Montage, const TCHAR* MomentName)
{
	AExplorationEnemyCharacter* Enemy = GetEnemy();

	if (!Montage || !Enemy)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s has no %s montage"),
			*GetNameSafe(Enemy), MomentName);

		return;
	}

	const float Length = Enemy->PlayAnimMontage(Montage);

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemySignalComponent] %s played %s montage %s (%.2fs)"),
		*GetNameSafe(Enemy), MomentName, *GetNameSafe(Montage), Length);
}

// ---------------------------------------------------------------------------
// Sound loop
// ---------------------------------------------------------------------------

void UExplorationEnemySignalComponent::StartSignalLoop(USoundBase* Sound, const TCHAR* MomentName)
{
	// One loop at a time: investigating and eating never overlap.
	StopSignalLoop();

	if (!Sound)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s has no %s sound"),
			*GetNameSafe(GetOwner()), MomentName);

		return;
	}

	LoopSound = Sound;

	LoopName = MomentName;

	LoopRetrySeconds = 0.0f;

	SpawnLoopSound();

	SetComponentTickEnabled(true);
}

void UExplorationEnemySignalComponent::StopSignalLoop()
{
	const bool bWasWanted = LoopSound != nullptr;

	LoopSound = nullptr;

	SetComponentTickEnabled(false);

	if (IsValid(SignalLoop))
	{
		SignalLoop->Stop();
	}

	SignalLoop = nullptr;

	if (bWasWanted)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s stopped the %s loop"),
			*GetNameSafe(GetOwner()), LoopName);
	}
}

void UExplorationEnemySignalComponent::SpawnLoopSound()
{
	AExplorationEnemyCharacter* Enemy = GetEnemy();

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	UAudioSubsystem* Audio = GameInstance ? GameInstance->GetSubsystem<UAudioSubsystem>() : nullptr;

	// PlaySFXAttached gives a sound without attenuation of its own the
	// project default.
	SignalLoop = (LoopSound && Enemy && Audio)
		? Audio->PlaySFXAttached(LoopSound, Enemy->GetRootComponent())
		: nullptr;

	if (!IsValid(SignalLoop) || !SignalLoop->IsPlaying())
	{
		// The engine skips a short sound the listener is too far to hear,
		// and a concurrency limit can refuse one. Neither is permanent, so
		// the loop stays wanted and tries again later instead of every tick.
		LoopRetrySeconds = ExplorationEnemySignals::LoopRetryIntervalSeconds;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemySignalComponent] %s could not start the %s loop; retrying in %.1fs"),
			*GetNameSafe(Enemy), LoopName, LoopRetrySeconds);

		return;
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemySignalComponent] %s playing %s loop %s"),
		*GetNameSafe(Enemy), LoopName, *GetNameSafe(LoopSound));
}

void UExplorationEnemySignalComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!LoopSound)
	{
		SetComponentTickEnabled(false);

		return;
	}

	const AActor* Owner = GetOwner();

	// Frozen by a player capture. The world is not paused, so the audio
	// engine would keep playing the loop on its own.
	const bool bFrozen = Owner && Owner->CustomTimeDilation <= 0.0f;

	if (IsValid(SignalLoop) && SignalLoop->IsPlaying())
	{
		const bool bIsPaused = SignalLoop->bIsPaused;

		if (bIsPaused != bFrozen)
		{
			SignalLoop->SetPaused(bFrozen);
		}

		return;
	}

	// Frozen: the loop resumes with the world.
	if (bFrozen)
	{
		return;
	}

	if (LoopRetrySeconds > 0.0f)
	{
		LoopRetrySeconds -= DeltaTime;

		return;
	}

	// The sound ended on its own (the asset does not loop), or the last
	// attempt did not start. Start it again.
	SpawnLoopSound();
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

AExplorationEnemyCharacter* UExplorationEnemySignalComponent::GetEnemy() const
{
	return Cast<AExplorationEnemyCharacter>(GetOwner());
}

const UExplorationEnemyDefinition* UExplorationEnemySignalComponent::GetDefinition() const
{
	const AExplorationEnemyCharacter* Enemy = GetEnemy();

	return Enemy ? Enemy->GetDefinition() : nullptr;
}
