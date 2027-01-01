// Copyright Xyzto Works

#include "Actors/ContainerActor.h"
#include "Cycle/CycleExcursionLink.h"
#include "Nevergone.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Data/ContainerDefinition.h"
#include "Data/LootTable.h"
#include "Data/ItemDefinition.h"
#include "Types/ItemWearRules.h"
#include "Data/ActorSaveData.h"
#include "Interfaces/Interactable.h"
#include "ActorComponents/InteractableComponent.h"
#include "ActorComponents/SaveableComponent.h"
#include "EngineTools/CollisionChannels.h"
#include "World/InventorySubsystem.h" // For EInventoryResult enum definition
#include "Characters/PlayerControllers/ExplorationPlayerController.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

#include "GameInstance/SaveKeys.h"

// ===========================================================================
// Lifecycle
// ===========================================================================

AContainerActor::AContainerActor()
{
    // Only while a part moves. A screen, with the world paused, is what opens it.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.bTickEvenWhenPaused = true;

    InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
    InteractionSphere->SetSphereRadius(80.f);

    // Collision setup:
    // - QueryAndPhysics so overlap events fire and line traces register hits.
    // - WorldDynamic object type matches interaction trace filters.
    // - Visibility / Camera ignored to avoid false positives.
    // - Interactable channel blocked so interaction line traces hit this sphere.
    // - All other channels overlapped.
    InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    InteractionSphere->SetCollisionObjectType(ECC_WorldDynamic);
    InteractionSphere->SetCollisionResponseToAllChannels(ECR_Overlap);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Visibility,        ECR_Ignore);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Camera,            ECR_Ignore);
    InteractionSphere->SetCollisionResponseToChannel(NevergoneCollision::Interactable, ECR_Block);
    RootComponent = InteractionSphere;

    ContainerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ContainerMesh"));
    ContainerMesh->SetupAttachment(RootComponent);
    ContainerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
    SaveableComponent     = CreateDefaultSubobject<USaveableComponent>(TEXT("SaveableComponent"));

    // Level-placed actor: state is saved while alive (Items, bHasBeenLooted)
    // but the actor itself is NEVER respawned by SpawnMissingActors — it lives in
    // the level package and is loaded by the engine. Setting this to false prevents
    // duplicate instances from being spawned by the save system if the world-actor
    // matching ever fails.
    SaveableComponent->bPersistAcrossLoads = false;

}

void AContainerActor::BeginPlay()
{
    Super::BeginPlay();

    // One placed by code gets its own right after.
    if (!Definition && IsNetStartupActor())
    {
        UE_LOG(LogTemp, Error, TEXT("[ContainerActor] '%s' has no Definition assigned — interactions will fail."),
            *GetName());
    }
}

void AContainerActor::Stock(UContainerDefinition* InDefinition, const FContainerLook& InLook, double Depth, const TArray<FRolledLoot>& Contents)
{
    Definition = InDefinition;
    Look = InLook;

    // Where it goes before what it is: with a mesh and a collision, it cuts the
    // paths where it stands.
    ContainerMesh->SetRelativeLocation(FVector(0.0, 0.0, Depth));
    ContainerMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    ContainerMesh->SetStaticMesh(Look.Body);

    for (const FContainerPart& Part : Look.Parts)
    {
        UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
        // Before the mesh: given one, it goes into the navmesh at once.
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetStaticMesh(Part.Mesh);
        Mesh->SetupAttachment(PartMeshes.IsValidIndex(Part.On) ? PartMeshes[Part.On].Get() : ContainerMesh, Part.Socket);
        Mesh->RegisterComponent();
        PartMeshes.Add(Mesh);
    }

    PlaceParts();

    Put(Contents);
}

void AContainerActor::Put(const TArray<FRolledLoot>& Contents)
{
    for (const FRolledLoot& Each : Contents)
    {
        AddInternal(Each.ItemDef, Each.Quantity);
    }

    bHasBeenLooted = true;
    OnContentsChanged.Broadcast();
}

