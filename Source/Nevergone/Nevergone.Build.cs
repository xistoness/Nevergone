// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Nevergone : ModuleRules
{
	public Nevergone(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			// PhysicsCore: UPhysicalMaterial and EPhysicalSurface, used by the noise system
			"PhysicsCore",
			"GameplayTags",
			"DeveloperSettings",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"UMG",
			"Slate",
			// --- Audio ---
			// AudioMixer: required for UAudioComponent, USoundBase, USoundClass, USoundMix
			"AudioMixer",
			// Two-bone IK of the left hand on a long gun
			"AnimationCore",
			// Night report written as JSON
			"Json",
			"JsonUtilities",
			// Frame cost of the photographed cameras
			"RHI",
			// Fonts of the night HUD
			"SlateCore",
			"EngineSettings"
		});
		

		PublicIncludePaths.AddRange(new string[] {
			"Nevergone",
			"Nevergone/Public"
		});
	}
}