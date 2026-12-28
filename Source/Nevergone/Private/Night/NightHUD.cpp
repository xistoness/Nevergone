// Copyright Xyzto Works

#include "Night/NightHUD.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"
#include "Night/NightAlly.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightPlayerController.h"
#include "Night/NightShelter.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Night"

namespace
{
	const FLinearColor Ink(0.92f, 0.9f, 0.84f, 0.95f);

	const FLinearColor Faint(0.75f, 0.73f, 0.68f, 0.75f);

	const FLinearColor Accent(1.0f, 0.68f, 0.28f, 1.0f);

	const FLinearColor Alarm(1.0f, 0.18f, 0.1f, 1.0f);

	const FLinearColor Shade(0.0f, 0.0f, 0.0f, 0.5f);

	constexpr float Margin = 48.0f;

	constexpr float Tall = 1080.0f;
}

ANightHUD::ANightHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));

	Typeface = Roboto.Object;
}

void ANightHUD::Text(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EAlign Align, bool bBold)
{
	const FSlateFontInfo Font(Typeface, FMath::Max(7.0f, Size * Unit * 0.75f), bBold ? TEXT("Bold") : TEXT("Regular"));

	const FVector2D Extent = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(What, Font);

	FVector2D Where(X * Unit, Y * Unit);

	if (Align != EAlign::Left)
	{
		Where.X -= Extent.X * (Align == EAlign::Centre ? 0.5f : 1.0f);
	}

	FCanvasTextItem Item(Where, What, Typeface, Colour);

	Item.SlateFontInfo = Font;

	Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f), FVector2D(1.5f, 1.5f));

	Canvas->DrawItem(Item);
}

float ANightHUD::Measure(const FText& What, float Size, bool bBold) const
{
	const FSlateFontInfo Font(Typeface, FMath::Max(7.0f, Size * Unit * 0.75f), bBold ? TEXT("Bold") : TEXT("Regular"));

	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(What, Font).X / Unit;
}

void ANightHUD::Box(float X, float Y, float Width, float Height, const FLinearColor& Colour)
{
	FCanvasTileItem Item(FVector2D(X * Unit, Y * Unit), FVector2D(Width * Unit, Height * Unit), Colour);

	Item.BlendMode = SE_BLEND_Translucent;

	Canvas->DrawItem(Item);
}

FText ANightHUD::KeyName(const TCHAR* Keyboard, const TCHAR* Gamepad) const
{
	return FText::AsCultureInvariant(Player->IsUsingGamepad() ? Gamepad : Keyboard);
}

void ANightHUD::DrawHUD()
{
	Super::DrawHUD();

	Mode = ANightGameMode::Get(this);
	Player = Cast<ANightPlayerController>(GetOwningPlayerController());
	Person = Player ? Player->GetControlled() : nullptr;

	if (!Mode || !Person || !Canvas || !FSlateApplication::IsInitialized())
	{
		return;
	}

	Unit = Canvas->SizeY / Tall;
	Wide = Canvas->SizeX / Unit;

	if (Mode->IsOver())
	{
		DrawResult();

		return;
	}

	DrawPeople();

	if (Player->IsPaused())
	{
		DrawPause();

		return;
	}

	DrawWeapon();
	DrawCrosshair();
	DrawOrder();
	DrawPrompt();
	DrawIntro();
}

void ANightHUD::DrawCrosshair()
{
	const float X = Wide * 0.5f;
	const float Y = Tall * 0.5f;

	if (!Person->CanAct())
	{
		return;
	}

	const FNightWeaponSpec& Spec = Person->GetConfig()->GetWeapon(Person->GetWeapon());

	const float Spread = Person->IsAiming() ? Spec.AimSpread : Spec.HipSpread;

	const float Gap = 5.0f + Spread * (Person->IsAiming() ? 13.0f : 9.0f) + (Person->WasJustFired(0.12f) ? 7.0f : 0.0f);

	const FLinearColor Colour = Person->IsReloading() ? FLinearColor(1.0f, 1.0f, 1.0f, 0.25f) : FLinearColor(1.0f, 1.0f, 1.0f, 0.8f);

	Box(X - 1.5f, Y - 1.5f, 3.0f, 3.0f, Colour);
	Box(X - Gap - 9.0f, Y - 1.0f, 9.0f, 2.0f, Colour);
	Box(X + Gap, Y - 1.0f, 9.0f, 2.0f, Colour);
	Box(X - 1.0f, Y - Gap - 9.0f, 2.0f, 9.0f, Colour);
	Box(X - 1.0f, Y + Gap, 2.0f, 9.0f, Colour);
}

