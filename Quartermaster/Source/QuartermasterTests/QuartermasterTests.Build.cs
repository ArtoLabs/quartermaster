// Copyright 2026 ArtoLabs. All Rights Reserved.

using UnrealBuildTool;

public class QuartermasterTests : ModuleRules
{
	public QuartermasterTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"InputCore",
			"Quartermaster",
			"QuartermasterGAS",
			"UnrealEd"
		});
	}
}
