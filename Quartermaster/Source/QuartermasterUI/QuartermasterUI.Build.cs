// Copyright 2026 ArtoLabs. All Rights Reserved.

using UnrealBuildTool;

public class QuartermasterUI : ModuleRules
{
	public QuartermasterUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"DeveloperSettings",
			"Engine",
			"GameplayTags",
			"Quartermaster",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"RenderCore",
			"RHI",
			"Slate",
			"SlateCore"
		});
	}
}
