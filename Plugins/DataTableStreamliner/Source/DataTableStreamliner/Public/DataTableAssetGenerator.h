// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DataTableColumnDefinition.h"
#include "EdGraph/EdGraphPin.h"
#include "DataTableAssetGenerator.generated.h"

class UDataTable;
class UUserDefinedStruct;

/** Result of checking for row name conflicts when appending */
struct FRowConflictInfo
{
	TArray<FName> ConflictingRowNames;
	int32 NewRowCount = 0;
};

/**
 * Generates UDataTable and UUserDefinedStruct assets from parsed schemas
 */
UCLASS()
class DATATABLESTREAMLINER_API UDataTableAssetGenerator : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Mode A: Generate a DataTable using an existing UScriptStruct
	 * @param Schema The parsed rows from the LLM
	 * @param RowStruct The existing struct to use as row type
	 * @param PackagePath Content browser path (e.g. "/Game/DataTables")
	 * @param TableName Asset name for the DataTable
	 * @param OutError Error message on failure
	 * @return The created DataTable, or nullptr on failure
	 */
	UDataTable* GenerateDataTableWithExistingStruct(
		const FParsedDataTableSchema& Schema,
		const UScriptStruct* RowStruct,
		const FString& PackagePath,
		const FString& TableName,
		FString& OutError);

	/**
	 * Mode B: Generate a UUserDefinedStruct + DataTable from AI-defined schema
	 * @param Schema The parsed columns and rows from the LLM
	 * @param PackagePath Content browser path
	 * @param TableName Asset name
	 * @param OutError Error message on failure
	 * @return The created DataTable, or nullptr on failure
	 */
	UDataTable* GenerateDataTableWithAIStruct(
		const FParsedDataTableSchema& Schema,
		const FString& PackagePath,
		const FString& TableName,
		FString& OutError);

	/** Check for row name conflicts before appending */
	FRowConflictInfo CheckRowConflicts(
		UDataTable* TargetTable,
		const FParsedDataTableSchema& Schema);

	/** Append rows to an existing DataTable. If bOverwriteConflicts is true, existing rows with the same name are replaced. */
	bool AppendRowsToDataTable(
		UDataTable* TargetTable,
		const FParsedDataTableSchema& Schema,
		bool bOverwriteConflicts,
		FString& OutError);

private:
	/**
	 * Create a UUserDefinedStruct from column definitions
	 * @return The created struct, or nullptr on failure
	 */
	UUserDefinedStruct* CreateUserDefinedStruct(
		const TArray<FDataTableColumnDefinition>& Columns,
		const FString& PackagePath,
		const FString& StructName,
		FString& OutError);

	/**
	 * Create and populate a DataTable using a given struct
	 */
	UDataTable* CreateAndPopulateDataTable(
		const FParsedDataTableSchema& Schema,
		const UScriptStruct* RowStruct,
		const FString& PackagePath,
		const FString& TableName,
		FString& OutError);

	/**
	 * Populate a single row's memory buffer from string values
	 */
	bool PopulateRowFromStrings(
		uint8* RowMemory,
		const UScriptStruct* RowStruct,
		const TMap<FString, FString>& ColumnValues,
		FString& OutError);

	/**
	 * Map EDataTableColumnType to an FEdGraphPinType for UUserDefinedStruct variable creation
	 */
	static FEdGraphPinType ColumnTypeToPinType(EDataTableColumnType ColumnType);

	/**
	 * Save an asset to disk and notify the asset registry
	 */
	static bool SaveAsset(UObject* Asset);
};