void ANightHUD::DrawWeapon()
{
	const float Right = Wide - Margin;
	const float Bottom = Tall - Margin;

	if (const ANightTurret* Turret = Person->GetMounted())
	{
		Text(LOCTEXT("Turret", "Fixed gun"), Right, Bottom - 112.0f, 22.0f, Faint, EAlign::Right);
		Text(FText::AsNumber(Turret->GetBelt()), Right, Bottom - 88.0f, 52.0f, Turret->GetBelt() > 0 ? Ink : Alarm, EAlign::Right, true);

		Box(Right - 220.0f, Bottom - 14.0f, 220.0f, 8.0f, Shade);
		Box(Right - 220.0f, Bottom - 14.0f, 220.0f * Turret->GetHeat(), 8.0f, Turret->IsOverheated() ? Alarm : Accent);

		return;
	}

	const bool bShotgun = Person->GetWeapon() == ENightWeapon::Shotgun;

	Text(bShotgun ? LOCTEXT("Shotgun", "Shotgun") : LOCTEXT("Pistol", "Pistol"), Right, Bottom - 112.0f, 22.0f, Faint, EAlign::Right);

	const FText Rounds = Person->IsReloading() ? LOCTEXT("Reloading", "Reloading")
		: FText::Format(INVTEXT("{0} / {1}"), FText::AsNumber(Person->GetLoaded()), bShotgun ? FText::AsNumber(Mode->GetShells()) : INVTEXT("\u221E"));

	Text(Rounds, Right, Bottom - 88.0f, Person->IsReloading() ? 34.0f : 52.0f, Person->GetLoaded() > 0 ? Ink : Alarm, EAlign::Right, true);

	Text(FText::Format(LOCTEXT("Depot", "Shells {0}    Material {1}    Safeguards {2}"), FText::AsNumber(Mode->GetShells()),
		FText::AsNumber(Mode->GetMaterial()), FText::AsNumber(Mode->GetSafeguards())), Right, Bottom - 20.0f, 20.0f, Faint, EAlign::Right);
}

void ANightHUD::DrawPeople()
{
	const float Row = 58.0f;

	float Y = Tall - Margin - Row * Mode->GetSurvivors().Num();

	int32 Number = 0;

	for (const UNightSurvivorComponent* Each : Mode->GetSurvivors())
	{
		++Number;

		const bool bMine = Each == Person;

		const FNightProfileSpec& Spec = Each->GetProfileSpec();

		FText State;

		FLinearColor Colour = Faint;

		const UNightAllyComponent* Brain = UNightAllyComponent::Of(Each);

		if (!Each->IsAlive())
		{
			State = LOCTEXT("StateDead", "Dead");
			Colour = FLinearColor(0.5f, 0.45f, 0.42f, 0.6f);
		}
		else if (Each->IsGrabbed())
		{
			State = LOCTEXT("StateGrabbed", "GRABBED");
			Colour = Alarm;
			Colour.A = 0.8f + 0.2f * FMath::Sin(GetWorld()->GetTimeSeconds() * 14.0f);
		}
		else if (Brain && !bMine && Brain->GetOrder() != ENightOrder::None)
		{
			switch (Brain->GetOrder())
			{
				case ENightOrder::Focus: State = LOCTEXT("StateFocus", "Shooting your target"); break;
				case ENightOrder::Repair: State = Each->IsRepairing() ? LOCTEXT("StateRepairOrder", "Repairing, as ordered") : LOCTEXT("StateToRepair", "Going to repair"); break;
				case ENightOrder::Trigger: State = LOCTEXT("StateTrigger", "Going to the detonator"); break;
				default: State = FText::Format(LOCTEXT("StateMove", "Going to: {0}"), Each->Post ? Each->Post->DisplayName : FText::GetEmpty()); break;
			}

			Colour = Accent;
		}
		else if (Each->IsRepairing())
		{
			State = LOCTEXT("StateRepairing", "Repairing");
		}
		else if (Each->IsReloading())
		{
			State = LOCTEXT("StateReloading", "Reloading");
		}
		else if (Each->Post)
		{
			State = Each->Post->DisplayName;
		}

		Box(Margin - 14.0f, Y - 2.0f, 330.0f, Row - 8.0f, bMine ? FLinearColor(0.0f, 0.0f, 0.0f, 0.6f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.32f));

		if (bMine)
		{
			Box(Margin - 14.0f, Y - 2.0f, 4.0f, Row - 8.0f, Accent);
		}

		Text(FText::AsNumber(Number), Margin + 2.0f, Y + 9.0f, 24.0f, Faint);

		Text(Spec.Name, Margin + 28.0f, Y + 1.0f, 24.0f, Each->IsAlive() ? Ink : Faint, EAlign::Left, bMine);

		Text(State, Margin + 28.0f, Y + 27.0f, 17.0f, Colour);

		Text(Spec.Trait, Margin + 306.0f, Y + 4.0f, 16.0f, Faint, EAlign::Right);

		if (Each->IsTurning())
		{
			// Nobody has to guess: the one beside them has to know in time.
			Text(LOCTEXT("StateTurning", "TURNING"), Margin + 306.0f, Y + 26.0f, 17.0f, Alarm, EAlign::Right, true);
		}
		else if (Each->IsAlive() && Each->IsBitten())
		{
			Text(LOCTEXT("StateBitten", "Bitten"), Margin + 306.0f, Y + 26.0f, 17.0f, Alarm, EAlign::Right, true);
		}

		Y += Row;
	}

	if (const UExplorationModeComponent* Exploration = Person->GetOwner()->FindComponentByClass<UExplorationModeComponent>())
	{
		const float Share = Exploration->GetStaminaFraction();

		if (Share < 0.995f)
		{
			Box(Margin - 14.0f, Tall - Margin + 6.0f, 330.0f, 5.0f, Shade);
			Box(Margin - 14.0f, Tall - Margin + 6.0f, 330.0f * Share, 5.0f, Ink);
		}
	}
}