void AContainerActor::Restore(const TArray<FInventoryEntry>& Contents, bool bWasSearched)
{
    Items = Contents;
    bSearched = bWasSearched;

    bHasBeenLooted = true;
    OnContentsChanged.Broadcast();
}

// ===========================================================================
// The lock
// ===========================================================================

void AContainerActor::Lock(int32 Skill, int32 Straps, UStaticMesh* Bar, USoundBase* Rattle, USoundBase* Unlocked)
{
    RequiredSkill = Skill;
    RattleSound = Rattle;
    UnlockedSound = Unlocked;

    static const FName LockSocket(TEXT("Lock"));

    if (Look.Padlock)
    {
        TArray<UStaticMeshComponent*> Holders = { ContainerMesh };
        Holders.Append(PartMeshes);

        for (UStaticMeshComponent* Holder : Holders)
        {
            if (Holder->DoesSocketExist(LockSocket))
            {
                UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
                Mesh->SetCanEverAffectNavigation(false);
                Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Mesh->SetStaticMesh(Look.Padlock);
                Mesh->SetupAttachment(Holder, LockSocket);
                Mesh->RegisterComponent();
                LockParts.Add(Mesh);

                return;
            }
        }
    }

    const UStaticMesh* Body = ContainerMesh->GetStaticMesh();

    if (!Body || !Bar)
    {
        return;
    }

    const FBox Box = Body->GetBoundingBox();
    const FVector BarSize = Bar->GetBoundingBox().GetSize();

    // A box of that size about that point, in the crate's own space.
    const auto AddPart = [&](const FVector& Centre, const FVector& Size)
    {
        UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
        // Before the mesh: given one, it goes into the navmesh at once.
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetStaticMesh(Bar);
        Part->SetupAttachment(ContainerMesh);
        Part->SetRelativeLocation(Centre);
        Part->SetRelativeScale3D(Size / BarSize);
        Part->RegisterComponent();
        LockParts.Add(Part);
    };

    // Over the lid, which stands on the body.
    constexpr double LidHeight = 4.0;
    constexpr double Thick = 1.6;
    constexpr double Wide = 6.0;

    const double Top = Box.Max.Z + LidHeight;

    for (int32 Index = 0; Index < Straps; ++Index)
    {
        const double Y = FMath::Lerp(Box.Min.Y, Box.Max.Y, (Index + 1.0) / (Straps + 1.0));

        AddPart(FVector(Box.GetCenter().X, Y, Top), FVector(Box.GetSize().X + Thick * 2.0, Wide, Thick));
        AddPart(FVector(Box.Max.X + Thick * 0.5, Y, Top * 0.5), FVector(Thick, Wide, Top));

        // The padlock, hanging on it: the body and what goes through the strap.
        AddPart(FVector(Box.Max.X + 4.0, Y, Top - 17.0), FVector(4.5, 9.0, 9.0));
        AddPart(FVector(Box.Max.X + 4.0, Y, Top - 10.5), FVector(2.0, 6.0, 5.0));
    }
}

bool AContainerActor::TryLock(const AActor* Interactor)
{
    if (RequiredSkill == 0)
    {
        return true;
    }

    const int32 Skill = UExplorationModeComponent::GetAptitudeOf(Interactor).Skill;
    const bool bOpens = Skill >= RequiredSkill;

    UE_LOG(LogNevergone, Log, TEXT("[ContainerActor] %s asks for Skill %d, %s has %d"),
        *GetNameSafe(this), RequiredSkill, *GetNameSafe(Interactor), Skill);

    if (USoundBase* Sound = bOpens ? UnlockedSound.Get() : RattleSound.Get())
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
    }

    if (!bOpens)
    {
        ShakeStart = GetWorld()->GetTimeSeconds();
        GetWorldTimerManager().SetTimer(ShakeTimer, this, &AContainerActor::Shake, 0.016f, true);

        const APawn* Hands = Cast<APawn>(Interactor);

        if (AExplorationPlayerController* Player = Hands ? Cast<AExplorationPlayerController>(Hands->GetController()) : nullptr)
        {
            Player->ShowExplorationPrompt(FText::Format(
                NSLOCTEXT("Container", "NeedsSkill", "Padlocked. It takes Skill {0} to open, and this survivor has {1}."),
                FText::AsNumber(RequiredSkill), FText::AsNumber(Skill)), 3.5f);
        }

        return false;
    }

    RequiredSkill = 0;

    for (UStaticMeshComponent* Part : LockParts)
    {
        Part->DestroyComponent();
    }

    LockParts.Reset();

    return true;
}

