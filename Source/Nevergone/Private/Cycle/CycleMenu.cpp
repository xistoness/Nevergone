// Copyright Xyzto Works

#include "Cycle/CycleMenu.h"

#include "Audio/AudioSubsystem.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleSubsystem.h"
#include "Cycle/CycleTalk.h"
#include "Data/DialogueData.h"
#include "Data/ItemDefinition.h"
#include "Localization/LocalizationSubsystem.h"
#include "Localization/NevergoneGameUserSettings.h"
#include "Night/NightConfig.h"
#include "Weapons/WeaponDefinition.h"
#include "World/DialogueSubsystem.h"

#include "Engine/GameInstance.h"
#include "Misc/App.h"

#define LOCTEXT_NAMESPACE "Cycle"

namespace
{
	// The board's columns. Rest is none of them, and the vehicle is not in the
	// game yet.
	constexpr ECycleTask BoardTasks[] = { ECycleTask::Leave, ECycleTask::Repair, ECycleTask::Heal, ECycleTask::Research };

	enum ENightColumn
	{
		PostColumn,
		WeaponColumn,
		SafeguardColumn,
	};

	FText Signed(int32 Value)
	{
		return FText::AsNumber(Value, &FNumberFormattingOptions().SetAlwaysSign(true));
	}
}

void UCycleMenu::Setup(UCycleSubsystem* InCycle, const UCycleConfig* InConfig)
{
	Cycle = InCycle;
	Config = InConfig;

	Dialogue = Cycle ? Cycle->GetGameInstance()->GetSubsystem<UDialogueSubsystem>() : nullptr;

	if (Dialogue)
	{
		Dialogue->OnDialogueNodeReady.AddUObject(this, &UCycleMenu::HandleDialogueNode);
		Dialogue->OnDialogueEnded.AddUObject(this, &UCycleMenu::HandleDialogueEnded);
	}
}

float UCycleMenu::GetAge() const
{
	return float(FApp::GetCurrentTime() - OpenedAt);
}

void UCycleMenu::Close()
{
	// The pause may have come over a conversation.
	const bool bTalking = Screen == ECycleScreen::Pause && Dialogue && Dialogue->IsDialogueActive();

	Open(bTalking ? ECycleScreen::Talk : ECycleScreen::None);
}

void UCycleMenu::Open(ECycleScreen InScreen)
{
	const bool bNew = Screen != InScreen;

	if (InScreen == ECycleScreen::Settings || InScreen == ECycleScreen::Campaigns)
	{
		if (bNew)
		{
			Under = Screen;
			UnderCursor = Cursor;
		}
	}
	else if (InScreen == ECycleScreen::Title)
	{
		bInGame = false;
	}

	Screen = InScreen;
	Asked = INDEX_NONE;

	if (bNew)
	{
		Cursor = 0;
		Cell = 0;
		OpenedAt = FApp::GetCurrentTime();
	}

	Write();

	if (bNew)
	{
		// Never on a row that does nothing.
		if (Rows.IsValidIndex(Cursor) && !Rows[Cursor].bEnabled)
		{
			Move(1);
		}

		OnScreen.Broadcast(Screen);
	}
}

void UCycleMenu::Talk(int32 Survivor)
{
	const FCycleSurvivor* Who = Cycle->GetState().Find(Survivor);

	if (!Who || !Dialogue)
	{
		return;
	}

	Subject = Survivor;
	Conversation = CycleTalk::Make(this, *Who);

	Open(ECycleScreen::Talk);

	Dialogue->StartDialogue(Conversation, nullptr);
}

void UCycleMenu::OpenResult(const FExcursionResult& Result)
{
	Excursion = Result;

	Open(ECycleScreen::Result);
}

void UCycleMenu::OpenNight(bool bWon, bool bCampaign, const TArray<FCycleTally>& People, const TArray<FCycleFigure>& InFigures)
{
	Night = { bWon, bCampaign, People, InFigures };

	Open(ECycleScreen::NightOver);
}

// ---------------------------------------------------------------------------
// What the player does
// ---------------------------------------------------------------------------

void UCycleMenu::Move(int32 Down)
{
	if (Screen == ECycleScreen::Map)
	{
		Go(FVector2D(0.0, Down));
		return;
	}

	for (int32 Step = 0; Step < Rows.Num(); ++Step)
	{
		Cursor = (Cursor + Down + Rows.Num()) % Rows.Num();

		if (Rows[Cursor].bEnabled)
		{
			break;
		}
	}

	// A question is about the row it was asked on.
	if (Asked != INDEX_NONE)
	{
		Asked = INDEX_NONE;
		Write();
	}

	Follow();
}

void UCycleMenu::Scroll(int32 Down)
{
	if (Screen == ECycleScreen::Campaigns && Rows.IsValidIndex(Cursor + Down))
	{
		Move(Down);
	}
}

void UCycleMenu::Follow()
{
	First = Screen == ECycleScreen::Campaigns
		? FMath::Clamp(First, FMath::Max(0, Cursor - CampaignsInSight + 1), FMath::Min(Cursor, FMath::Max(0, Rows.Num() - CampaignsInSight))) : 0;
}

void UCycleMenu::Go(const FVector2D& Way)
{
	const auto Where = [this](int32 Row)
	{
		// About the middle of what is written there.
		return Spots.IsValidIndex(Row) ? Spots[Row].At + FVector2D(130.0, 60.0) : GetTape(Row - Spots.Num());
	};

	int32 Best = INDEX_NONE;
	double Least = 0.0;

	for (int32 Row = 0; Row < Rows.Num(); ++Row)
	{
		const FVector2D To = Where(Row) - Where(Cursor);
		const double Ahead = To | Way;
		const double Aside = FMath::Abs(To | FVector2D(-Way.Y, Way.X));

		// Straight ahead counts for more than near.
		if (Row != Cursor && Rows[Row].bEnabled && Ahead > 20.0 && Aside < Ahead * 2.2 && (Best == INDEX_NONE || Ahead + Aside * 1.6 < Least))
		{
			Best = Row;
			Least = Ahead + Aside * 1.6;
		}
	}

	if (Best != INDEX_NONE)
	{
		Cursor = Best;

		// What the buttons do depends on where it is.
		Write();
	}
}

