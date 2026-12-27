// Copyright Xyzto Works

#include "ActorComponents/ExcursionStrikeComponent.h"

#include "Nevergone.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Characters/PlayerControllers/ExplorationEnemyController.h"
#include "Data/ItemDefinition.h"
#include "Data/NoiseDefinition.h"
#include "EngineTools/CaptureLine.h"
#include "World/CycleAssetSettings.h"
#include "World/ExcursionEncounterSubsystem.h"
#include "World/ExcursionNoiseSubsystem.h"
#include "World/InventorySubsystem.h"

#include "Animation/AnimMontage.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	UInventorySubsystem* GetInventory(const UActorComponent& Component)
	{
		const UWorld* World = Component.GetWorld();

		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;

		return GameInstance ? GameInstance->GetSubsystem<UInventorySubsystem>() : nullptr;
	}
}

UExcursionStrikeComponent::UExcursionStrikeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UExcursionStrikeComponent::Describe(FStrikeSituation& Situation) const
{
	const UWorld* World = GetWorld();

	const UInventorySubsystem* Inventory = GetInventory(*this);

	const UExcursionEncounterSubsystem* Encounter = World ? World->GetSubsystem<UExcursionEncounterSubsystem>() : nullptr;

	Situation.bInCapture = Encounter && Encounter->IsInCapture(GetOwner());
	Situation.bRecovering = World && World->GetTimeSeconds() < ReadyTime;
	Situation.bHasItem = Inventory && Inventory->FindMostWorn(TAG_Item_Safeguard) != nullptr;
	Situation.StaminaCost = StaminaCost;
}

void UExcursionStrikeComponent::Strike()
{
	ACharacter* Survivor = Cast<ACharacter>(GetOwner());

	if (!Survivor)
	{
		return;
	}

	ReadyTime = GetWorld()->GetTimeSeconds() + RecoverySeconds;

	const UCycleAssetSettings* Assets = GetDefault<UCycleAssetSettings>();

	if (USoundBase* Swing = Assets->StrikeSwingSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Swing, Survivor->GetActorLocation());
	}

	if (StrikeMontage)
	{
		Survivor->PlayAnimMontage(StrikeMontage);
	}

	AExplorationEnemyCharacter* Target = FindTarget();

	if (!Target)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionStrikeComponent] %s struck the air"), *GetNameSafe(GetOwner()));

		return;
	}

	const FVector Away = (Target->GetActorLocation() - Survivor->GetActorLocation()).GetSafeNormal2D(
		UE_SMALL_NUMBER, Survivor->GetActorForwardVector());

	Survivor->SetActorRotation(FRotator(0.0f, Away.Rotation().Yaw, 0.0f));

	AExplorationEnemyController* Brain = Cast<AExplorationEnemyController>(Target->GetController());

	Brain->Stagger(StunSeconds, Away * PushDistance, Survivor);

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionStrikeComponent] %s struck %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Target));

	if (UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(this))
	{
		if (const UNoiseDefinition* Impact = Assets->StrikeNoise.LoadSynchronous())
		{
			Noise->EmitNoise(Impact, Target->GetActorLocation(), Survivor);
		}
	}

	WearItem();
}

AExplorationEnemyCharacter* UExcursionStrikeComponent::FindTarget() const
{
	const ACharacter* Survivor = Cast<ACharacter>(GetOwner());

	const FVector Origin = Survivor->GetActorLocation();

	const FVector Body = Survivor->GetActorForwardVector().GetSafeNormal2D();

	const FVector Look = FRotator(0.0f, Survivor->GetControlRotation().Yaw, 0.0f).Vector();

	TArray<AExplorationEnemyCharacter*> Enemies;
	TArray<FStrikeCandidate> Candidates;

	for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const FVector Offset = It->GetActorLocation() - Origin;

		// Another floor is not in reach.
		if (Offset.Size2D() > Reach || FMath::Abs(Offset.Z) > Reach)
		{
			continue;
		}

		const FVector Direction = Offset.GetSafeNormal2D();

		const AExplorationEnemyController* Brain = Cast<AExplorationEnemyController>(It->GetController());

		const AActor* Blocker = nullptr;

		FStrikeCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.Distance = Offset.Size2D();
		Candidate.FrontDot = FMath::Max(Body | Direction, Look | Direction);
		Candidate.bLineFree = CaptureLine::FindBlock(Survivor, *It, Blocker) == ECaptureLineBlock::None;
		Candidate.bCanBeStruck = Brain && Brain->CanBeStaggered();

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionStrikeComponent] %s could strike %s: %.0f cm, front %.2f, blocked by %s, can be struck %d"),
			*GetNameSafe(GetOwner()), *GetNameSafe(*It), Candidate.Distance, Candidate.FrontDot,
			*GetNameSafe(Blocker), Candidate.bCanBeStruck ? 1 : 0);

		Enemies.Add(*It);
	}

	const int32 Picked = StrikeRules::PickTarget(Candidates, Reach, FMath::Cos(FMath::DegreesToRadians(HalfAngle)));

	return Enemies.IsValidIndex(Picked) ? Enemies[Picked] : nullptr;
}

void UExcursionStrikeComponent::WearItem() const
{
	UInventorySubsystem* Inventory = GetInventory(*this);

	int32 StrikesLeft = 0;

	UItemDefinition* Item = Inventory ? Inventory->WearMostWorn(TAG_Item_Safeguard, StrikesLeft) : nullptr;

	if (!Item)
	{
		return;
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionStrikeComponent] %s has %s with %d strikes left"),
		*GetNameSafe(GetOwner()), *GetNameSafe(Item), StrikesLeft);

	if (StrikesLeft > 0)
	{
		return;
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionStrikeComponent] %s broke %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Item));

	if (USoundBase* Break = GetDefault<UCycleAssetSettings>()->ItemBreakSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Break, GetOwner()->GetActorLocation());
	}
}
