// Copyright Xyzto Works

#include "Mission/MissionGraphLibrary.h"

#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_Event.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "WidgetBlueprint.h"

namespace
{
	bool IsExec(const UEdGraphPin* Pin)
	{
		return Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec;
	}

	bool HasExec(const UEdGraphNode* Node)
	{
		return Node->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return IsExec(Pin); });
	}

	void Name(const UEdGraphNode* Node, TArray<FString>& Out)
	{
		Out.Add(FString::Printf(TEXT("%s: %s"), *Node->GetGraph()->GetName(),
			*Node->GetNodeTitle(ENodeTitleType::ListView).ToString()));
	}

	void Reach(UEdGraphNode* From, TSet<UEdGraphNode*>& Seen)
	{
		if (Seen.Contains(From)) { return; }
		Seen.Add(From);
		for (UEdGraphPin* Pin : From->Pins)
		{
			if (Pin->Direction != EGPD_Output || !IsExec(Pin)) { continue; }
			for (UEdGraphPin* To : Pin->LinkedTo) { Reach(To->GetOwningNode(), Seen); }
		}
	}

	// Drops Node, then every node without execution that only fed what left.
	void Drop(UEdGraphNode* Node, TArray<FString>& Out)
	{
		TArray<UEdGraphNode*> Feeders;
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin->Direction != EGPD_Input || IsExec(Pin)) { continue; }
			for (UEdGraphPin* From : Pin->LinkedTo) { Feeders.AddUnique(From->GetOwningNode()); }
		}
		Name(Node, Out);
		UEdGraph* Graph = Node->GetGraph();
		Node->BreakAllNodeLinks();
		Graph->RemoveNode(Node);

		for (UEdGraphNode* Feeder : Feeders)
		{
			if (!Feeder->GetGraph() || !Graph->Nodes.Contains(Feeder) || HasExec(Feeder)) { continue; }
			const bool bUsed = Feeder->Pins.ContainsByPredicate([](const UEdGraphPin* Pin)
				{ return Pin->Direction == EGPD_Output && Pin->LinkedTo.Num() > 0; });
			if (!bUsed) { Drop(Feeder, Out); }
		}
	}

	// Takes a node with one way out from the middle of an execution line.
	void Splice(UEdGraphNode* Node, TArray<FString>& Out)
	{
		TArray<UEdGraphPin*> Before;
		UEdGraphPin* After = nullptr;
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (!IsExec(Pin)) { continue; }
			if (Pin->Direction == EGPD_Input) { Before.Append(Pin->LinkedTo); }
			else if (Pin->LinkedTo.Num() > 0) { After = Pin->LinkedTo[0]; }
		}
		Drop(Node, Out);
		for (UEdGraphPin* Pin : Before)
		{
			if (After) { Pin->MakeLinkTo(After); }
			// A branch whose two ways now lead to the same place chooses nothing.
			if (UK2Node_IfThenElse* Branch = Cast<UK2Node_IfThenElse>(Pin->GetOwningNode()))
			{
				if (Branch->GetThenPin()->LinkedTo == Branch->GetElsePin()->LinkedTo) { Splice(Branch, Out); return; }
			}
		}
	}

	void Collect(UWidget* Widget, TArray<UWidget*>& Out)
	{
		Out.AddUnique(Widget);
		if (UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) { Collect(Panel->GetChildAt(Index), Out); }
		}
	}

	void Dump(UWidget* Widget, int32 Depth, TArray<FString>& Out)
	{
		Out.Add(FString::Printf(TEXT("%s%s (%s)%s"), *FString::ChrN(Depth * 2, TEXT(' ')), *Widget->GetName(),
			*Widget->GetClass()->GetName(), Widget->bIsVariable ? TEXT(" *") : TEXT("")));
		if (UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) { Dump(Panel->GetChildAt(Index), Depth + 1, Out); }
		}
	}
}

TArray<FString> UMissionGraphLibrary::DumpTree(UWidgetBlueprint* Blueprint)
{
	TArray<FString> Out;
	if (Blueprint && Blueprint->WidgetTree && Blueprint->WidgetTree->RootWidget) { Dump(Blueprint->WidgetTree->RootWidget, 0, Out); }
	return Out;
}

