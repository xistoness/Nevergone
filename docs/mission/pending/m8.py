from ed import sub
P='Source/Nevergone/Public/'; C='Source/Nevergone/Private/'
sub(P+'Types/ExcursionTypes.h',[('	UPROPERTY(BlueprintReadOnly, Category = "Excursion")\n	EExcursionEndReason EndReason','	// Who went out. Empty when nobody told.\n	UPROPERTY(BlueprintReadOnly, Category = "Excursion")\n	FText SurvivorName;\n\n	UPROPERTY(BlueprintReadOnly, Category = "Excursion")\n	EExcursionEndReason EndReason')])
sub(C+'Widgets/ExcursionResultWidget.cpp',[('''		HeaderText->SetText(bSurvived
			? LOCTEXT("ExitedHeader", "Back from the excursion")
			: LOCTEXT("KilledHeader", "The survivor did not come back"));''','''		if (Result.SurvivorName.IsEmpty())
		{
			HeaderText->SetText(bSurvived
				? LOCTEXT("ExitedHeader", "Back from the excursion")
				: LOCTEXT("KilledHeader", "The survivor did not come back"));
		}
		else
		{
			HeaderText->SetText(FText::Format(bSurvived
				? LOCTEXT("ExitedHeaderNamed", "{0} is back from the excursion")
				: LOCTEXT("KilledHeaderNamed", "{0} did not come back"), Result.SurvivorName));
		}''')])
g=C+'Characters/PlayerControllers/ExplorationPlayerController.cpp'
sub(g,[('        PossessedCharacter->EnableExplorationMode();\n    }\n\n    if (UGameInstance* GI = GetGameInstance())\n    {\n        if (UGameContextManager* ContextManager','        PossessedCharacter->EnableExplorationMode();\n\n        CycleExcursionLink::ApplySurvivor(*PossessedCharacter);\n    }\n\n    if (UGameInstance* GI = GetGameInstance())\n    {\n        if (UGameContextManager* ContextManager'),('    ExcursionResultWidget->ShowResult(Result);\n','    ExcursionEnd = Result;\n\n    ExcursionResultWidget->ShowResult(CycleExcursionLink::Describe(this, Result));\n'),
('        TEXT("[ExplorationPlayerController] %s: result confirmed, restarting the excursion"),\n        *GetNameSafe(this));\n','        TEXT("[ExplorationPlayerController] %s: result confirmed"),\n        *GetNameSafe(this));\n\n    // In a campaign the way out leads to the shelter.\n    if (CycleExcursionLink::Finish(this, ExcursionEnd))\n    {\n        return;\n    }\n'),
('#include "World/ExcursionSubsystem.h"\n','#include "World/ExcursionSubsystem.h"\n#include "Cycle/CycleExcursionLink.h"\n')])
sub(P+'Characters/PlayerControllers/ExplorationPlayerController.h',[('struct FExcursionResult;\n',''),('#include "ExplorationPlayerController.generated.h"','#include "Types/ExcursionTypes.h"\n#include "ExplorationPlayerController.generated.h"'),
('    void HandleExcursionResultContinue();\n','    void HandleExcursionResultContinue();\n\n    // The one on the result screen, for when it is confirmed.\n    UPROPERTY(Transient)\n    FExcursionResult ExcursionEnd;\n')])
sub(C+'Actors/ContainerActor.cpp',[('            for (const FRolledLoot& Drop : Rolled)\n            {\n                if (!Drop.ItemDef || Drop.Quantity <= 0) continue;\n','''            // A campaign has a table of its own. What opens a door of the level
            // still comes from here.
            const ULootTable* CampaignLoot = CycleExcursionLink::FindLoot(this);

            for (const FRolledLoot& Drop : Rolled)
            {
                if (!Drop.ItemDef || Drop.Quantity <= 0) continue;
                if (CampaignLoot && Drop.ItemDef->Category != EItemCategory::KeyItem) continue;
'''),
('            UE_LOG(LogTemp, Log, TEXT("[ContainerActor] \'%s\' first-open roll','''            if (CampaignLoot)
            {
                for (const FRolledLoot& Drop : CampaignLoot->Roll())
                {
                    AddInternal(Drop.ItemDef, Drop.Quantity);
                }
            }

            UE_LOG(LogTemp, Log, TEXT("[ContainerActor] '%s' first-open roll'''),
('#include "Actors/ContainerActor.h"\n','#include "Actors/ContainerActor.h"\n#include "Cycle/CycleExcursionLink.h"\n')])
sub(C+'Night/NightPlayerController.cpp',[('	if (Mode->GetCommandLine().Scenario == TEXT("Bot"))','	if (Mode->GetCommandLine().Scenario == TEXT("Bot") && Mode->GetSetup().bWaves)')])
