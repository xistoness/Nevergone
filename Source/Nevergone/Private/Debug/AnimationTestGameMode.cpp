// Copyright Xyzto Works

#include "Debug/AnimationTestGameMode.h"

#include "Nevergone.h"

#include "Animation/AnimSequence.h"
#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "AnimationTest"

namespace
{
	constexpr float StageApart = 65.0f;
	constexpr float StageHoldSeconds = 1.5f;

	// The meshes look along their Y.
	const FRotator MeshTurn(0.0f, -90.0f, 0.0f);

	FTransform RootAt(const UAnimSequence& Animation, float Time)
	{
		return Animation.ExtractRootTrackTransform(FAnimExtractContext(static_cast<double>(Time)), nullptr);
	}

	// Where the root has taken the body by then, over as many turns as it took.
	FTransform TravelAt(const UAnimSequence& Animation, float Seconds)
	{
		const float Length = Animation.GetPlayLength();
		const FTransform Start = RootAt(Animation, 0.0f);
		const FTransform Turn = RootAt(Animation, Length).GetRelativeTransform(Start);

		FTransform Travel = RootAt(Animation, FMath::Fmod(Seconds, Length)).GetRelativeTransform(Start);

		for (int32 Done = FMath::FloorToInt32(Seconds / Length); Done > 0; --Done)
		{
			Travel = Travel * Turn;
		}

		return Travel;
	}
}

AAnimationTestGameMode::AAnimationTestGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	DefaultPawnClass = nullptr;
	HUDClass = AAnimationTestHUD::StaticClass();

	ListAsset = TSoftObjectPtr<UAnimationTestList>(FSoftObjectPath(TEXT("/Game/Cycle/AnimationTest/DA_AnimationTest.DA_AnimationTest")));
}

void AAnimationTestGameMode::BeginPlay()
{
	Super::BeginPlay();

	List = ListAsset.LoadSynchronous();

	if (!List || !List->Body || !List->OtherBody || List->Entries.IsEmpty())
	{
		UE_LOG(LogNevergone, Error, TEXT("[AnimationTestGameMode] Nothing to show in %s"), *ListAsset.ToString());

		SetActorTickEnabled(false);

		return;
	}

	const auto Make = [this](USkeletalMesh* Mesh)
	{
		ASkeletalMeshActor* Actor = GetWorld()->SpawnActor<ASkeletalMeshActor>();

		USkeletalMeshComponent* Component = Actor->GetSkeletalMeshComponent();

		Component->SetMobility(EComponentMobility::Movable);
		Component->SetSkeletalMesh(Mesh);
		Component->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

		return Actor;
	};

	Body = Make(List->Body);
	OtherBody = Make(List->OtherBody);

	UE_LOG(LogNevergone, Log, TEXT("[AnimationTestGameMode] %s: %d bones, %.1f cm high"), *GetNameSafe(List->Body),
		List->Body->GetRefSkeleton().GetNum(), List->Body->GetImportedBounds().GetBox().GetSize().Z);

	Camera = GetWorld()->SpawnActor<ACameraActor>();
	Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	Camera->GetCameraComponent()->SetFieldOfView(50.0f);

	Step(0);

	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->SetViewTarget(Camera);
	}
}

void AAnimationTestGameMode::Step(int32 By)
{
	Index = (Index + By + List->Entries.Num()) % List->Entries.Num();
	Seconds = 0.0f;

	const FAnimationTestEntry& Entry = List->Entries[Index];

	Body->GetSkeletalMeshComponent()->PlayAnimation(Entry.Animation, true);
	OtherBody->GetSkeletalMeshComponent()->PlayAnimation(Entry.Other ? Entry.Other : Entry.Animation, true);

	// The time is set here, the same for both.
	Body->GetSkeletalMeshComponent()->SetPlayRate(0.0f);
	OtherBody->GetSkeletalMeshComponent()->SetPlayRate(0.0f);

	UE_LOG(LogNevergone, Log, TEXT("[AnimationTestGameMode] %s"), *Describe());

	Pose();
}

void AAnimationTestGameMode::Pose()
{
	const FAnimationTestEntry& Entry = List->Entries[Index];

	const auto Put = [this, &Entry](ASkeletalMeshActor& Actor, const UAnimSequence& Animation, const FVector& Place, float Yaw)
	{
		const float Length = Animation.GetPlayLength();
		const float At = Entry.bHolds ? FMath::Min(Seconds, Length - KINDA_SMALL_NUMBER) : FMath::Fmod(Seconds, Length);

		Actor.GetSkeletalMeshComponent()->SetPosition(At, false);

		const FTransform Stand(MeshTurn + FRotator(0.0f, Yaw, 0.0f), Place);

		Actor.SetActorTransform(Entry.bTravels ? TravelAt(Animation, Seconds) * Stand : Stand);
	};

	const bool bFaces = Entry.Facing > 0.0f;

	Put(*Body, *Entry.Animation, bFaces ? FVector::ZeroVector : FVector(0.0f, -StageApart, 0.0f), 0.0f);
	Put(*OtherBody, Entry.Other ? *Entry.Other : *Entry.Animation,
		bFaces ? FVector(Entry.Facing, 0.0f, 0.0f) : FVector(0.0f, StageApart, 0.0f), bFaces ? 180.0f : 0.0f);
}

