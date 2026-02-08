// Copyright Epic Games, Inc. All Rights Reserved.

#include "DataTableStreamlinerModule.h"
#include "SDataTableStreamlinerWidget.h"
#include "ToolMenus.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#define LOCTEXT_NAMESPACE "FDataTableStreamlinerModule"

DEFINE_LOG_CATEGORY(LogDataTableStreamliner);

const FName FDataTableStreamlinerModule::TabName(TEXT("DataTableStreamliner"));

void FDataTableStreamlinerModule::StartupModule()
{
	UE_LOG(LogDataTableStreamliner, Log, TEXT("DataTableStreamliner module starting up"));

	// Register the nomad tab spawner
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabName,
		FOnSpawnTab::CreateRaw(this, &FDataTableStreamlinerModule::OnSpawnTab))
		.SetDisplayName(LOCTEXT("TabTitle", "DataTable Streamliner"))
		.SetTooltipText(LOCTEXT("TabTooltip", "Generate DataTables from natural language using AI"))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory())
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.DataTable"));

	// Register menu extensions after ToolMenus is initialized
	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(
		this, &FDataTableStreamlinerModule::RegisterMenuExtensions));
}

void FDataTableStreamlinerModule::ShutdownModule()
{
	UE_LOG(LogDataTableStreamliner, Log, TEXT("DataTableStreamliner module shutting down"));

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabName);

	UnregisterMenuExtensions();
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
}

TSharedRef<SDockTab> FDataTableStreamlinerModule::OnSpawnTab(const FSpawnTabArgs& SpawnTabArgs)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SDataTableStreamlinerWidget)
		];
}

void FDataTableStreamlinerModule::RegisterMenuExtensions()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	UToolMenu* ToolsMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
	FToolMenuSection& Section = ToolsMenu->FindOrAddSection("DataTableStreamliner");

	Section.AddMenuEntry(
		"OpenDataTableStreamliner",
		LOCTEXT("OpenLabel", "DataTable Streamliner"),
		LOCTEXT("OpenTooltip", "Open the DataTable Streamliner tool to generate DataTables from natural language"),
		FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.DataTable"),
		FUIAction(FExecuteAction::CreateLambda([this]()
		{
			FGlobalTabmanager::Get()->TryInvokeTab(TabName);
		}))
	);
}

void FDataTableStreamlinerModule::UnregisterMenuExtensions()
{
	// Menu extensions are automatically cleaned up by FToolMenuOwnerScoped
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FDataTableStreamlinerModule, DataTableStreamliner)
