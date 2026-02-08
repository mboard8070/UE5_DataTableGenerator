// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "DataTableStreamlinerConfiguration.h"
#include "DataTableStreamlinerManager.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDTSConfigurationChanged);

/**
 * Editor subsystem that manages the DataTable Streamliner configuration
 * Handles JSON persistence of settings across editor sessions
 */
UCLASS(BlueprintType)
class DATATABLESTREAMLINER_API UDataTableStreamlinerManager : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	//~ Begin UEditorSubsystem Interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End UEditorSubsystem Interface

	/** Get the current configuration */
	UFUNCTION(BlueprintPure, Category = "DataTable Streamliner")
	const FDataTableStreamlinerConfiguration& GetCurrentConfiguration() const { return CurrentConfig; }

	/** Get a mutable reference to the configuration */
	FDataTableStreamlinerConfiguration& GetMutableConfiguration() { return CurrentConfig; }

	/** Save configuration to disk */
	UFUNCTION(BlueprintCallable, Category = "DataTable Streamliner")
	bool SaveConfiguration();

	/** Load configuration from disk */
	UFUNCTION(BlueprintCallable, Category = "DataTable Streamliner")
	bool LoadConfiguration();

	/** Get the path to the configuration file */
	UFUNCTION(BlueprintPure, Category = "DataTable Streamliner")
	FString GetConfigurationFilePath() const;

	/** Notify that configuration changed (triggers save) */
	void NotifyConfigurationChanged();

	/** Called when the configuration changes */
	UPROPERTY(BlueprintAssignable, Category = "DataTable Streamliner")
	FOnDTSConfigurationChanged OnConfigurationChanged;

private:
	UPROPERTY()
	FDataTableStreamlinerConfiguration CurrentConfig;
};
