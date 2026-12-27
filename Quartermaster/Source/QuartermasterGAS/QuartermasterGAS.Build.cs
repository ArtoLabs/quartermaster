// Copyright 2026 ArtoLabs. All Rights Reserved.

using UnrealBuildTool;

public class QuartermasterGAS : ModuleRules
{
	public QuartermasterGAS(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"DeveloperSettings",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"Quartermaster"
		});
	}
}
