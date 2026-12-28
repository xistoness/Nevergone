// Copyright Xyzto Works

#include "Night/NightHUD.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"
#include "Interface/InterfacePen.h"
#include "Interface/InterfaceWidget.h"
#include "Interface/MenuHostComponent.h"
#include "Night/NightAlly.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightPlayerController.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"

#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "Night"

void ANightHUD::BeginPlay()
{
	Super::BeginPlay();

	// Under the screens.
	Sheet = UInterfaceWidget::Show(GetOwningPlayerController(), 10);

	if (Sheet)
	{
		Sheet->OnInterfacePaint.BindUObject(this, &ANightHUD::HandlePaint);
	}
}

void ANightHUD::HandlePaint(FInterfacePen& Pen)
{
	Player = Cast<ANightPlayerController>(GetOwningPlayerController());

	if (!Player)
	{
		return;
	}

	Sheet->bGamepad = Player->GetHost()->IsUsingGamepad();

	if (bShowHUD && !Player->GetHost()->IsOpen())
	{
		Paint(Pen);
	}
}

void ANightHUD::Paint(FInterfacePen& Pen)
{
	Mode = ANightGameMode::Get(this);
	Person = Player->GetControlled();

	if (!Mode || !Person || Mode->IsOver())
	{
		return;
	}

	DrawCrosshair(Pen);
	DrawPerson(Pen);
	DrawPrompts(Pen);
	DrawOrders(Pen);
}

void ANightHUD::DrawPrompt(FInterfacePen& Pen, const FInterfaceKey& Key, float Down)
{
	Pen.Key(Key, Pen.Wide * 0.5f - Pen.MeasureKey(Key) * 0.5f, Pen.Tall * 0.69f + Down);
}

void ANightHUD::DrawCrosshair(FInterfacePen& Pen) const
{
	if (!Person->CanAct())
	{
		return;
	}

	const float X = Pen.Wide * 0.5f;
	const float Y = Pen.Tall * 0.5f;

	const FNightWeaponSpec& Spec = Person->GetConfig()->GetWeapon(Person->GetWeapon());

	const float Spread = Person->IsAiming() ? Spec.AimSpread : Spec.HipSpread;
	const float Gap = 5.0f + Spread * (Person->IsAiming() ? 13.0f : 9.0f) + (Person->WasJustFired(0.12f) ? 7.0f : 0.0f);

	FLinearColor Colour = Pen.Style.Said;
	Colour.A *= Person->IsReloading() ? 0.3f : 0.9f;

	Pen.Box(X - 1.5f, Y - 1.5f, 3.0f, 3.0f, Colour);
	Pen.Box(X - Gap - 9.0f, Y - 1.0f, 9.0f, 2.0f, Colour);
	Pen.Box(X + Gap, Y - 1.0f, 9.0f, 2.0f, Colour);
	Pen.Box(X - 1.0f, Y - Gap - 9.0f, 2.0f, 9.0f, Colour);
	Pen.Box(X - 1.0f, Y + Gap, 2.0f, 9.0f, Colour);
}

void ANightHUD::DrawPerson(FInterfacePen& Pen) const
{
	const UInterfaceStyle& Style = Pen.Style;

	const float Bottom = Pen.Tall - 78.0f;

	// Chalk on air: a shadow keeps it readable over the snow of a muzzle flash.
	const auto Write = [&Pen, &Style](const FText& What, float X, float Middle, float Size, const FLinearColor& Colour, EInterfaceAlign Align)
	{
		Pen.Pen(What, X + 3.0f, Middle - Size * 0.6f + 3.0f, Size, Style.Shadow, Align);
		Pen.Over();
		Pen.Text(What, X, Middle - Size * 0.6f, Size, Colour, Align);
	};

	const FText Name = Person->GetProfileSpec().Name;

	Write(Name, 82.0f, Bottom, 84.0f, Person->IsBitten() ? Style.Alarm : Style.Chalk, EInterfaceAlign::Left);

	const auto Draw = [&Pen, &Style](TArray<FVector2D> Points, float Thickness, float Share)
	{
		TArray<FVector2D> Under = Points;

		for (FVector2D& Point : Under)
		{
			Point += FVector2D(3.0f, 3.0f);
		}

		Pen.Stroke(Under, Thickness, Style.Shadow, Share);
		Pen.Over();
		Pen.Stroke(Points, Thickness, Style.Chalk, Share);
	};

	// The safeguard they wear: a small shield, gone when it breaks.
	if (Person->HasSafeguard())
	{
		const FVector2D At(82.0f + Pen.Measure(Name, 84.0f) + 44.0f, Bottom - 4.0f);

		Draw({ At + FVector2D(-15.0f, -17.0f), At + FVector2D(0.0f, -22.0f), At + FVector2D(15.0f, -17.0f), At + FVector2D(14.0f, 4.0f), At + FVector2D(0.0f, 21.0f),
			At + FVector2D(-14.0f, 4.0f), At + FVector2D(-15.0f, -18.0f) }, 5.0f, 1.0f);
	}

	// Breath, only while there is less than all of it.
	const UExplorationModeComponent* Moves = Person->GetBody()->FindComponentByClass<UExplorationModeComponent>();

	if (const float Breath = Moves ? Moves->GetStaminaFraction() : 1.0f; Breath < 0.995f)
	{
		Draw({ FVector2D(84.0f, Bottom + 46.0f), FVector2D(304.0f, Bottom + 43.0f) }, 8.0f, Breath);
	}

	const float Right = Pen.Wide - 82.0f;

	const ANightTurret* Turret = Person->GetMounted();

	const bool bShotgun = !Turret && Person->GetWeapon() == ENightWeapon::Shotgun;

	const FText Weapon = Turret ? LOCTEXT("Turret", "Fixed gun") : bShotgun ? LOCTEXT("Shotgun", "Shotgun") : LOCTEXT("Pistol", "Pistol");

	const int32 Loaded = Turret ? Turret->GetBelt() : Person->GetLoaded();

	Write(Weapon, Right, Bottom - 84.0f, 48.0f, Style.Chalk, EInterfaceAlign::Right);

	// What is left in the depot, where it runs out.
	float Edge = Right;

	if (bShotgun)
	{
		const FText Rest = FText::AsNumber(Mode->GetShells());

		Write(Rest, Right, Bottom + 14.0f, 52.0f, Mode->GetShells() > 0 ? Style.ChalkFaint : Style.Alarm, EInterfaceAlign::Right);

		Edge -= Pen.Measure(Rest, 52.0f) + 18.0f;
	}

	FLinearColor Colour = Loaded > 0 && !(Turret && Turret->IsOverheated()) ? Style.Chalk : Style.Alarm;
	Colour.A *= !Turret && Person->IsReloading() ? 0.4f : 1.0f;

	Write(FText::AsNumber(Loaded), Edge, Bottom, 112.0f, Colour, EInterfaceAlign::Right);
}

