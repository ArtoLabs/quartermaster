// Copyright 2026 ArtoLabs. All Rights Reserved.

using UnrealBuildTool;

public class QuartermasterEditor : ModuleRules
{
	public QuartermasterEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Quartermaster",
			"UnrealEd"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AssetDefinition",
			"AssetRegistry",
			"AssetTools",
			"ContentBrowser",
			"DesktopPlatform",
			"DeveloperSettings",
			"GameplayTags",
			"InputCore",
			"PhysicsCore",
			"PlacementMode",
			"Projects",
			"PropertyEditor",
			"QuartermasterUI",
			"RenderCore",
			"RHI",
			"Slate",
			"SlateCore",
			"StaticMeshEditor",
			"ToolMenus",
			"WorkspaceMenuStructure"
		});
	}
}