void ANightHUD::DrawPrompt()
{
	const float X = Wide * 0.5f;
	const float Y = Tall * 0.69f;

	const FText Key = KeyName(TEXT("E"), TEXT("X"));

	if (const ANightBarrier* Barrier = Person->GetRepairTarget())
	{
		Text(Barrier->IsStanding() ? LOCTEXT("Repairing", "Repairing") : LOCTEXT("Raising", "Raising the barricade"), X, Y, 22.0f, Ink, EAlign::Centre);

		Box(X - 120.0f, Y + 34.0f, 240.0f, 8.0f, Shade);
		Box(X - 120.0f, Y + 34.0f, 240.0f * Person->GetRepairShare(), 8.0f, Accent);

		return;
	}

	if (!Person->CanAct())
	{
		// Only when there is nobody else to take over.
		Text(LOCTEXT("Held", "Nobody else can help"), X, Y, 26.0f, Alarm, EAlign::Centre, true);

		return;
	}

	float Line = Y;

	auto Say = [&](const FText& What, const FLinearColor& Colour)
	{
		Text(What, X, Line, 21.0f, Colour, EAlign::Centre);

		Line += 28.0f;
	};

	if (Person->GetMounted())
	{
		Say(FText::Format(LOCTEXT("LeaveGun", "Tap {0} to leave the gun"), Key), Faint);
	}
	else if (Mode->FindTurretInReach(Person->GetFeet()))
	{
		Say(FText::Format(LOCTEXT("TakeGun", "Tap {0} to use the fixed gun"), Key), Ink);
	}
	else if (Mode->FindDetonatorInReach(Person->GetFeet()))
	{
		Say(FText::Format(LOCTEXT("Detonate", "Tap {0} to set off the charge outside"), Key), Ink);
	}

	if (const ANightBarrier* Barrier = Person->GetMounted() ? nullptr : Person->FindRepairable())
	{
		const int32 Cost = Barrier->GetRepairMaterial();

		if (Mode->GetMaterial() < Cost)
		{
			Say(LOCTEXT("NoMaterial", "Not enough material to repair"), Faint);
		}
		else if (Barrier->IsStanding())
		{
			Say(FText::Format(LOCTEXT("HoldRepair", "Hold {0} to repair ({1} material)"), Key, FText::AsNumber(Cost)), Ink);
		}
		else
		{
			Say(FText::Format(LOCTEXT("HoldRaise", "Hold {0} to raise the barricade again ({1} material)"), Key, FText::AsNumber(Cost)), Ink);
		}
	}
}

void ANightHUD::Line(float X, float Y, float ToX, float ToY, float Weight, const FLinearColor& Colour)
{
	FCanvasLineItem Item(FVector2D(X * Unit, Y * Unit), FVector2D(ToX * Unit, ToY * Unit));

	Item.LineThickness = Weight * Unit;
	Item.BlendMode = SE_BLEND_Translucent;

	Item.SetColor(Colour);

	Canvas->DrawItem(Item);
}