void ANightHUD::DrawPrompts(FInterfacePen& Pen) const
{
	if (Person->GetRepairTarget())
	{
		const FVector2D From(Pen.Wide * 0.5f - 120.0f, Pen.Tall * 0.69f + 18.0f);

		Pen.Stroke(From, From + FVector2D(240.0f, -2.0f), 8.0f, Pen.Style.Shadow);
		Pen.Over();
		Pen.Stroke(From, From + FVector2D(240.0f, -2.0f), 8.0f, Pen.Style.Chalk, Person->GetRepairShare());

		return;
	}

	if (!Person->CanAct())
	{
		return;
	}

	float Down = 0.0f;

	const auto Offer = [&Pen, &Down](const FText& Keyboard, const FText& Gamepad, const FText& Does)
	{
		DrawPrompt(Pen, { Keyboard, Gamepad, Does }, Down);

		Down += 52.0f;
	};

	if (Person->GetMounted())
	{
		Offer(INVTEXT("E"), INVTEXT("X"), LOCTEXT("LeaveGun", "Leave"));

		return;
	}

	if (Mode->FindTurretInReach(Person->GetFeet()))
	{
		Offer(INVTEXT("E"), INVTEXT("X"), LOCTEXT("TakeGun", "Use"));
	}
	else if (Mode->FindDetonatorInReach(Person->GetFeet()))
	{
		Offer(INVTEXT("E"), INVTEXT("X"), LOCTEXT("Detonate", "Set off"));
	}
	else if (Mode->CanTakeSafeguard(*Person))
	{
		Offer(INVTEXT("E"), INVTEXT("X"), FText::Format(LOCTEXT("TakeSafeguard", "Take a safeguard ({0})"), FText::AsNumber(Mode->GetSafeguards())));
	}

	if (const ANightBarrier* Barrier = Person->FindRepairable())
	{
		const int32 Cost = Barrier->GetRepairMaterial();

		const FText Does = FText::Format(Barrier->IsStanding() ? LOCTEXT("HoldRepair", "Repair ({0} of {1})") : LOCTEXT("HoldRaise", "Rebuild ({0} of {1})"),
			FText::AsNumber(Cost), FText::AsNumber(Mode->GetMaterial()));

		if (Mode->GetMaterial() >= Cost)
		{
			const FText Hold = NSLOCTEXT("Night", "HoldKey", "Hold {0}");

			Offer(FText::Format(Hold, INVTEXT("E")), FText::Format(Hold, INVTEXT("X")), Does);
		}
		else
		{
			// No key does it: the numbers alone say why.
			Pen.Text(Does, Pen.Wide * 0.5f, Pen.Tall * 0.69f + Down, 28.0f, Pen.Style.Alarm, EInterfaceAlign::Centre, EInterfaceFont::Print);
		}
	}
}