void UCycleMenu::Turn(int32 Right)
{
	if (Screen == ECycleScreen::Map)
	{
		Go(FVector2D(Right, 0.0));
		return;
	}

	if (!Rows.IsValidIndex(Cursor) || !Rows[Cursor].bEnabled)
	{
		return;
	}

	if (const int32 Cells = Rows[Cursor].Cells.Num(); Cells > 0)
	{
		Cell = (Cell + Right + Cells) % Cells;
	}
	else if (Rows[Cursor].Turn)
	{
		// A copy: the rows are written again inside.
		const TFunction<void(int32)> Act = Rows[Cursor].Turn;
		Act(Right);
	}
}

void UCycleMenu::Press(ECycleButton Button)
{
	if (Button == ECycleButton::Back)
	{
		GoBack();
		return;
	}

	if (Button == ECycleButton::Use)
	{
		if (!Rows.IsValidIndex(Cursor) || !Rows[Cursor].bEnabled)
		{
			return;
		}

		if (Rows[Cursor].Pick)
		{
			const TFunction<void(int32)> Act = Rows[Cursor].Pick;
			Act(Cell);
		}
		else if (Rows[Cursor].Use)
		{
			const TFunction<void()> Act = Rows[Cursor].Use;
			Act();
		}
		else
		{
			Turn(1);
		}

		return;
	}

	switch (Screen)
	{
	case ECycleScreen::Campaigns:
		if (Button == ECycleButton::First && Listed.IsValidIndex(Cursor))
		{
			Asked = Listed[Cursor];
			Tried(true);
		}
		break;

	case ECycleScreen::Board:
		if (Button == ECycleButton::First && Cycle->GetState().FindLeaver())
		{
			OnConfirm.Broadcast();
			Open(ECycleScreen::Backpack);
		}
		else if (Button == ECycleButton::Second && Rows.IsValidIndex(Cursor))
		{
			Tried(Rows[Cursor].Survivor != 0 && Cycle->ToggleSafeguard(Rows[Cursor].Survivor));
		}
		break;

	case ECycleScreen::Map:
	{
		const FCycleSurvivor* There = Spots.IsValidIndex(Cursor) ? FindSurvivor(Rows[Cursor].Survivor) : nullptr;

		if (There && Button == ECycleButton::First)
		{
			PickUp(There->Id);
		}
		else if (There && Button == ECycleButton::Second)
		{
			Tried(Cycle->Control(There->Id));
		}
		break;
	}

	case ECycleScreen::Backpack:
		if (Button == ECycleButton::First && !GetKind().IsNone())
		{
			Tried(Cycle->Unpack(GetKind()));
		}
		break;

	default:
		break;
	}
}

void UCycleMenu::Hover(int32 Row, int32 InCell)
{
	if (!Rows.IsValidIndex(Row) || !Rows[Row].bEnabled)
	{
		return;
	}

	if (Row != Cursor && Asked != INDEX_NONE)
	{
		return;
	}

	const bool bMoved = Cursor != Row;

	Cursor = Row;

	if (Screen == ECycleScreen::Map && bMoved)
	{
		Write();
	}

	if (Rows[Row].Cells.IsValidIndex(InCell))
	{
		Cell = InCell;
	}
}

void UCycleMenu::Click(int32 Row, int32 InCell)
{
	if (!Rows.IsValidIndex(Row) || !Rows[Row].bEnabled || (Row != Cursor && Asked != INDEX_NONE))
	{
		return;
	}

	Hover(Row, InCell);

	if (InCell != INDEX_NONE && Rows[Row].Cells.IsEmpty())
	{
		Turn(InCell > 0 ? 1 : -1);
	}
	else if (Rows[Row].Cells.IsEmpty() || InCell != INDEX_NONE)
	{
		Use();
	}
}

void UCycleMenu::GoBack()
{
	if (Asked != INDEX_NONE)
	{
		Asked = INDEX_NONE;
		Write();
		return;
	}

	switch (Screen)
	{
	case ECycleScreen::Campaigns:
	case ECycleScreen::Settings:
		Open(Under);
		Hover(UnderCursor);
		break;

	case ECycleScreen::Backpack:
		Open(ECycleScreen::Board);
		break;

	case ECycleScreen::Map:
		Open(ECycleScreen::Board);
		Hover(UnderCursor);
		break;

	case ECycleScreen::Talk:
		if (Dialogue && Dialogue->IsDialogueActive())
		{
			Dialogue->EndDialogue();
		}
		else
		{
			Close();
		}
		break;

	// These are left by choosing.
	case ECycleScreen::Title:
	case ECycleScreen::Over:
	case ECycleScreen::NightOver:
	case ECycleScreen::Result:
		break;

	default:
		Close();
		break;
	}
}

void UCycleMenu::Tried(bool bDone)
{
	(bDone ? OnConfirm : OnRefuse).Broadcast();

	Write();
}

// ---------------------------------------------------------------------------
// The screens
// ---------------------------------------------------------------------------

FCycleRow& UCycleMenu::Add(const FText& Label, TFunction<void()> InUse)
{
	FCycleRow& Row = Rows.AddDefaulted_GetRef();
	Row.Label = Label;
	Row.Use = MoveTemp(InUse);
	return Row;
}

void UCycleMenu::Figure(const FText& Label, int32 Value, bool bAlarm)
{
	Figures.Add({ Label, FText::AsNumber(Value), bAlarm });
}

