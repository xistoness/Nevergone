// Copyright Xyzto Works

#include "Cycle/CycleScenes.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Night/NightDefences.h"

#include "Actors/ContainerActor.h"
#include "Data/ItemDefinition.h"
#include "Widgets/InventoryContextMenuWidget.h"
#include "Widgets/InventoryWidget.h"
#include "World/InventorySubsystem.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/SpotLightComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SpotLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"

bool CycleScenes::Arrange(UCycleSubsystem& Cycle, const FString& Scene)
{
	const bool bDusk = Scene == TEXT("Dusk");
	const bool bDawn = Scene == TEXT("Dawn");

	const bool bOut = Scene == TEXT("Out");

	if (Scene != TEXT("Morning") && !bDusk && !bDawn && !bOut)
	{
		return false;
	}

	Cycle.StartNew();

	const TArray<FCycleSurvivor> Group = Cycle.GetState().Group;

	if (bOut)
	{
		return Cycle.Send(Group[0].Id, TEXT("PoliceStation")) && Cycle.StartDay();
	}

	if (!bDusk && !bDawn)
	{
		Cycle.Send(Group[0].Id, TEXT("Pharmacy"));
		Cycle.Send(Group[1].Id, TEXT("Market"));
		Cycle.SetTask(Group[2].Id, ECycleTask::Research);
		Cycle.Pack(CycleItems::Safeguard);
		Cycle.ToggleSafeguard(Group[1].Id);

		return true;
	}

	Cycle.Send(Group[0].Id, TEXT("School"));
	Cycle.SetTask(Group[1].Id, ECycleTask::Heal);
	Cycle.SetTask(Group[2].Id, ECycleTask::Research);
	Cycle.StartDay();

	FCycleExcursionResult Out;
	Out.bBitten = true;
	Out.Brought.Add(CycleItems::Food, 2);
	Out.Brought.Add(CycleItems::Material, 8);
	Out.Brought.Add(CycleItems::Shells, 14);
	Out.Rescued = CycleRules::MakeRescued(Cycle.GetState(), { FString(), FString(), FString(), FString() });

	Cycle.FinishExcursion(Out);

	if (bDusk)
	{
		return true;
	}

	Cycle.StartNight();

	FCycleNightResult Night;
	Night.AmmoLeft = { { CycleItems::Shells, 21 } };
	Night.MaterialLeft = 3;
	Night.Dead = { Cycle.GetState().Group.Last().Id };
	Night.Bitten = { Group[2].Id };
	Night.Barriers = { { TEXT("Wall"), false, 0.0f }, { TEXT("Gate"), true, 0.4f } };

	return Cycle.FinishNight(Night);
}