void AContainerActor::Shake()
{
    constexpr double Seconds = 0.45;
    constexpr double Degrees = 2.2;

    const double Along = (GetWorld()->GetTimeSeconds() - ShakeStart) / Seconds;

    const bool bOver = Along >= 1.0;

    ContainerMesh->SetRelativeRotation(FRotator(0.0, bOver ? 0.0 : Degrees * (1.0 - Along) * FMath::Sin(Along * UE_TWO_PI * 5.0), 0.0));

    if (bOver)
    {
        GetWorldTimerManager().ClearTimer(ShakeTimer);
    }
}

// ===========================================================================
// IInteractable
// ===========================================================================

void AContainerActor::Interact_Implementation(AActor* Interactor)
{
    UE_LOG(LogTemp, Log, TEXT("[ContainerActor] '%s' interact triggered by '%s'."),
        *GetName(), *GetNameSafe(Interactor));

    if (!Definition)
    {
        UE_LOG(LogTemp, Warning, TEXT("[ContainerActor] '%s' has no Definition — ignoring interact."),
            *GetName());
        return;
    }

    if (!TryLock(Interactor))
    {
        return;
    }

    EnsureInitialized();

    // Hand off to the player controller, which owns the widget instance and
    // input mode transitions (mirrors the Inventory pattern).
    APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
    AExplorationPlayerController* ExpPC = Cast<AExplorationPlayerController>(PC);
    if (!ExpPC)
    {
        UE_LOG(LogTemp, Error, TEXT("[ContainerActor] '%s' interact: no AExplorationPlayerController."),
            *GetName());
        return;
    }

    ExpPC->OpenContainerInteraction(this);
    OnContainerOpen();
}

void AContainerActor::OnContainerOpen()
{
    bSearched = true;
    OpeningGoal = 1.0;
    SetActorTickEnabled(PartMeshes.Num() > 0);

    BP_ContainerOpen();
}

void AContainerActor::OnContainerClose()
{
    OpeningGoal = 0.0;
    SetActorTickEnabled(PartMeshes.Num() > 0);

    BP_ContainerClose();
}

void AContainerActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    constexpr double Seconds = 0.45;

    Opening = FMath::FInterpConstantTo(Opening, OpeningGoal, static_cast<double>(DeltaSeconds), 1.0 / Seconds);

    PlaceParts();

    if (Opening == OpeningGoal)
    {
        SetActorTickEnabled(false);
    }
}

void AContainerActor::PlaceParts()
{
    const double Share = FMath::SmoothStep(0.0, 1.0, Opening);

    for (int32 Index = 0; Index < PartMeshes.Num(); ++Index)
    {
        const FContainerPart& Part = Look.Parts[Index];

        PartMeshes[Index]->SetRelativeLocationAndRotation(Part.Offset + Part.Slide * Share, Part.Turn * Share);
    }
}

// ===========================================================================
// First-open initialization
// ===========================================================================

