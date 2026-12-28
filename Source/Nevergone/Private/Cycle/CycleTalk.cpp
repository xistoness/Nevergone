// Copyright Xyzto Works

#include "Cycle/CycleTalk.h"

#include "Cycle/CycleTypes.h"
#include "Data/DialogueData.h"

#define LOCTEXT_NAMESPACE "CycleTalk"

UDialogueData* CycleTalk::Make(UObject* Outer, const FCycleSurvivor& Who)
{
	UDialogueData* Talk = NewObject<UDialogueData>(Outer);

	const auto Say = [Talk, &Who](const FText& What)
	{
		FDialogueNode& Node = Talk->Nodes.AddDefaulted_GetRef();
		Node.SpeakerName = FText::AsCultureInvariant(Who.Name);
		Node.Body = What;
	};

	// The answer to the first thing is the node after the first, and so on.
	const auto Ask = [Talk](std::initializer_list<FText> Things)
	{
		for (const FText& What : Things)
		{
			FDialogueChoice& Choice = Talk->Nodes[0].Choices.AddDefaulted_GetRef();
			Choice.Label = What;
			Choice.NextNodeIndex = Talk->Nodes[0].Choices.Num();
		}
	};

	// Never how long an infection has left.
	if (Who.bInfected)
	{
		Say(LOCTEXT("Bitten", "It burns. I can still hold a gun."));
		Ask({ LOCTEXT("BittenLook", "Let me see it."), LOCTEXT("BittenRest", "You should lie down.") });
		Say(LOCTEXT("BittenLookAnswer", "There is nothing to see. Tell me where to stand."));
		Say(LOCTEXT("BittenRestAnswer", "If I lie down I won't get up."));
	}
	else if (Who.Hunger > 0)
	{
		Say(LOCTEXT("Hungry", "I haven't eaten."));
		Ask({ LOCTEXT("HungryFind", "We'll find something."), LOCTEXT("HungryHold", "Hold on a little longer.") });
		Say(LOCTEXT("HungryFindAnswer", "Soon, then. My hands are shaking."));
		Say(LOCTEXT("HungryHoldAnswer", "I'm holding."));
	}
	else
	{
		Say(LOCTEXT("Well", "I slept a little. What do we do?"));
		Ask({ LOCTEXT("WellHold", "We hold until dawn."), LOCTEXT("WellHow", "How are the others?") });
		Say(LOCTEXT("WellHoldAnswer", "Then we hold."));
		Say(LOCTEXT("WellHowAnswer", "Tired. Nobody says it."));
	}

	return Talk;
}

#undef LOCTEXT_NAMESPACE