void ANightHUD::DrawOrder()
{
	// What an order is called, in as few words as it takes.
	auto Name = [](const FNightOrderTarget& Order)
	{
		switch (Order.Kind)
		{
			case ENightOrder::Focus: return LOCTEXT("OrderFocus", "Shoot");
			case ENightOrder::Trigger: return LOCTEXT("OrderTrigger", "Set off");
			case ENightOrder::Repair:
			{
				const ANightBarrier* Barrier = Cast<ANightBarrier>(Order.Actor.Get());

				return Barrier && !Barrier->IsStanding() ? LOCTEXT("OrderRaise", "Rebuild") : LOCTEXT("OrderRepair", "Repair");
			}
			case ENightOrder::Move:
			{
				const ANightPost* Post = Cast<ANightPost>(Order.Actor.Get());

				return FText::Format(LOCTEXT("OrderMove", "Defend {0}"), Post ? Post->DisplayName : FText::GetEmpty());
			}
			default: return FText::GetEmpty();
		}
	};

	// Where its target is on the screen, and half its height there.
	auto Find = [this](const FNightOrderTarget& Order, FVector2D& OutAt, float& OutHalf)
	{
		const ANightZombie* Zombie = Cast<ANightZombie>(Order.Actor.Get());

		const FVector Screen = Project(Zombie ? Zombie->GetChestLocation() : Order.Point, false);

		OutAt = FVector2D(Screen.X, Screen.Y) / Unit;
		OutHalf = 34.0f;

		if (Zombie)
		{
			OutHalf = FMath::Clamp(FMath::Abs(float(Project(Zombie->GetFeet(), false).Y - Screen.Y)) / Unit, 24.0f, 170.0f);
		}

		return Order.Kind != ENightOrder::None && Screen.Z > 0.0f;
	};

	FVector2D At;

	float Half = 0.0f;

	auto Corners = [this](const FVector2D& Centre, float Size, const FLinearColor& Colour)
	{
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const float SX = Corner & 1 ? 1.0f : -1.0f;
			const float SY = Corner & 2 ? 1.0f : -1.0f;

			const float X = Centre.X + SX * Size;
			const float Y = Centre.Y + SY * Size;

			Line(X, Y, X - SX * 14.0f, Y, 4.0f, Colour);
			Line(X, Y, X, Y - SY * 14.0f, 4.0f, Colour);
		}
	};

	// Orders under way: a small lozenge on the target, with who is on it.
	for (const UNightSurvivorComponent* Each : Mode->GetSurvivors())
	{
		const UNightAllyComponent* Brain = UNightAllyComponent::Of(Each);

		if (Each == Person || !Brain || !Find(Brain->GetOrderTarget(), At, Half))
		{
			continue;
		}

		const FLinearColor Colour(Accent.R, Accent.G, Accent.B, 0.75f);

		constexpr float Size = 8.0f;

		const float Y = At.Y - Half - 14.0f;

		Line(At.X - Size, Y, At.X, Y - Size, 2.5f, Colour);
		Line(At.X, Y - Size, At.X + Size, Y, 2.5f, Colour);
		Line(At.X + Size, Y, At.X, Y + Size, 2.5f, Colour);
		Line(At.X, Y + Size, At.X - Size, Y, 2.5f, Colour);

		Text(Each->GetProfileSpec().Name, At.X, Y - 32.0f, 16.0f, Colour, EAlign::Centre);

		// Closing in on it as the order is given.
		if (const float Since = Player->GetSinceOrder(); Player->GetLastExecutor() == Each && Since < 0.35f)
		{
			Corners(At, Half + 40.0f * (1.0f - Since / 0.35f), Accent);
		}
	}

	const float X = Wide * 0.5f;

	float Y = Tall * 0.5f + 62.0f;

	if (Player->IsOrdering())
	{
		const FNightOrderTarget& Order = Player->GetOrderPreview();

		if (!Order.IsValid())
		{
			Text(LOCTEXT("OrderNothing", "No order here: point at a zombie, a barricade, a post or a charge"), X, Y, 20.0f, Faint, EAlign::Centre);
		}
		else
		{
			const UNightSurvivorComponent* Who = NightOrders::FindExecutor(*Mode, Order, Person);

			const bool bMaterial = NightOrders::HasMaterialFor(*Mode, Order);

			const FText By = !Who ? LOCTEXT("OrderNobody", "nobody can") : !bMaterial ? LOCTEXT("OrderNoMaterial", "no material") : Who->GetProfileSpec().Name;

			const FLinearColor Colour = Who && bMaterial ? Ink : Alarm;

			if (Find(Order, At, Half))
			{
				Corners(At, Half, Colour);
			}

			Text(FText::Format(INVTEXT("{0} \u2014 {1}"), Name(Order), By), X, Y, 24.0f, Colour, EAlign::Centre, true);
		}

		Y += 34.0f;
	}

	// Orders over: a tick, a dash or a cross, never told apart by colour alone.
	for (const FNightOrderNotice& Notice : Player->GetNotices())
	{
		FLinearColor Colour = Notice.End == ENightOrderEnd::Done ? FLinearColor(0.45f, 0.9f, 0.4f) : Notice.End == ENightOrderEnd::Cancelled ? Faint : Alarm;

		Colour.A = FMath::Clamp((FNightOrderNotice::Seconds - Notice.Age) * 2.0f, 0.0f, 1.0f);

		auto Sign = [&](float SX, float SY, float S)
		{
			switch (Notice.End)
			{
				case ENightOrderEnd::Done:
					Line(SX - S, SY, SX - S * 0.25f, SY + S * 0.7f, 4.0f, Colour);
					Line(SX - S * 0.25f, SY + S * 0.7f, SX + S, SY - S * 0.8f, 4.0f, Colour);
					break;
				case ENightOrderEnd::Cancelled:
					Line(SX - S, SY, SX + S, SY, 4.0f, Colour);
					break;
				default:
					Line(SX - S, SY - S, SX + S, SY + S, 4.0f, Colour);
					Line(SX - S, SY + S, SX + S, SY - S, 4.0f, Colour);
					break;
			}
		};

		if (Find(Notice.Order, At, Half))
		{
			Sign(At.X, At.Y, 16.0f);
		}

		const FText How = Notice.End == ENightOrderEnd::Done ? LOCTEXT("OrderDone", "done")
			: Notice.End == ENightOrderEnd::Cancelled ? LOCTEXT("OrderCancelled", "cancelled") : LOCTEXT("OrderImpossible", "not possible");

		const FText What = Notice.Order.Kind == ENightOrder::None ? LOCTEXT("OrderNone", "No order") : Name(Notice.Order);

		Text(Notice.Who.IsValid() ? FText::Format(INVTEXT("{0}: {1}, {2}"), Notice.Who->GetProfileSpec().Name, What, How)
			: Notice.Order.Kind == ENightOrder::None ? What : FText::Format(INVTEXT("{0}: {1}"), What, How), X + 14.0f, Y, 20.0f, Colour, EAlign::Left);

		Sign(X - 8.0f, Y + 13.0f, 8.0f);

		Y += 28.0f;
	}
}

