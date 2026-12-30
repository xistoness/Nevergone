// Copyright Xyzto Works

using UnrealBuildTool;

// Code only the editor needs. Gameplay stays in Nevergone; nothing there
// depends on this module.
public class NevergoneEditor : ModuleRules
{
	public NevergoneEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"AssetRegistry",
			"AnimGraphRuntime",
			"DataValidation",
			"UnrealEd",
			"BlueprintGraph",
			"Kismet",
			"UMG",
			"UMGEditor",
			"SlateCore",
			"Nevergone"
		});
	}
}
