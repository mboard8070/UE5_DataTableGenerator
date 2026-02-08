// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class DataTableStreamliner : ModuleRules
{
	public DataTableStreamliner(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Slate",
			"SlateCore",
			"InputCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UnrealEd",
			"HTTP",
			"Json",
			"JsonUtilities",
			"AssetTools",
			"ContentBrowser",
			"EditorSubsystem",
			"ToolMenus",
			"Projects",
			"Kismet",
			"BlueprintGraph",
			"PropertyEditor",
			"WorkspaceMenuStructure"
		});
	}
}
