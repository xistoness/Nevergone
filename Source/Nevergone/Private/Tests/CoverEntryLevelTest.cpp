// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Tests/SmokeSaveSlot.h"

#include "Nevergone.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Actors/KnockableProp.h"
#include "Audio/AudioSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/NoiseDefinition.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "World/ExcursionNoiseSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneCoverEntry
{
	static const TCHAR* BarrelClassPath =
		TEXT("/Game/Blueprints/Actors/KnockableObject/BP_KnockablePropCover.BP_KnockablePropCover_C");

	// A stage of its own, high above the level so nothing there is in the way.
	const FVector Stage(0.0, 0.0, 30000.0);

	// The near face of the wall, on X.
	constexpr double WallFace = 450.0;

	constexpr double WallY = -500.0;

	constexpr double BarrelX = 450.0;

	constexpr double OffAxisY = 40.0;

	constexpr double StepTimeout = 6.0;

	// Running and walking into a wall and into a knockable cover, with the real
	// survivor and the real barrel, and the cover mix through every way out.
	class FCheckEntryCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();

			World = AutomationCommon::GetAnyGameWorld();
			Controller = World ? World->GetFirstPlayerController() : nullptr;

			if (!Survivor.IsValid() && Controller)
			{
				Survivor = Cast<ACharacterBase>(Controller->GetPawn());
			}

			Cover = Survivor.IsValid() ? Survivor->FindComponentByClass<UExcursionCoverComponent>() : nullptr;
			Mode = Survivor.IsValid() ? Survivor->FindComponentByClass<UExplorationModeComponent>() : nullptr;
			Audio = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UAudioSubsystem>() : nullptr;

			if (!Test)
			{
				return true;
			}

			// The new level may not have its survivor yet, and does not need it.
			if (Step == 11 && Audio)
			{
				return CheckReload(*Test);
			}

			if (!Cover || !Mode || !Audio)
			{
				Test->AddError(TEXT("No player survivor with a cover component, or no audio subsystem"));

				return Finish();
			}

			const double Waited = FPlatformTime::Seconds() - StepStart;

			// The first step runs once, whenever the level is ready.
			if (Step > 0 && Waited > StepTimeout)
			{
				Test->AddError(FString::Printf(TEXT("Stuck at step %d: survivor at %s, %.0f cm/s, %s"), Step,
					*(Survivor->GetActorLocation() - Stage).ToCompactString(), Survivor->GetVelocity().Size2D(),
					Cover->IsInCover() ? TEXT("in cover") : TEXT("out of cover")));

				return Finish();
			}

			switch (Step)
			{
			case 0:
				return Build(*Test);

			case 1:
				if (Waited < 0.5)
				{
					return false;
				}

				Put(WallY);
				Mode->Input_SprintPressed();

				return Next();

			case 2:
				Mode->Input_Move(0.0f, 1.0f);

				if (!Cover->IsInCover())
				{
					return false;
				}

				Mode->Input_SprintReleased();

				Test->TestTrue(TEXT("Running into the wall: a noisy entry"), Cover->GetLastEntry() == ECoverEntry::Noisy);
				Test->TestTrue(TEXT("The noise comes out of the wall"), HeardFromWall());
				Test->TestTrue(TEXT("In cover: the mix is on"), Audio->IsCoverMixActive());

				Cover->ExitCover(ECoverExitReason::Stick);

				Test->TestFalse(TEXT("Out of cover: the mix is off"), Audio->IsCoverMixActive());

				Put(WallY);

				return Next();

			case 3:
				// The run is forgotten, and so is its noise.
				return Waited > 1.2 ? Next() : false;

			case 4:
				Mode->Input_Move(0.0f, 1.0f);

				if (!Cover->IsInCover())
				{
					return false;
				}

				Test->TestTrue(TEXT("Walking into the wall: silent"), Cover->GetLastEntry() == ECoverEntry::Silent);
				Test->TestFalse(TEXT("Walking into the wall: no noise"), HeardFromWall());

				CheckExits(*Test);

				PutBarrel(*Test);
				Put(0.0);
				Mode->Input_SprintPressed();

				return Next();

			case 5:
				// Into the barrel at a run, and let go once it is hit.
				if (Barrel.IsValid())
				{
					MaxTilt = FMath::Max(MaxTilt, GetTilt());
				}

				if (Waited < 1.0 || (Waited < 3.0 && !IsBarrelLoose()))
				{
					Mode->Input_Move(0.0f, 1.0f);

					bEnteredBarrel |= Cover->IsInCover();

					return false;
				}

				Test->AddInfo(FString::Printf(TEXT("After the run: survivor at %s, last entry %d; barrel box %s, trigger box %s"),
					*(Survivor->GetActorLocation() - Stage).ToCompactString(), static_cast<int32>(Cover->GetLastEntry()),
					*DescribeBox(*Barrel, UStaticMeshComponent::StaticClass()), *DescribeBox(*Barrel, UBoxComponent::StaticClass())));

				Mode->Input_SprintReleased();

				return Next();

			case 6:
			{
				if (!Barrel.IsValid())
				{
					Test->AddError(TEXT("The barrel is gone"));

					return Finish();
				}

				MaxTilt = FMath::Max(MaxTilt, GetTilt());

				if (Waited < 2.5)
				{
					return false;
				}

				Test->AddInfo(FString::Printf(TEXT("The barrel tilted up to %.0f deg and moved %.0f cm"), MaxTilt,
					FVector::Dist2D(Barrel->GetActorLocation(), BarrelStart)));

				Test->TestFalse(TEXT("Running into the barrel: no cover"), bEnteredBarrel);
				Test->TestTrue(TEXT("Running into the barrel: it falls over"), MaxTilt > 60.0);
				Test->TestFalse(TEXT("The mix never came on"), Audio->IsCoverMixActive());

				Barrel->Destroy();

				PutBarrel(*Test);

				// Again off its axis: too near its side to hide at, and it falls
				// all the same.
				if (!bOffAxis)
				{
					bOffAxis = true;
					MaxTilt = 0.0;

					Put(OffAxisY);
					Mode->Input_SprintPressed();

					Step = 4;

					return Next();
				}

				Put(0.0);

				return Next();
			}

			case 7:
				return Waited > 1.2 ? Next() : false;

			case 8:
				Mode->Input_Move(0.0f, 1.0f);

				if (!Cover->IsInCover())
				{
					return false;
				}

				Test->TestTrue(TEXT("Walking into the barrel: silent"), Cover->GetLastEntry() == ECoverEntry::Silent);
				Test->TestTrue(TEXT("Walking into the barrel: it stands"), Barrel.IsValid() && GetTilt() < 1.0
					&& FVector::Dist2D(Barrel->GetActorLocation(), BarrelStart) < 1.0);

				// The player goes to another body.
				Test->TestTrue(TEXT("Before changing bodies: the mix is on"), Audio->IsCoverMixActive());

				Controller->UnPossess();

				return Next();

			case 9:
				if (Waited < 0.3)
				{
					return false;
				}

				Test->TestFalse(TEXT("Without the player: the mix is off"), Audio->IsCoverMixActive());

				Cover->ExitCover(ECoverExitReason::Forced);

				Controller->Possess(Survivor.Get());

				Put(WallY, WallFace - Survivor->GetCapsuleComponent()->GetScaledCapsuleRadius() - 2.0);

				return Next();

			case 10:
				if (Waited < 0.3 || (!Cover->IsInCover() && !Cover->TryEnterCover(FVector::ForwardVector)))
				{
					return false;
				}

				Test->TestTrue(TEXT("Before the level reloads: the mix is on"), Audio->IsCoverMixActive());

				OldWorld = World;

				// The rest of the run gets a clean level too.
				UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World)));

				return Next();

			default:
				return Finish();
			}
		}

	private:
		bool Next()
		{
			++Step;

			StepStart = FPlatformTime::Seconds();

			return false;
		}

		bool Finish()
		{
			if (Audio && bAudioReplaced)
			{
								Audio->CoverSoundMix = OldMix.Get();
				Audio->ZombieSoundClass = OldClass.Get();
			}

			return true;
		}

		bool CheckReload(FAutomationTestBase& Test)
		{
			const double Waited = FPlatformTime::Seconds() - StepStart;

			if (OldWorld.Get() == World || Waited < 1.0)
			{
				if (Waited > StepTimeout)
				{
					Test.AddError(TEXT("The level did not reload"));

					return Finish();
				}

				return false;
			}

			Test.TestFalse(TEXT("The level reloaded: the mix is off"), Audio->IsCoverMixActive());

			return Finish();
		}

		// Stands the survivor on the stage, looking along X.
		void Put(double Y, double X = 0.0) const
		{
			Survivor->GetCharacterMovement()->StopMovementImmediately();

			Survivor->SetActorLocationAndRotation(
				Stage + FVector(X, Y, Survivor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0),
				FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);

			Controller->SetControlRotation(FRotator::ZeroRotator);
		}

		AStaticMeshActor* SpawnBlock(const FVector& Location, const FVector& Scale) const
		{
			AStaticMeshActor* Block = World->SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);

			if (Block)
			{
				UStaticMeshComponent* Mesh = Block->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				Mesh->SetCollisionProfileName(TEXT("BlockAll"));
				Block->SetActorScale3D(Scale);
			}

			return Block;
		}

		bool Build(FAutomationTestBase& Test)
		{
			SpawnBlock(Stage - FVector(0.0, 0.0, 50.0), FVector(20.0, 20.0, 1.0));

			Wall = SpawnBlock(Stage + FVector(WallFace + 50.0, WallY, 150.0), FVector(1.0, 6.0, 3.0));

			if (!Wall.IsValid())
			{
				Test.AddError(TEXT("Could not build the stage"));

				return Finish();
			}

			// Assets of its own: the ones in the game instance are the designer's.
			OldMix = Audio->CoverSoundMix;
			OldClass = Audio->ZombieSoundClass;
			bAudioReplaced = true;

			Audio->CoverSoundMix = NewObject<USoundMix>(Audio);
			Audio->ZombieSoundClass = NewObject<USoundClass>(Audio);

			UNoiseDefinition* Noise = NewObject<UNoiseDefinition>(Cover);
			Noise->NoiseTag = TAG_Noise_CoverEntry;

			if (const FObjectProperty* Property = FindFProperty<FObjectProperty>(Cover->GetClass(), TEXT("CoverEntryNoise")))
			{
				Property->SetObjectPropertyValue_InContainer(Cover, Noise);
			}
			else
			{
				Test.AddError(TEXT("No CoverEntryNoise in the cover component"));
			}

			Put(WallY);

			return Next();
		}

		// The entry noise, looked up as a listener does: at the contact point,
		// somewhere at the height of the probe.
		bool HeardFromWall() const
		{
			const UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(World);

			for (double Height = 40.0; Noise && Height < 80.0; Height += 1.0)
			{
				const FVector Point = Stage + FVector(WallFace, Survivor->GetActorLocation().Y, Height);

				if (Noise->FindNoiseSource(Survivor.Get(), Point, TAG_Noise_CoverEntry.GetTag().GetTagName()) == Wall.Get())
				{
					return true;
				}
			}

			return false;
		}

		void CheckExits(FAutomationTestBase& Test) const
		{
			// Already in cover from the walk: each way out is taken from a new entry.
			Cover->ExitCover(ECoverExitReason::Stick);

			for (const ECoverExitReason Reason : { ECoverExitReason::Stick, ECoverExitReason::Sprint, ECoverExitReason::Jump,
				ECoverExitReason::Aim, ECoverExitReason::ModeEnded, ECoverExitReason::InputSuspended, ECoverExitReason::Forced,
				ECoverExitReason::SurfaceMoved })
			{
				const FString Name = CoverRules::ExitReasonName(Reason);

				Test.TestTrue(*FString::Printf(TEXT("Enters for the %s exit"), *Name), Cover->TryEnterCover(FVector::ForwardVector));
				Test.TestTrue(*FString::Printf(TEXT("%s: the mix is on before"), *Name), Audio->IsCoverMixActive());

				Cover->ExitCover(Reason);

				Test.TestFalse(*FString::Printf(TEXT("%s: the mix is off after"), *Name), Audio->IsCoverMixActive());
			}

			// A capture or a screen.
			Test.TestTrue(TEXT("Enters before the capture"), Cover->TryEnterCover(FVector::ForwardVector));

			Mode->SetInputSuspended(true);

			Test.TestFalse(TEXT("Caught: the mix is off"), Audio->IsCoverMixActive());

			Mode->SetInputSuspended(false);
		}

		void PutBarrel(FAutomationTestBase& Test)
		{
			BarrelStart = Stage + FVector(BarrelX, 0.0, 0.0);

			UClass* Class = LoadClass<AKnockableProp>(nullptr, BarrelClassPath);

			AKnockableProp* Prop = Class
				? World->SpawnActorDeferred<AKnockableProp>(Class, FTransform(BarrelStart), nullptr, nullptr,
					ESpawnActorCollisionHandlingMethod::AlwaysSpawn)
				: nullptr;

			if (!Prop)
			{
				Test.AddError(FString::Printf(TEXT("Could not spawn %s"), BarrelClassPath));

				return;
			}

			// The rule under test is the design's, whatever the Blueprint has.
			if (const FFloatProperty* Threshold = FindFProperty<FFloatProperty>(Class, TEXT("KnockSpeedThreshold")))
			{
				Test.AddInfo(FString::Printf(TEXT("KnockSpeedThreshold in the Blueprint: %.0f"),
					Threshold->GetPropertyValue_InContainer(Prop)));

				Threshold->SetPropertyValue_InContainer(Prop, 400.0f);
			}

			Prop->FinishSpawning(FTransform(BarrelStart));

			BarrelStart = Prop->GetActorLocation();

			Barrel = Prop;
		}

		static FString DescribeBox(const AActor& Actor, TSubclassOf<UPrimitiveComponent> Class)
		{
			const UPrimitiveComponent* Component = Cast<UPrimitiveComponent>(Actor.GetComponentByClass(Class));

			const FBox Box = Component ? Component->Bounds.GetBox() : FBox(ForceInit);

			return FString::Printf(TEXT("%s to %s"), *(Box.Min - Stage).ToCompactString(), *(Box.Max - Stage).ToCompactString());
		}

		bool IsBarrelLoose() const
		{
			return Barrel.IsValid() && Cast<UPrimitiveComponent>(Barrel->GetRootComponent())->IsSimulatingPhysics();
		}

		double GetTilt() const
		{
			return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Barrel->GetActorUpVector().Z, -1.0, 1.0)));
		}

		int32 Step = 0;

		double StepStart = FPlatformTime::Seconds();

		UWorld* World = nullptr;

		APlayerController* Controller = nullptr;

		UExcursionCoverComponent* Cover = nullptr;

		UExplorationModeComponent* Mode = nullptr;

		UAudioSubsystem* Audio = nullptr;

		TWeakObjectPtr<ACharacterBase> Survivor;

		TWeakObjectPtr<UWorld> OldWorld;

		TWeakObjectPtr<AActor> Wall;

		TWeakObjectPtr<AKnockableProp> Barrel;

		FVector BarrelStart = FVector::ZeroVector;

		double MaxTilt = 0.0;

		bool bEnteredBarrel = false;

		bool bOffAxis = false;

		TWeakObjectPtr<USoundMix> OldMix;

		TWeakObjectPtr<USoundClass> OldClass;

		bool bAudioReplaced = false;
	};
}

// With the real survivor, barrel and physics. Meant to run with -game: in the
// editor the map would load without playing.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverEntryLevelTest, "Nevergone.World.CoverEntry",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverEntryLevelTest::RunTest(const FString& Parameters)
{
	static const TCHAR* MapName = TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01");

	if (!AutomationOpenMap(MapName))
	{
		AddError(FString::Printf(TEXT("Could not open %s"), MapName));
		return false;
	}

	// AMyGameMode logs this as an Error whenever a level ends, and this test ends one.
	AddExpectedErrorPlain(TEXT("GameMode EndPlay called"), EAutomationExpectedErrorFlags::Contains, 0);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCoverEntry::FCheckEntryCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
