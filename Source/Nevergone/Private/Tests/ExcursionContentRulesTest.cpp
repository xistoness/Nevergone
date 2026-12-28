// Copyright Xyzto Works

#include "Misc/AutomationTest.h"

#include "EngineTools/ExcursionContentRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ContentRulesFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentRulesNoiseOcclusionTest, "Nevergone.Excursion.ContentRules.NoiseOcclusion", ContentRulesFlags)

bool FContentRulesNoiseOcclusionTest::RunTest(const FString&)
{
	const auto Check = [](TFunctionRef<void(FNoiseOcclusionSubject&)> Change)
	{
		FNoiseOcclusionSubject Subject;
		Subject.bBlocks = true;
		Subject.bMesh = true;
		Change(Subject);

		return ExcursionContentRules::CheckNoiseOcclusion(Subject);
	};

	TestTrue(TEXT("A wall muffles"), Check([](FNoiseOcclusionSubject&) {}) == ENoiseOcclusionFault::None);
	TestTrue(TEXT("A character does not"), Check([](FNoiseOcclusionSubject& S) { S.bOnCharacter = true; }) == ENoiseOcclusionFault::Character);
	TestTrue(TEXT("Nor a sphere"), Check([](FNoiseOcclusionSubject& S) { S.bMesh = false; }) == ENoiseOcclusionFault::NotAMesh);
	TestTrue(TEXT("Nor a mesh nobody sees"), Check([](FNoiseOcclusionSubject& S) { S.bSeen = false; }) == ENoiseOcclusionFault::Unseen);
	TestTrue(TEXT("A door's box does"), Check([](FNoiseOcclusionSubject& S) { S.bMesh = false; S.bDoorBox = true; S.bSeen = false; }) == ENoiseOcclusionFault::None);
	TestTrue(TEXT("What blocks nothing is never wrong"), Check([](FNoiseOcclusionSubject& S) { S.bBlocks = false; S.bOnCharacter = true; }) == ENoiseOcclusionFault::None);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentRulesMontageTest, "Nevergone.Excursion.ContentRules.Montage", ContentRulesFlags)

bool FContentRulesMontageTest::RunTest(const FString&)
{
	const FName Full(TEXT("DefaultSlot"));
	const FName Upper(TEXT("UpperBody"));

	TestTrue(TEXT("Every slot is there"), ExcursionContentRules::FindMissingSlots({ Full }, { Upper, Full }).IsEmpty());
	TestTrue(TEXT("One is missing"), ExcursionContentRules::FindMissingSlots({ Full, Upper }, { Full }) == TArray<FName>({ Upper }));
	TestTrue(TEXT("A graph with no slot plays nothing"), ExcursionContentRules::FindMissingSlots({ Full }, {}) == TArray<FName>({ Full }));

	TestFalse(TEXT("One section ends"), ExcursionContentRules::NeverEnds(TArray<int32>({ INDEX_NONE })));
	TestTrue(TEXT("One that goes back to itself does not"), ExcursionContentRules::NeverEnds(TArray<int32>({ 0 })));
	TestFalse(TEXT("A chain ends"), ExcursionContentRules::NeverEnds(TArray<int32>({ 1, 2, INDEX_NONE })));
	TestTrue(TEXT("A chain that ends in a loop does not"), ExcursionContentRules::NeverEnds(TArray<int32>({ 1, 2, 1 })));
	TestFalse(TEXT("A loop never reached is no loop"), ExcursionContentRules::NeverEnds(TArray<int32>({ INDEX_NONE, 1 })));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
