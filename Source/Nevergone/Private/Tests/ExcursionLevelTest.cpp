// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"


#include "ActorComponents/ExcursionCommandComponent.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExcursionStrikeComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/UnitStatsComponent.h"
#include "Actors/ExcursionExit.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Characters/PlayerControllers/ExplorationPlayerController.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CycleRules.h"
#include "Data/DialogueData.h"
#include "Data/ExplorationEnemyDefinition.h"
#include "Data/ItemDefinition.h"
#include "Interface/MenuHostComponent.h"
#include "Interfaces/Interactable.h"
#include "World/DialogueSubsystem.h"
#include "World/ExcursionEncounterSubsystem.h"
#include "World/ExcursionSubsystem.h"
#include "World/FlagsSubsystem.h"
#include "World/InventorySubsystem.h"

#include "EngineUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneExcursionLevel
{
	// The excursion opened by itself, without a campaign: who goes in, what their
	// attributes decide, and a second try from the result screen.
	class FCheckCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			Test = FAutomationTestFramework::Get().GetCurrentTest();
			World = AutomationCommon::GetAnyGameWorld();

			AExplorationPlayerController* Player = World ? Cast<AExplorationPlayerController>(World->GetFirstPlayerController()) : nullptr;

			Survivor = Player ? Cast<ACharacterBase>(Player->GetPawn()) : nullptr;

			if (!Test || FPlatformTime::Seconds() - Start > 60.0)
			{
				if (Test)
				{
					Test->AddError(FString::Printf(TEXT("Stuck at step %d"), Step));
				}

				return true;
			}

			if (!Survivor || World->GetTimeSeconds() < 1.0)
			{
				return false;
			}

			if (Step == 0)
			{
				CheckSurvivor();
				CheckCapture();
				CheckDialogue();

				Enemies = CountEnemies();
				Test->TestTrue(TEXT("Enemies in the level"), Enemies > 0);

				Entry = Survivor->GetActorLocation();
				First = World;

				UInventorySubsystem* Inventory = World->GetGameInstance()->GetSubsystem<UInventorySubsystem>();

				Test->AddInfo(FString::Printf(TEXT("The backpack takes %.1f"), Inventory->GetMaxWeight()));

				UItemDefinition* Hammer = UCycleConfig::Get()->FindItem(CycleItems::Safeguard);

				Carried = CountCarried();
				Test->TestTrue(TEXT("Picks something up"), Inventory->AddItem(Hammer, 1) == EInventoryResult::Success);

				Survivor->SetActorLocation(Entry + FVector(0.0, 0.0, 400.0));

				UCycleMenu* Menu = Player->GetHost()->GetMenu();

				Leave(*Player, Menu);

				if (Test->TestTrue(TEXT("The result is on screen"), Menu && Menu->GetScreen() == ECycleScreen::Result))
				{
					Menu->Use();
				}

				++Step;
				return false;
			}

			if (World == First)
			{
				return false;
			}

			Test->TestTrue(TEXT("The same level again"), World->GetMapName().EndsWith(TEXT("L_Building")));
			Test->TestEqual(TEXT("With all of its enemies"), CountEnemies(), Enemies);
			Test->TestTrue(TEXT("Back at the way in"), FVector::Dist2D(Survivor->GetActorLocation(), Entry) < 100.0);
			Test->TestEqual(TEXT("What was picked up went back"), CountCarried(), Carried);
			Test->TestFalse(TEXT("The world runs"), World->IsPaused());

			return true;
		}

	private:

		// By the door: asked first, and only leaving leaves.
		void Leave(AExplorationPlayerController& Player, UCycleMenu* Menu) const
		{
			TActorIterator<AExcursionExit> Door(World);
			const UExcursionSubsystem* Excursion = UExcursionSubsystem::Get(World);

			if (!Test->TestTrue(TEXT("A way out"), Door && Menu))
			{
				return;
			}

			IInteractable::Execute_Interact(*Door, Survivor);
			Test->TestTrue(TEXT("Asked, with the world paused"), Menu->GetScreen() == ECycleScreen::Leave && World->IsPaused() && !Excursion->HasEnded());

			Menu->Use();
			Test->TestTrue(TEXT("The button that asks does not answer"), Menu->GetScreen() == ECycleScreen::None && !World->IsPaused() && !Excursion->HasEnded());

			IInteractable::Execute_Interact(*Door, Survivor);
			Menu->Back();
			Test->TestTrue(TEXT("Back stays too"), Menu->GetScreen() == ECycleScreen::None && !World->IsPaused() && !Excursion->HasEnded());

			IInteractable::Execute_Interact(*Door, Survivor);
			Menu->Move(1);
			Menu->Use();
			Test->TestTrue(TEXT("And out"), Excursion->HasEnded());
		}

		void CheckSurvivor() const
		{
			Test->TestNotNull(TEXT("Attributes"), Survivor->GetUnitStats());
			Test->TestNotNull(TEXT("Movement"), Survivor->FindComponentByClass<UExplorationModeComponent>());
			Test->TestNotNull(TEXT("Cover"), Survivor->FindComponentByClass<UExcursionCoverComponent>());
			Test->TestNotNull(TEXT("Throw"), Survivor->FindComponentByClass<UExcursionThrowComponent>());
			Test->TestNotNull(TEXT("Orders"), Survivor->FindComponentByClass<UExcursionCommandComponent>());
			Test->TestNotNull(TEXT("Strike"), Survivor->FindComponentByClass<UExcursionStrikeComponent>());
			Test->TestTrue(TEXT("Exploring"), Survivor->IsInExplorationMode());
		}

		// The Strength of whoever is caught, one point above what is written on them.
		void CheckCapture() const
		{
			const UExcursionEncounterSubsystem* Encounter = UExcursionEncounterSubsystem::Get(World);

			const UExplorationEnemyDefinition* Zombie = NewObject<UExplorationEnemyDefinition>();

			int32& Strength = Survivor->GetUnitStats()->Attributes.Strength;

			const int32 Usual = Strength;

			for (const int32 Each : { 2, 4, 10 })
			{
				Strength = Each;

				Test->TestEqual(FString::Printf(TEXT("Death chance with Strength %d"), Each), Encounter->ComputeDeathChance(*Zombie, Survivor),
					30.0f - 2.0f * (Each + 1));
			}

			Strength = Usual;
		}

		// A choice opens by a flag or by an attribute, and a choice sets a flag.
		void CheckDialogue() const
		{
			UDialogueSubsystem* Dialogue = World->GetGameInstance()->GetSubsystem<UDialogueSubsystem>();
			UFlagsSubsystem* Flags = World->GetGameInstance()->GetSubsystem<UFlagsSubsystem>();

			static const FName Known(TEXT("Automation_Known"));

			UDialogueData* Talk = NewObject<UDialogueData>();
			Talk->Nodes.SetNum(2);

			FDialogueChoice& ByFlag = Talk->Nodes[0].Choices.AddDefaulted_GetRef();
			ByFlag.Condition.Type = EDialogueConditionType::GlobalFlag;
			ByFlag.Condition.FlagName = Known;
			ByFlag.NextNodeIndex = 1;

			FDialogueChoice& ByStrength = Talk->Nodes[0].Choices.AddDefaulted_GetRef();
			ByStrength.Condition.Type = EDialogueConditionType::AttributeMin;
			ByStrength.Condition.AttributeToCheck = EUnitAttribute::Strength;
			ByStrength.Condition.MinValue = Survivor->GetUnitStats()->Attributes.Strength + 1;
			ByStrength.NextNodeIndex = 1;

			FDialogueChoice& Tell = Talk->Nodes[1].Choices.AddDefaulted_GetRef();
			Tell.Effects.AddDefaulted_GetRef().Type = EDialogueEffectType::SetFlag;
			Tell.Effects[0].Param = Known;

			const auto IsOnFirst = [Dialogue]()
			{
				FDialogueNode Node;
				return Dialogue->GetCurrentNode(Node) && Node.Choices.Num() == 2;
			};

			Flags->ClearFlag(Known);

			Test->TestTrue(TEXT("The talk starts"), Dialogue->StartDialogue(Talk, nullptr));

			Dialogue->SelectChoice(0);
			Test->TestTrue(TEXT("Shut without the flag"), IsOnFirst());

			Dialogue->SelectChoice(1);
			Test->TestTrue(TEXT("Shut for whoever is one short"), IsOnFirst());

			++Survivor->GetUnitStats()->Attributes.Strength;
			Dialogue->SelectChoice(1);
			--Survivor->GetUnitStats()->Attributes.Strength;
			Test->TestFalse(TEXT("Open for whoever is strong enough"), IsOnFirst());

			Dialogue->SelectChoice(0);
			Test->TestFalse(TEXT("The last choice ends it"), Dialogue->IsDialogueActive());
			Test->TestTrue(TEXT("And leaves the flag"), Flags->HasFlag(Known));

			Dialogue->StartDialogue(Talk, nullptr);
			Dialogue->SelectChoice(0);
			Test->TestFalse(TEXT("Open with the flag"), IsOnFirst());
			Dialogue->EndDialogue();

			Flags->ClearFlag(Known);
		}

		int32 CountEnemies() const
		{
			int32 Count = 0;

			for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
			{
				++Count;
			}

			return Count;
		}

		int32 CountCarried() const
		{
			int32 Count = 0;

			for (const FInventoryEntry& Each : World->GetGameInstance()->GetSubsystem<UInventorySubsystem>()->GetInventory())
			{
				Count += Each.Quantity;
			}

			return Count;
		}

		FAutomationTestBase* Test = nullptr;

		UWorld* World = nullptr;

		ACharacterBase* Survivor = nullptr;

		// Weak: the next one may be where that one was.
		TWeakObjectPtr<UWorld> First;

		FVector Entry = FVector::ZeroVector;

		int32 Enemies = 0;

		int32 Carried = 0;

		int32 Step = 0;

		double Start = FPlatformTime::Seconds();
	};
}

// What the excursion has to keep doing, whatever leaves the project around it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneExcursionLevelTest, "Nevergone.Excursion.Level",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneExcursionLevelTest::RunTest(const FString& Parameters)
{
	if (!NevergoneLevelTest::Open(*this, NevergoneLevelTest::Excursion))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneExcursionLevel::FCheckCommand());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
