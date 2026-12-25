// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Tests/SmokeSaveSlot.h"

#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Actors/Door.h"
#include "Actors/ExcursionThrowable.h"
#include "AIController.h"
#include "Characters/CharacterBase.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/ItemDefinition.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineTools/CollisionChannels.h"
#include "EngineTools/DoorLeafNav.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "Navigation/PathFollowingComponent.h"
#include "Types/CoverRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneDoorLeaf
{
	static const TCHAR* DoorClassPath = TEXT("/Game/Blueprints/Actors/Doors/BP_Door.BP_Door_C");

	static const TCHAR* ThrownItemPath = TEXT("/Game/Data/ItemDefinition/Throwable/ID_Throwable_Canteen.ID_Throwable_Canteen");

	// A stage of its own, high above the level so nothing there is in the way.
	const FVector Stage(0.0, 0.0, 30000.0);

	// No step waits longer than this for what it expects.
	constexpr double StepTimeout = 6.0;

	template <typename ValueType>
	void SetDoorProperty(ADoor& Door, const TCHAR* Name, ValueType Value)
	{
		if (const FProperty* Property = Door.GetClass()->FindPropertyByName(Name))
		{
			*Property->ContainerPtrToValuePtr<ValueType>(&Door) = Value;
		}
	}

	// Where the leaf of a door is now, on the ground plane.
	struct FLeaf
	{
		// The middle, at the height of its bounds.
		FVector Middle = FVector::ZeroVector;

		// From the hinge to the free end, unit.
		FVector Along = FVector::ZeroVector;

		// Out of the face away from the doorway, unit.
		FVector Outside = FVector::ZeroVector;

		float HalfLength = 0.0f;

		float HalfThickness = 0.0f;
	};

	FLeaf GetLeaf(const ADoor& Door)
	{
		FLeaf Leaf;

		const UStaticMeshComponent* Mesh = Door.FindComponentByClass<UStaticMeshComponent>();

		if (!Mesh || !Mesh->GetStaticMesh())
		{
			return Leaf;
		}

		const FBoxSphereBounds Bounds = Mesh->GetStaticMesh()->GetBounds();

		const FTransform& Transform = Mesh->GetComponentTransform();

		const FVector Size = Bounds.BoxExtent * Transform.GetScale3D().GetAbs();

		Leaf.Middle = Transform.TransformPosition(Bounds.Origin);
		Leaf.Along = (Leaf.Middle - Transform.GetLocation()).GetSafeNormal2D();
		Leaf.HalfLength = FMath::Max(Size.X, Size.Y);
		Leaf.HalfThickness = FMath::Min(Size.X, Size.Y);

		const FVector Side(-Leaf.Along.Y, Leaf.Along.X, 0.0);

		const bool bToDoorway = FVector::DotProduct(Door.GetNoiseLocation() - Leaf.Middle, Side) > 0.0;

		Leaf.Outside = bToDoorway ? -Side : Side;

		return Leaf;
	}

	// What every step needs from the world.
	struct FPlayer
	{
		UWorld* World = nullptr;

		APlayerController* Controller = nullptr;

		ACharacterBase* Survivor = nullptr;

		UExcursionCoverComponent* Cover = nullptr;

		UExplorationModeComponent* Mode = nullptr;

		FPlayer()
		{
			World = AutomationCommon::GetAnyGameWorld();
			Controller = World ? World->GetFirstPlayerController() : nullptr;
			Survivor = Controller ? Cast<ACharacterBase>(Controller->GetPawn()) : nullptr;
			Cover = Survivor ? Survivor->FindComponentByClass<UExcursionCoverComponent>() : nullptr;
			Mode = Survivor ? Survivor->FindComponentByClass<UExplorationModeComponent>() : nullptr;
		}

		bool IsValid() const { return Cover && Mode; }

		float Radius() const { return Survivor->GetCapsuleComponent()->GetScaledCapsuleRadius(); }

		// Stands the survivor at Spot on the stage, looking along Facing.
		void Put(const FVector& Spot, const FVector& Facing) const
		{
			Survivor->GetCharacterMovement()->StopMovementImmediately();

			const FVector Body(Spot.X, Spot.Y, Stage.Z + Survivor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0);

			Survivor->SetActorLocationAndRotation(Body, Facing.Rotation(), false, nullptr, ETeleportType::ResetPhysics);

			Controller->SetControlRotation(Facing.Rotation());
		}
	};

	// The real door on a stage, with the player's own survivor: when the leaf
	// becomes solid, and everything that must agree with it.
	class FCheckLeafCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();

			const FPlayer Player;

			if (!Test)
			{
				return true;
			}

			if (!Player.IsValid() || (Step > 0 && !Door.IsValid()))
			{
				Test->AddError(TEXT("No player survivor with a cover component in the level, or no door on the stage"));

				return true;
			}

			const double Waited = FPlatformTime::Seconds() - StepStart;

			if (Step > 0 && Waited > StepTimeout)
			{
				Test->AddError(FString::Printf(TEXT("Stuck at step %d: door %s, leaf %s, survivor at %s, %s"), Step,
					*UEnum::GetValueAsString(Door->GetState()), Door->IsLeafSolid() ? TEXT("solid") : TEXT("not solid"),
					*(Player.Survivor->GetActorLocation() - Stage).ToCompactString(),
					Player.Cover->IsInCover() ? TEXT("in cover") : TEXT("out of cover")));

				Player.Cover->ExitCover(ECoverExitReason::Forced);

				return true;
			}

			const FVector Body = Player.Survivor->GetActorLocation();

			switch (Step)
			{
			case 0:
				return Build(*Test, Player);

			case 1:
			{
				// Opened from the back, with the survivor sent at once to where the
				// leaf will stop.
				Player.Put(Stage - FVector(150.0, 0.0, 0.0), FVector::ForwardVector);

				Test->TestTrue(TEXT("The door opens"), Door->TryOpen(Player.Survivor));

				Test->TestFalse(TEXT("Swinging: not solid"), Door->IsLeafSolid());

				const UBoxComponent* Box = Door->GetCollisionBox();

				const FVector Hinge = Door->FindComponentByClass<UStaticMeshComponent>()->GetComponentLocation();

				Occupied = FVector(Box->GetComponentLocation().X + 55.0, Hinge.Y, 0.0);

				Player.Put(Occupied, FVector::ForwardVector);

				return Next();
			}

			case 2:
				if (Waited < 1.2)
				{
					return false;
				}

				Test->TestFalse(TEXT("Somebody inside: not solid"), Door->IsLeafSolid());

				Test->TestFalse(TEXT("Somebody inside: no cover"), Door->IsLeafCover());

				Test->TestTrue(FString::Printf(TEXT("Nobody was pushed (%.1f cm)"), FVector::Dist2D(Body, Occupied)),
					FVector::Dist2D(Body, Occupied) < 1.0);

				Leaf = GetLeaf(*Door);

				Test->AddInfo(FString::Printf(TEXT("Leaf %.0f cm long and %.1f thick; ShoulderClearanceRadius of %s is %.1f"),
					Leaf.HalfLength * 2.0f, Leaf.HalfThickness * 2.0f, *GetNameSafe(Player.Survivor->GetClass()),
					GetShoulderClearance(*Player.Cover)));

				// To the doorway side of the leaf.
				Player.Put(Leaf.Middle - Leaf.Outside * 60.0, Leaf.Outside);

				return Next();

			case 3:
				if (!Door->IsLeafSolid())
				{
					return false;
				}

				CheckLines(*Test, Player);

				return Next();

			case 4:
				// Into the leaf, on foot.
				if (Waited < 0.8)
				{
					Player.Survivor->AddMovementInput(Leaf.Outside, 1.0f);

					return false;
				}

				Test->TestTrue(FString::Printf(TEXT("The leaf stops the body (%.1f cm from its middle)"), GetOut(Body)),
					GetOut(Body) < -Player.Radius());

				Test->TestFalse(TEXT("The doorway side is no cover"), Player.Cover->TryEnterCover(Leaf.Outside));

				// Out of the way of the throw.
				Player.Put(Stage - FVector(300.0, 0.0, 0.0), FVector::ForwardVector);

				return Throw(*Test, Player);

			case 5:
				return CheckThrow(*Test);

			case 6:
				// Outside, with the body sticking out past the free end.
				Player.Put(Leaf.Middle + Leaf.Along * (Leaf.HalfLength - 15.0) + Leaf.Outside * (Player.Radius() + Leaf.HalfThickness + 20.0),
					-Leaf.Outside);

				return Next();

			case 7:
				// By the stick, like any cover: forward is into the leaf.
				if (Waited < 0.3)
				{
					return false;
				}

				Player.Mode->Input_Move(0.0f, 1.0f);

				return Player.Cover->IsInCover() ? Next() : false;

			case 8:
			{
				if (Waited < 1.2)
				{
					return false;
				}

				Test->TestTrue(TEXT("In cover behind the leaf"), Player.Cover->IsInCover());

				const double ToEnd = Leaf.HalfLength - FVector::DotProduct(Body - Leaf.Middle, Leaf.Along);

				Test->TestTrue(FString::Printf(TEXT("The body stops %.1f inside the free end"), ToEnd), ToEnd > 30.0);

				Test->TestTrue(FString::Printf(TEXT("The body is out of the leaf (%.1f cm from its middle)"), GetOut(Body)),
					GetOut(Body) >= Player.Radius() - 1.0);

				return Next();
			}

			case 9:
				// To the hinge, for the slit. The camera looks at the leaf.
				if (Waited < 1.0)
				{
					Player.Mode->Input_Move(FVector::DotProduct(FVector::CrossProduct(FVector::UpVector, -Leaf.Outside), -Leaf.Along) > 0.0
						? 1.0f : -1.0f, 0.0f);

					return false;
				}

				Test->TestTrue(TEXT("Peeks by the hinge"), Player.Cover->BeginPeek());

				Test->TestTrue(TEXT("Through the slit"), Player.Cover->GetPeekType() == ECoverPeekType::Slit);

				Player.Cover->EndPeek();

				Test->TestTrue(TEXT("The door closes"), Door->TryClose(Player.Survivor));

				Test->TestFalse(TEXT("Closing: not solid"), Door->IsLeafSolid());

				return Next();

			case 10:
				if (Waited < 0.2)
				{
					return false;
				}

				Test->TestFalse(TEXT("Closing the door ends the cover"), Player.Cover->IsInCover());

				// Latched from the front and broken from there: the leaf goes back.
				Player.Put(Stage + FVector(200.0, 0.0, 0.0), -FVector::ForwardVector);

				return Next();

			case 11:
				if (Waited < 0.8)
				{
					return false;
				}

				Door->InteractHold(Player.Survivor);

				Test->TestTrue(TEXT("The latched door breaks"), Door->TryBreak(Player.Survivor));

				return Next();

			case 12:
				if (!Door->IsLeafSolid())
				{
					return false;
				}

				Leaf = GetLeaf(*Door);

				Test->TestFalse(TEXT("A broken leaf is no cover"), Door->IsLeafCover());

				Player.Put(Leaf.Middle + Leaf.Outside * (Player.Radius() + Leaf.HalfThickness + 1.0), -Leaf.Outside);

				Test->TestFalse(TEXT("Nobody hides behind a broken leaf"), Player.Cover->TryEnterCover(-Leaf.Outside));

				Door->Destroy();

				return true;

			default:
				return true;
			}
		}

	private:
		bool Next()
		{
			++Step;

			StepStart = FPlatformTime::Seconds();

			return false;
		}

		// How far a point is from the middle of the leaf, positive outside.
		double GetOut(const FVector& Point) const
		{
			return FVector::DotProduct(Point - Leaf.Middle, Leaf.Outside);
		}

		static float GetShoulderClearance(const UExcursionCoverComponent& Cover)
		{
			const FFloatProperty* Property = FindFProperty<FFloatProperty>(Cover.GetClass(), TEXT("ShoulderClearanceRadius"));

			return Property ? Property->GetPropertyValue_InContainer(&Cover) : -1.0f;
		}

		bool Build(FAutomationTestBase& Test, const FPlayer& Player)
		{
			// The floor first: the door looks for it, and finds it from the next
			// frame on.
			if (!Floor.IsValid())
			{
				Floor = Player.World->SpawnActor<AStaticMeshActor>(Stage - FVector(0.0, 0.0, 50.0), FRotator::ZeroRotator);

				if (!Floor.IsValid())
				{
					Test.AddError(TEXT("Could not build the stage"));

					return true;
				}

				UStaticMeshComponent* Mesh = Floor->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				Mesh->SetCollisionProfileName(TEXT("BlockAll"));
				Floor->SetActorScale3D(FVector(20.0, 20.0, 1.0));

				return false;
			}

			UClass* DoorClass = LoadClass<ADoor>(nullptr, DoorClassPath);

			ADoor* NewDoor = DoorClass
				? Player.World->SpawnActorDeferred<ADoor>(DoorClass, FTransform(Stage), nullptr, nullptr,
					ESpawnActorCollisionHandlingMethod::AlwaysSpawn)
				: nullptr;

			if (!NewDoor)
			{
				Test.AddError(TEXT("Could not build the stage"));

				return true;
			}

			SetDoorProperty(*NewDoor, TEXT("bStartLocked"), false);
			SetDoorProperty(*NewDoor, TEXT("LatchSide"), EDoorLatchSide::Front);

			// Wherever its pivot is, the leaf stands on the floor.
			const UStaticMeshComponent* Mesh = NewDoor->FindComponentByClass<UStaticMeshComponent>();

			if (!Mesh || !Mesh->GetStaticMesh())
			{
				Test.AddError(TEXT("The door has no leaf"));

				return true;
			}

			const FBox LeafBox = Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(Mesh->GetRelativeTransform());

			NewDoor->FinishSpawning(FTransform(Stage - FVector(0.0, 0.0, LeafBox.Min.Z)));

			// The save system does this for the doors placed in the level.
			ISaveParticipant::Execute_OnPostRestore(NewDoor);

			Door = NewDoor;

			Test.TestFalse(TEXT("Closed: the leaf is not solid"), NewDoor->IsLeafSolid());

			return Next();
		}

		// The lines the capture and the hearing draw, across the solid leaf.
		void CheckLines(FAutomationTestBase& Test, const FPlayer& Player) const
		{
			const FVector In = Leaf.Middle - Leaf.Outside * 50.0;
			const FVector Out = Leaf.Middle + Leaf.Outside * 50.0;
			const FVector Past = Leaf.Along * (Leaf.HalfLength * 2.0f);

			Test.TestTrue(TEXT("The leaf holds the capture"),
				ADoor::FindSolidLeafBetween(Player.World, In, Out) == Door.Get());

			Test.TestNull(TEXT("Past its free end the line is free"),
				ADoor::FindSolidLeafBetween(Player.World, In + Past, Out + Past));

			Test.TestNull(TEXT("No closed door in the line"), ADoor::FindClosedDoorBetween(Player.World, In, Out));

			Test.TestFalse(TEXT("The leaf does not muffle"),
				Player.World->LineTraceTestByChannel(In, Out, NevergoneCollision::NoiseOcclusion));

			Test.TestTrue(TEXT("The leaf hides"), Player.World->LineTraceTestByChannel(In, Out, ECC_Visibility));

			Test.TestFalse(TEXT("The leaf is not in the way of the camera"),
				Player.World->LineTraceTestByChannel(In, Out, ECC_Camera,
					FCollisionQueryParams(SCENE_QUERY_STAT(DoorLeafTest), false, Player.Survivor)));
		}

		// At the leaf from outside it, starting within the interaction sphere of
		// the door, which must not cut the arc.
		bool Throw(FAutomationTestBase& Test, const FPlayer& Player)
		{
			const FVector From = Leaf.Middle + Leaf.Outside * 300.0;

			const FVector Velocity = -Leaf.Outside * 1200.0 + FVector(0.0, 0.0, 100.0);

			TArray<FVector> Points;

			FHitResult Hit;

			Test.TestTrue(TEXT("The arc hits something"),
				AExcursionThrowable::PredictFlight(Player.Survivor, From, Velocity, 3.0f, Points, Hit));

			Test.TestTrue(FString::Printf(TEXT("The arc ends at the leaf, not at %s of %s (%s, thrown from %s, leaf at %s)"),
				*GetNameSafe(Hit.GetComponent()), *GetNameSafe(Hit.GetActor()), *(Hit.Location - Stage).ToCompactString(),
				*(From - Stage).ToCompactString(), *(Leaf.Middle - Stage).ToCompactString()),
				Door->IsLeaf(Hit.GetComponent()));

			Predicted = Points.Num() > 0 ? Points.Last() : From;

			UItemDefinition* Item = LoadObject<UItemDefinition>(nullptr, ThrownItemPath);

			AExcursionThrowable* NewThrown = Player.World->SpawnActor<AExcursionThrowable>(From, FRotator::ZeroRotator);

			if (!Item || !NewThrown)
			{
				Test.AddError(TEXT("Nothing to throw"));

				return true;
			}

			NewThrown->Launch(Velocity, Item, Player.Survivor);

			Thrown = NewThrown;

			return Next();
		}

		bool CheckThrow(FAutomationTestBase& Test)
		{
			if (!Thrown.IsValid())
			{
				Test.AddError(TEXT("The thrown object is gone before it hit"));

				return true;
			}

			const FVector Velocity = Thrown->FindComponentByClass<UProjectileMovementComponent>()->Velocity;

			// Still on its way.
			if (FVector::DotProduct(Velocity, Leaf.Outside) <= 0.0)
			{
				return false;
			}

			// The first frame after the bounce: at most a frame of the way back.
			const double Off = FVector::Dist(Thrown->GetActorLocation(), Predicted);

			const double Allowed = 5.0 + Velocity.Size() * Thrown->GetWorld()->GetDeltaSeconds();

			Test.TestTrue(FString::Printf(TEXT("The object hits where the arc ends (%.1f cm off, %.1f allowed)"), Off, Allowed),
				Off <= Allowed);

			Thrown->Destroy();

			return Next();
		}

		int32 Step = 0;

		double StepStart = FPlatformTime::Seconds();

		TWeakObjectPtr<AStaticMeshActor> Floor;

		TWeakObjectPtr<ADoor> Door;

		TWeakObjectPtr<AExcursionThrowable> Thrown;

		FLeaf Leaf;

		// Where the survivor stood in the way of the leaf.
		FVector Occupied = FVector::ZeroVector;

		FVector Predicted = FVector::ZeroVector;
	};

	// Reaches what the navigation system keeps for itself: a game never builds
	// a static navmesh, and this test does.
	class FNavAccess : public UNavigationSystemV1
	{
	public:
		static void PopulateOctree(UNavigationSystemV1& NavSys)
		{
			(NavSys.*(&FNavAccess::ConditionalPopulateNavOctree))();
		}
	};

	// The door placed in the level, on a navmesh built here and now (in memory
	// only), and an agent sent to the far side of its leaf.
	class FCheckPathsCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();

			UWorld* World = AutomationCommon::GetAnyGameWorld();

			if (!Test || !World)
			{
				return true;
			}

			const double Waited = FPlatformTime::Seconds() - StepStart;

			switch (Step)
			{
			case 0:
				return Build(*Test, *World);

			case 1:
			{
				if (!Door.IsValid() || !Walker.IsValid())
				{
					Test->AddError(TEXT("The door or the walker is gone"));

					return true;
				}

				const FVector Body = Walker->GetActorLocation();

				bInsideLeaf |= Door->IsLeafSolid() && FMath::Abs(FVector::DotProduct(Body - Goal, Outside)) > GoalDistance - 5.0
					&& FMath::Abs(FVector::DotProduct(Body - Goal, Outside)) < GoalDistance + 5.0
					&& FMath::Abs(FVector::DotProduct(Body - Goal, Along)) < 20.0;

				if (FVector::Dist2D(Body, Goal) > 60.0)
				{
					if (Waited > 15.0)
					{
						Test->AddError(FString::Printf(TEXT("The walker did not get behind the leaf: at %s, goal %s, door %s, leaf %s"),
							*Body.ToCompactString(), *Goal.ToCompactString(), *UEnum::GetValueAsString(Door->GetState()),
							Door->IsLeafSolid() ? TEXT("solid") : TEXT("not solid")));

						return true;
					}

					return false;
				}

				Test->AddInfo(FString::Printf(TEXT("The walker got behind the leaf in %.1f s"), Waited));

				Test->TestFalse(TEXT("It went round the leaf, not through it"), bInsideLeaf);

				Test->TestTrue(TEXT("The leaf ended up solid"), Door->IsLeafSolid());

				Test->TestTrue(TEXT("The floor under the leaf is out of the paths"),
					Door->FindComponentByClass<UDoorLeafNavComponent>()->IsBlocking());

				CheckPathBack(*Test, *World);

				Test->TestTrue(TEXT("The door closes"), Door->TryClose(nullptr));

				Test->TestFalse(TEXT("Closing gives the floor back"),
					Door->FindComponentByClass<UDoorLeafNavComponent>()->IsBlocking());

				++Step;

				StepStart = FPlatformTime::Seconds();

				return false;
			}

			case 2:
			{
				// Shut again, a walk across where the leaf opens to is put on hold,
				// as at another door, and the leaf becomes solid meanwhile.
				if (Waited < 1.0)
				{
					return false;
				}

				AAIController* Controller = Walker.IsValid() ? Cast<AAIController>(Walker->GetController()) : nullptr;

				if (!Controller || !Door.IsValid())
				{
					Test->AddError(TEXT("The door or the walker is gone"));

					return true;
				}

				const FVector Height(0.0, 0.0, Walker->GetActorLocation().Z);

				const auto Stand = [&](const FVector& Spot)
				{
					Walker->GetCharacterMovement()->StopMovementImmediately();

					Walker->SetActorLocation(FVector(Spot.X, Spot.Y, 0.0) + Height, false, nullptr, ETeleportType::ResetPhysics);
				};

				// The leaf opens away from who opens it.
				Stand(Door->GetCollisionBox()->GetComponentLocation() - Along * 150.0);

				Door->TryOpen(Walker.Get());

				Stand(Goal - Outside * (GoalDistance * 2.0));

				UPathFollowingComponent* PathFollowing = Controller->GetPathFollowingComponent();

				Test->TestTrue(TEXT("A walk across the opening leaf starts"),
					Controller->MoveToLocation(Goal, 10.0f, false, true, false, false, nullptr, false)
						== EPathFollowingRequestResult::RequestSuccessful);

				HeldMove = PathFollowing->GetCurrentRequestId();

				PathFollowing->PauseMove(HeldMove, EPathFollowingVelocityMode::Reset);

				++Step;

				StepStart = FPlatformTime::Seconds();

				return false;
			}

			case 3:
			{
				if (Waited < 1.0)
				{
					return false;
				}

				AAIController* Controller = Walker.IsValid() ? Cast<AAIController>(Walker->GetController()) : nullptr;

				if (!Controller || !Door.IsValid())
				{
					Test->AddError(TEXT("The door or the walker is gone"));

					return true;
				}

				UPathFollowingComponent* PathFollowing = Controller->GetPathFollowingComponent();

				if (PathFollowing->GetStatus() == EPathFollowingStatus::Paused)
				{
					Test->TestTrue(TEXT("The leaf became solid on the way of the walk on hold"), Door->IsLeafSolid());

					// What a door does when it lets an agent go.
					PathFollowing->ResumeMove(HeldMove);

					UDoorLeafNavComponent::RefreshPath(PathFollowing);

					Test->TestTrue(TEXT("The walk goes on"), PathFollowing->GetStatus() == EPathFollowingStatus::Moving);

					return false;
				}

				if (FVector::Dist2D(Walker->GetActorLocation(), Goal) > 60.0)
				{
					if (Waited < 8.0 && PathFollowing->GetStatus() == EPathFollowingStatus::Moving)
					{
						return false;
					}

					Test->AddError(FString::Printf(TEXT("The walk on hold did not get behind the leaf: at %s, goal %s"),
						*Walker->GetActorLocation().ToCompactString(), *Goal.ToCompactString()));
				}

				Walker->Destroy();

				return true;
			}

			default:
				return true;
			}
		}

	private:
		static constexpr double GoalDistance = 75.0;

		// Builds the navmesh as Build Paths would, and leaves it static as the
		// level has it.
		static ARecastNavMesh* BuildNavMesh(UWorld& World)
		{
			UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);

			ARecastNavMesh* NavMesh = NavSys ? Cast<ARecastNavMesh>(NavSys->GetDefaultNavDataInstance()) : nullptr;

			const FProperty* Mode = NavMesh ? NavMesh->GetClass()->FindPropertyByName(TEXT("RuntimeGeneration")) : nullptr;

			if (!Mode)
			{
				return nullptr;
			}

			ERuntimeGenerationType& Generation = *Mode->ContainerPtrToValuePtr<ERuntimeGenerationType>(NavMesh);

			const ERuntimeGenerationType Previous = Generation;

			Generation = ERuntimeGenerationType::Dynamic;

			FNavAccess::PopulateOctree(*NavSys);

			NavSys->Build();

			Generation = Previous;

			NavMesh->ConditionalConstructGenerator();

			return NavMesh;
		}

		bool Build(FAutomationTestBase& Test, UWorld& World)
		{
			for (TActorIterator<ADoor> It(&World); It; ++It)
			{
				if (It->GetState() == EDoorState::Closed)
				{
					Door = *It;

					break;
				}
			}

			ARecastNavMesh* NavMesh = Door.IsValid() ? BuildNavMesh(World) : nullptr;

			if (!NavMesh)
			{
				Test.AddError(TEXT("No closed door or no navmesh in the level"));

				return true;
			}

			const FTransform Box = Door->GetCollisionBox()->GetComponentTransform();

			UStaticMeshComponent* Mesh = Door->FindComponentByClass<UStaticMeshComponent>();

			// Either way of opening, whichever has room behind the leaf: the leaf
			// goes away from the walker.
			for (const double Side : { 1.0, -1.0 })
			{
				const FVector Axis = Box.GetRotation().GetForwardVector() * Side;

				const FVector Hinge = Mesh->GetComponentLocation();

				const FVector ToHinge = (Hinge - Box.GetLocation()).ProjectOnToNormal(Box.GetRotation().GetRightVector()).GetSafeNormal2D();

				const FVector Behind = Hinge + Axis * 60.0 + ToHinge * GoalDistance;

				const FVector Start = Box.GetLocation() - Axis * 200.0;

				UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);

				FNavLocation StartOnNav;
				FNavLocation GoalOnNav;

				const FVector Near(20.0, 20.0, 250.0);

				if (!NavSys->ProjectPointToNavigation(Start, StartOnNav, Near) || !NavSys->ProjectPointToNavigation(Behind, GoalOnNav, Near))
				{
					continue;
				}

				ACharacter* NewWalker = World.SpawnActor<ACharacter>(StartOnNav.Location + FVector(0.0, 0.0, 95.0), Axis.Rotation());

				AAIController* Controller = World.SpawnActor<AAIController>();

				if (!NewWalker || !Controller)
				{
					continue;
				}

				Controller->Possess(NewWalker);

				Walker = NewWalker;
				Goal = GoalOnNav.Location;
				Along = Axis;
				Outside = ToHinge;

				if (Controller->MoveToLocation(Goal, 10.0f, false, true, false, false, nullptr, false)
					!= EPathFollowingRequestResult::RequestSuccessful)
				{
					Test.AddInfo(FString::Printf(TEXT("No path to behind the leaf on side %+.0f"), Side));

					NewWalker->Destroy();

					continue;
				}

				++Step;

				StepStart = FPlatformTime::Seconds();

				return false;
			}

			Test.AddError(TEXT("No room behind the leaf of the level's door"));

			return true;
		}

		// From behind the leaf to the other side of the door, round the leaf and
		// through the doorway.
		void CheckPathBack(FAutomationTestBase& Test, UWorld& World) const
		{
			const FVector Doorway = Door->GetCollisionBox()->GetComponentLocation();

			const FVector Other = Doorway - Along * 200.0;

			const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(&World, Goal, Other, Walker.Get());

			if (!Path || !Path->IsValid() || Path->IsPartial())
			{
				Test.AddError(TEXT("No way back through the open doorway"));

				return;
			}

			const FVector Up(0.0, 0.0, Doorway.Z - Goal.Z);

			for (int32 Index = 1; Index < Path->PathPoints.Num(); ++Index)
			{
				Test.TestNull(TEXT("The way back does not cross the leaf"),
					ADoor::FindSolidLeafBetween(&World, Path->PathPoints[Index - 1] + Up, Path->PathPoints[Index] + Up));
			}
		}

		int32 Step = 0;

		double StepStart = FPlatformTime::Seconds();

		// The walk put on hold.
		FAIRequestID HeldMove;

		TWeakObjectPtr<ADoor> Door;

		TWeakObjectPtr<ACharacter> Walker;

		FVector Goal = FVector::ZeroVector;

		// From the doorway along the open leaf, and out of its far face.
		FVector Along = FVector::ZeroVector;

		FVector Outside = FVector::ZeroVector;

		// The walker was seen in the middle of the solid leaf.
		bool bInsideLeaf = false;
	};
}

// The leaf of the door with its real Blueprint and mesh, and a real navmesh.
// Meant to run with -game: in the editor the map would load without playing.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneDoorLeafLevelTest, "Nevergone.World.DoorLeaf",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneDoorLeafLevelTest::RunTest(const FString& Parameters)
{
	static const TCHAR* MapName = TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01");

	if (!AutomationOpenMap(MapName))
	{
		AddError(FString::Printf(TEXT("Could not open %s"), MapName));
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneDoorLeaf::FCheckLeafCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneDoorLeaf::FCheckPathsCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
