// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/SmokeSaveSlot.h"

#include "Characters/PlayerControllers/LookInput.h"
#include "Characters/PlayerControllers/LookSettings.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interface/MenuHostComponent.h"
#include "Localization/NevergoneGameUserSettings.h"
#include "Night/NightPlayerController.h"
#include "Night/NightSurvivorComponent.h"
#include "Slate/SceneViewport.h"
#include "Cycle/CycleMenu.h"

#if WITH_DEV_AUTOMATION_TESTS

constexpr EAutomationTestFlags LookRulesFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneLookDevicesTest, "Nevergone.Interface.Look.Devices", LookRulesFlags)

bool FNevergoneLookDevicesTest::RunTest(const FString&)
{
	const ULookSettings& Settings = *GetDefault<ULookSettings>();

	// A second of the same hand, at any frame rate.
	const auto Second = [&Settings](int32 Frames, const FVector2D& Counts, const FVector2D& Stick, const FLookPreferences& Preferences, bool bAiming = false)
	{
		FLookInput Look;
		FVector2D Sum = FVector2D::ZeroVector;

		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Look.Add(Counts / Frames, Stick);
			Sum += Look.Take(1.0f / Frames, bAiming, Settings, Preferences);
		}

		// Whatever the smoothing still holds.
		for (int32 Frame = 0; Frame < 10; ++Frame)
		{
			Sum += Look.Take(1.0f / Frames, bAiming, Settings, Preferences);
		}

		return Sum;
	};

	const FLookPreferences Plain;
	const FVector2D Counts(600.0, 200.0);

	TestEqual(TEXT("The mouse turns the same at 30 frames"), Second(30, Counts, FVector2D::ZeroVector, Plain).X, 600.0 * Settings.MouseDegrees, 0.01);
	TestEqual(TEXT("And at 144"), Second(144, Counts, FVector2D::ZeroVector, Plain).X, 600.0 * Settings.MouseDegrees, 0.01);
	TestTrue(TEXT("Up is up"), Second(60, Counts, FVector2D::ZeroVector, Plain).Y > 0.0);
	TestEqual(TEXT("The stick too"), Second(30, FVector2D::ZeroVector, FVector2D(1.0, 0.0), Plain).X, Second(144, FVector2D::ZeroVector, FVector2D(1.0, 0.0), Plain).X, 5.0);

	// Each device by its own preference, and both by the aim's.
	FLookPreferences Chosen;
	Chosen.Mouse = 2.0f;
	Chosen.Gamepad = 0.5f;
	Chosen.Aim = 0.5f;

	const double Mouse = Second(60, Counts, FVector2D::ZeroVector, Plain).X;
	const double Stick = Second(60, FVector2D::ZeroVector, FVector2D(1.0, 0.0), Plain).X;

	TestEqual(TEXT("A faster mouse"), Second(60, Counts, FVector2D::ZeroVector, Chosen).X, Mouse * 2.0, 0.01);
	TestEqual(TEXT("A slower stick"), Second(60, FVector2D::ZeroVector, FVector2D(1.0, 0.0), Chosen).X, Stick * 0.5, 0.01);
	TestEqual(TEXT("Slower while aiming"), Second(60, Counts, FVector2D::ZeroVector, Chosen, true).X, Mouse, 0.01);

	// Slower than it was: 0.07 of the engine's axis, 0.75 of the controller and
	// 2.5 of the engine again; 100 and the same for the stick.
	TestTrue(TEXT("The mouse is slower than it was"), Settings.MouseDegrees < 0.07f * 0.75f * 2.5f);
	TestTrue(TEXT("And the stick"), Settings.StickYawRate < 100.0f * 0.75f * 2.5f);

	// Smoothing: nearly all of it at once at 60 frames, all of it with zero.
	TestTrue(TEXT("No lag to feel"), LookRules::SmoothingShare(1.0f / 60.0f, Settings.MouseSmoothing) > 0.8f);
	TestEqual(TEXT("Zero is off"), LookRules::SmoothingShare(1.0f / 60.0f, 0.0f), 1.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneLookStickTest, "Nevergone.Interface.Look.Stick", LookRulesFlags)

