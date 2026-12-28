// Copyright Xyzto Works

#include "Characters/PlayerControllers/LookInput.h"

#include "Characters/PlayerControllers/LookSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Localization/NevergoneGameUserSettings.h"

float LookRules::StickSpeed(float Travel, float DeadZone, float Curve)
{
	const float Live = FMath::Clamp((Travel - DeadZone) / FMath::Max(1.0f - DeadZone, UE_KINDA_SMALL_NUMBER), 0.0f, 1.0f);

	return FMath::Pow(Live, Curve);
}

float LookRules::Accelerate(float Now, float Wanted, float DeltaTime, float Seconds)
{
	return Wanted <= Now || Seconds <= 0.0f ? Wanted : FMath::Min(Wanted, Now + DeltaTime / Seconds);
}

float LookRules::SmoothingShare(float DeltaTime, float Seconds)
{
	return Seconds <= 0.0f ? 1.0f : 1.0f - FMath::Exp(-DeltaTime / Seconds);
}

// ---------------------------------------------------------------------------
// FLookInput
// ---------------------------------------------------------------------------

void FLookInput::Read(const APlayerController& Player)
{
	if (const UPlayerInput* Input = Player.PlayerInput)
	{
		// The engine's viewport hands over the right stick upside down: up is
		// negative, unlike the mouse.
		const FVector Pushed = Input->GetRawVectorKeyValue(EKeys::Gamepad_Right2D);

		Add(FVector2D(Input->GetRawVectorKeyValue(EKeys::MouseX).X, Input->GetRawVectorKeyValue(EKeys::MouseY).X), FVector2D(Pushed.X, -Pushed.Y));
	}
}

void FLookInput::Add(const FVector2D& MouseCounts, const FVector2D& StickPosition)
{
	Mouse += MouseCounts;
	Stick = StickPosition;
}

FVector2D FLookInput::Take(float DeltaTime, bool bAiming)
{
	FLookPreferences Preferences;

	if (const UNevergoneGameUserSettings* Settings = UNevergoneGameUserSettings::GetNevergoneGameUserSettings())
	{
		Preferences = { Settings->GetLookSensitivity(ELookSensitivity::Mouse), Settings->GetLookSensitivity(ELookSensitivity::Gamepad),
			Settings->GetLookSensitivity(ELookSensitivity::Aim) };
	}

	return Take(DeltaTime, bAiming, *GetDefault<ULookSettings>(), Preferences);
}

FVector2D FLookInput::Take(float DeltaTime, bool bAiming, const ULookSettings& Settings, const FLookPreferences& Preferences)
{
	// What is held back goes out in the next frames: no movement is lost.
	FVector2D Moved = Mouse * LookRules::SmoothingShare(DeltaTime, Settings.MouseSmoothing);

	if ((Mouse - Moved).SizeSquared() < 0.01)
	{
		Moved = Mouse;
	}

	Mouse -= Moved;

	StickNow = LookRules::Accelerate(StickNow, LookRules::StickSpeed(Stick.Size(), Settings.StickDeadZone, Settings.StickCurve), DeltaTime, Settings.StickAcceleration);

	const FVector2D Pushed = Stick.GetSafeNormal() * StickNow * DeltaTime;

	// Read again every frame it is held.
	Stick = FVector2D::ZeroVector;

	const FVector2D Turn = Moved * Settings.MouseDegrees * Preferences.Mouse
		+ FVector2D(Pushed.X * Settings.StickYawRate, Pushed.Y * Settings.StickPitchRate) * Preferences.Gamepad;

	return bAiming ? Turn * Preferences.Aim : Turn;
}

void FLookInput::Clear()
{
	*this = FLookInput();
}

// ---------------------------------------------------------------------------
// FLookRecoil
// ---------------------------------------------------------------------------

namespace
{
	// Takes from what is owed only what goes the other way.
	double Settle(double Owed, double Turn)
	{
		return Owed * Turn >= 0.0 ? Owed : FMath::Abs(Turn) >= FMath::Abs(Owed) ? 0.0 : Owed + Turn;
	}
}

void FLookRecoil::Kick(const FVector2D& Degrees)
{
	Rising += Degrees;
	Owed += Degrees;
	RiseLeft = -1.0f;
}

void FLookRecoil::Correct(const FVector2D& Turn)
{
	Owed = FVector2D(Settle(Owed.X, Turn.X), Settle(Owed.Y, Turn.Y));
}

void FLookRecoil::Forgive(const FVector2D& Turn)
{
	Correct(-Turn);
}

FVector2D FLookRecoil::Take(float DeltaTime, float RiseSeconds, float ReturnSeconds)
{
	if (!Rising.IsZero())
	{
		// Negative: a shot since the last frame.
		RiseLeft = RiseLeft < 0.0f ? RiseSeconds : RiseLeft;

		const FVector2D Step = DeltaTime >= RiseLeft ? Rising : Rising * (DeltaTime / RiseLeft);

		RiseLeft = FMath::Max(0.0f, RiseLeft - DeltaTime);
		Rising = DeltaTime > 0.0f && RiseLeft <= 0.0f ? FVector2D::ZeroVector : Rising - Step;

		return Step;
	}

	FVector2D Step = Owed * LookRules::SmoothingShare(DeltaTime, ReturnSeconds);

	// The tail of the curve is not worth waiting for.
	if ((Owed - Step).SizeSquared() < FMath::Square(0.01))
	{
		Step = Owed;
	}

	Owed -= Step;

	return -Step;
}

void FLookRecoil::Clear()
{
	*this = FLookRecoil();
}
