// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "Data/ItemDefinition.h"
#include "Widgets/InventoryWidget.h"
#include "World/InventorySubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Engine/GameInstance.h"
#include "UObject/UObjectIterator.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneInventoryMenu
{
	// The backpack without a mouse: confirm on something to throw, and confirm
	// again on what the menu offers first.
	class FEquipCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();

			UInventoryWidget* Widget = nullptr;

			for (TObjectIterator<UInventoryWidget> It; It; ++It)
			{
				if (It->GetWorld() == World && It->IsInViewport())
				{
					Widget = *It;
				}
			}

			if (!Widget)
			{
				if (FPlatformTime::Seconds() - Began < 40.0)
				{
					return false;
				}

				Test->AddError(TEXT("No inventory screen"));
				return true;
			}

			UInventorySubsystem* Inventory = World->GetGameInstance()->GetSubsystem<UInventorySubsystem>();
			UItemDefinition* Bottle = LoadObject<UItemDefinition>(nullptr, TEXT("/Game/Cycle/BuildingKit/Items/ID_Bottle.ID_Bottle"));

			if (!Test->TestNotNull(TEXT("Something to throw"), Bottle))
			{
				return true;
			}

			while (Inventory->GetInventory().Num() > 0)
			{
				Inventory->RemoveItem(Inventory->GetInventory()[0].Definition.LoadSynchronous(), MAX_int32);
			}

			Inventory->ClearLoadout();

			const int32 Slots = Inventory->GetLoadout().QuickItems.Num();

			Inventory->AddItem(Bottle, Slots + 1);

			for (int32 Slot = 0; Slot < Slots; ++Slot)
			{
				Test->TestEqual(TEXT("The first one that is free"), Inventory->FindFreeQuickSlot(), Slot);

				// The menu, and its first option.
				Widget->OpenInventory();
				Widget->ConfirmSelection();
				Widget->ConfirmSelection();
				Test->TestFalse(TEXT("The menu is closed"), Widget->CancelSelection());
				Widget->CloseInventory();

				Test->TestTrue(TEXT("In the slot, and out of the backpack"), Inventory->GetLoadout().QuickItems[Slot].Get() == Bottle
					&& Inventory->HasItem(Bottle, Slots - Slot) && !Inventory->HasItem(Bottle, Slots - Slot + 1));
			}

			Test->TestFalse(TEXT("With no slot left it is not offered"), Inventory->CanEquip(Bottle));

			if (const UPanelWidget* Grid = Cast<UPanelWidget>(Widget->GetWidgetFromName(TEXT("EquipmentGrid"))))
			{
				Test->AddInfo(FString::Printf(TEXT("EquipmentGrid: %d slots"), Grid->GetChildrenCount()));
			}

			Inventory->ClearLoadout();
			Inventory->RemoveItem(Bottle, MAX_int32);

			return true;
		}

	private:

		double Began = FPlatformTime::Seconds();
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneInventoryMenuTest, "Nevergone.Excursion.Backpack.EquipWithoutMouse",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneInventoryMenuTest::RunTest(const FString&)
{
	AutomationOpenMap(TEXT("/Game/Cycle/BuildingKit/Maps/L_BuildingTest"), true);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneInventoryMenu::FEquipCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