TArray<FString> UMissionGraphLibrary::RemoveEvents(UWidgetBlueprint* Blueprint, const TArray<FName>& Events)
{
	TArray<FString> Out;
	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		TSet<UEdGraphNode*> Leaving, Staying;
		TArray<UEdGraphNode*> Roots;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			const UK2Node_Event* Event = Cast<UK2Node_Event>(Node);
			if (!Event) { continue; }
			const UK2Node_ComponentBoundEvent* Bound = Cast<UK2Node_ComponentBoundEvent>(Node);
			const FName Key = Bound ? Bound->GetComponentPropertyName() : Event->GetFunctionName();
			if (Events.Contains(Key)) { Roots.Add(Node); Reach(Node, Leaving); }
			else { Reach(Node, Staying); }
		}
		for (UEdGraphNode* Node : Leaving.Difference(Staying))
		{
			if (Graph->Nodes.Contains(Node)) { Drop(Node, Out); }
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return Out;
}

TArray<FString> UMissionGraphLibrary::RemoveWidgets(UWidgetBlueprint* Blueprint, const TArray<FName>& Widgets)
{
	TArray<FString> Out;
	TArray<UWidget*> Leaving;
	for (const FName& WidgetName : Widgets)
	{
		UWidget* Widget = Blueprint->WidgetTree->FindWidget(WidgetName);
		if (!Widget) { Out.Add(FString::Printf(TEXT("ERROR: no widget %s"), *WidgetName.ToString())); continue; }
		Collect(Widget, Leaving);
	}

	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	for (UWidget* Widget : Leaving)
	{
		for (UEdGraph* Graph : Graphs)
		{
			TArray<UEdGraphNode*> Gets = Graph->Nodes.FilterByPredicate([Widget](const UEdGraphNode* Node)
			{
				const UK2Node_VariableGet* Get = Cast<UK2Node_VariableGet>(Node);
				return Get && Get->GetVarName() == Widget->GetFName();
			});
			for (UEdGraphNode* Get : Gets)
			{
				TArray<UEdGraphNode*> Calls;
				for (UEdGraphPin* Pin : Get->Pins)
				{
					for (UEdGraphPin* To : Pin->LinkedTo) { Calls.AddUnique(To->GetOwningNode()); }
				}
				for (UEdGraphNode* Call : Calls)
				{
					if (!HasExec(Call)) { Out.Add(FString::Printf(TEXT("ERROR: %s feeds a value"), *Widget->GetName())); continue; }
					Splice(Call, Out);
				}
				if (Graph->Nodes.Contains(Get)) { Drop(Get, Out); }
			}
		}
	}

	for (UWidget* Widget : Leaving)
	{
		const FName WidgetName = Widget->GetFName();
		Out.Add(FString::Printf(TEXT("widget %s"), *WidgetName.ToString()));
		Blueprint->WidgetTree->RemoveWidget(Widget);
		Widget->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
		if (Blueprint->WidgetVariableNameToGuidMap.Contains(WidgetName)) { Blueprint->OnVariableRemoved(WidgetName); }
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return Out;
}

TArray<FString> UMissionGraphLibrary::Compile(UWidgetBlueprint* Blueprint)
{
	TArray<FString> Out;
	FBlueprintEditorUtils::RefreshAllNodes(Blueprint);

	// Pins the code no longer has, kept only because something was linked to them.
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		for (UEdGraphNode* Node : TArray<UEdGraphNode*>(Graph->Nodes))
		{
			for (UEdGraphPin* Pin : Node->Pins.FilterByPredicate([](const UEdGraphPin* Each) { return Each->bOrphanedPin; }))
			{
				// The one field that only changed its name.
				UEdGraphPin* Now = Pin->GetName().Contains(TEXT("CombatConsumables"))
					? Node->FindPin(FName(*Pin->GetName().Replace(TEXT("CombatConsumables"), TEXT("QuickItems"))), Pin->Direction) : nullptr;
				if (Now) { GetDefault<UEdGraphSchema_K2>()->MovePinLinks(*Pin, *Now); }
				Out.Add(FString::Printf(TEXT("pin %s of %s%s"), *Pin->GetName(), *Node->GetNodeTitle(ENodeTitleType::ListView).ToString(),
					Now ? *FString::Printf(TEXT(" -> QuickItems, %d links"), Now->LinkedTo.Num()) : TEXT("")));
				Pin->BreakAllPinLinks();
				if (Pin->ParentPin) { Pin->ParentPin->SubPins.Remove(Pin); Pin->ParentPin = nullptr; }
				Node->RemovePin(Pin);
			}
		}
	}

	FCompilerResultsLog Log;
	FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::None, &Log);
	for (const TSharedRef<FTokenizedMessage>& Message : Log.Messages) { Out.Add(TEXT("COMPILE: ") + Message->ToText().ToString()); }
	return Out;
}