void UCycleMenu::Write()
{
	Title = FText::GetEmpty();
	Note = FText::GetEmpty();
	Columns.Reset();
	Rows.Reset();
	Tallies.Reset();
	Figures.Reset();
	Hints.Reset();
	Kinds.Reset();
	Spots.Reset();
	Listed.Reset();

	switch (Screen)
	{
	case ECycleScreen::Title: WriteTitle(); break;
	case ECycleScreen::Campaigns: WriteCampaigns(); break;
	case ECycleScreen::Settings: WriteSettings(); break;
	case ECycleScreen::Summary: WriteSummary(); break;
	case ECycleScreen::Board: WriteBoard(); break;
	case ECycleScreen::Backpack: WriteBackpack(); break;
	case ECycleScreen::Map: WriteMap(); break;
	case ECycleScreen::Talk: WriteTalk(); break;
	case ECycleScreen::StartNight: WriteStartNight(); break;
	case ECycleScreen::Pause: WritePause(); break;
	case ECycleScreen::Leave: WriteLeave(); break;
	case ECycleScreen::Over: WriteOver(); break;
	case ECycleScreen::NightOver: WriteNightOver(); break;
	case ECycleScreen::Result: WriteResult(); break;
	default: break;
	}

	Cursor = FMath::Clamp(Cursor, 0, FMath::Max(0, Rows.Num() - 1));

	Follow();
}

void UCycleMenu::WriteTitle()
{
	Title = LOCTEXT("GameName", "Nevergone");

	Add(LOCTEXT("Continue", "Continue"), [this]()
	{
		Resume(Cycle->GetLatest());
	}).bEnabled = Cycle->HasSavedCampaign();

	Add(LOCTEXT("New", "New campaign"), [this]()
	{
		Cycle->StartNew();

		OnConfirm.Broadcast();
		OnTravel.ExecuteIfBound();
	});

	Add(LOCTEXT("Campaigns", "Campaigns"), [this]()
	{
		OnConfirm.Broadcast();
		Open(ECycleScreen::Campaigns);
	}).bEnabled = Cycle->HasSavedCampaign();

	Add(LOCTEXT("Settings", "Settings"), [this]() { OnConfirm.Broadcast(); Open(ECycleScreen::Settings); });
	Add(LOCTEXT("Quit", "Quit"), [this]() { OnQuit.ExecuteIfBound(); });

	Hint(ECycleButton::Use, LOCTEXT("HintChoose", "Choose"));
}

void UCycleMenu::Resume(int32 Slot)
{
	if (Cycle->Continue(Slot))
	{
		OnConfirm.Broadcast();
		OnTravel.ExecuteIfBound();
		return;
	}

	Tried(false);
	Note = LOCTEXT("BadSave", "Cannot be read");
}

void UCycleMenu::WriteCampaigns()
{
	Title = LOCTEXT("Campaigns", "Campaigns");

	const TArray<FCycleSlot>& Slots = Cycle->GetSlots();

	Listed = Cycle->GetByLatest();

	for (const int32 Slot : Listed)
	{
		const FCycleSlot& Each = Slots[Slot];

		const bool bAsked = Slot == Asked;

		FCycleRow& Row = Add(FText::Format(LOCTEXT("CampaignNumber", "Campaign {0}"), FText::AsNumber(Each.Number)), [this, Slot, bAsked]()
		{
			if (bAsked)
			{
				Asked = INDEX_NONE;
				Tried(Cycle->DeleteCampaign(Slot));

				// Nothing left to choose from.
				if (Listed.IsEmpty())
				{
					Open(ECycleScreen::Title);
				}

				return;
			}

			Resume(Slot);
		});

		// The time is the clock's own already, written the way the system writes it.
		Row.Value = bAsked ? LOCTEXT("DeleteSure", "Delete?") : FText::Format(LOCTEXT("CampaignRow", "Day {0}    {1}"), FText::AsNumber(Each.Day),
			FText::AsDateTime(Each.SavedAt, EDateTimeStyle::Short, EDateTimeStyle::Short, FText::GetInvariantTimeZone(), FInternationalization::Get().GetDefaultLocale()));

		if (!bAsked)
		{
			// As many names as the door is wide.
			const int32 Named = FMath::Min(Each.Names.Num(), 3);

			FString Names = FString::Join(MakeArrayView(Each.Names.GetData(), Named), TEXT("  "));

			if (Each.Names.Num() > Named)
			{
				Names += FString::Printf(TEXT("  +%d"), Each.Names.Num() - Named);
			}

			Row.Detail = FText::AsCultureInvariant(Names);
		}
		Row.bAlarm = bAsked;
	}

	if (Asked != INDEX_NONE)
	{
		Hint(ECycleButton::Use, LOCTEXT("HintDelete", "Delete"));
		Hint(ECycleButton::Back, LOCTEXT("HintKeep", "Keep"));
		return;
	}

	Hint(ECycleButton::Use, LOCTEXT("Continue", "Continue"));
	Hint(ECycleButton::First, LOCTEXT("HintDelete", "Delete"));
	Hint(ECycleButton::Back, LOCTEXT("HintBack", "Back"));
}

void UCycleMenu::AddVolume(const FText& Label, uint8 Category)
{
	UAudioSubsystem* Audio = Cycle->GetGameInstance()->GetSubsystem<UAudioSubsystem>();

	if (!Audio)
	{
		return;
	}

	const ENevergoneAudioCategory Which = static_cast<ENevergoneAudioCategory>(Category);

	const int32 Tenths = FMath::RoundToInt32(Audio->GetCategoryVolume(Which) * 10.0f);

	FCycleRow& Row = Add(Label);
	Row.Value = FText::AsNumber(Tenths);
	Row.Turn = [this, Audio, Which, Tenths](int32 Right)
	{
		Audio->SetCategoryVolume(Which, FMath::Clamp(Tenths + Right, 0, 10) / 10.0f);
		Tried(true);
	};
}

void UCycleMenu::AddSensitivity(const FText& Label, uint8 Which)
{
	UNevergoneGameUserSettings* Settings = UNevergoneGameUserSettings::GetNevergoneGameUserSettings();

	if (!Settings)
	{
		return;
	}

	const ELookSensitivity Kind = static_cast<ELookSensitivity>(Which);

	const int32 Tenths = FMath::RoundToInt32(Settings->GetLookSensitivity(Kind) * 10.0f);

	FNumberFormattingOptions Format;
	Format.SetMinimumFractionalDigits(1);
	Format.SetMaximumFractionalDigits(1);

	FCycleRow& Row = Add(Label);
	Row.Value = FText::AsNumber(Tenths / 10.0f, &Format);
	Row.Turn = [this, Settings, Kind, Tenths](int32 Right)
	{
		Settings->SetLookSensitivity(Kind, (Tenths + Right) / 10.0f);
		Tried(true);
	};
}