void AAnimationTestGameMode::TurnCamera(float DeltaTime)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();

	const float Turn = (Player->IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (Player->IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f);
	const float Closer = (Player->IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (Player->IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f);

	// Going round by itself, until somebody takes it.
	bCameraStill |= Turn != 0.0f;

	CameraYaw += DeltaTime * (bCameraStill ? Turn * 90.0f : 20.0f);
	CameraDistance = FMath::Clamp(CameraDistance - Closer * DeltaTime * 200.0f, 90.0f, 700.0f);

	const FVector Middle = (Body->GetActorLocation() + OtherBody->GetActorLocation()) / 2.0f + FVector(0.0f, 0.0f, 90.0f);
	const FVector Eye = Middle + FRotator(-8.0f, CameraYaw + 180.0f, 0.0f).Vector() * -CameraDistance;

	Camera->SetActorLocationAndRotation(Eye, (Middle - Eye).Rotation());
}

void AAnimationTestGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	APlayerController* Player = GetWorld()->GetFirstPlayerController();

	if (!Player || !List)
	{
		return;
	}

	if (Player->WasInputKeyJustPressed(EKeys::Escape))
	{
		UKismetSystemLibrary::QuitGame(this, Player, EQuitPreference::Quit, false);

		return;
	}

	if (Player->WasInputKeyJustPressed(EKeys::Right)) Step(1);
	if (Player->WasInputKeyJustPressed(EKeys::Left)) Step(-1);
	if (Player->WasInputKeyJustPressed(EKeys::SpaceBar)) bPaused = !bPaused;
	if (Player->WasInputKeyJustPressed(EKeys::R)) bCameraStill = false;

	if (!bPaused)
	{
		Seconds += DeltaTime;

		const FAnimationTestEntry& Entry = List->Entries[Index];

		if (Entry.bHolds && Seconds > Entry.Animation->GetPlayLength() + StageHoldSeconds)
		{
			Seconds = 0.0f;
		}
	}

	Pose();
	TurnCamera(DeltaTime);
}

FString AAnimationTestGameMode::Describe() const
{
	return List ? FString::Printf(TEXT("%d/%d  %s"), Index + 1, List->Entries.Num(), *List->Entries[Index].Title) : FString();
}

void AAnimationTestGameMode::BuildFrames(TArray<FNightFrame>& OutFrames)
{
	bPaused = true;

	for (int32 Each = 0; Each < List->Entries.Num(); ++Each)
	{
		const UAnimSequence* Animation = List->Entries[Each].Animation;

		for (int32 Moment = 0; Moment < 3; ++Moment)
		{
			const float At = Animation->GetPlayLength() * (Moment + 1) / 4.0f + (List->Entries[Each].bHolds ? Animation->GetPlayLength() * Moment / 8.0f : 0.0f);

			for (const bool bSide : { false, true })
			{
				const FTransform Travel = List->Entries[Each].bTravels ? TravelAt(*Animation, At) * FTransform(MeshTurn) : FTransform::Identity;
				const FVector Middle = Travel.GetLocation() + FVector(List->Entries[Each].Facing / 2.0f, 0.0f, 85.0f);

				FNightFrame& Frame = OutFrames.AddDefaulted_GetRef();

				Frame.Name = FString::Printf(TEXT("Scene_Anim_%02d_%s_%d_%s"), Each + 1, *GetNameSafe(Animation), Moment + 1, bSide ? TEXT("Side") : TEXT("Front"));
				Frame.Wait = bSide ? 0.25f : 0.4f;
				// From the side, a little to the front: one body would hide the other.
				Frame.Eye = Middle + (bSide ? FVector(210.0f, -360.0f, 20.0f) : FVector(420.0f, 0.0f, 20.0f));
				Frame.Look = Middle;
				Frame.Fov = 50.0f;
				Frame.Before = [this, Each, At]()
				{
					Step(Each - Index);

					Seconds = At;
				};
			}
		}
	}
}

void AAnimationTestHUD::DrawHUD()
{
	Super::DrawHUD();

	const AAnimationTestGameMode* Mode = GetWorld()->GetAuthGameMode<AAnimationTestGameMode>();

	if (!Mode || !Canvas)
	{
		return;
	}

	const auto Write = [this](const FText& Text, float Y, const UFont* Font)
	{
		FCanvasTextItem Item(FVector2D(40.0f, Y), Text, Font, FLinearColor::White);

		Item.EnableShadow(FLinearColor::Black);

		Canvas->DrawItem(Item);
	};

	Write(FText::AsCultureInvariant(Mode->Describe()), 30.0f, GEngine->GetLargeFont());
	Write(LOCTEXT("Keys", "Left / Right: animation    Space: pause    A / D: turn    W / S: distance    R: go round    Esc: quit"), 60.0f, GEngine->GetMediumFont());
}

#undef LOCTEXT_NAMESPACE
