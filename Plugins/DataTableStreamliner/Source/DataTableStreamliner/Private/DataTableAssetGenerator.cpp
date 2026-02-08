// Copyright Epic Games, Inc. All Rights Reserved.

#include "DataTableAssetGenerator.h"
#include "DataTableStreamlinerModule.h"
#include "Engine/DataTable.h"
#include "Engine/UserDefinedStruct.h"
#include "UserDefinedStructure/UserDefinedStructEditorData.h"
#include "Kismet2/StructureEditorUtils.h"
#include "EdGraphSchema_K2.h"
#include "AssetToolsModule.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "Misc/PackageName.h"

// ============================================================================
// Public API
// ============================================================================

UDataTable* UDataTableAssetGenerator::GenerateDataTableWithExistingStruct(
	const FParsedDataTableSchema& Schema,
	const UScriptStruct* RowStruct,
	const FString& PackagePath,
	const FString& TableName,
	FString& OutError)
{
	if (!RowStruct)
	{
		OutError = TEXT("RowStruct is null");
		return nullptr;
	}

	return CreateAndPopulateDataTable(Schema, RowStruct, PackagePath, TableName, OutError);
}

UDataTable* UDataTableAssetGenerator::GenerateDataTableWithAIStruct(
	const FParsedDataTableSchema& Schema,
	const FString& PackagePath,
	const FString& TableName,
	FString& OutError)
{
	if (Schema.Columns.Num() == 0)
	{
		OutError = TEXT("No columns defined in schema");
		return nullptr;
	}

	// Create the UUserDefinedStruct first
	FString StructName = FString::Printf(TEXT("F%s_Row"), *Schema.TableName);
	UUserDefinedStruct* NewStruct = CreateUserDefinedStruct(Schema.Columns, PackagePath, StructName, OutError);
	if (!NewStruct)
	{
		return nullptr;
	}

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Created UUserDefinedStruct: %s"), *NewStruct->GetPathName());

	// Now create the DataTable using this struct
	return CreateAndPopulateDataTable(Schema, NewStruct, PackagePath, TableName, OutError);
}

// ============================================================================
// Append API
// ============================================================================

FRowConflictInfo UDataTableAssetGenerator::CheckRowConflicts(
	UDataTable* TargetTable,
	const FParsedDataTableSchema& Schema)
{
	FRowConflictInfo Info;
	Info.NewRowCount = Schema.Rows.Num();

	if (!TargetTable)
	{
		return Info;
	}

	for (const FDataTableRowData& RowData : Schema.Rows)
	{
		FName RowName(*RowData.RowName);
		if (TargetTable->FindRowUnchecked(RowName) != nullptr)
		{
			Info.ConflictingRowNames.Add(RowName);
		}
	}

	return Info;
}

bool UDataTableAssetGenerator::AppendRowsToDataTable(
	UDataTable* TargetTable,
	const FParsedDataTableSchema& Schema,
	bool bOverwriteConflicts,
	FString& OutError)
{
	if (!TargetTable)
	{
		OutError = TEXT("Target DataTable is null");
		return false;
	}

	const UScriptStruct* RowStruct = TargetTable->RowStruct;
	if (!RowStruct)
	{
		OutError = TEXT("Target DataTable has no RowStruct");
		return false;
	}

	const int32 StructSize = RowStruct->GetStructureSize();
	const int32 StructAlignment = RowStruct->GetMinAlignment();

	int32 SuccessCount = 0;
	int32 SkippedCount = 0;

	for (const FDataTableRowData& RowData : Schema.Rows)
	{
		FName RowName(*RowData.RowName);

		// Check if row already exists
		if (TargetTable->FindRowUnchecked(RowName) != nullptr)
		{
			if (!bOverwriteConflicts)
			{
				SkippedCount++;
				continue;
			}
			// Remove the existing row so we can re-add it
			TargetTable->RemoveRow(RowName);
		}

		// Allocate and populate
		uint8* RowMemory = static_cast<uint8*>(FMemory::Malloc(StructSize, StructAlignment));
		RowStruct->InitializeStruct(RowMemory);

		FString PopulateError;
		if (PopulateRowFromStrings(RowMemory, RowStruct, RowData.ColumnValues, PopulateError))
		{
			TargetTable->AddRow(RowName, *reinterpret_cast<FTableRowBase*>(RowMemory));
			SuccessCount++;
		}
		else
		{
			UE_LOG(LogDataTableStreamliner, Warning, TEXT("Failed to populate row '%s': %s"),
				*RowData.RowName, *PopulateError);
		}

		RowStruct->DestroyStruct(RowMemory);
		FMemory::Free(RowMemory);
	}

	if (SuccessCount == 0 && SkippedCount == 0)
	{
		OutError = TEXT("No rows could be appended successfully");
		return false;
	}

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Appended %d rows (%d skipped) to DataTable %s"),
		SuccessCount, SkippedCount, *TargetTable->GetName());

	SaveAsset(TargetTable);

	return true;
}