TArray<FNightFrame> CycleScenes::Build(UWorld& World, const FString& Scene)
{
	TArray<FNightFrame> Frames;

	if (Scene == TEXT("Out"))
	{
		const auto Look = [&Frames, &World](const FString& Name, const FVector& At, const FVector& From)
		{
			// About what the survivor's torch gives. The building is dark.
			ASpotLight* Torch = World.SpawnActor<ASpotLight>(At + From * 1.2, (-From).Rotation());
			Torch->SetMobility(EComponentMobility::Movable);
			Torch->SpotLightComponent->SetIntensityUnits(ELightUnits::Candelas);
			Torch->SpotLightComponent->SetIntensity(1500.0f);
			Torch->SpotLightComponent->SetOuterConeAngle(40.0f);

			FNightFrame& Frame = Frames.AddDefaulted_GetRef();
			Frame.Name = Name;
			Frame.Wait = 1.5f;
			Frame.Eye = At + From;
			Frame.Look = At;
			Frame.Fov = 80.0f;
		};

		FNightFrame& Walk = Frames.AddDefaulted_GetRef();
		Walk.Name = TEXT("0_Walk");
		Walk.Wait = 2.0f;

		// The backpack, with something in a quick slot and something to put in one.
		const auto Backpack = [&Frames, &World](const TCHAR* Name, TFunction<void(UInventoryWidget&)> Before)
		{
			FNightFrame& Frame = Frames.AddDefaulted_GetRef();
			Frame.Name = Name;
			Frame.Wait = 1.0f;
			Frame.Before = [&World, Before]()
			{
				TArray<UUserWidget*> Found;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&World, Found, UInventoryWidget::StaticClass(), true);

				if (!Found.IsEmpty())
				{
					Before(*CastChecked<UInventoryWidget>(Found[0]));
				}
			};
		};

		Backpack(TEXT("0_Backpack"), [&World](UInventoryWidget& Screen)
		{
			UInventorySubsystem* Inventory = World.GetGameInstance()->GetSubsystem<UInventorySubsystem>();
			UItemDefinition* Bottle = LoadObject<UItemDefinition>(nullptr, TEXT("/Game/Cycle/BuildingKit/Items/ID_Bottle.ID_Bottle"));

			Inventory->AddItem(Bottle, 2);
			Inventory->EquipConsumable(1, Bottle);

			Screen.OpenInventory();
			Screen.ConfirmSelection();
		});
		Backpack(TEXT("0_BackpackPicker"), [](UInventoryWidget& Screen)
		{
			TArray<UUserWidget*> Found;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&Screen, Found, UInventoryContextMenuWidget::StaticClass(), false);

			for (UUserWidget* Each : Found)
			{
				if (const UButton* Equip = Cast<UButton>(Each->GetWidgetFromName(TEXT("EquipButton"))))
				{
					Equip->OnClicked.Broadcast();
				}
			}
		});
		Backpack(TEXT("0_BackpackQuick"), [](UInventoryWidget& Screen)
		{
			Screen.CancelSelection();

			for (int32 Step = 0; Step < 6; ++Step)
			{
				Screen.NavigateRight();
			}

			Screen.NavigateDown();
		});
		Backpack(TEXT("0_Walk2"), [](UInventoryWidget& Screen) { Screen.CloseInventory(); });

		int32 Index = 0;

		for (TActorIterator<AContainerActor> It(&World); It; ++It)
		{
			Look(FString::Printf(TEXT("1_Container%d"), ++Index), It->GetActorLocation(), It->GetActorForwardVector() * 230.0 + FVector(0.0, 0.0, 110.0));
		}

		return Frames;
	}

	ACycleShelterGameMode* Mode = World.GetAuthGameMode<ACycleShelterGameMode>();
	ACyclePlayerController* Player = Cast<ACyclePlayerController>(World.GetFirstPlayerController());

	if (!Mode || !Player || !Player->GetMenu())
	{
		return Frames;
	}

	UCycleMenu* Menu = Player->GetMenu();

	// A screen, over what the player sees.
	const auto Screen = [&Frames, Menu](const TCHAR* Name, ECycleScreen Which)
	{
		FNightFrame& Frame = Frames.AddDefaulted_GetRef();
		Frame.Name = Name;
		Frame.Wait = 2.5f;
		Frame.Before = [Menu, Which]() { Menu->Close(); Menu->Open(Which); };
	};

	const auto View = [&Frames, Menu](const TCHAR* Name, const FVector& Eye, const FVector& Look, float Fov = 80.0f)
	{
		FNightFrame& Frame = Frames.AddDefaulted_GetRef();
		Frame.Name = Name;
		Frame.Wait = 1.0f;
		Frame.Before = [Menu]() { Menu->Close(); };
		Frame.Eye = Eye;
		Frame.Look = Look;
		Frame.Fov = Fov;
	};

	const TArray<FCycleSurvivor>& Group = UCycleSubsystem::Get(&World)->GetState().Group;

	if (Scene == TEXT("Dawn"))
	{
		Screen(TEXT("1_Summary"), ECycleScreen::Summary);
		Screen(TEXT("2_Board"), ECycleScreen::Board);

		// With yesterday's place crossed out, and two who never came back from another.
		FCycleBuilding& Building = const_cast<FCycleState&>(UCycleSubsystem::Get(&World)->GetState()).OpenBuilding(TEXT("PoliceStation"));
		Building.Bodies.AddDefaulted_GetRef().Name = TEXT("Marcus");
		Building.Bodies.AddDefaulted_GetRef().Name = TEXT("Ida");

		Screen(TEXT("2_Map"), ECycleScreen::None);
		Frames.Last().Before = [Menu]() { Menu->Open(ECycleScreen::Board); Menu->Hover(1, 0); Menu->Use(); };

		Screen(TEXT("3_Result"), ECycleScreen::None);
		Frames.Last().Before = [Menu]()
		{

			FExcursionResult Result;
			Result.SurvivorName = INVTEXT("Marcus");
			Result.Condition = EExcursionSurvivorCondition::Infected;
			Result.RescuedSurvivors.Add(INVTEXT("Ruth"));

			for (const FName Item : { CycleItems::Food, CycleItems::Material, CycleItems::Shells })
			{
				FExcursionItemCount& Each = Result.ItemsFound.AddDefaulted_GetRef();
				Each.Item = UCycleConfig::Get()->FindItem(Item);
				Each.Quantity = 4;
			}

			Menu->OpenResult(Result);
		};

		Screen(TEXT("4_Over"), ECycleScreen::Over);
		Screen(TEXT("5_NightOver"), ECycleScreen::None);
		Frames.Last().Before = [Menu]()
		{
			Menu->OpenNight(true, false, { { INVTEXT("Marcus") }, { INVTEXT("Elena"), FText::GetEmpty(), true }, { INVTEXT("Theo"), FText::GetEmpty(), false, true } },
				{ { INVTEXT("Zombies"), INVTEXT("61") }, { INVTEXT("Shells left"), INVTEXT("12") } });
		};

		return Frames;
	}

	if (Scene == TEXT("Dusk"))
	{
		Screen(TEXT("1_Summary"), ECycleScreen::Summary);
		Screen(TEXT("2_Talk"), ECycleScreen::None);
		Frames.Last().Before = [Menu, Who = Group[0].Id]() { Menu->Talk(Who); };
		Screen(TEXT("3_Walk"), ECycleScreen::None);
		View(TEXT("4_Interior"), FVector(620, 900, 260), FVector(-300, -400, 60), 90.0f);

		// One of each mounted, one point still bare.
		FNightFrame& Mounted = Frames.AddDefaulted_GetRef();
		Mounted.Name = TEXT("5_Yard");
		Mounted.Wait = 1.0f;
		Mounted.Eye = FVector(-1250, -500, 420);
		Mounted.Look = FVector(-800, 100, 0);
		Mounted.Fov = 90.0f;
		Mounted.Before = [Menu, Mode]()
		{
			Menu->Close();

			for (AActor* Point : { static_cast<AActor*>(Mode->GetTraps()[0]), static_cast<AActor*>(Mode->GetExplosives()[0]) })
			{
				FCycleUse Use;
				Use.Kind = ECycleUse::Mount;
				Use.Actor = Point;
				Mode->Work(Use);
			}
		};

		Screen(TEXT("6_StartNight"), ECycleScreen::StartNight);
		return Frames;
	}

	View(TEXT("1_Interior"), FVector(620, 900, 260), FVector(-300, -400, 60), 90.0f);
	View(TEXT("2_InteriorBack"), FVector(620, -900, 260), FVector(-300, 500, 60), 90.0f);
	View(TEXT("3_Board"), FVector(-535, -330, 150), FVector(-655, -330, 125), 85.0f);
	View(TEXT("4_Bench"), FVector(290, -850, 165), FVector(390, -953, 95), 80.0f);
	View(TEXT("5_Stove"), FVector(-40, 300, 150), FVector(-250, 500, 60), 60.0f);
	View(TEXT("6_Workbench"), FVector(-200, -720, 170), FVector(-340, -950, 80), 70.0f);
	View(TEXT("7_Barrel"), FVector(-1050, 700, 170), FVector(-800, 925, 50), 60.0f);
	View(TEXT("8_Outside"), FVector(-1700, -1500, 700), FVector(0, 0, 100), 90.0f);
	Screen(TEXT("9_Walk"), ECycleScreen::None);
	Screen(TEXT("A_Board"), ECycleScreen::Board);

	// The third person in the hand, over a place that is free.
	Screen(TEXT("A_Map"), ECycleScreen::None);
	Frames.Last().Before = [Menu]() { Menu->Open(ECycleScreen::Board); Menu->Hover(2, 0); Menu->Use(); };

	Screen(TEXT("B_Backpack"), ECycleScreen::Backpack);
	Screen(TEXT("C_Pause"), ECycleScreen::Pause);
	Screen(TEXT("C_Leave"), ECycleScreen::Leave);
	Screen(TEXT("D_Title"), ECycleScreen::Title);

	// More than there is room for, somewhere down the list.
	Screen(TEXT("E_Campaigns"), ECycleScreen::Campaigns);
	Frames.Last().Before = [Menu, Mode]()
	{
		UCycleSubsystem* Cycle = UCycleSubsystem::Get(Mode);
		const int32 Mine = Cycle->GetLatest();

		for (int32 Index = 0; Index < 8; ++Index)
		{
			Cycle->StartNew();
		}

		Cycle->Continue(Mine);

		Menu->Open(ECycleScreen::Campaigns);
		Menu->Move(-1);
		Menu->Move(-1);
	};
	Screen(TEXT("F_Settings"), ECycleScreen::Settings);

	return Frames;
}
