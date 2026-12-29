// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Tests/NightTestStage.h"
#include "Tests/SmokeSaveSlot.h"

#include "ActorComponents/ExcursionCoverComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneCameraWall
{
	// A stage of its own, high above the level so nothing there is in the way.
	const FVector Stage(0.0, 0.0, 20000.0);

	constexpr float HighWall = 300.0f;

	// The perimeter's, the tallest that counts as low.
	constexpr float LowWall = 150.0f;

	// Between the wall and the capsule: leaning on it.
	constexpr float Gap = 1.0f;

	constexpr float WallThickness = 20.0f;

	constexpr double SettleSeconds = 1.2;

	// How far the camera may be from its own height, in cm.
	constexpr double HeightTolerance = 2.0;

	struct FCase
	{
		const TCHAR* Name;

		// 0 for open ground: what the others are measured against.
		float Wall = 0.0f;

		// Where the wall is, seen from the camera: 0 ahead, 90 to the right.
		float Bearing = 0.0f;

		bool bAim = false;
	};

	const TArray<FCase>& GetCases()
	{
		static const TArray<FCase> Cases = {
			{ TEXT("Open ground") },
			{ TEXT("Low wall to the right"), LowWall, 90.0f },
			{ TEXT("Low wall ahead"), LowWall, 0.0f },
			{ TEXT("Low wall to the left"), LowWall, -90.0f },
			{ TEXT("Low wall behind"), LowWall, 180.0f },
			{ TEXT("Low wall at a slant"), LowWall, 45.0f },
			{ TEXT("High wall to the right"), HighWall, 90.0f },
			{ TEXT("High wall ahead"), HighWall, 0.0f },
			{ TEXT("High wall to the left"), HighWall, -90.0f },
			{ TEXT("High wall behind"), HighWall, 180.0f },
			{ TEXT("High wall at a slant"), HighWall, 45.0f },
			{ TEXT("Aiming, open ground"), 0.0f, 0.0f, true },
			{ TEXT("Aiming, low wall to the right"), LowWall, 90.0f, true },
			{ TEXT("Aiming, low wall ahead"), LowWall, 0.0f, true },
			{ TEXT("Aiming, high wall to the right"), HighWall, 90.0f, true },
			{ TEXT("Aiming, high wall ahead"), HighWall, 0.0f, true },
		};

		return Cases;
	}

	AStaticMeshActor* SpawnBox(UWorld& World, const FVector& Center, const FRotator& Turn, const FVector& Size)
	{
		AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Center, Turn);

		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();

		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));

		Actor->SetActorScale3D(Size / 100.0);

		return Actor;
	}

	// The player's own survivor, leaning on a wall on every side of the view.
	class FCheckCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();

			UWorld* World = AutomationCommon::GetAnyGameWorld();

			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;

			ACharacterBase* Survivor = Controller ? Cast<ACharacterBase>(Controller->GetPawn()) : nullptr;

			if (!Test || !Survivor || !Survivor->FindComponentByClass<UExcursionCoverComponent>())
			{
				if (Test)
				{
					Test->AddError(TEXT("No player survivor with a cover component in the level"));
				}

				return true;
			}

			ANightPlayerController* Night = Cast<ANightPlayerController>(Controller);

			// The excursion has no aim of its own.
			while (Index < GetCases().Num() && GetCases()[Index].bAim && !Night)
			{
				++Index;
			}

			if (Index >= GetCases().Num())
			{
				return true;
			}

			const FCase& Case = GetCases()[Index];

			const FRotator Look(-10.0, 0.0, 0.0);

			Controller->SetControlRotation(Look);

			const FVector ToWall = FRotator(0.0, Case.Bearing, 0.0).Vector();

			const float Radius = Survivor->GetCapsuleComponent()->GetScaledCapsuleRadius();

			if (!bPlaced)
			{
				bPlaced = true;

				if (!Floor)
				{
					Floor = SpawnBox(*World, Stage - FVector(0.0, 0.0, 50.0), FRotator::ZeroRotator, FVector(4000.0, 4000.0, 100.0));
				}

				if (Case.Wall > 0.0f)
				{
					Wall = SpawnBox(*World, Stage + ToWall * (Radius + Gap + WallThickness * 0.5) + FVector(0.0, 0.0, Case.Wall * 0.5),
						ToWall.Rotation(), FVector(WallThickness, 1200.0, Case.Wall));
				}

				Survivor->GetCharacterMovement()->StopMovementImmediately();
				Survivor->SetActorLocationAndRotation(Stage + FVector(0.0, 0.0, Survivor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0),
					FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);

				if (Night)
				{
					Night->Input_Aim(Case.bAim);
				}

				Start = World->GetTimeSeconds();
			}

			if (World->GetTimeSeconds() - Start < SettleSeconds)
			{
				return false;
			}

			const FVector Camera = Controller->PlayerCameraManager->GetCameraLocation() - Survivor->GetActorLocation();

			const FString Name = FString(Case.Name) + TEXT(": ");

			Test->AddInfo(Name + FString::Printf(TEXT("camera %.1f behind, %.1f to the right, %.1f up"), -Camera.X, Camera.Y, Camera.Z));

			if (Case.Wall <= 0.0f)
			{
				Open = Camera;
			}
			else
			{
				Check(*Test, *World, *Survivor, Case, Name, Camera, ToWall, Radius);
			}

			if (Wall)
			{
				Wall->Destroy();
				Wall = nullptr;
			}

			++Index;

			bPlaced = false;

			return false;
		}

	private:

		void Check(FAutomationTestBase& Test, const UWorld& World, const ACharacterBase& Survivor, const FCase& Case, const FString& Name,
			const FVector& Camera, const FVector& ToWall, float Radius) const
		{
			// The arm rises with its length: a camera pushed in is lower by that alone.
			const double Rise = FMath::Tan(FMath::DegreesToRadians(10.0));

			const double Lost = (Open.X - Camera.X) * Rise;

			const bool bLow = Case.Wall < HighWall;

			Test.TestTrue(Name + FString::Printf(TEXT("keeps its height (%.1f, %.1f in the open)"), Camera.Z, Open.Z),
				Camera.Z >= Open.Z + Lost - HeightTolerance);

			if (bLow)
			{
				Test.TestTrue(Name + TEXT("not pulled in"), Camera.X <= Open.X + HeightTolerance);
				Test.TestTrue(Name + TEXT("the side is kept"), FMath::Abs(Camera.Y - Open.Y) <= HeightTolerance);
				Test.TestTrue(Name + TEXT("goes over it, not up in the air"), Camera.Z <= Open.Z + 30.0);
			}
			else
			{
				Test.TestTrue(Name + TEXT("not past the wall"), FVector::DotProduct(Camera, ToWall) < Radius + Gap - 5.0);
			}

			Test.TestFalse(Name + TEXT("inside something"), World.OverlapBlockingTestByChannel(Survivor.GetActorLocation() + Camera, FQuat::Identity,
				ECC_Camera, FCollisionShape::MakeSphere(5.0f), FCollisionQueryParams(SCENE_QUERY_STAT(CameraWallTest), false, &Survivor)));
		}

		AStaticMeshActor* Floor = nullptr;

		AStaticMeshActor* Wall = nullptr;

		FVector Open = FVector::ZeroVector;

		int32 Index = 0;

		bool bPlaced = false;

		double Start = 0.0;
	};
}

// No wall takes the camera's height, in the excursion and at night.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCameraWallTest, "Nevergone.World.CameraAtWalls",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCameraWallTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01")))
	{
		AddError(TEXT("Could not open Level_01"));

		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCameraWall::FCheckCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightCameraWallTest, "Nevergone.Night.Level.CameraAtWalls",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNightCameraWallTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]() { Stage->Mode().SetAlliesActive(false); });

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCameraWall::FCheckCommand());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
