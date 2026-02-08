// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogDataTableStreamliner, Log, All);

class FDataTableStreamlinerModule : public IModuleInterface
{
public:
	static const FName TabName;

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	static FDataTableStreamlinerModule& Get()
	{
		return FModuleManager::LoadModuleChecked<FDataTableStreamlinerModule>("DataTableStreamliner");
	}

	static bool IsAvailable()
	{
		return FModuleManager::Get().IsModuleLoaded("DataTableStreamliner");
	}

private:
	void RegisterMenuExtensions();
	void UnregisterMenuExtensions();

	TSharedRef<class SDockTab> OnSpawnTab(const class FSpawnTabArgs& SpawnTabArgs);
};