void UCycleMenu::WriteSettings()
{
	Title = LOCTEXT("Settings", "Settings");

	AddVolume(LOCTEXT("VolumeMaster", "Volume"), static_cast<uint8>(ENevergoneAudioCategory::Master));
	AddVolume(LOCTEXT("VolumeMusic", "Music"), static_cast<uint8>(ENevergoneAudioCategory::Music));
	AddVolume(LOCTEXT("VolumeEffects", "Effects"), static_cast<uint8>(ENevergoneAudioCategory::SFX));
	AddVolume(LOCTEXT("VolumeInterface", "Interface"), static_cast<uint8>(ENevergoneAudioCategory::UI));

	AddSensitivity(LOCTEXT("SensitivityMouse", "Mouse sensitivity"), static_cast<uint8>(ELookSensitivity::Mouse));
	AddSensitivity(LOCTEXT("SensitivityGamepad", "Controller sensitivity"), static_cast<uint8>(ELookSensitivity::Gamepad));
	AddSensitivity(LOCTEXT("SensitivityAim", "While aiming"), static_cast<uint8>(ELookSensitivity::Aim));

	if (UNevergoneGameUserSettings* Settings = UNevergoneGameUserSettings::GetNevergoneGameUserSettings())
	{
		FCycleRow& Crouch = Add(LOCTEXT("Crouch", "Crouch"));
		Crouch.Value = Settings->IsCrouchToggle() ? LOCTEXT("CrouchToggle", "Press") : LOCTEXT("CrouchHold", "Hold");
		Crouch.Turn = [this, Settings](int32)
		{
			Settings->SetCrouchToggle(!Settings->IsCrouchToggle());
			Tried(true);
		};
	}

	if (ULocalizationSubsystem* Languages = Cycle->GetGameInstance()->GetSubsystem<ULocalizationSubsystem>(); Languages && Languages->GetSupportedCultures().Num() > 1)
	{
		FCycleRow& Language = Add(LOCTEXT("Language", "Language"));
		Language.Value = Languages->GetCultureDisplayName(Languages->GetCurrentCulture());
		Language.Turn = [this, Languages](int32 Right)
		{
			const TArray<FString> Codes = Languages->GetSupportedCultures();
			const int32 At = Codes.IndexOfByKey(Languages->GetCurrentCulture());

			Languages->SetCurrentCulture(Codes[(FMath::Max(At, 0) + Right + Codes.Num()) % Codes.Num()]);
			Tried(true);
		};
	}

	Hint(ECycleButton::Use, LOCTEXT("HintChange", "Change"));
	Hint(ECycleButton::Back, LOCTEXT("HintBack", "Back"));
}

void UCycleMenu::WriteSummary()
{
	const FCycleState& State = Cycle->GetState();

	const bool bDawn = State.Phase == ECyclePhase::Morning;

	Title = FText::Format(LOCTEXT("DayOf", "Day {0}"), FText::AsNumber(State.Day));

	// --- Who is here, and what they did or what was done to them ---

	const auto Fate = [&State](const FString& Name) -> FText
	{
		for (const FCycleLine& Line : State.Lines)
		{
			if (Line.Name != Name)
			{
				continue;
			}

			switch (Line.Note)
			{
			case ECycleNote::Rested: return TaskName(ECycleTask::Rest);
			case ECycleNote::Repaired: return TaskName(ECycleTask::Repair);
			case ECycleNote::NothingToRepair: return LOCTEXT("NothingToRepair", "Nothing to repair");
			case ECycleNote::NoMaterial: return LOCTEXT("NoMaterial", "No material");
			case ECycleNote::Treated: return FText::Format(LOCTEXT("Treated", "Treated {0}"), FText::AsCultureInvariant(Line.Other));
			case ECycleNote::NobodyInfected: return LOCTEXT("NobodyInfected", "Nobody to treat");
			case ECycleNote::NoMedicine: return LOCTEXT("NoMedicine", "No medicine");
			case ECycleNote::Researched: return TaskName(ECycleTask::Research);
			case ECycleNote::Returned: return LOCTEXT("Returned", "Unharmed");
			case ECycleNote::BittenOutside:
			case ECycleNote::BittenTonight: return LOCTEXT("Bitten", "Bitten");
			case ECycleNote::Joined: return LOCTEXT("Joined", "Joined");
			case ECycleNote::WentHungry: return LOCTEXT("Hungry", "Hungry");
			default: break;
			}
		}

		return FText::GetEmpty();
	};

	for (const FCycleSurvivor& Each : State.Group)
	{
		Tallies.Add({ FText::AsCultureInvariant(Each.Name), Fate(Each.Name), Each.bInfected, false });
	}

	TMap<FName, int32> Moved;

	for (const FCycleLine& Line : State.Lines)
	{
		const FText Name = FText::AsCultureInvariant(Line.Name);

		switch (Line.Note)
		{
		case ECycleNote::DiedOutside: Tallies.Add({ Name, LOCTEXT("DiedOutside", "Did not come back"), false, true }); break;
		case ECycleNote::DiedTonight: Tallies.Add({ Name, FText::GetEmpty(), false, true }); break;
		case ECycleNote::Turned: Tallies.Add({ Name, LOCTEXT("Turned", "Turned"), false, true }); break;
		case ECycleNote::Starved: Tallies.Add({ Name, LOCTEXT("Starved", "Starved"), false, true }); break;
		case ECycleNote::FoundBody: Tallies.Add({ FText::AsCultureInvariant(Line.Other), LOCTEXT("BodyFound", "Body found"), false, true }); break;
		case ECycleNote::GroupFull: Tallies.Add({ Name, LOCTEXT("GroupFull", "No room"), false, false }); break;

		case ECycleNote::Found: Moved.FindOrAdd(FName(*Line.Other)) += FMath::RoundToInt32(Line.Amount); break;
		case ECycleNote::Spent: Moved.FindOrAdd(FName(*Line.Other)) -= FMath::RoundToInt32(Line.Amount); break;
		case ECycleNote::Ate: Moved.FindOrAdd(CycleItems::Food) -= FMath::RoundToInt32(Line.Amount); break;
		case ECycleNote::Repaired: Moved.FindOrAdd(CycleItems::Material) -= FMath::RoundToInt32(Line.Amount); break;
		case ECycleNote::Treated: Moved.FindOrAdd(CycleItems::Medicine) -= 1; break;
		default: break;
		}
	}

	// --- What came in and what went out ---

	const auto Tell = [this, &Moved](FName Item)
	{
		if (const int32 Change = Moved.FindRef(Item); Change != 0)
		{
			Figures.Add({ GetItemName(Item), Signed(Change), false });
		}

		Moved.Remove(Item);
	};

	for (const FName Item : { CycleItems::Material, CycleItems::Shells, CycleItems::Medicine, CycleItems::Food, CycleItems::Safeguard })
	{
		Tell(Item);
	}

	TArray<FName> Others;
	Moved.GenerateKeyArray(Others);

	for (const FName Item : Others)
	{
		Tell(Item);
	}

	for (const FCycleLine& Line : State.Lines)
	{
		if (Line.Note == ECycleNote::BarrierFell)
		{
			Figures.Add({ LOCTEXT("Barricades", "Barricades"), Signed(-FMath::RoundToInt32(Line.Amount)), true });
		}
	}

	Add(FText::GetEmpty(), [this]() { OnConfirm.Broadcast(); Close(); });

	Hint(ECycleButton::Use, bDawn ? LOCTEXT("HintStartDay", "Start the day") : LOCTEXT("GoOn", "Go on"));
}

