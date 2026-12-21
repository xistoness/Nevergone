// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Tests/SmokeSaveSlot.h"

#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/CharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMeshActor.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "Types/CoverRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneCoverCamera
{
	// A stage of its own, high above the level so nothing there is in the way.
	const FVector Stage(0.0, 0.0, 20000.0);

	constexpr float WallHalfLength = 400.0f;

	constexpr float HighWall = 300.0f;

	constexpr float LowWall = 110.0f;

	// The gap left between the wall and the capsule: pressed against it.
	constexpr float Gap = 1.0f;

	// Long enough for the camera to blend.
	constexpr double SettleSeconds = 1.2;

	// And for a crouched slide to get to the edge and stop there first.
	constexpr double SlideSeconds = 1.0;

	// How near an edge the survivor can enter: from there it goes on to the edge.
	constexpr float EntryAlong = 340.0f;

	// How far inside the edge the survivor stops, by default, and by how much it
	// may miss.
	constexpr float BodyInset = 35.0f;

	constexpr float StopTolerance = 5.0f;

	// Something sticking out of low cover, under the top and next to the body.
	constexpr float LipAlong = -200.0f;

	constexpr float LipDepth = 4.0f;

	// How far under the top the camera hides, by default.
	constexpr float CameraBelowTop = 10.0f;

	// The front of both walls faces -X, so the survivor's right is -Y.
	const FVector Normal(-1.0, 0.0, 0.0);

	// The camera never moves faster than this, nor may a frame be judged by less
	// than MinJump: anything beyond is a pop. The blends start at ~500 cm/s.
	constexpr double MaxCameraSpeed = 900.0;

	constexpr double MinJump = 8.0;

	// One spot against a wall and what the camera must do there.
	struct FCase
	{
		const TCHAR* Name;

		bool bLow = false;

		// Where along the wall, to the survivor's right from its middle.
		float Along = 0.0f;

		// The camera's yaw and pitch, 0 looking straight at the wall: on the way
		// in, or once peeking for a peek (hiding looks at the wall by itself).
		float Yaw = 0.0f;

		float Pitch = -10.0f;

		bool bPeek = false;

		// How far along the wall the camera must be from the survivor.
		float MinSide = 0.0f;

		float MaxSide = 0.0f;

		// Leave the cover at the end, still beside the wall, and look at that too.
		bool bLeave = false;

		// Keep pushing the look while hiding: it must do nothing.
		bool bPushLook = false;

		// Hold the stick into the wall from the entry on.
		bool bHoldStick = false;

		// Slide on towards the nearest edge from the entry on.
		bool bSlide = false;
	};

	const TArray<FCase>& GetCases()
	{
		// The edges are at 400. By default the side is 50 and the peek goes 50
		// past the edge.
		// Looking aside in a peek the arm (100) swings the camera along the wall too.
		static const TArray<FCase> Cases = {
			{ TEXT("Middle of high cover"), false, 0.0f, 0.0f, -10.0f, false, -3.0f, 3.0f, true },
			{ TEXT("Entered looking aside, pushing the look"), false, 0.0f, 35.0f, 20.0f, false, -3.0f, 3.0f, true, true },
			{ TEXT("Ran into high cover towards the camera"), false, 0.0f, 180.0f, -10.0f, false, -3.0f, 3.0f, false, false, true },
			{ TEXT("Near the right edge"), false, 340.0f, 0.0f, -10.0f, false, -55.0f, -45.0f },
			{ TEXT("Near the left edge"), false, -340.0f, 0.0f, -10.0f, false, 45.0f, 55.0f },
			{ TEXT("Peek at the right edge"), false, 390.0f, 0.0f, -10.0f, true, 78.0f, 92.0f },
			{ TEXT("Peek at the left edge"), false, -390.0f, 0.0f, -10.0f, true, -92.0f, -78.0f },
			{ TEXT("Slid to the right edge"), false, 200.0f, 0.0f, -10.0f, true, 78.0f, 92.0f, false, false, false, true },
			{ TEXT("Slid to the left edge"), false, -200.0f, 0.0f, -10.0f, true, -92.0f, -78.0f, false, false, false, true },
			{ TEXT("Slid to the edge of low cover"), true, 200.0f, 0.0f, -10.0f, false, -55.0f, -45.0f, false, false, false, true },
			{ TEXT("Peek at the right edge, looking right"), false, 390.0f, -30.0f, -10.0f, true, 12.0f, 38.0f },
			{ TEXT("Peek at the right edge, looking left"), false, 390.0f, 30.0f, -10.0f, true, 110.0f, 136.0f },
			{ TEXT("Peek at the left edge, looking right"), false, -390.0f, -30.0f, -10.0f, true, -136.0f, -110.0f },
			{ TEXT("Peek at the left edge, looking left"), false, -390.0f, 30.0f, -35.0f, true, -47.0f, -21.0f },
			{ TEXT("Middle of low cover"), true, 0.0f, 0.0f, -10.0f, false, -3.0f, 3.0f },
			{ TEXT("Next to a lip in low cover"), true, LipAlong, 0.0f, -10.0f, false, -3.0f, 3.0f },
			{ TEXT("Peek over low cover"), true, 0.0f, 0.0f, -10.0f, true, -3.0f, 3.0f, true },
			{ TEXT("Peek over low cover, looking down"), true, 0.0f, 0.0f, -30.0f, true, -3.0f, 3.0f },
		};

		return Cases;
	}

	void SpawnBox(UWorld& World, const FVector& Center, const FVector& Size,
		const TCHAR* Shape = TEXT("/Engine/BasicShapes/Cube.Cube"))
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, Shape);

		AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);

		if (!Cube || !Actor)
		{
			return;
		}

		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();

		Mesh->SetMobility(EComponentMobility::Movable);

		Mesh->SetStaticMesh(Cube);

		Actor->SetActorScale3D(Size / 100.0);

		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	}

	// Puts the player's own survivor (the Blueprint, with its values) against
	// a wall, case by case, and reads where the camera ends up.
	class FCheckCameraCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();

			UWorld* World = AutomationCommon::GetAnyGameWorld();

			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;

			ACharacterBase* Survivor = Controller ? Cast<ACharacterBase>(Controller->GetPawn()) : nullptr;

			UExcursionCoverComponent* Cover = Survivor
				? Survivor->FindComponentByClass<UExcursionCoverComponent>() : nullptr;

			if (!Test || !Cover || !Controller->PlayerCameraManager)
			{
				if (Test)
				{
					Test->AddError(TEXT("No player survivor with a cover component in the level"));
				}

				return true;
			}

			if (!bStageBuilt)
			{
				bStageBuilt = true;

				OwnTargetOffset = Survivor->GetCameraBoom()->TargetOffset;

				// Two walls back to back on one floor, 2000 apart.
				SpawnBox(*World, Stage + FVector(1000.0, 0.0, -50.0), FVector(4000.0, 2000.0, 100.0));

				SpawnBox(*World, GetWallFront(false) + FVector(10.0, 0.0, HighWall * 0.5), FVector(20.0, WallHalfLength * 2.0, HighWall));

				SpawnBox(*World, GetWallFront(true) + FVector(10.0, 0.0, LowWall * 0.5), FVector(20.0, WallHalfLength * 2.0, LowWall));

				SpawnBox(*World, GetWallFront(true) + CoverRules::SlideTangent(Normal) * LipAlong
					+ Normal * (LipDepth * 0.5) + FVector(0.0, 0.0, 80.0), FVector(LipDepth, 100.0, 10.0));
			}

			const TArray<FCase>& Cases = GetCases();

			const FCase& Case = Cases[Index];

			WatchForPops(*Test, *World, *Controller, Case);

			if (Case.bPushLook && Step != EStep::Place && Step != EStep::Enter)
			{
				PushLook(*Test, *Controller);
			}

			// Running into the wall with the camera in front: the stick is down.
			if (Case.bHoldStick && Step == EStep::Settle)
			{
				if (UExplorationModeComponent* Mode = Survivor->FindComponentByClass<UExplorationModeComponent>())
				{
					// Halfway a second key for a moment, as if to slide: read by the
					// turned view, neither may leave the cover.
					const bool bSecondKey = HasWaited(0.6) && !HasWaited(0.8);

					Mode->Input_Move(bSecondKey ? 1.0f : 0.0f, -1.0f);
				}
			}

			// The camera looks at the wall: its right is the survivor's left.
			if (Case.bSlide && Step == EStep::Settle)
			{
				if (UExplorationModeComponent* Mode = Survivor->FindComponentByClass<UExplorationModeComponent>())
				{
					Mode->Input_Move(Case.Along > 0.0f ? -1.0f : 1.0f, 0.0f);
				}
			}

			switch (Step)
			{
			case EStep::Place:
				Place(*Survivor, *Controller, *Cover, Case);

				Next(EStep::Enter);

				return false;

			case EStep::Enter:
				// A moment to land on the floor.
				if (!HasWaited(0.3))
				{
					return false;
				}

				if (!Cover->TryEnterCover(-Normal))
				{
					Test->AddError(FString::Printf(TEXT("%s: no cover to enter"), Case.Name));

					return Advance(*Cover);
				}

				Survivor->SetActorLocation(Survivor->GetActorLocation()
					+ CoverRules::SlideTangent(Normal) * (Case.Along - GetEntryAlong(Case)));

				Next(EStep::Settle);

				return false;

			case EStep::Settle:
				if (!HasWaited(SettleSeconds + (Case.bSlide ? SlideSeconds : 0.0)))
				{
					return false;
				}

				HiddenHeight = GetCamera(*Controller).Z;

				if (!Case.bPeek)
				{
					Check(*Test, *World, *Survivor, *Controller, *Cover, Case);

					return Finish(*Cover, Case);
				}

				if (!Cover->BeginPeek())
				{
					Test->AddError(FString::Printf(TEXT("%s: the peek did not start"), Case.Name));

					return Advance(*Cover);
				}

				Controller->SetControlRotation(FRotator(Case.Pitch, Case.Yaw, 0.0));

				Next(EStep::Peek);

				return false;

			case EStep::Peek:
				if (!HasWaited(SettleSeconds))
				{
					return false;
				}

				Check(*Test, *World, *Survivor, *Controller, *Cover, Case);

				return Finish(*Cover, Case);

			case EStep::Leave:
				if (!HasWaited(SettleSeconds))
				{
					return false;
				}

				Test->TestTrue(FString::Printf(TEXT("%s: the pivot goes back after leaving"), Case.Name),
					Survivor->GetCameraBoom()->TargetOffset.Equals(OwnTargetOffset, 0.5));

				// Out of cover the same input turns the view: it was the cover
				// holding it, not a push that never got there.
				if (Case.bPushLook)
				{
					Test->TestTrue(FString::Printf(TEXT("%s: the look works again after leaving"), Case.Name),
						FMath::Abs(FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw)) > 5.0);
				}

				return Advance(*Cover);
			}

			return true;
		}

	private:
		enum class EStep : uint8 { Place, Enter, Settle, Peek, Leave };

		static FVector GetWallFront(bool bLow)
		{
			return Stage + FVector(bLow ? 2000.0 : 0.0, 0.0, 0.0);
		}

		// The player's own look input, as the mouse or the stick sends it.
		static void PushLook(FAutomationTestBase& Test, const APlayerController& Controller)
		{
			const FObjectProperty* Property = FindFProperty<FObjectProperty>(Controller.GetClass(), TEXT("LookInput"));

			const UInputAction* Look = Property
				? Cast<UInputAction>(Property->GetObjectPropertyValue_InContainer(&Controller)) : nullptr;

			UEnhancedInputLocalPlayerSubsystem* Input =
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller.GetLocalPlayer());

			if (!Look || !Input)
			{
				Test.AddError(TEXT("No look input to push"));

				return;
			}

			Input->InjectInputForAction(Look, FInputActionValue(FVector2D(0.2, 0.1)), {}, {});
		}

		static float GetEntryAlong(const FCase& Case)
		{
			return FMath::Clamp(Case.Along, -EntryAlong, EntryAlong);
		}

		static FVector GetCamera(const APlayerController& Controller)
		{
			return Controller.PlayerCameraManager->GetCameraLocation();
		}

		bool HasWaited(double Seconds) const
		{
			return FPlatformTime::Seconds() - StepStart >= Seconds;
		}

		void Next(EStep NewStep)
		{
			Step = NewStep;

			StepStart = FPlatformTime::Seconds();
		}

		// The end of a case, or the way out of the cover first.
		bool Finish(UExcursionCoverComponent& Cover, const FCase& Case)
		{
			if (!Case.bLeave)
			{
				return Advance(Cover);
			}

			Cover.ExitCover(ECoverExitReason::Forced);

			Next(EStep::Leave);

			return false;
		}

		// Every frame from the entry on, the camera must not jump. The test itself
		// moves the survivor to the edge, and there the entry does not count.
		void WatchForPops(FAutomationTestBase& Test, const UWorld& World, const APlayerController& Controller, const FCase& Case)
		{
			const FVector Camera = GetCamera(Controller);

			const double Seconds = FMath::Max(World.GetDeltaSeconds(), LastSeconds);

			const bool bMovedByTest = Step == EStep::Place || Step == EStep::Enter
				|| (Step == EStep::Settle && Case.Along != GetEntryAlong(Case))
				// The turn at the start of a peek, and the look pushed after leaving.
				// Turning half around, the arm slides along the wall.
				|| Case.bHoldStick
				|| (Step == EStep::Peek && !HasWaited(0.05)) || (Step == EStep::Leave && Case.bPushLook);

			const double Jump = FVector::Dist(Camera, LastCamera);

			if (!bMovedByTest && Jump > FMath::Max(MinJump, MaxCameraSpeed * Seconds))
			{
				Test.AddError(FString::Printf(TEXT("%s: the camera jumped %.1f cm in a frame of %.3f s (step %d, %.2f s in)"),
					Case.Name, Jump, Seconds, static_cast<int32>(Step), FPlatformTime::Seconds() - StepStart));
			}

			LastCamera = Camera;

			LastSeconds = World.GetDeltaSeconds();
		}

		// On to the next case. True when there is none left.
		bool Advance(UExcursionCoverComponent& Cover)
		{
			Cover.ExitCover(ECoverExitReason::Forced);

			++Index;

			Next(EStep::Place);

			return Index >= GetCases().Num();
		}

		static void Place(ACharacterBase& Survivor, APlayerController& Controller, UExcursionCoverComponent& Cover,
			const FCase& Case)
		{
			Cover.ExitCover(ECoverExitReason::Forced);

			Survivor.GetCharacterMovement()->StopMovementImmediately();

			const UCapsuleComponent* Capsule = Survivor.GetCapsuleComponent();

			const FVector Spot = GetWallFront(Case.bLow) + Normal * (Capsule->GetScaledCapsuleRadius() + Gap
					+ (Case.bLow && Case.Along == LipAlong ? LipDepth : 0.0f))
				+ CoverRules::SlideTangent(Normal) * GetEntryAlong(Case)
				+ FVector(0.0, 0.0, Capsule->GetScaledCapsuleHalfHeight() + 3.0);

			Survivor.SetActorLocationAndRotation(Spot, (-Normal).Rotation(), false, nullptr, ETeleportType::ResetPhysics);

			Controller.SetControlRotation(Case.bPeek ? FRotator(-10.0, 0.0, 0.0) : FRotator(Case.Pitch, Case.Yaw, 0.0));
		}

		void Check(FAutomationTestBase& Test, const UWorld& World, const ACharacterBase& Survivor,
			const APlayerController& Controller, const UExcursionCoverComponent& Cover, const FCase& Case) const
		{
			const FVector Camera = GetCamera(Controller);

			const double Side = FVector::DotProduct(Camera - Survivor.GetActorLocation(), CoverRules::SlideTangent(Normal));

			Test.AddInfo(FString::Printf(TEXT("%s: camera %.1f cm along the cover, %.1f cm above the floor (%.1f before the peek)"),
				Case.Name, Side, Camera.Z - Stage.Z, HiddenHeight - Stage.Z));

			Test.TestTrue(FString::Printf(TEXT("%s: still in cover"), Case.Name), Cover.IsInCover());

			Test.TestEqual(FString::Printf(TEXT("%s: peeking"), Case.Name), Cover.IsPeeking(), Case.bPeek);

			Test.TestTrue(FString::Printf(TEXT("%s: camera at %.1f along the cover, expected %.0f to %.0f"),
				Case.Name, Side, Case.MinSide, Case.MaxSide), Side >= Case.MinSide && Side <= Case.MaxSide);

			const double Along = FVector::DotProduct(Survivor.GetActorLocation() - Stage, CoverRules::SlideTangent(Normal));

			// At an edge, all of the body stays in the cover.
			if (Case.bSlide || FMath::Abs(Case.Along) > EntryAlong)
			{
				Test.TestTrue(FString::Printf(TEXT("%s: the body stops inside the edge (%.1f from it)"), Case.Name,
					WallHalfLength - FMath::Abs(Along)),
					FMath::Abs(WallHalfLength - FMath::Abs(Along) - BodyInset) <= StopTolerance);
			}

			// And the throw still leaves from past it.
			if (Case.bPeek && !Case.bLow)
			{
				FVector Origin;

				const bool bThrows = Cover.GetPeekThrowOrigin(Origin);

				const double Past = FMath::Abs(FVector::DotProduct(Origin - Stage, CoverRules::SlideTangent(Normal))) - WallHalfLength;

				Test.TestTrue(FString::Printf(TEXT("%s: the throw leaves %.1f past the edge"), Case.Name, Past),
					bThrows && Past > 20.0);
			}

			if (Case.bHoldStick)
			{
				Test.TestTrue(FString::Printf(TEXT("%s: the second key slides"), Case.Name),
					FMath::Abs(Survivor.GetActorLocation().Y - Stage.Y) > 15.0);
			}

			// Hiding, the view is at the wall whatever the player does, and low
			// cover hides the body of who stands a few steps past it, if not the head.
			if (!Case.bPeek)
			{
				const FRotator View = Controller.PlayerCameraManager->GetCameraRotation();

				Test.TestTrue(FString::Printf(TEXT("%s: the view is at the wall (yaw %.1f, pitch %.1f)"), Case.Name,
					View.Yaw, FRotator::NormalizeAxis(View.Pitch)),
					FMath::Abs(FRotator::NormalizeAxis(View.Yaw)) < 2.0
						&& FMath::Abs(FRotator::NormalizeAxis(View.Pitch) + 10.0) < 2.0);

				const FVector Chest = GetWallFront(Case.bLow) - Normal * 320.0
					+ CoverRules::SlideTangent(Normal) * FVector::DotProduct(Camera - Stage, CoverRules::SlideTangent(Normal))
					+ FVector(0.0, 0.0, 120.0);

				Test.TestTrue(FString::Printf(TEXT("%s: who stands past the cover is hidden"), Case.Name),
					World.LineTraceTestByChannel(Camera, Chest, ECC_Visibility,
						FCollisionQueryParams(SCENE_QUERY_STAT(CoverCameraTest), false, &Survivor)));
			}

			// The same height everywhere, whatever sticks out of the furniture.
			if (Case.bLow && !Case.bPeek)
			{
				Test.TestTrue(FString::Printf(TEXT("%s: camera %.1f above the floor, just under the top"), Case.Name,
					Camera.Z - Stage.Z), FMath::Abs(Camera.Z - Stage.Z - (LowWall - CameraBelowTop)) <= 3.0);
			}

			// What is in the middle of the screen is past the wall, not on it.
			if (Case.bPeek)
			{
				const FVector View = Controller.PlayerCameraManager->GetCameraRotation().Vector();

				const double ToWall = FVector::DotProduct(GetWallFront(Case.bLow) - Camera, -Normal);

				const FVector Past = Camera + View * ((ToWall + 30.0) / FVector::DotProduct(View, -Normal));

				Test.TestFalse(FString::Printf(TEXT("%s: the wall is in the way of the camera"), Case.Name),
					World.LineTraceTestByChannel(Camera, Past, ECC_Visibility,
						FCollisionQueryParams(SCENE_QUERY_STAT(CoverCameraTest), false, &Survivor)));
			}

			// Peeking over the top is for seeing over it.
			if (Case.bPeek && Case.bLow)
			{
				Test.TestTrue(FString::Printf(TEXT("%s: camera rises"), Case.Name), Camera.Z > HiddenHeight + 30.0);

				Test.TestTrue(FString::Printf(TEXT("%s: camera above the cover"), Case.Name), Camera.Z > Stage.Z + LowWall + 10.0);
			}

			Test.TestTrue(FString::Printf(TEXT("%s: camera in front of the wall"), Case.Name),
				FVector::DotProduct(Camera - GetWallFront(Case.bLow), Normal) > 5.0);

			Test.TestFalse(FString::Printf(TEXT("%s: camera inside something"), Case.Name),
				World.OverlapBlockingTestByChannel(Camera, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(5.0f),
					FCollisionQueryParams(SCENE_QUERY_STAT(CoverCameraTest), false, &Survivor)));
		}

		bool bStageBuilt = false;

		int32 Index = 0;

		EStep Step = EStep::Place;

		double StepStart = FPlatformTime::Seconds();

		double HiddenHeight = 0.0;

		// The boom's pivot offset before any cover.
		FVector OwnTargetOffset = FVector::ZeroVector;

		FVector LastCamera = FVector::ZeroVector;

		double LastSeconds = 0.0;
	};

	// From where the slide stops, on to other covers past a gap: a piece as
	// narrow as the body, then a column.
	class FCheckSwitchCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();

			UWorld* World = AutomationCommon::GetAnyGameWorld();

			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;

			ACharacterBase* Survivor = Controller ? Cast<ACharacterBase>(Controller->GetPawn()) : nullptr;

			UExcursionCoverComponent* Cover = Survivor
				? Survivor->FindComponentByClass<UExcursionCoverComponent>() : nullptr;

			UExplorationModeComponent* Mode = Survivor
				? Survivor->FindComponentByClass<UExplorationModeComponent>() : nullptr;

			// The first command already told what is missing.
			if (!Test || !Cover || !Mode)
			{
				return true;
			}

			const FVector Right = CoverRules::SlideTangent(Normal);

			const FVector Origin = Stage + FVector(0.0, 6000.0, 0.0);

			const FVector Body = Survivor->GetActorLocation() - Origin;

			const double Along = FVector::DotProduct(Body, Right);

			const FVector FromColumn = (Body - Right * ColumnAlong - FVector(ColumnRadius, 0.0, 0.0)).GetSafeNormal2D();

			const double Waited = FPlatformTime::Seconds() - StepStart;

			// The clock runs from the first step on, not from when this was queued.
			if (Step > 0 && Waited > 8.0)
			{
				Test->AddError(FString::Printf(TEXT("Switching: stuck at step %d, %.1f along, %s"), Step, Along,
					Cover->IsInCover() ? TEXT("in cover") : TEXT("out of cover")));

				Cover->ExitCover(ECoverExitReason::Forced);

				return true;
			}

			switch (Step)
			{
			case 0:
			{
				SpawnBox(*World, Origin + FVector(0.0, 0.0, -50.0), FVector(2000.0, 2000.0, 100.0));

				SpawnBox(*World, Origin - Right * 200.0 + FVector(10.0, 0.0, HighWall * 0.5), FVector(20.0, 400.0, HighWall));

				SpawnBox(*World, Origin + Right * NarrowAlong + FVector(10.0, 0.0, HighWall * 0.5),
					FVector(20.0, NarrowWidth, HighWall));

				SpawnBox(*World, Origin + Right * ColumnAlong + FVector(ColumnRadius, 0.0, HighWall * 0.5),
					FVector(ColumnRadius * 2.0, ColumnRadius * 2.0, HighWall), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

				const UCapsuleComponent* Capsule = Survivor->GetCapsuleComponent();

				Survivor->GetCharacterMovement()->StopMovementImmediately();

				Survivor->SetActorLocationAndRotation(Origin - Right * 100.0 + Normal * (Capsule->GetScaledCapsuleRadius() + Gap)
					+ FVector(0.0, 0.0, Capsule->GetScaledCapsuleHalfHeight() + 3.0), (-Normal).Rotation(), false, nullptr,
					ETeleportType::ResetPhysics);

				Controller->SetControlRotation(FRotator(-10.0, 0.0, 0.0));

				return Next();
			}

			case 1:
				return Waited > 0.3 && Cover->TryEnterCover(-Normal) ? Next() : false;

			case 2:
				// Along the wall, stopping, and over the gap.
				Mode->Input_Move(-1.0f, 0.0f);

				return !Cover->IsSwitching() && Along > NarrowAlong - NarrowWidth ? Next() : false;

			case 3:
				if (Waited < 0.8)
				{
					return false;
				}

				Test->TestTrue(FString::Printf(TEXT("Narrow piece: the body is in its middle (%.1f off)"), Along - NarrowAlong),
					FMath::Abs(Along - NarrowAlong) <= StopTolerance);

				CheckPeek(*Test, *Cover, TEXT("Narrow piece, sent right"), 1.0f);

				return Next();

			case 4:
				// Not long enough to switch back.
				if (Waited < 0.1)
				{
					Mode->Input_Move(1.0f, 0.0f);

					return false;
				}

				CheckPeek(*Test, *Cover, TEXT("Narrow piece, sent left"), -1.0f);

				return Next();

			case 5:
				Mode->Input_Move(-1.0f, 0.0f);

				return !Cover->IsSwitching() && Along > (NarrowAlong + ColumnAlong) * 0.5 ? Next() : false;

			case 6:
				// The stick let go, for the view to turn to where it leans now.
				if (Waited < 1.0)
				{
					return false;
				}

				ColumnStart = FromColumn;

				return Next();

			default:
				// Goes on round the column. Gets nowhere, and the time above runs
				// out, if what curves is taken for an edge.
				Mode->Input_Move(-1.0f, 0.0f);

				if (!Cover->IsInCover() || FVector::DotProduct(FromColumn, ColumnStart) < 0.5)
				{
					Test->TestTrue(TEXT("Column: still in cover going round it"), Cover->IsInCover());

					Cover->ExitCover(ECoverExitReason::Forced);

					return true;
				}

				return false;
			}
		}

	private:
		static constexpr float NarrowAlong = 130.0f;

		static constexpr float NarrowWidth = 50.0f;

		static constexpr float ColumnAlong = 280.0f;

		static constexpr float ColumnRadius = 28.0f;

		static void CheckPeek(FAutomationTestBase& Test, UExcursionCoverComponent& Cover, const TCHAR* What, float Side)
		{
			Test.TestTrue(FString::Printf(TEXT("%s: peeks"), What), Cover.BeginPeek());

			Test.TestEqual(FString::Printf(TEXT("%s: to that side"), What), Cover.GetPeekSide(), Side);

			Cover.EndPeek();
		}

		bool Next()
		{
			++Step;

			StepStart = FPlatformTime::Seconds();

			return false;
		}

		int32 Step = 0;

		// Where the body was from the column's axis, before going round.
		FVector ColumnStart = FVector::ZeroVector;

		double StepStart = FPlatformTime::Seconds();
	};
}

// The cover camera with the player's real Blueprint: its arm, its capsule and
// its camera values, against walls built for the test. The rules alone cannot
// tell that the walls leave the camera no room.
// Tests run in alphabetical order, and the name keeps this one after the smoke
// tests: they leave this level open, and leaving a level logs Errors (the
// characters trace their own end that way) that would fail them.
// Meant to run with -game: in the editor the map would load without playing.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverCameraLevelTest, "Nevergone.World.CoverCamera",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverCameraLevelTest::RunTest(const FString& Parameters)
{
	static const TCHAR* MapName = TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01");

	if (!AutomationOpenMap(MapName))
	{
		AddError(FString::Printf(TEXT("Could not open %s"), MapName));
		return false;
	}

	// The engine's periodic garbage collection may land here, and the characters
	// trace it as an Error. Nothing to do with the camera.
	AddExpectedErrorPlain(TEXT("[BaseCharacter]: BeginDestroy"), EAutomationExpectedErrorFlags::Contains, -1);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCoverCamera::FCheckCameraCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCoverCamera::FCheckSwitchCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