// ============================================================================
// UUserDefinedStruct Creation (Mode B)
// ============================================================================

FEdGraphPinType UDataTableAssetGenerator::ColumnTypeToPinType(EDataTableColumnType ColumnType)
{
	FEdGraphPinType PinType;
	PinType.PinCategory = UEdGraphSchema_K2::PC_Boolean; // default

	switch (ColumnType)
	{
	case EDataTableColumnType::Float:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Real;
		PinType.PinSubCategory = UEdGraphSchema_K2::PC_Double;
		break;
	case EDataTableColumnType::Int32:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Int;
		break;
	case EDataTableColumnType::Bool:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Boolean;
		break;
	case EDataTableColumnType::String:
		PinType.PinCategory = UEdGraphSchema_K2::PC_String;
		break;
	case EDataTableColumnType::Name:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Name;
		break;
	case EDataTableColumnType::Text:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Text;
		break;
	case EDataTableColumnType::Vector:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Struct;
		PinType.PinSubCategoryObject = TBaseStructure<FVector>::Get();
		break;
	case EDataTableColumnType::Rotator:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Struct;
		PinType.PinSubCategoryObject = TBaseStructure<FRotator>::Get();
		break;
	case EDataTableColumnType::LinearColor:
		PinType.PinCategory = UEdGraphSchema_K2::PC_Struct;
		PinType.PinSubCategoryObject = TBaseStructure<FLinearColor>::Get();
		break;
	case EDataTableColumnType::SoftObject:
		PinType.PinCategory = UEdGraphSchema_K2::PC_SoftObject;
		PinType.PinSubCategoryObject = UObject::StaticClass();
		break;
	}

	return PinType;
}

UUserDefinedStruct* UDataTableAssetGenerator::CreateUserDefinedStruct(
	const TArray<FDataTableColumnDefinition>& Columns,
	const FString& PackagePath,
	const FString& StructName,
	FString& OutError)
{
	// Create the struct asset
	FString FullPath = PackagePath / StructName;
	UUserDefinedStruct* NewStruct = FStructureEditorUtils::CreateUserDefinedStruct(
		CreatePackage(*FullPath), *StructName, RF_Public | RF_Standalone);

	if (!NewStruct)
	{
		OutError = FString::Printf(TEXT("Failed to create UUserDefinedStruct at %s"), *FullPath);
		return nullptr;
	}

	// Remove the default member that UE creates automatically
	TArray<FStructVariableDescription>& VarDescs = FStructureEditorUtils::GetVarDesc(NewStruct);
	if (VarDescs.Num() > 0)
	{
		FStructureEditorUtils::RemoveVariable(NewStruct, VarDescs[0].VarGuid);
	}

	// Add each column as a variable
	for (const FDataTableColumnDefinition& Column : Columns)
	{
		FEdGraphPinType PinType = ColumnTypeToPinType(Column.ColumnType);

		// AddVariable returns true on success
		if (FStructureEditorUtils::AddVariable(NewStruct, PinType))
		{
			// The new variable was added at the end, rename it
			TArray<FStructVariableDescription>& CurrentVars = FStructureEditorUtils::GetVarDesc(NewStruct);
			if (CurrentVars.Num() > 0)
			{
				FGuid NewVarGuid = CurrentVars.Last().VarGuid;
				FStructureEditorUtils::RenameVariable(NewStruct, NewVarGuid, Column.ColumnName);
			}
		}
		else
		{
			UE_LOG(LogDataTableStreamliner, Warning, TEXT("Failed to add variable '%s' to struct"), *Column.ColumnName);
		}
	}

	// Compile the struct
	NewStruct->Status = EUserDefinedStructureStatus::UDSS_UpToDate;
	FStructureEditorUtils::CompileStructure(NewStruct);

	SaveAsset(NewStruct);

	return NewStruct;
}

// ============================================================================
// DataTable Creation & Population
// ============================================================================