void AContainerActor::EnsureInitialized()
{
    if (bHasBeenLooted)
    {
        UE_LOG(LogTemp, Verbose, TEXT("[ContainerActor] '%s' already looted — skipping roll."),
            *GetName());
        return;
    }

    if (Definition && !Definition->LootTable.IsNull())
    {
        ULootTable* Table = Definition->LootTable.LoadSynchronous();
        if (Table)
        {
            const TArray<FRolledLoot> Rolled = Table->Roll();
            // A campaign has a table of its own. What opens a door of the level
            // still comes from here.
            const ULootTable* CampaignLoot = CycleExcursionLink::FindLoot(this);

            for (const FRolledLoot& Drop : Rolled)
            {
                if (!Drop.ItemDef || Drop.Quantity <= 0) continue;
                if (CampaignLoot && Drop.ItemDef->Category != EItemCategory::KeyItem) continue;
                AddInternal(Drop.ItemDef, Drop.Quantity);
            }
            if (CampaignLoot)
            {
                for (const FRolledLoot& Drop : CampaignLoot->Roll(CycleExcursionLink::GetFindScale(this, true)))
                {
                    AddInternal(Drop.ItemDef, Drop.Quantity);
                }
            }

            UE_LOG(LogTemp, Log, TEXT("[ContainerActor] '%s' first-open roll produced %d entries."),
                *GetName(), Items.Num());
        }
    }

    bHasBeenLooted = true;
    OnContentsChanged.Broadcast();
}

// ===========================================================================
// IItemSource
// ===========================================================================

int32 AContainerActor::GetMaxSlots() const
{
    return Definition ? Definition->MaxSlots : 0;
}

bool AContainerActor::HasItem(const UItemDefinition* ItemDef, int32 Quantity) const
{
    if (!ItemDef || Quantity <= 0) return false;

    int32 Total = 0;
    for (const FInventoryEntry& Entry : Items)
    {
        if (Entry.Definition.LoadSynchronous() == ItemDef)
        {
            Total += Entry.Quantity;
            if (Total >= Quantity) return true;
        }
    }
    return false;
}

bool AContainerActor::CanAcceptItem(const UItemDefinition* ItemDef, int32 Quantity) const
{
    if (!ItemDef || Quantity <= 0) return false;

    // Mirror the AddInternal stack-merging logic in dry-run mode.
    int32 Remaining = Quantity;
    const int32 MaxStack = FMath::Max(1, ItemDef->MaxStackSize);

    // Pass 1: room in existing stacks
    for (const FInventoryEntry& Entry : Items)
    {
        if (Entry.Definition.LoadSynchronous() != ItemDef) continue;
        const int32 Room = MaxStack - Entry.Quantity;
        if (Room > 0)
        {
            Remaining -= FMath::Min(Room, Remaining);
            if (Remaining <= 0) return true;
        }
    }

    // Pass 2: open new slots
    int32 FreeSlots = GetMaxSlots() - Items.Num();
    while (Remaining > 0 && FreeSlots > 0)
    {
        Remaining -= FMath::Min(MaxStack, Remaining);
        --FreeSlots;
    }

    return Remaining <= 0;
}

EInventoryResult AContainerActor::ReceiveTransfer(UItemDefinition* ItemDef, int32 Quantity, const TArray<int32>& Wear)
{
    const EInventoryResult Result = AddInternal(ItemDef, Quantity, Wear);
    if (Result == EInventoryResult::Success)
    {
        UE_LOG(LogTemp, Log, TEXT("[ContainerActor] '%s' ReceiveTransfer: '%s' x%d. UsedSlots=%d."),
            *GetName(),
            *ItemDef->DisplayName.ToString(),
            Quantity,
            Items.Num());
        OnContentsChanged.Broadcast();
    }
    return Result;
}

