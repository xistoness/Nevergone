// Copyright Xyzto Works

#include "Night/NightShotSubsystem.h"

#include "Night/NightCommandLine.h"
#include "Nevergone.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "DynamicRHI.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "RHIStats.h"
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
			Frame.Wait = FMath::Max(PerShotSeconds, Line.ShotSeconds);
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

void UNightShotSubsystem::ReportFrames(const FString& Name)
{
	if (FNightCommandLine::Read().ShotSeconds > 0.0f && !FrameMs.IsEmpty())
	{
		auto Mean = [](const TArray<float>& Values)
		{
			float Sum = 0.0f;

			for (const float Value : Values)
			{
				Sum += Value;
			}

			return Sum / Values.Num();
		};

		const float Average = Mean(FrameMs);

		FrameMs.Sort();

		FTextureMemoryStats Memory;

		RHIGetTextureMemoryStats(Memory);

		UE_LOG(LogNevergone, Log, TEXT("[NightShotSubsystem] Frames %s: %d, %.2f ms, p99 %.2f ms, GPU %.2f ms, textures %.0f MB"),
			*Name, FrameMs.Num(), Average, FrameMs[FMath::Min(FrameMs.Num() - 1, FrameMs.Num() * 99 / 100)], Mean(GpuMs),
			(Memory.StreamingMemorySize + Memory.NonStreamingMemorySize) / (1024.0 * 1024.0));
	}

	FrameMs.Reset();
	GpuMs.Reset();
}

void UNightShotSubsystem::Begin()
{
	if (Lens)
	{
		const FNightCommandLine Line = FNightCommandLine::Read();

		Frames = NightScenes::Build(*GetWorld(), Line.ShotSet);

		// Asked for a time, the scene is being measured.
		for (FNightFrame& Frame : Frames)
		{
			Frame.Wait = FMath::Max(Frame.Wait, Line.ShotSeconds);
		}
	}
}

void UNightShotSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Wait -= DeltaTime;

	const double Now = FPlatformTime::Seconds();

	// Nothing of the first moments: the view has just moved.
	if (bBegun && !bRequested && Frames.IsValidIndex(Index) && Frames[Index].Wait - Wait > 1.0f)
	{
		FrameMs.Add(static_cast<float>((Now - LastFrame) * 1000.0));
		GpuMs.Add(static_cast<float>(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))));
	}

	LastFrame = Now;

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
		ReportFrames(Frame.Name);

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
