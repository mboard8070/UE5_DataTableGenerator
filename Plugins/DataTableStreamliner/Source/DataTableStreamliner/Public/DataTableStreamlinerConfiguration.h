// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DataTableStreamlinerConfiguration.generated.h"

/**
 * Central configuration for the DataTable Streamliner plugin
 */
USTRUCT(BlueprintType)
struct FDataTableStreamlinerConfiguration
{
	GENERATED_BODY()

	// LLM Settings

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
	FString LLMEndpointURL = TEXT("http://localhost");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
	int32 LLMEndpointPort = 11434;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
	FString LLMModelName = TEXT("llama3.2:3b-instruct-q3_k_m");

	// Output Settings

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Output")
	FString OutputPath = TEXT("/Game/DataTables");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Output")
	FString TableName = TEXT("DT_Generated");

	// Struct Mode: true = use existing struct (Mode A), false = let AI define (Mode B)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Schema")
	bool bUseExistingStruct = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Schema")
	FString SelectedStructPath;

	// Append Mode

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Output")
	bool bAppendToExisting = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Output")
	FString ExistingDataTablePath;  // e.g. "/Game/DataTables/DT_Weapons"

	// Last Description

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Session")
	FString LastDescription;

	FDataTableStreamlinerConfiguration()
		: LLMEndpointURL(TEXT("http://localhost"))
		, LLMEndpointPort(11434)
		, LLMModelName(TEXT("llama3.2:3b-instruct-q3_k_m"))
		, OutputPath(TEXT("/Game/DataTables"))
		, TableName(TEXT("DT_Generated"))
		, bUseExistingStruct(false)
		, bAppendToExisting(false)
	{
	}
};