void UCycleMenu::WriteBoard()
{
	const FCycleState& State = Cycle->GetState();

	Title = FText::Format(LOCTEXT("DayOf", "Day {0}"), FText::AsNumber(State.Day));

	for (const ECycleTask Task : BoardTasks)
	{
		Columns.Add(TaskName(Task));
	}

	for (const FCycleSurvivor& Each : State.Group)
	{
		const int32 Id = Each.Id;

		FCycleRow& Row = Add(FText::AsCultureInvariant(Each.Name));
		Row.Survivor = Id;
		Row.bAlarm = Each.bInfected;
		Row.bMine = Id == State.Controlled;
		Row.bGuarded = CycleRules::HasSafeguard(State, Each);

		for (const ECycleTask Task : BoardTasks)
		{
			const FCyclePlace* Place = Each.Task == Task ? CycleRules::FindPlace(Each.Place, Cycle->GetNumbers()) : nullptr;

			Row.Cells.Add({ Place ? Place->Name : FText::GetEmpty(), Each.Task == Task });
		}

		Row.Pick = [this, Id](int32 To)
		{
			const FCycleSurvivor* Who = Cycle->GetState().Find(Id);

			if (BoardTasks[To] == ECycleTask::Leave)
			{
				OnConfirm.Broadcast();
				OpenMap(Id);
				return;
			}

			// Again on the same place rubs it out.
			Tried(Who && Cycle->SetTask(Id, Who->Task == BoardTasks[To] ? ECycleTask::Rest : BoardTasks[To]));
		};
	}

	Add(LOCTEXT("StartDay", "Start the day"), [this]()
	{
		if (Cycle->StartDay())
		{
			OnConfirm.Broadcast();
			OnTravel.ExecuteIfBound();
		}
	});

	const FCycleStock& Stock = State.Stock;

	Figure(GetItemName(CycleItems::Material), Stock.Get(CycleItems::Material));
	WriteAmmo();
	Figure(GetItemName(CycleItems::Medicine), Stock.Get(CycleItems::Medicine));

	// Red when the next dawn takes more than there is.
	Figure(GetItemName(CycleItems::Food), Stock.Get(CycleItems::Food), Stock.Get(CycleItems::Food) < State.Group.Num() * Cycle->GetNumbers().FoodPerPerson);
	Figure(GetItemName(CycleItems::Safeguard), Stock.Get(CycleItems::Safeguard));

	if (const int32 Hurt = State.Barriers.FilterByPredicate([](const FCycleBarrier& Barrier) { return Barrier.Integrity < 1.0f; }).Num(); Hurt > 0)
	{
		Figure(LOCTEXT("Damaged", "Damaged"), Hurt);
	}

	Hint(ECycleButton::Use, LOCTEXT("HintMark", "Mark"));

	if (State.FindLeaver())
	{
		Hint(ECycleButton::First, LOCTEXT("Backpack", "Backpack"));
	}

	Hint(ECycleButton::Second, LOCTEXT("SafeguardRow", "Safeguard"));

	Hint(ECycleButton::Back, LOCTEXT("HintBack", "Back"));
}

void UCycleMenu::WriteBackpack()
{
	const FCycleState& State = Cycle->GetState();

	if (const FCycleSurvivor* Leaver = State.FindLeaver())
	{
		Title = FText::AsCultureInvariant(Leaver->Name);
	}

	for (const FCycleStock* From : { &State.Backpack, &State.Stock })
	{
		for (const FCycleItem& Item : From->Items)
		{
			if (CycleRules::CanPack(Item.Id))
			{
				Kinds.AddUnique(Item.Id);
			}
		}
	}

	// In an order that does not change while things move.
	Kinds.Sort(FNameLexicalLess());

	for (const FName Kind : Kinds)
	{
		FCycleRow& Row = Add(GetItemName(Kind), [this, Kind]() { Tried(Cycle->Pack(Kind)); });
		Row.Value = FText::AsNumber(State.Stock.Get(Kind));
		Row.Turn = [this, Kind](int32 Right) { Tried(Right > 0 ? Cycle->Unpack(Kind) : Cycle->Pack(Kind)); };
	}

	if (!Kinds.IsEmpty())
	{
		Hint(ECycleButton::Use, LOCTEXT("HintPack", "Pack"));
		Hint(ECycleButton::First, LOCTEXT("HintUnpack", "Take out"));
	}

	Hint(ECycleButton::Back, LOCTEXT("HintBack", "Back"));
}