bool FNevergoneLookStickTest::RunTest(const FString&)
{
	TestEqual(TEXT("A stick at rest does nothing"), LookRules::StickSpeed(0.12f, 0.15f, 2.0f), 0.0f);
	TestEqual(TEXT("All the way is all of it"), LookRules::StickSpeed(1.0f, 0.15f, 2.0f), 1.0f);
	TestTrue(TEXT("Fine near the centre"), LookRules::StickSpeed(0.4f, 0.15f, 2.0f) < 0.12f);

	TestTrue(TEXT("Gains speed little by little"), LookRules::Accelerate(0.0f, 1.0f, 0.016f, 0.2f) < 0.1f);
	TestEqual(TEXT("Up to all of it"), LookRules::Accelerate(0.95f, 1.0f, 0.016f, 0.2f), 1.0f);
	TestEqual(TEXT("Stops at once"), LookRules::Accelerate(1.0f, 0.0f, 0.016f, 0.2f), 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneLookRecoilTest, "Nevergone.Interface.Look.Recoil", LookRulesFlags)

bool FNevergoneLookRecoilTest::RunTest(const FString&)
{
	constexpr float Frame = 1.0f / 60.0f;

	// The view after a kick of 2 degrees, with the hand turning it by some over
	// the first frames.
	double Left = 0.0;

	const auto Run = [&Left](double Hand, int32 HandFrames, double& OutTop, double& OutFirst)
	{
		FLookRecoil Recoil;
		Recoil.Kick(FVector2D(0.0, 2.0));

		double View = 0.0;
		OutTop = 0.0;

		for (int32 Index = 0; Index < 120; ++Index)
		{
			if (Index < HandFrames)
			{
				Recoil.Correct(FVector2D(0.0, Hand / HandFrames));
				View += Hand / HandFrames;
			}

			View += Recoil.Take(Frame, 0.05f, 0.12f).Y;
			OutTop = FMath::Max(OutTop, View);

			if (Index == 0)
			{
				OutFirst = View;
			}

			// Where the hand stopped.
			if (Index == HandFrames - 1)
			{
				Left = View;
			}
		}

		return View;
	};

	double Top = 0.0;
	double First = 0.0;

	TestEqual(TEXT("It comes back"), Run(0.0, 0, Top, First), 0.0, 0.001);
	TestEqual(TEXT("From all the way up"), Top, 2.0, 0.001);
	TestTrue(TEXT("Not in one frame"), First > 0.0 && First < 1.0);

	TestEqual(TEXT("Part of the way back by hand: never below where it was"), Run(-1.0, 12, Top, First), 0.0, 0.001);
	TestEqual(TEXT("All of it, still rising: the same"), Run(-2.0, 2, Top, First), 0.0, 0.001);

	const double Past = Run(-3.0, 12, Top, First);

	TestTrue(TEXT("Past it, by the hand"), Past < -1.0 + 0.001);
	TestEqual(TEXT("And not one bit further than where the hand left it"), Past, Left, 0.001);
	TestEqual(TEXT("Up, to another target: that far up"), Run(1.0, 12, Top, First), 1.0, 0.001);

	return true;
}

namespace NevergoneLook
{
	// Moves the mouse and pushes the stick, through the player's own keys, at one
	// sensitivity and at twice as much.
	class FTurnCommand : public IAutomationLatentCommand
	{
	public:

		explicit FTurnCommand(const FString& InMode, bool bInShelter = false) : Mode(InMode), bShelter(bInShelter) {}

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
			UNevergoneGameUserSettings* Settings = UNevergoneGameUserSettings::GetNevergoneGameUserSettings();

			if (FPlatformTime::Seconds() - Start > 60.0)
			{
				Test->AddError(FString::Printf(TEXT("%s: stuck at %d"), *Mode, Round));
				return Finish(*Settings);
			}

			if (!Player || !Player->GetPawn() || World->GetTimeSeconds() < 2.0 || (bShelter != (World->GetAuthGameMode<ACycleShelterGameMode>() != nullptr)))
			{
				return false;
			}

			// The shelter opens on a screen.
			if (UMenuHostComponent* Host = Player->FindComponentByClass<UMenuHostComponent>(); Host && Host->IsOpen())
			{
				Host->GetMenu()->Close();
				return false;
			}

			if (Round < 0)
			{
				Kept = { Settings->GetLookSensitivity(ELookSensitivity::Mouse), Settings->GetLookSensitivity(ELookSensitivity::Gamepad), Settings->GetLookSensitivity(ELookSensitivity::Aim) };
				Round = 0;
			}

			if (Round == 6)
			{
				Test->TestTrue(Mode + TEXT(": the mouse turns the view"), Turned[0] > 1.0);
				Test->TestEqual(Mode + TEXT(": twice as much with twice the sensitivity"), Turned[1] / Turned[0], 2.0, 0.1);
				Test->TestTrue(Mode + TEXT(": the stick turns the view"), Turned[2] > 1.0);
				Test->TestTrue(Mode + TEXT(": more with its own sensitivity"), Turned[3] / Turned[2] > 1.4);
				Test->TestTrue(Mode + TEXT(": the stick pushed up looks up"), Turned[4] > 1.0);
				Test->TestTrue(Mode + TEXT(": the mouse pushed up looks up"), Turned[5] > 1.0);
				return Finish(*Settings);
			}

			const bool bMouse = Round < 2 || Round == 5;
			const bool bPitch = Round >= 4;

			if (Step == 0)
			{
				Settings->SetLookSensitivity(ELookSensitivity::Mouse, Round == 1 ? 2.0f : 1.0f);
				Settings->SetLookSensitivity(ELookSensitivity::Gamepad, Round == 3 ? 2.0f : 1.0f);
				Before = GetAngle(*Player, bPitch);
				At = World->GetTimeSeconds();
			}

			++Step;

			if (bMouse && Step <= 5)
			{
				Send(*Player, bPitch ? EKeys::MouseY : EKeys::MouseX, 40.0f, 1);
			}
			else if (!bMouse && World->GetTimeSeconds() - At < 0.4)
			{
				Push(*World, *Player, bPitch, 0.9f);
			}
			else if (!bMouse && !bReleased)
			{
				Push(*World, *Player, bPitch, 0.0f);
				bReleased = true;
				At = World->GetTimeSeconds() - 0.4;
			}
			else if (World->GetTimeSeconds() - At > 0.6)
			{
				const double Turn = FMath::FindDeltaAngleDegrees(Before, GetAngle(*Player, bPitch));

				// Which way matters for looking up.
				Turned[Round++] = bPitch ? Turn : FMath::Abs(Turn);
				Step = 0;
				bReleased = false;
			}

			return false;
		}

	private:

		static void Send(APlayerController& Player, const FKey& Key, float Value, int32 Samples)
		{
			Player.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Key, Value, 1.0f / 60.0f, Samples, 0u));
		}

		static double GetAngle(const APlayerController& Player, bool bPitch)
		{
			return bPitch ? Player.GetControlRotation().Pitch : Player.GetControlRotation().Yaw;
		}

		// Up goes in where the pad itself comes in, because the engine's viewport
		// turns that axis over on the way to the player.
		static void Push(const UWorld& World, APlayerController& Player, bool bUp, float Value)
		{
			FSceneViewport* Viewport = World.GetGameViewport() ? World.GetGameViewport()->GetGameViewport() : nullptr;

			if (!bUp)
			{
				Send(Player, EKeys::Gamepad_RightX, Value, 1);
			}
			else if (Viewport)
			{
				Viewport->OnAnalogValueChanged(FGeometry(), FAnalogInputEvent(EKeys::Gamepad_RightY, FModifierKeysState(), 0, false, 0, 0, Value));
			}
		}

		bool Finish(UNevergoneGameUserSettings& Settings)
		{
			if (Round >= 0)
			{
				Settings.SetLookSensitivity(ELookSensitivity::Mouse, Kept.Mouse);
				Settings.SetLookSensitivity(ELookSensitivity::Gamepad, Kept.Gamepad);
			}

			if (bShelter)
			{
				UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld())->DeleteAll();
			}

			return true;
		}

		FString Mode;
		bool bShelter = false;
		bool bReleased = false;

		FLookPreferences Kept;
		double Turned[6] = {};
		double Before = 0.0;
		double At = 0.0;
		int32 Round = -1;
		int32 Step = 0;
		double Start = FPlatformTime::Seconds();
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneLookNightTest, "Nevergone.Interface.Look.Night",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneLookNightTest::RunTest(const FString&)
{
	AutomationOpenMap(TEXT("/Game/Night/Maps/L_Night"), true);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLook::FTurnCommand(TEXT("Night")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneLookShelterTest, "Nevergone.Interface.Look.Shelter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneLookShelterTest::RunTest(const FString&)
{
	UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

	if (!TestNotNull(TEXT("A game running"), Cycle))
	{
		return false;
	}

	Cycle->SetSlots(TEXT("Automation_Cycle_Look"));
	Cycle->DeleteAll();
	Cycle->StartNew();
	Cycle->Travel();

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLook::FTurnCommand(TEXT("Shelter"), true));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneLookExcursionTest, "Nevergone.Interface.Look.Excursion",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneLookExcursionTest::RunTest(const FString&)
{
	// AMyGameMode logs this as an Error whenever a level ends.
	AddExpectedErrorPlain(TEXT("GameMode EndPlay called"), EAutomationExpectedErrorFlags::Contains, 0);

	AutomationOpenMap(TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01"), true);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLook::FTurnCommand(TEXT("Excursion")));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