void ANightHUD::DrawControls(float X, float Y)
{
	const TPair<FText, FText> Lines[] =
	{
		{ KeyName(TEXT("Left / right mouse"), TEXT("RT / LT")), LOCTEXT("HelpShoot", "Shoot / aim") },
		{ KeyName(TEXT("R   Q"), TEXT("B   Y")), LOCTEXT("HelpReload", "Reload / change weapon") },
		{ KeyName(TEXT("Tab   1 2 3"), TEXT("RB   D-pad")), LOCTEXT("HelpSwitch", "Change survivor") },
		{ KeyName(TEXT("Hold E"), TEXT("Hold X")), LOCTEXT("HelpRepair", "Repair a barricade") },
		{ KeyName(TEXT("Tap E"), TEXT("Tap X")), LOCTEXT("HelpUse", "Fixed gun / detonator") },
		{ KeyName(TEXT("Hold C, point, release"), TEXT("Hold LB, point, release")), LOCTEXT("HelpOrder", "Give an order") },
		{ KeyName(TEXT("Shift   Ctrl"), TEXT("L3   R3")), LOCTEXT("HelpMove", "Run / crouch") },
		{ KeyName(TEXT("Esc"), TEXT("Start")), LOCTEXT("HelpPause", "Pause") },
	};

	for (const TPair<FText, FText>& Line : Lines)
	{
		Text(Line.Key, X, Y, 21.0f, Accent);
		Text(Line.Value, X + 300.0f, Y, 21.0f, Ink);

		Y += 31.0f;
	}
}

