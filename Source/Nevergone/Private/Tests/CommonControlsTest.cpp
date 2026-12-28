// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/SmokeSaveSlot.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneControls
{
	// Jumps with each key, then pauses and resumes with each: the same keys in
	// every level a day goes through.
	class FCommonKeysCommand : public IAutomationLatentCommand
	{
	public:

		explicit FCommonKeysCommand(const FString& InMap) : Map(InMap) {}

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
			const ACharacter* Body = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;

			const double Now = FPlatformTime::Seconds();

			if (Now - Start > 60.0)
			{
				Test->AddError(FString::Printf(TEXT("%s: stuck at %d"), *Map, Index));
				return true;
			}

			if (!World || World->GetName() != Map || !Body || (Index == 0 && !bPressed && World->GetTimeSeconds() < 4.0))
			{
				return false;
			}

			// Each pausing key twice: pauses, resumes.
			static const FKey Keys[] = { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom,
				EKeys::Escape, EKeys::Escape, EKeys::Gamepad_Special_Right, EKeys::Gamepad_Special_Right };

			if (Index == UE_ARRAY_COUNT(Keys))
			{
				return true;
			}

			const bool bJump = Index < 2;
			const bool bPauses = Index % 2 == 0;
			const FKey& Key = Keys[Index];

			if (!bPressed)
			{
				if (!Body->GetCharacterMovement()->IsMovingOnGround() || Now - At < 0.3)
				{
					return false;
				}

				Send(*Player, Key, IE_Pressed);
				bPressed = true;
				At = Now;
				return false;
			}

			const bool bDone = bJump ? Body->GetCharacterMovement()->IsFalling() : World->IsPaused() == bPauses;

			if (!bDone && Now - At < 1.5)
			{
				return false;
			}

			// Kept down after the screen closed, it repeats: nothing opens again.
			if (!bJump && !bPauses && bDone && Now - At < 0.6)
			{
				Send(*Player, Key, IE_Repeat);
				return false;
			}

			Test->TestTrue(FString::Printf(TEXT("%s: %s %s"), *Map, *Key.ToString(), bJump ? TEXT("jumps") : bPauses ? TEXT("pauses") : TEXT("resumes")), bDone);

			Send(*Player, Key, IE_Released);

			bPressed = false;
			At = Now;
			++Index;
			return false;
		}

	private:

		static void Send(APlayerController& Player, const FKey& Key, EInputEvent Event)
		{
			Player.InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.0f : 1.0f));
		}

		FString Map;
		int32 Index = 0;
		bool bPressed = false;
		double At = 0.0;
		double Start = FPlatformTime::Seconds();
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneControlsNightTest, "Nevergone.Interface.Controls.Night",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneControlsNightTest::RunTest(const FString&)
{
	AutomationOpenMap(TEXT("/Game/Night/Maps/L_Night"), true);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneControls::FCommonKeysCommand(TEXT("L_Night")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneControlsExcursionTest, "Nevergone.Interface.Controls.Excursion",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneControlsExcursionTest::RunTest(const FString&)
{
	// AMyGameMode logs this as an Error whenever a level ends.
	AddExpectedErrorPlain(TEXT("GameMode EndPlay called"), EAutomationExpectedErrorFlags::Contains, 0);

	AutomationOpenMap(TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01"), true);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneControls::FCommonKeysCommand(TEXT("Level_01")));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