const FCycleSurvivor* UCycleMenu::FindSurvivor(int32 Id) const
{
	return Id != 0 ? Cycle->GetState().Find(Id) : nullptr;
}

void UCycleMenu::PickUp(int32 Survivor)
{
	Held = Survivor;
	HeldMine = Cycle->GetState().Controlled == Survivor ? Survivor : 0;

	Tried(Cycle->SetTask(Survivor, ECycleTask::Rest));
}

void UCycleMenu::OpenMap(int32 Survivor)
{
	const FCycleSurvivor* Who = FindSurvivor(Survivor);
	const bool bOut = Who && Who->Task == ECycleTask::Leave;

	UnderCursor = Cursor;
	Held = bOut ? 0 : Survivor;
	HeldMine = 0;

	Open(ECycleScreen::Map);

	const FCycleState& State = Cycle->GetState();
	const TArray<FCyclePlace>& City = Cycle->GetNumbers().City;

	// Where they are going, or somewhere nobody is.
	Cursor = City.IndexOfByPredicate([&](const FCyclePlace& Each) { return bOut ? Each.Id == Who->Place : !State.FindAt(Each.Id) && !CycleRules::IsVisited(State, Each.Id); });

	if (Cursor == INDEX_NONE)
	{
		// Somebody goes to each one left: any of those.
		Cursor = FMath::Max(0, City.IndexOfByPredicate([&State](const FCyclePlace& Each) { return !CycleRules::IsVisited(State, Each.Id); }));
	}

	Write();
}

void UCycleMenu::WriteMap()
{
	const FCycleState& State = Cycle->GetState();
	const FCycleNumbers& Numbers = Cycle->GetNumbers();

	const FCycleSurvivor* Hand = FindSurvivor(Held);

	if (Hand && Hand->Task == ECycleTask::Leave)
	{
		Hand = nullptr;
		Held = 0;
	}

	for (const FCyclePlace& Place : Numbers.City)
	{
		const bool bVisited = CycleRules::IsVisited(State, Place.Id);

		Spots.Add({ Place.Name, Place.Map, Place.Likely, CycleRules::CountHeads(Place, Numbers), bVisited });

		if (const FCycleBuilding* Kept = State.FindBuilding(Place.Id))
		{
			for (const FCycleBody& Each : Kept->Bodies)
			{
				Spots.Last().Lost.Add(FText::AsCultureInvariant(Each.Name));
			}
		}

		const FCycleSurvivor* There = State.FindAt(Place.Id);

		FCycleRow& Row = Add(Place.Name, [this, Id = Place.Id]()
		{
			const FCycleSurvivor* Before = Cycle->GetState().FindAt(Id);

			if (Held != 0)
			{
				const int32 Going = Held;

				// Whoever was going there comes back to the hand.
				Held = Before ? Before->Id : 0;
				const bool bSent = Cycle->Send(Going, Id);

				if (bSent && Going == HeldMine && Cycle->GetState().Controlled == 0)
				{
					Cycle->Control(Going);
				}

				HeldMine = 0;
				Tried(bSent);
			}
			else if (Before)
			{
				PickUp(Before->Id);
			}
			else
			{
				Tried(false);
			}
		});

		Row.bEnabled = !bVisited;
		Row.Survivor = There ? There->Id : 0;
		Row.bMine = There && There->Id == State.Controlled;
		Row.bAlarm = There && There->bInfected;
	}

	for (const FCycleSurvivor& Each : State.Group)
	{
		if (Each.Task != ECycleTask::Leave)
		{
			FCycleRow& Row = Add(FText::AsCultureInvariant(Each.Name), [this, Id = Each.Id]() { Held = Held == Id ? 0 : Id; Tried(true); });
			Row.Survivor = Each.Id;
			Row.bAlarm = Each.bInfected;
		}
	}

	Cursor = FMath::Clamp(Cursor, 0, FMath::Max(0, Rows.Num() - 1));

	const bool bPlace = Spots.IsValidIndex(Cursor);
	const bool bThere = bPlace && Rows[Cursor].Survivor != 0;

	if (!bPlace || Held != 0)
	{
		Hint(ECycleButton::Use, bPlace ? LOCTEXT("HintSend", "Send") : LOCTEXT("HintHold", "Pick"));
	}

	if (bThere)
	{
		Hint(ECycleButton::First, LOCTEXT("HintRecall", "Bring back"));
		Hint(ECycleButton::Second, LOCTEXT("HintControl", "Control"));
	}

	Hint(ECycleButton::Back, LOCTEXT("HintBack", "Back"));
}

void UCycleMenu::WriteTalk()
{
	Title = FText::GetEmpty();
	Said = FText::GetEmpty();

	FDialogueNode Node;

	if (!Dialogue || !Dialogue->GetCurrentNode(Node))
	{
		return;
	}

	Title = Node.SpeakerName;
	Said = Node.Body;

	for (int32 Index = 0; Index < Node.Choices.Num(); ++Index)
	{
		const FDialogueChoice& Choice = Node.Choices[Index];

		const bool bOpen = Dialogue->EvaluateCondition(Choice.Condition);

		FCycleRow& Row = Add(bOpen || Choice.LockedTooltip.IsEmpty() ? Choice.Label
			: FText::Format(INVTEXT("{0} ({1})"), Choice.Label, Choice.LockedTooltip), [this, Index]() { OnConfirm.Broadcast(); Dialogue->SelectChoice(Index); });

		Row.bEnabled = bOpen;
	}

	if (Rows.IsEmpty())
	{
		Add(LOCTEXT("GoOn", "Go on"), [this]() { GoBack(); });
	}

	if (Conversation && Cycle->IsActive() && Cycle->GetState().Phase == ECyclePhase::Preparation)
	{
		Add(LOCTEXT("Gear", "Weapon and post"), [this]()
		{
			const int32 Who = Subject;

			Dialogue->EndDialogue();
			Open(ECycleScreen::StartNight);

			Cursor = FMath::Max(0, Rows.IndexOfByPredicate([Who](const FCycleRow& Row) { return Row.Survivor == Who; }));
		});
	}

	Hint(ECycleButton::Use, LOCTEXT("HintChoose", "Choose"));
	Hint(ECycleButton::Back, LOCTEXT("HintLeave", "Leave"));
}