UDataTable* UDataTableAssetGenerator::CreateAndPopulateDataTable(
	const FParsedDataTableSchema& Schema,
	const UScriptStruct* RowStruct,
	const FString& PackagePath,
	const FString& TableName,
	FString& OutError)
{
	// Create the DataTable package
	FString FullPath = PackagePath / (TEXT("DT_") + TableName);
	UPackage* Package = CreatePackage(*FullPath);
	if (!Package)
	{
		OutError = FString::Printf(TEXT("Failed to create package at %s"), *FullPath);
		return nullptr;
	}

	// Create the DataTable object
	UDataTable* DataTable = NewObject<UDataTable>(Package, *FString(TEXT("DT_") + TableName),
		RF_Public | RF_Standalone);
	if (!DataTable)
	{
		OutError = TEXT("Failed to create UDataTable object");
		return nullptr;
	}

	// Set the row struct (cast away const - UDataTable stores it as non-const internally)
	DataTable->RowStruct = const_cast<UScriptStruct*>(RowStruct);

	// Populate rows
	const int32 StructSize = RowStruct->GetStructureSize();
	const int32 StructAlignment = RowStruct->GetMinAlignment();

	int32 SuccessCount = 0;
	for (const FDataTableRowData& RowData : Schema.Rows)
	{
		// Allocate a row buffer owned by the DataTable
		FName RowName(*RowData.RowName);

		// Allocate row memory in the DataTable's internal map
		uint8* RowMemory = static_cast<uint8*>(FMemory::Malloc(StructSize, StructAlignment));
		RowStruct->InitializeStruct(RowMemory);

		// Populate fields from string values
		FString PopulateError;
		if (PopulateRowFromStrings(RowMemory, RowStruct, RowData.ColumnValues, PopulateError))
		{
			// Add to the DataTable's internal row map
			// Use AddRow which takes FTableRowBase& - this works because the memory layout is compatible
			DataTable->AddRow(RowName, *reinterpret_cast<FTableRowBase*>(RowMemory));
			SuccessCount++;
		}
		else
		{
			UE_LOG(LogDataTableStreamliner, Warning, TEXT("Failed to populate row '%s': %s"),
				*RowData.RowName, *PopulateError);
		}

		// Clean up our temporary buffer (AddRow made a copy)
		RowStruct->DestroyStruct(RowMemory);
		FMemory::Free(RowMemory);
	}

	if (SuccessCount == 0)
	{
		OutError = TEXT("No rows could be populated successfully");
		Package->MarkAsGarbage();
		return nullptr;
	}

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Populated %d/%d rows in DataTable %s"),
		SuccessCount, Schema.Rows.Num(), *TableName);

	SaveAsset(DataTable);

	return DataTable;
}

bool UDataTableAssetGenerator::PopulateRowFromStrings(
	uint8* RowMemory,
	const UScriptStruct* RowStruct,
	const TMap<FString, FString>& ColumnValues,
	FString& OutError)
{
	bool bAnySet = false;

	for (TFieldIterator<FProperty> It(RowStruct); It; ++It)
	{
		FProperty* Property = *It;
		FString PropertyName = Property->GetName();

		// Also try with the display name for UUserDefinedStruct properties
		FString DisplayName = Property->GetAuthoredName();

		const FString* Value = ColumnValues.Find(PropertyName);
		if (!Value)
		{
			Value = ColumnValues.Find(DisplayName);
		}
		if (!Value)
		{
			// Try case-insensitive match
			for (const auto& Pair : ColumnValues)
			{
				if (Pair.Key.Equals(PropertyName, ESearchCase::IgnoreCase) ||
					Pair.Key.Equals(DisplayName, ESearchCase::IgnoreCase))
				{
					Value = &Pair.Value;
					break;
				}
			}
		}

		if (Value && !Value->IsEmpty())
		{
			void* PropertyAddr = Property->ContainerPtrToValuePtr<void>(RowMemory);
			const TCHAR* ImportResult = Property->ImportText_Direct(**Value, PropertyAddr, nullptr, PPF_None);

			if (ImportResult)
			{
				bAnySet = true;
			}
			else
			{
				UE_LOG(LogDataTableStreamliner, Warning,
					TEXT("ImportText failed for property '%s' with value '%s'"),
					*PropertyName, **Value);
			}
		}
	}

	if (!bAnySet)
	{
		OutError = TEXT("No properties were set on this row");
	}

	return bAnySet;
}

// ============================================================================
// Asset Saving
// ============================================================================

bool UDataTableAssetGenerator::SaveAsset(UObject* Asset)
{
	if (!Asset)
	{
		return false;
	}

	UPackage* Package = Asset->GetOutermost();
	Package->MarkPackageDirty();

	// Notify asset registry
	FAssetRegistryModule::AssetCreated(Asset);

	// Save to disk
	FString PackageFileName = FPackageName::LongPackageNameToFilename(
		Package->GetName(), FPackageName::GetAssetPackageExtension());

	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	bool bSaved = UPackage::SavePackage(Package, Asset, *PackageFileName, SaveArgs);

	if (bSaved)
	{
		UE_LOG(LogDataTableStreamliner, Log, TEXT("Saved asset: %s"), *PackageFileName);
	}
	else
	{
		UE_LOG(LogDataTableStreamliner, Warning, TEXT("Failed to save asset: %s"), *PackageFileName);
	}

	return bSaved;
}