void ANightHUD::DrawIntro()
{
	// While the first wave is on its way.
	if (Mode->GetWave() != INDEX_NONE || !Mode->AreWavesEnabled())
	{
		return;
	}

	const float X = Margin;

	Box(X - 14.0f, 70.0f, 610.0f, 365.0f, Shade);

	Text(LOCTEXT("IntroTitle", "Hold the shelter until dawn"), X, 82.0f, 32.0f, Ink, EAlign::Left, true);
	Text(LOCTEXT("IntroLine", "They all have to die. The sky lightens as they do."), X, 126.0f, 20.0f, Faint);

	DrawControls(X, 168.0f);
}

void ANightHUD::DrawPause()
{
	Box(0.0f, 0.0f, Wide, Tall, FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));

	const float X = Wide * 0.5f - 300.0f;

	Text(LOCTEXT("PauseTitle", "Paused"), X, 260.0f, 48.0f, Ink, EAlign::Left, true);

	DrawControls(X, 350.0f);

	Text(FText::Format(LOCTEXT("PauseKeys", "{0} to go on      {1} to quit"), KeyName(TEXT("Esc"), TEXT("Start")), KeyName(TEXT("Delete"), TEXT("Back"))),
		X, 640.0f, 22.0f, Faint);
}

void ANightHUD::DrawResult()
{
	const FNightReport& Report = Mode->GetReport();

	const bool bWon = Report.Outcome == ENightOutcome::Victory;

	Box(0.0f, 0.0f, Wide, Tall, bWon ? FLinearColor(0.0f, 0.0f, 0.0f, 0.4f) : FLinearColor(0.05f, 0.0f, 0.0f, 0.65f));

	const float X = Wide * 0.5f - 340.0f;

	Text(bWon ? LOCTEXT("Won", "Dawn") : LOCTEXT("Lost", "Nobody saw the dawn"), X, 170.0f, 64.0f, bWon ? Accent : Alarm, EAlign::Left, true);

	const int32 Whole = FMath::FloorToInt(Report.Seconds);

	Text(FText::Format(LOCTEXT("ResultTime", "The night lasted {0}:{1}"), FText::AsNumber(Whole / 60),
		FText::AsCultureInvariant(FString::Printf(TEXT("%02d"), Whole % 60))), X, 262.0f, 24.0f, Faint);

	float Y = 320.0f;

	for (const UNightSurvivorComponent* Each : Mode->GetSurvivors())
	{
		const FText State = !Each->IsAlive() ? LOCTEXT("ResultDead", "Died") : Each->IsBitten() ? LOCTEXT("ResultBitten", "Alive, bitten") : LOCTEXT("ResultFine", "Unharmed");

		Text(Each->GetProfileSpec().Name, X, Y, 28.0f, Ink, EAlign::Left, true);
		Text(State, X + 240.0f, Y, 28.0f, !Each->IsAlive() ? Alarm : Each->IsBitten() ? Accent : Ink);

		Y += 42.0f;
	}

	Y += 24.0f;

	auto Line = [&](const FText& Name, const FText& Value)
	{
		Text(Name, X, Y, 22.0f, Faint);
		Text(Value, X + 460.0f, Y, 22.0f, Ink, EAlign::Right);

		Y += 32.0f;
	};

	Line(LOCTEXT("ResultKills", "Zombies killed"), FText::AsNumber(Report.Kills()));
	Line(LOCTEXT("ResultGrabs", "Grabs / rescues"), FText::Format(INVTEXT("{0} / {1}"), FText::AsNumber(Report.Grabs), FText::AsNumber(Report.Rescues)));
	Line(LOCTEXT("ResultPerimeter", "Perimeter lost"), FText::Format(INVTEXT("{0} / {1}"), FText::AsNumber(Report.PerimeterLost), FText::AsNumber(Mode->GetPerimeter().Num())));
	Line(LOCTEXT("ResultPosts", "Post barricades lost"), FText::AsNumber(Report.PostBarriersLost));
	Line(LOCTEXT("ResultLeft", "Shells / material left"), FText::Format(INVTEXT("{0} / {1}"), FText::AsNumber(Report.ShellsLeft), FText::AsNumber(Report.MaterialLeft)));

	Text(FText::Format(LOCTEXT("ResultKeys", "{0} {2}      {1} to quit"), KeyName(TEXT("Enter"), TEXT("A")), KeyName(TEXT("Delete"), TEXT("Back")), Mode->GetConfirmText()),
		X, Y + 40.0f, 24.0f, Ink);
}

#undef LOCTEXT_NAMESPACE