void UCycleMenu::HandleDialogueNode(const FDialogueNode&)
{
	if (Screen == ECycleScreen::Talk)
	{
		Cursor = 0;
		Write();

		if (Rows.IsValidIndex(0) && !Rows[0].bEnabled)
		{
			Move(1);
		}
	}
}

void UCycleMenu::HandleDialogueEnded()
{
	Conversation = nullptr;

	if (Screen == ECycleScreen::Talk)
	{
		Close();
	}
}

void UCycleMenu::TurnPost(int32 Survivor, int32 Right)
{
	const FCycleSurvivor* Who = Cycle->GetState().Find(Survivor);

	TArray<FName> Posts;
	PostNames.GenerateKeyArray(Posts);
	Posts.Sort(FNameLexicalLess());

	// The last choice: no post, on patrol.
	Posts.Add(NAME_None);

	if (Who)
	{
		const int32 At = Posts.IndexOfByKey(Who->Post);

		Tried(Cycle->SetPost(Survivor, Posts[(FMath::Max(At, 0) + Right + Posts.Num()) % Posts.Num()]));
	}
}

void UCycleMenu::WriteAmmo()
{
	const FCycleState& State = Cycle->GetState();

	const UNightConfig* NightConfig = UNightConfig::DefaultAsset().LoadSynchronous();

	if (!NightConfig)
	{
		return;
	}

	TSet<FName> Told;

	for (const UWeaponDefinition* Weapon : NightConfig->Weapons)
	{
		if (Weapon->Ammo.IsNone() || Told.Contains(Weapon->Ammo) || (State.Stock.Get(Weapon->Ammo) == 0 && State.Weapons.Get(Weapon->Id) == 0))
		{
			continue;
		}

		Told.Add(Weapon->Ammo);

		Figure(Weapon->AmmoName, State.Stock.Get(Weapon->Ammo));
	}
}

void UCycleMenu::WriteStartNight()
{
	const FCycleState& State = Cycle->GetState();

	Title = FText::Format(LOCTEXT("NightTitle", "Night {0}"), FText::AsNumber(State.Day));

	Columns = { LOCTEXT("PostRow", "Post"), LOCTEXT("WeaponRow", "Weapon"), LOCTEXT("SafeguardRow", "Safeguard") };

	for (const FCycleSurvivor& Each : State.Group)
	{
		const int32 Id = Each.Id;

		FCycleRow& Row = Add(FText::AsCultureInvariant(Each.Name));
		Row.Survivor = Id;
		Row.bAlarm = Each.bInfected;

		// The first of the group is the one the player starts the night as.
		Row.bMine = &Each == &State.Group[0];

		Row.Cells.Add({ PostNames.Contains(Each.Post) ? PostNames[Each.Post] : LOCTEXT("Patrol", "Patrol") });
		Row.Cells.Add({ GetWeaponName(Each.Weapon) });
		Row.Cells.Add({ FText::GetEmpty(), CycleRules::HasSafeguard(State, Each) });

		Row.Pick = [this, Id](int32 Column)
		{
			Column == PostColumn ? TurnPost(Id, 1) : Tried(Column == WeaponColumn ? Cycle->ChangeWeapon(Id) : Cycle->ToggleSafeguard(Id));
		};
	}

	Add(LOCTEXT("BeginNight", "Let the night come"), [this]()
	{
		if (Cycle->StartNight())
		{
			OnConfirm.Broadcast();
			OnTravel.ExecuteIfBound();
		}
	});

	const int32 Traps = State.Mounted.FilterByPredicate([](const FCycleMounted& Each) { return Each.Kind == ECycleMount::Trap; }).Num();

	Figure(GetItemName(CycleItems::Material), State.Stock.Get(CycleItems::Material));
	WriteAmmo();

	for (const FCycleItem& Each : State.Weapons.Items)
	{
		Figure(GetWeaponName(Each.Id), CycleRules::CountFree(State, Each.Id));
	}

	Figure(GetItemName(CycleItems::Safeguard), State.Stock.Get(CycleItems::Safeguard));
	Figure(LOCTEXT("Traps", "Traps"), Traps);
	Figure(LOCTEXT("Charges", "Charges"), State.Mounted.Num() - Traps);

	Hint(ECycleButton::Use, LOCTEXT("HintChange", "Change"));
	Hint(ECycleButton::Back, LOCTEXT("NotYet", "Not yet"));
}

void UCycleMenu::WritePause()
{
	Title = LOCTEXT("Paused", "Paused");

	Add(LOCTEXT("Resume", "Resume"), [this]() { OnConfirm.Broadcast(); Close(); });
	Add(LOCTEXT("Settings", "Settings"), [this]() { OnConfirm.Broadcast(); Open(ECycleScreen::Settings); });
	Add(LOCTEXT("ToMenu", "Quit to menu"), [this]() { OnLeave.ExecuteIfBound(); });

	Hint(ECycleButton::Use, LOCTEXT("HintChoose", "Choose"));
	Hint(ECycleButton::Back, LOCTEXT("Resume", "Resume"));
}

void UCycleMenu::WriteLeave()
{
	Title = LOCTEXT("LeaveTitle", "Leave the building?");
	Note = LOCTEXT("LeaveNote", "What is still in there stays, and so does whoever is not following.");

	// Staying first: the button that opened this must not also answer it.
	Add(LOCTEXT("LeaveNot", "Keep looking"), [this]() { OnConfirm.Broadcast(); Close(); });
	Add(LOCTEXT("LeaveNow", "Leave"), [this]() { OnConfirm.Broadcast(); OnExit.ExecuteIfBound(); });

	Hint(ECycleButton::Use, LOCTEXT("HintChoose", "Choose"));
	Hint(ECycleButton::Back, LOCTEXT("LeaveNot", "Keep looking"));
}

