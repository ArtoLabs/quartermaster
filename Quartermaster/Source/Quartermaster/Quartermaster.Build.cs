// Copyright 2026 ArtoLabs. All Rights Reserved.

using UnrealBuildTool;

public class Quartermaster : ModuleRules
{
	public Quartermaster(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"DeveloperSettings",
			"Engine",
			"EnhancedInput",
			"GameplayTags",
			"InputCore",
			"NetCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AssetRegistry",
			"CoreOnline",
			"Json",
			"JsonUtilities",
			"PhysicsCore",
			"Projects"
		});
	}
}
