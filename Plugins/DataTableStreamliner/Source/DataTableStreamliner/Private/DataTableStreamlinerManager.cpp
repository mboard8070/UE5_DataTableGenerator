// Copyright Epic Games, Inc. All Rights Reserved.

#include "DataTableStreamlinerManager.h"
#include "DataTableStreamlinerModule.h"
#include "Misc/FileHelper.h"
#include "JsonObjectConverter.h"
#include "HAL/PlatformFileManager.h"

void UDataTableStreamlinerManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogDataTableStreamliner, Log, TEXT("DataTableStreamlinerManager initialized"));

	LoadConfiguration();
}

void UDataTableStreamlinerManager::Deinitialize()
{
	SaveConfiguration();

	Super::Deinitialize();
}

bool UDataTableStreamlinerManager::SaveConfiguration()
{
	FString ConfigPath = GetConfigurationFilePath();

	// Ensure directory exists
	FString Directory = FPaths::GetPath(ConfigPath);
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	if (!PlatformFile.DirectoryExists(*Directory))
	{
		PlatformFile.CreateDirectoryTree(*Directory);
	}

	// Convert to JSON
	FString JsonString;
	if (!FJsonObjectConverter::UStructToJsonObjectString(CurrentConfig, JsonString))
	{
		UE_LOG(LogDataTableStreamliner, Error, TEXT("Failed to serialize configuration to JSON"));
		return false;
	}

	// Write to file
	if (!FFileHelper::SaveStringToFile(JsonString, *ConfigPath))
	{
		UE_LOG(LogDataTableStreamliner, Error, TEXT("Failed to save configuration to: %s"), *ConfigPath);
		return false;
	}

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Configuration saved to: %s"), *ConfigPath);
	return true;
}

bool UDataTableStreamlinerManager::LoadConfiguration()
{
	FString ConfigPath = GetConfigurationFilePath();

	if (!FPaths::FileExists(ConfigPath))
	{
		UE_LOG(LogDataTableStreamliner, Log, TEXT("No existing configuration found at: %s"), *ConfigPath);
		return false;
	}

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *ConfigPath))
	{
		UE_LOG(LogDataTableStreamliner, Error, TEXT("Failed to load configuration from: %s"), *ConfigPath);
		return false;
	}

	if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonString, &CurrentConfig))
	{
		UE_LOG(LogDataTableStreamliner, Error, TEXT("Failed to parse configuration JSON"));
		return false;
	}

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Configuration loaded from: %s"), *ConfigPath);
	return true;
}

FString UDataTableStreamlinerManager::GetConfigurationFilePath() const
{
	return FPaths::ProjectSavedDir() / TEXT("DataTableStreamliner") / TEXT("Configuration.json");
}

void UDataTableStreamlinerManager::NotifyConfigurationChanged()
{
	OnConfigurationChanged.Broadcast();
}
