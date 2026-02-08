// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DataTableColumnDefinition.h"
#include "Interfaces/IHttpRequest.h"
#include "DataTableLLMParser.generated.h"

DECLARE_DELEGATE_TwoParams(FOnDTParseComplete, bool /*bSuccess*/, const FString& /*ErrorMessage*/);
DECLARE_DELEGATE_TwoParams(FOnConnectionTestComplete, bool /*bSuccess*/, const FString& /*ErrorMessage*/);
DECLARE_DELEGATE_OneParam(FOnModelsReceived, const TArray<FString>& /*ModelNames*/);

/**
 * Handles communication with a local Ollama LLM to parse natural language
 * descriptions into DataTable schemas and row data
 */
UCLASS()
class DATATABLESTREAMLINER_API UDataTableLLMParser : public UObject
{
	GENERATED_BODY()

public:
	UDataTableLLMParser();

	// Configuration

	void SetEndpoint(const FString& URL, int32 Port = 11434);
	void SetModel(const FString& ModelName);

	FString GetEndpointURL() const { return EndpointURL; }
	int32 GetEndpointPort() const { return EndpointPort; }
	FString GetModelName() const { return ModelName; }

	// Connection

	void CheckConnection(FOnConnectionTestComplete OnComplete);
	void FetchAvailableModels(FOnModelsReceived OnComplete);

	// Struct Introspection

	/** Iterate FProperty fields on a UScriptStruct, returning a human-readable column schema */
	static FString IntrospectStruct(const UScriptStruct* Struct);

	// Parsing

	/** Mode A: Parse description using an existing struct's schema */
	void ParseWithExistingStruct(const FString& Description, const UScriptStruct* RowStruct, FOnDTParseComplete OnComplete);

	/** Mode A with append context: includes existing row names so the LLM avoids duplicates */
	void ParseWithExistingStruct(const FString& Description, const UScriptStruct* RowStruct, const TArray<FName>& ExistingRowNames, FOnDTParseComplete OnComplete);

	/** Mode B: Parse description letting the AI define columns and rows */
	void ParseWithAIStruct(const FString& Description, FOnDTParseComplete OnComplete);

	bool IsParseInProgress() const { return bParseInProgress; }

	/** Get the last parsed schema */
	const FParsedDataTableSchema& GetLastParsedSchema() const { return LastParsedSchema; }

private:
	/** Build prompt for Mode A (existing struct), optionally with existing row names for append mode */
	FString BuildModeAPrompt(const FString& UserDescription, const FString& StructSchema, const TArray<FName>& ExistingRowNames = TArray<FName>()) const;

	/** Build prompt for Mode B (AI-defined schema) */
	FString BuildModeBPrompt(const FString& UserDescription) const;

	/** Send request to Ollama */
	void SendLLMRequest(const FString& Prompt, FOnDTParseComplete OnComplete);

	/** Handle HTTP response */
	void OnHttpResponseReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful, FOnDTParseComplete Callback);

	/** Parse the JSON response from the LLM into FParsedDataTableSchema */
	bool ParseJSONResponse(const FString& JSONString, bool bExpectColumns, FString& OutError);

	/** Sanitize JSON (remove trailing commas, fix quotes) */
	static FString SanitizeJSON(const FString& RawJSON);

	/** Extract clean JSON from LLM output (strip markdown, brace-depth matching) */
	static FString ExtractJSONFromResponse(const FString& RawResponse);

	/** Map a type string from LLM to EDataTableColumnType */
	static EDataTableColumnType StringToColumnType(const FString& TypeStr);

	/** Map an FProperty subtype to a type string for prompts */
	static FString PropertyToTypeString(const FProperty* Property);

	UPROPERTY()
	FString EndpointURL = TEXT("http://localhost");

	UPROPERTY()
	int32 EndpointPort = 11434;

	UPROPERTY()
	FString ModelName = TEXT("llama3.2:3b-instruct-q3_k_m");

	FParsedDataTableSchema LastParsedSchema;

	bool bParseInProgress = false;
};