EInventoryResult AContainerActor::ProvideTransfer(UItemDefinition* ItemDef, int32 Quantity, TArray<int32>& OutWear)
{
    if (!ItemDef || Quantity <= 0) return EInventoryResult::FailedNotFound;

    int32 Remaining = Quantity;
    for (int32 i = Items.Num() - 1; i >= 0 && Remaining > 0; --i)
    {
        FInventoryEntry& Entry = Items[i];
        if (Entry.Definition.LoadSynchronous() != ItemDef) continue;

        const int32 Take = FMath::Min(Entry.Quantity, Remaining);
        Entry.Quantity -= Take;
        ItemWearRules::Give(OutWear, ItemWearRules::Take(Entry.Wear, Take));
        Remaining      -= Take;

        if (Entry.Quantity <= 0)
        {
            Items.RemoveAt(i);
        }
    }

    if (Remaining > 0)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[ContainerActor] '%s' ProvideTransfer '%s' x%d: only %d available."),
            *GetName(),
            *ItemDef->DisplayName.ToString(),
            Quantity,
            Quantity - Remaining);
        return EInventoryResult::FailedNotFound;
    }

    UE_LOG(LogTemp, Log, TEXT("[ContainerActor] '%s' ProvideTransfer: '%s' x%d. UsedSlots=%d."),
        *GetName(),
        *ItemDef->DisplayName.ToString(),
        Quantity,
        Items.Num());

    OnContentsChanged.Broadcast();
    return EInventoryResult::Success;
}

FText AContainerActor::GetSourceDisplayName() const
{
    if (Definition && !Definition->DisplayName.IsEmpty())
    {
        return Definition->DisplayName;
    }

    // Fallback used only when a level was placed without a Definition asset —
    // legitimate gameplay never hits this branch, but we still surface a
    // localizable header rather than the raw actor name (which may include
    // engine-generated suffixes like "_C_42").
    UE_LOG(LogTemp, Warning,
        TEXT("[ContainerActor] GetSourceDisplayName: actor '%s' has no Definition — using fallback label"),
        *GetName());

    return NSLOCTEXT("Container", "MissingDefinitionFallback", "Container");
}

EInventoryResult AContainerActor::AddInternal(UItemDefinition* ItemDef, int32 Quantity, const TArray<int32>& Wear)
{
    if (!ItemDef || Quantity <= 0)
    {
        return EInventoryResult::FailedNotFound;
    }

    int32 Remaining       = Quantity;
    TArray<int32> WearLeft = Wear;
    const int32 MaxStack  = FMath::Max(1, ItemDef->MaxStackSize);

    // Pass 1: top up existing stacks.
    for (FInventoryEntry& Entry : Items)
    {
        if (Entry.Definition.LoadSynchronous() != ItemDef) continue;
        const int32 Room = MaxStack - Entry.Quantity;
        if (Room <= 0) continue;

        const int32 Take = FMath::Min(Room, Remaining);
        Entry.Quantity += Take;
        ItemWearRules::Give(Entry.Wear, ItemWearRules::Take(WearLeft, Take));
        Remaining      -= Take;
        if (Remaining <= 0) break;
    }

    // Pass 2: open new slots.
    while (Remaining > 0)
    {
        if (Items.Num() >= GetMaxSlots())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[ContainerActor] '%s' AddInternal: ran out of slots, %d unit(s) of '%s' rejected."),
                *GetName(), Remaining, *ItemDef->DisplayName.ToString());
            return EInventoryResult::FailedInventoryFull;
        }
        FInventoryEntry NewEntry;
        NewEntry.Definition        = ItemDef;
        NewEntry.Quantity          = FMath::Min(MaxStack, Remaining);
        NewEntry.AcquiredTimestamp = FDateTime::UtcNow();
        ItemWearRules::Give(NewEntry.Wear, ItemWearRules::Take(WearLeft, NewEntry.Quantity));
        Items.Add(NewEntry);
        Remaining -= NewEntry.Quantity;
    }

    return EInventoryResult::Success;
}

// ===========================================================================
// Read access
// ===========================================================================

float AContainerActor::GetTotalWeight() const
{
    float Total = 0.f;
    for (const FInventoryEntry& Entry : Items)
    {
        const UItemDefinition* Def = Entry.Definition.LoadSynchronous();
        if (!Def) continue;
        Total += Def->WeightPerUnit * (float)Entry.Quantity;
    }
    return Total;
}