void ANightHUD::DrawOrders(FInterfacePen& Pen) const
{
	const UInterfaceStyle& Style = Pen.Style;

	const auto Project = [this, &Pen](const FVector& Where, FVector2D& OutAt)
	{
		FVector2D Pixels;

		if (!UGameplayStatics::ProjectWorldToScreen(Player, Where, Pixels, false))
		{
			return false;
		}

		OutAt = Pen.FromPixels(Pixels);

		return true;
	};

	// Where its target is on the screen, and half its height there.
	const auto Find = [&Project](const FNightOrderTarget& Order, FVector2D& OutAt, float& OutHalf)
	{
		if (Order.Kind == ENightOrder::None)
		{
			return false;
		}

		const ANightZombie* Zombie = Cast<ANightZombie>(Order.Actor.Get());

		if (!Project(Zombie ? Zombie->GetChestLocation() : Order.Point, OutAt))
		{
			return false;
		}

		OutHalf = 34.0f;

		if (FVector2D Feet; Zombie && Project(Zombie->GetFeet(), Feet))
		{
			OutHalf = FMath::Clamp(FMath::Abs(float(Feet.Y - OutAt.Y)), 24.0f, 170.0f);
		}

		return true;
	};

	const auto Corners = [&Pen](const FVector2D& Centre, float Size, const FLinearColor& Colour)
	{
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const float SX = Corner & 1 ? 1.0f : -1.0f;
			const float SY = Corner & 2 ? 1.0f : -1.0f;

			const FVector2D At = Centre + FVector2D(SX, SY) * Size;

			Pen.Stroke(At, At - FVector2D(SX * 16.0f, 0.0f), 5.0f, Colour);
			Pen.Stroke(At, At - FVector2D(0.0f, SY * 16.0f), 5.0f, Colour);
		}
	};

	const auto Name = [&Pen, &Style](const UNightSurvivorComponent& Who, const FVector2D& At, const FLinearColor& Colour)
	{
		Pen.Pen(Who.GetProfileSpec().Name, At.X + 2.0f, At.Y - 38.0f, 34.0f, Style.Shadow, EInterfaceAlign::Centre);
		Pen.Over();
		Pen.Text(Who.GetProfileSpec().Name, At.X, At.Y - 40.0f, 34.0f, Colour, EInterfaceAlign::Centre);
	};

	FVector2D At;
	float Half = 0.0f;

	// Orders under way: a small lozenge on the target, with who is on it.
	for (const UNightSurvivorComponent* Each : Mode->GetSurvivors())
	{
		const UNightAllyComponent* Brain = UNightAllyComponent::Of(Each);

		if (Each == Person || !Brain || !Find(Brain->GetOrderTarget(), At, Half))
		{
			continue;
		}

		const FVector2D Mark(At.X, At.Y - Half - 14.0f);
		const FVector2D Lozenge[] = { Mark + FVector2D(-9.0, 0.0), Mark + FVector2D(0.0, -9.0), Mark + FVector2D(9.0, 0.0), Mark + FVector2D(0.0, 9.0), Mark + FVector2D(-9.0, 0.0) };

		Pen.Stroke(Lozenge, 4.0f, Style.Chalk);

		Name(*Each, Mark - FVector2D(0.0, 10.0), Style.Chalk);

		// Closing in on it as the order is given.
		if (const float Since = Player->GetSinceOrder(); Player->GetLastExecutor() == Each && Since < 0.35f)
		{
			Corners(At, Half + 40.0f * (1.0f - Since / 0.35f), Style.Selected);
		}
	}

	if (Player->IsOrdering() && Find(Player->GetOrderPreview(), At, Half))
	{
		const FNightOrderTarget& Order = Player->GetOrderPreview();

		const UNightSurvivorComponent* Who = NightOrders::FindExecutor(*Mode, Order, Person);

		const bool bCan = Who && NightOrders::HasMaterialFor(*Mode, Order);

		Corners(At, Half, bCan ? Style.Selected : Style.Alarm);

		if (bCan)
		{
			Name(*Who, At - FVector2D(0.0, Half + 14.0), Style.Selected);
		}
	}

	// Orders over: a tick, a dash or a cross, never told apart by colour alone.
	for (const FNightOrderNotice& Notice : Player->GetNotices())
	{
		if (!Find(Notice.Order, At, Half))
		{
			continue;
		}

		FLinearColor Colour = Notice.End == ENightOrderEnd::Impossible ? Style.Alarm : Style.Chalk;
		Colour.A *= FMath::Clamp((FNightOrderNotice::Seconds - Notice.Age) * 2.0f, 0.0f, 1.0f);

		constexpr float S = 17.0f;

		if (Notice.End == ENightOrderEnd::Done)
		{
			const FVector2D Tick[] = { At + FVector2D(-S, 0.0), At + FVector2D(-S * 0.25, S * 0.7), At + FVector2D(S, -S * 0.8) };

			Pen.Stroke(Tick, 6.0f, Colour);
		}
		else if (Notice.End == ENightOrderEnd::Cancelled)
		{
			Pen.Stroke(At - FVector2D(S, 0.0), At + FVector2D(S, 0.0), 6.0f, Colour);
		}
		else
		{
			Pen.Cross(At.X, At.Y, S, Colour);
		}
	}
}

#undef LOCTEXT_NAMESPACE
