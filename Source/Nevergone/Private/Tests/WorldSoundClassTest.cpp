// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Audio/AudioSubsystem.h"

#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneWorldSoundClassTest, "Nevergone.Audio.WorldSoundClass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneWorldSoundClassTest::RunTest(const FString& Parameters)
{
	USoundClass* Zombie = NewObject<USoundClass>(GetTransientPackage());
	USoundClass* SFX = NewObject<USoundClass>(GetTransientPackage());
	USoundClass* Default = NewObject<USoundClass>(GetTransientPackage());
	USoundClass* Own = NewObject<USoundClass>(GetTransientPackage());

	USoundWave* Plain = NewObject<USoundWave>(GetTransientPackage());
	Plain->SoundClassObject = nullptr;

	USoundWave* WithDefault = NewObject<USoundWave>(GetTransientPackage());
	WithDefault->SoundClassObject = Default;

	USoundWave* WithOwn = NewObject<USoundWave>(GetTransientPackage());
	WithOwn->SoundClassObject = Own;

	const auto Pick = [&](const USoundBase* Sound, bool bFromZombie)
	{
		return UAudioSubsystem::PickWorldSoundClass(Sound, bFromZombie, Zombie, SFX, Default);
	};

	TestTrue(TEXT("Zombie, sound without a class"), Pick(Plain, true) == Zombie);
	TestTrue(TEXT("Zombie, sound with its own class: the emitter wins"), Pick(WithOwn, true) == Zombie);

	TestTrue(TEXT("Anybody else, sound without a class: effects"), Pick(Plain, false) == SFX);
	TestTrue(TEXT("Anybody else, the project's default class: effects"), Pick(WithDefault, false) == SFX);
	TestNull(TEXT("Anybody else, its own class: kept"), Pick(WithOwn, false));

	TestTrue(TEXT("No zombie class authored: like any other sound"),
		UAudioSubsystem::PickWorldSoundClass(Plain, true, nullptr, SFX, Default) == SFX);

	TestNull(TEXT("No sound: nothing to apply"), Pick(nullptr, true));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
