// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DataTableColumnDefinition.generated.h"

/**
 * Supported column types for AI-generated DataTable schemas
 */
UENUM(BlueprintType)
enum class EDataTableColumnType : uint8
{
	Float		UMETA(DisplayName = "Float"),
	Int32		UMETA(DisplayName = "Int32"),
	Bool		UMETA(DisplayName = "Bool"),
	String		UMETA(DisplayName = "String"),
	Name		UMETA(DisplayName = "Name"),
	Text		UMETA(DisplayName = "Text"),
	Vector		UMETA(DisplayName = "Vector"),
	Rotator		UMETA(DisplayName = "Rotator"),
	LinearColor	UMETA(DisplayName = "LinearColor"),
	SoftObject	UMETA(DisplayName = "SoftObjectPath")
};

/**
 * Definition of a single column in a DataTable schema
 */
USTRUCT(BlueprintType)
struct FDataTableColumnDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	FString ColumnName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	EDataTableColumnType ColumnType = EDataTableColumnType::String;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	FString DefaultValue;

	FDataTableColumnDefinition() = default;

	FDataTableColumnDefinition(const FString& InName, EDataTableColumnType InType, const FString& InDefault = TEXT(""))
		: ColumnName(InName)
		, ColumnType(InType)
		, DefaultValue(InDefault)
	{
	}
};

/**
 * A single row of data with named column values (all as strings)
 */
USTRUCT(BlueprintType)
struct FDataTableRowData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	FString RowName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	TMap<FString, FString> ColumnValues;
};

/**
 * Complete parsed schema from LLM output: table name, column definitions, and row data
 */
USTRUCT(BlueprintType)
struct FParsedDataTableSchema
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	FString TableName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	TArray<FDataTableColumnDefinition> Columns;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DataTable")
	TArray<FDataTableRowData> Rows;

	void Reset()
	{
		TableName.Empty();
		Columns.Empty();
		Rows.Empty();
	}

	bool IsValid() const
	{
		return !TableName.IsEmpty() && Rows.Num() > 0;
	}
};
