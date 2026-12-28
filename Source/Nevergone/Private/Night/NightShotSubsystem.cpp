// Copyright Xyzto Works

#include "Night/NightShotSubsystem.h"

#include "Night/NightCommandLine.h"
#include "Nevergone.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"

namespace
{
	FString ShotNameOf(const AActor* Actor)
	{
		for (const FName& Tag : Actor->Tags)
		{
			FString Name = Tag.ToString();

			if (Name.RemoveFromStart(TEXT("Shot.")))
			{
				return Name;
			}
		}

		return FString();
	}
}

bool UNightShotSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);

	return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld()
		&& !FNightCommandLine::Read().ShotFolder.IsEmpty();
}

void UNightShotSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const FNightCommandLine Line = FNightCommandLine::Read();

	Folder = Line.ShotFolder;

	if (Line.ShotSet.StartsWith(TEXT("Scene_")))
	{
		Lens = InWorld.SpawnActor<ACameraActor>();

		Lens->GetCameraComponent()->SetConstraintAspectRatio(false);

		return;
	}

	for (TActorIterator<ACameraActor> It(&InWorld); It; ++It)
	{
		const FString Name = ShotNameOf(*It);

		if (!Name.IsEmpty() && (Line.ShotSet.IsEmpty() || Name.StartsWith(Line.ShotSet)))
		{
			FNightFrame& Frame = Frames.AddDefaulted_GetRef();

			Frame.Name = Name;
			Frame.Wait = PerShotSeconds;
			Frame.Before = [this, Camera = TWeakObjectPtr<ACameraActor>(*It)]()
			{
				GetWorld()->GetFirstPlayerController()->SetViewTarget(Camera.Get());
			};
		}
	}

	Frames.Sort([](const FNightFrame& A, const FNightFrame& B) { return A.Name < B.Name; });

	UE_LOG(LogNevergone, Log, TEXT("[NightShotSubsystem] %d cameras to photograph"), Frames.Num());
}

void UNightShotSubsystem::Look(const FNightFrame& Frame)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();

	if (Frame.Eye.IsSet())
	{
		Lens->SetActorLocationAndRotation(Frame.Eye.GetValue(), (Frame.Look - Frame.Eye.GetValue()).Rotation());

		Lens->GetCameraComponent()->SetFieldOfView(Frame.Fov);

		Player->SetViewTarget(Lens);
	}
	else if (Lens && Player->GetViewTarget() == Lens)
	{
		Player->SetViewTarget(Player->GetPawn());
	}
}

void UNightShotSubsystem::Begin()
{
	if (Lens)
	{
		Frames = NightScenes::Build(*GetWorld(), FNightCommandLine::Read().ShotSet);
	}
}

void UNightShotSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Wait -= DeltaTime;

	// Kept there: a grab would hand the view to somebody else.
	if (bBegun && Frames.IsValidIndex(Index) && Frames[Index].Eye.IsSet())
	{
		Look(Frames[Index]);
	}

	if (Wait > 0.0f)
	{
		return;
	}

	if (Index == INDEX_NONE)
	{
		Begin();

		Index = 0;
	}

	if (!Frames.IsValidIndex(Index))
	{
		UE_LOG(LogNevergone, Log, TEXT("[NightShotSubsystem] Done"));

		UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);

		Wait = 1000.0f;

		return;
	}

	const FNightFrame& Frame = Frames[Index];

	if (!bBegun)
	{
		Waited += DeltaTime;

		if (Frame.When && !Frame.When() && Waited < Frame.Patience)
		{
			return;
		}

		bBegun = true;

		Look(Frame);

		if (Frame.Before)
		{
			Frame.Before();
		}

		Wait = Frame.Wait;

		return;
	}

	if (!bRequested)
	{
		const FString File = Folder / (Frame.Name + TEXT(".png"));

		FScreenshotRequest::RequestScreenshot(File, Frame.bWidgets, false);

		UE_LOG(LogNevergone, Log, TEXT("[NightShotSubsystem] Photograph %s"), *File);

		bRequested = true;

		// Time for the file to be written before the view moves.
		Wait = 0.1f;

		return;
	}

	++Index;

	bBegun = false;
	bRequested = false;
	Waited = 0.0f;
}

TStatId UNightShotSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNightShotSubsystem, STATGROUP_Tickables);
}