// ===========================================================================
// ISaveParticipant
// ===========================================================================

void AContainerActor::WriteSaveData_Implementation(FActorSaveData& OutData) const
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    FObjectAndNameAsStringProxyArchive Proxy(Writer, false);

    // Manual per-field serialization. FArchive does NOT have a built-in
    // operator<< for FInventoryEntry (USTRUCT), so we serialize each field
    // explicitly. Same pattern WorldItemActor uses for its primitives.
    //
    // Order: count, then for each entry [path-string, quantity, ticks].
    // The DateTime is written as raw int64 ticks (FDateTime exposes GetTicks /
    // ctor-from-ticks) to dodge the same operator<< issue.
    int32 NumItems = Items.Num();
    Proxy << NumItems;

    for (const FInventoryEntry& Entry : Items)
    {
        FString PathStr = Entry.Definition.IsNull()
            ? FString()
            : Entry.Definition.ToSoftObjectPath().ToString();

        int32  TempQuantity  = Entry.Quantity;
        int64  TempTicks     = Entry.AcquiredTimestamp.GetTicks();

        Proxy << PathStr;
        Proxy << TempQuantity;
        Proxy << TempTicks;
    }

    bool TempLooted = bHasBeenLooted;
    Proxy << TempLooted;

    // After everything else: a save from before wear simply ends above.
    for (const FInventoryEntry& Entry : Items)
    {
        TArray<int32> TempWear = Entry.Wear;
        Proxy << TempWear;
    }

    FSavePayload Payload;
    Payload.Data = MoveTemp(Bytes);
    OutData.CustomDataMap.Add(SaveKeys::Container, MoveTemp(Payload));

    UE_LOG(LogTemp, Log, TEXT("[ContainerActor] '%s' WriteSaveData: %d entries, looted=%s."),
        *GetName(), Items.Num(), bHasBeenLooted ? TEXT("true") : TEXT("false"));
}

void AContainerActor::ReadSaveData_Implementation(const FActorSaveData& InData)
{
    const FSavePayload* Payload = InData.CustomDataMap.Find(SaveKeys::Container);
    if (!Payload)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[ContainerActor] '%s' ReadSaveData: no payload for key '%s' — keeping defaults (will re-roll loot on first open)."),
            *GetName(), *SaveKeys::Container.ToString());
        return;
    }

    FMemoryReader Reader(Payload->Data, true);
    FObjectAndNameAsStringProxyArchive Proxy(Reader, false);

    Items.Reset();

    int32 NumItems = 0;
    Proxy << NumItems;

    Items.Reserve(NumItems);
    for (int32 i = 0; i < NumItems; ++i)
    {
        FString PathStr;
        int32   TempQuantity = 0;
        int64   TempTicks    = 0;

        Proxy << PathStr;
        Proxy << TempQuantity;
        Proxy << TempTicks;

        FInventoryEntry NewEntry;
        if (!PathStr.IsEmpty())
        {
            NewEntry.Definition = TSoftObjectPtr<UItemDefinition>(FSoftObjectPath(PathStr));
        }
        NewEntry.Quantity          = TempQuantity;
        NewEntry.AcquiredTimestamp = FDateTime(TempTicks);
        Items.Add(MoveTemp(NewEntry));
    }

    Proxy << bHasBeenLooted;

    for (FInventoryEntry& Entry : Items)
    {
        if (Reader.AtEnd()) break;
        Proxy << Entry.Wear;
    }

    UE_LOG(LogTemp, Log, TEXT("[ContainerActor] '%s' ReadSaveData: %d entries, looted=%s."),
        *GetName(), Items.Num(), bHasBeenLooted ? TEXT("true") : TEXT("false"));
}

void AContainerActor::OnPostRestore_Implementation()
{
    // No visual state to refresh yet — closed/open animation, lid sprite, etc.
    // Hook reserved for when art adds them.
    OnContentsChanged.Broadcast();
}