void UCycleMenu::WriteOver()
{
	WriteSummary();

	Rows.Reset();
	Hints.Reset();

	Add(FText::GetEmpty(), [this]() { OnLeave.ExecuteIfBound(); });

	Hint(ECycleButton::Use, LOCTEXT("MainMenu", "Main menu"));
}

void UCycleMenu::WriteNightOver()
{
	Title = Night.bWon ? LOCTEXT("Dawn", "Dawn") : LOCTEXT("OverTitle", "Nobody is left");

	Add(Night.bCampaign ? LOCTEXT("GoOn", "Go on") : LOCTEXT("Again", "Again"), [this]() { OnConfirm.Broadcast(); OnNight.ExecuteIfBound(); });

	if (!Night.bCampaign)
	{
		Tallies = Night.People;
		Figures = Night.Figures;

		Add(LOCTEXT("ToMenu", "Quit to menu"), [this]() { OnLeave.ExecuteIfBound(); });
	}

	Hint(ECycleButton::Use, LOCTEXT("HintChoose", "Choose"));
}

void UCycleMenu::WriteResult()
{
	Title = Cycle->IsActive() ? FText::Format(LOCTEXT("DayOf", "Day {0}"), FText::AsNumber(Cycle->GetState().Day)) : LOCTEXT("ExcursionOver", "Excursion");

	const bool bDead = Excursion.Condition == EExcursionSurvivorCondition::Dead;
	const bool bBitten = Excursion.Condition == EExcursionSurvivorCondition::Infected;

	Tallies.Add({ Excursion.SurvivorName.IsEmpty() ? LOCTEXT("SomebodyOut", "Survivor") : Excursion.SurvivorName,
		bDead ? LOCTEXT("DiedOutside", "Did not come back") : bBitten ? LOCTEXT("Bitten", "Bitten") : LOCTEXT("Returned", "Unharmed"), bBitten, bDead });

	for (const FText& Each : Excursion.RescuedSurvivors)
	{
		Tallies.Add({ Each, LOCTEXT("Rescued", "Rescued") });
	}

	// What somebody dead was carrying is not coming home.
	for (const FExcursionItemCount& Each : bDead ? TArray<FExcursionItemCount>() : Excursion.ItemsFound)
	{
		Figures.Add({ Each.Item ? Each.Item->DisplayName : FText::GetEmpty(), Signed(Each.Quantity) });
	}

	for (const FExcursionItemCount& Each : Excursion.ItemsSpent)
	{
		Figures.Add({ Each.Item ? Each.Item->DisplayName : FText::GetEmpty(), Signed(-Each.Quantity) });
	}

	Add(FText::GetEmpty(), [this]() { OnConfirm.Broadcast(); OnResult.ExecuteIfBound(); });

	Hint(ECycleButton::Use, Cycle->IsActive() ? LOCTEXT("HintHome", "To the shelter") : LOCTEXT("Again", "Again"));
}

// ---------------------------------------------------------------------------
// Words
// ---------------------------------------------------------------------------

FText UCycleMenu::TaskName(ECycleTask Task)
{
	switch (Task)
	{
	case ECycleTask::Leave: return LOCTEXT("TaskLeave", "Go out");
	case ECycleTask::Repair: return LOCTEXT("TaskRepair", "Repair");
	case ECycleTask::Vehicle: return LOCTEXT("TaskVehicle", "Vehicle");
	case ECycleTask::Heal: return LOCTEXT("TaskHeal", "Treat");
	case ECycleTask::Research: return LOCTEXT("TaskResearch", "Research");
	default: return LOCTEXT("TaskRest", "Rest");
	}
}

FText UCycleMenu::GetWeaponName(FName Weapon) const
{
	const UNightConfig* NightConfig = UNightConfig::DefaultAsset().LoadSynchronous();

	const UWeaponDefinition* Found = !NightConfig ? nullptr : Weapon.IsNone() ? NightConfig->Sidearm.Get() : NightConfig->FindWeapon(Weapon);

	return Found ? Found->Name : FText::FromName(Weapon);
}

FText UCycleMenu::GetItemName(FName Item) const
{
	// Whichever thing serves as one.
	return Item == CycleItems::Safeguard ? LOCTEXT("SafeguardRow", "Safeguard") : Config->GetItemName(Item);
}

FName UCycleMenu::GetPicture(FName Item) const
{
	return FName(TEXT("Item_") + GetNameSafe(Config->FindItem(Item)));
}

bool UCycleMenu::IsDawn() const
{
	return Screen == ECycleScreen::Over || (Screen == ECycleScreen::Summary && Cycle->GetState().Phase == ECyclePhase::Morning);
}

FText UCycleMenu::DescribeCurrent() const
{
	const FCycleSurvivor* Who = Rows.IsValidIndex(Cursor) && Rows[Cursor].Survivor != 0 ? Cycle->GetState().Find(Rows[Cursor].Survivor) : nullptr;

	return !Who ? FText::GetEmpty() : FText::Format(LOCTEXT("Attributes", "{0}     Strength {1}     Dexterity {2}     Intelligence {3}     Skill {4}     Resistance {5}"),
		FText::AsCultureInvariant(Who->Name), FText::AsNumber(Who->Strength), FText::AsNumber(Who->Dexterity), FText::AsNumber(Who->Intelligence),
		FText::AsNumber(Who->Skill), FText::AsNumber(Who->Resistance));
}

TArray<FName> UCycleMenu::GetPacked() const
{
	TArray<FName> Units;

	for (const FCycleItem& Item : Cycle->GetState().Backpack.Items)
	{
		for (int32 Unit = 0; Unit < Item.Count; ++Unit)
		{
			Units.Add(Item.Id);
		}
	}

	return Units;
}

int32 UCycleMenu::GetPockets() const
{
	return CycleRules::GetBackpackLimit(Cycle->GetState(), Cycle->GetNumbers());
}

#undef LOCTEXT_NAMESPACE
