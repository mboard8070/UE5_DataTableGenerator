// Copyright Epic Games, Inc. All Rights Reserved.

#include "DataTableLLMParser.h"
#include "DataTableStreamlinerModule.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UnrealType.h"

UDataTableLLMParser::UDataTableLLMParser()
{
}

void UDataTableLLMParser::SetEndpoint(const FString& URL, int32 Port)
{
	EndpointURL = URL;
	EndpointPort = Port;
}

void UDataTableLLMParser::SetModel(const FString& InModelName)
{
	ModelName = InModelName;
}

// ============================================================================
// Connection
// ============================================================================

void UDataTableLLMParser::CheckConnection(FOnConnectionTestComplete OnComplete)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();

	Request->SetURL(FString::Printf(TEXT("%s:%d/api/tags"), *EndpointURL, EndpointPort));
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(5.0f);

	Request->OnProcessRequestComplete().BindLambda(
		[OnComplete](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bSuccess)
		{
			if (bSuccess && Resp.IsValid() && Resp->GetResponseCode() == 200)
			{
				OnComplete.ExecuteIfBound(true, TEXT(""));
			}
			else
			{
				OnComplete.ExecuteIfBound(false, TEXT("Could not connect to Ollama. Is it running?"));
			}
		});

	Request->ProcessRequest();
}

void UDataTableLLMParser::FetchAvailableModels(FOnModelsReceived OnComplete)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();

	Request->SetURL(FString::Printf(TEXT("%s:%d/api/tags"), *EndpointURL, EndpointPort));
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(10.0f);

	Request->OnProcessRequestComplete().BindLambda(
		[OnComplete](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bSuccess)
		{
			TArray<FString> ModelNames;

			if (bSuccess && Resp.IsValid() && Resp->GetResponseCode() == 200)
			{
				TSharedPtr<FJsonObject> JsonResponse;
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());

				if (FJsonSerializer::Deserialize(Reader, JsonResponse))
				{
					const TArray<TSharedPtr<FJsonValue>>* ModelsArray;
					if (JsonResponse->TryGetArrayField(TEXT("models"), ModelsArray))
					{
						for (const TSharedPtr<FJsonValue>& ModelValue : *ModelsArray)
						{
							TSharedPtr<FJsonObject> ModelObj = ModelValue->AsObject();
							if (ModelObj.IsValid())
							{
								FString Name = ModelObj->GetStringField(TEXT("name"));
								if (!Name.IsEmpty())
								{
									ModelNames.Add(Name);
								}
							}
						}
					}
				}
			}

			OnComplete.ExecuteIfBound(ModelNames);
		});

	Request->ProcessRequest();
}

// ============================================================================
// Struct Introspection
// ============================================================================

FString UDataTableLLMParser::PropertyToTypeString(const FProperty* Property)
{
	if (CastField<FFloatProperty>(Property) || CastField<FDoubleProperty>(Property))
	{
		return TEXT("Float");
	}
	if (CastField<FIntProperty>(Property) || CastField<FInt16Property>(Property) || CastField<FInt64Property>(Property))
	{
		return TEXT("Int32");
	}
	if (CastField<FBoolProperty>(Property))
	{
		return TEXT("Bool");
	}
	if (CastField<FStrProperty>(Property))
	{
		return TEXT("String");
	}
	if (CastField<FNameProperty>(Property))
	{
		return TEXT("Name");
	}
	if (CastField<FTextProperty>(Property))
	{
		return TEXT("Text");
	}
	if (const FStructProperty* StructProp = CastField<FStructProperty>(Property))
	{
		FName StructName = StructProp->Struct->GetFName();
		if (StructName == NAME_Vector || StructName == TEXT("Vector3d"))
		{
			return TEXT("Vector");
		}
		if (StructName == NAME_Rotator || StructName == TEXT("Rotator3d"))
		{
			return TEXT("Rotator");
		}
		if (StructName == TEXT("LinearColor"))
		{
			return TEXT("LinearColor");
		}
		if (StructName == TEXT("SoftObjectPath"))
		{
			return TEXT("SoftObjectPath");
		}
	}
	if (CastField<FSoftObjectProperty>(Property))
	{
		return TEXT("SoftObjectPath");
	}

	return TEXT("String");
}

FString UDataTableLLMParser::IntrospectStruct(const UScriptStruct* Struct)
{
	if (!Struct)
	{
		return TEXT("(no struct)");
	}

	FString Result;
	Result += FString::Printf(TEXT("Struct: %s\n"), *Struct->GetName());
	Result += TEXT("Columns:\n");

	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		const FProperty* Property = *It;
		FString TypeStr = PropertyToTypeString(Property);
		// Use authored name (clean display name) to avoid GUID-decorated names from UUserDefinedStruct
		FString PropName = Property->GetAuthoredName();
		if (PropName.IsEmpty())
		{
			PropName = Property->GetName();
		}
		Result += FString::Printf(TEXT("  - %s (%s)\n"), *PropName, *TypeStr);
	}

	return Result;
}

// ============================================================================
// Parsing
// ============================================================================

void UDataTableLLMParser::ParseWithExistingStruct(const FString& Description, const UScriptStruct* RowStruct, FOnDTParseComplete OnComplete)
{
	if (bParseInProgress)
	{
		OnComplete.ExecuteIfBound(false, TEXT("Parse already in progress"));
		return;
	}

	FString StructSchema = IntrospectStruct(RowStruct);
	FString Prompt = BuildModeAPrompt(Description, StructSchema);

	bParseInProgress = true;

	// Use a weak lambda wrapper to handle response and parse expecting rows-only
	TWeakObjectPtr<UDataTableLLMParser> WeakThis(this);
	FOnDTParseComplete WrappedCallback = FOnDTParseComplete::CreateLambda(
		[WeakThis, OnComplete](bool bSuccess, const FString& Error)
		{
			OnComplete.ExecuteIfBound(bSuccess, Error);
		});

	SendLLMRequest(Prompt, WrappedCallback);
}

void UDataTableLLMParser::ParseWithExistingStruct(const FString& Description, const UScriptStruct* RowStruct, const TArray<FName>& ExistingRowNames, FOnDTParseComplete OnComplete)
{
	if (bParseInProgress)
	{
		OnComplete.ExecuteIfBound(false, TEXT("Parse already in progress"));
		return;
	}

	FString StructSchema = IntrospectStruct(RowStruct);
	FString Prompt = BuildModeAPrompt(Description, StructSchema, ExistingRowNames);

	bParseInProgress = true;

	TWeakObjectPtr<UDataTableLLMParser> WeakThis(this);
	FOnDTParseComplete WrappedCallback = FOnDTParseComplete::CreateLambda(
		[WeakThis, OnComplete](bool bSuccess, const FString& Error)
		{
			OnComplete.ExecuteIfBound(bSuccess, Error);
		});

	SendLLMRequest(Prompt, WrappedCallback);
}

void UDataTableLLMParser::ParseWithAIStruct(const FString& Description, FOnDTParseComplete OnComplete)
{
	if (bParseInProgress)
	{
		OnComplete.ExecuteIfBound(false, TEXT("Parse already in progress"));
		return;
	}

	FString Prompt = BuildModeBPrompt(Description);

	bParseInProgress = true;
	SendLLMRequest(Prompt, OnComplete);
}

// ============================================================================
// Prompts
// ============================================================================

FString UDataTableLLMParser::BuildModeAPrompt(const FString& UserDescription, const FString& StructSchema, const TArray<FName>& ExistingRowNames) const
{
	FString Prompt;
	Prompt += TEXT("Generate DataTable rows as JSON. Output ONLY valid JSON.\n\n");
	Prompt += TEXT("STRUCT:\n");
	Prompt += StructSchema;
	Prompt += TEXT("\nFORMAT: {\"tableName\":\"X\",\"rows\":[{\"rowName\":\"Row_Name\",\"Col\":\"val\"}]}\n");
	Prompt += TEXT("All values are strings. Floats: \"25.0\", Ints: \"42\", Bools: \"true\"/\"false\".\n");
	Prompt += TEXT("Do NOT copy the example.\n");

	Prompt += TEXT("\nUSER: 3 office supplies\nStruct: ItemName (String), Price (Float)\n");
	Prompt += TEXT("ASSISTANT: {\"tableName\":\"OfficeSupplies\",\"rows\":[{\"rowName\":\"Row_Stapler\",\"ItemName\":\"Stapler\",\"Price\":\"12.0\"},{\"rowName\":\"Row_Notebook\",\"ItemName\":\"Notebook\",\"Price\":\"5.0\"},{\"rowName\":\"Row_Pen\",\"ItemName\":\"Ballpoint Pen\",\"Price\":\"2.0\"}]}\n\n");

	if (ExistingRowNames.Num() > 0)
	{
		FString RowList;
		for (int32 i = 0; i < ExistingRowNames.Num(); i++)
		{
			if (i > 0) RowList += TEXT(", ");
			RowList += ExistingRowNames[i].ToString();
		}
		Prompt += FString::Printf(TEXT("EXISTING ROWS (avoid these names): %s\n"), *RowList);
	}

	Prompt += FString::Printf(TEXT("USER: %s\nASSISTANT:"), *UserDescription);

	return Prompt;
}

FString UDataTableLLMParser::BuildModeBPrompt(const FString& UserDescription) const
{
	FString Prompt;
	Prompt += TEXT("Generate a DataTable schema and rows as JSON. Output ONLY valid JSON.\n\n");
	Prompt += TEXT("FORMAT: {\"tableName\":\"X\",\"columns\":[{\"name\":\"Col\",\"type\":\"String\"}],\"rows\":[{\"rowName\":\"Row_Name\",\"Col\":\"val\"}]}\n");
	Prompt += TEXT("TYPES: Float, Int32, Bool, String, Name, Text\n");
	Prompt += TEXT("All values are strings. Floats: \"25.0\", Ints: \"42\", Bools: \"true\"/\"false\".\n");
	Prompt += TEXT("PascalCase column names. Do NOT copy the example.\n\n");
	Prompt += TEXT("USER: 3 office supplies with name and price\n");
	Prompt += TEXT("ASSISTANT: {\"tableName\":\"OfficeSupplies\",\"columns\":[{\"name\":\"ItemName\",\"type\":\"String\"},{\"name\":\"Price\",\"type\":\"Float\"}],\"rows\":[{\"rowName\":\"Row_Stapler\",\"ItemName\":\"Stapler\",\"Price\":\"12.0\"},{\"rowName\":\"Row_Notebook\",\"ItemName\":\"Notebook\",\"Price\":\"5.0\"},{\"rowName\":\"Row_Pen\",\"ItemName\":\"Ballpoint Pen\",\"Price\":\"2.0\"}]}\n\n");
	Prompt += FString::Printf(TEXT("USER: %s\nASSISTANT:"), *UserDescription);

	return Prompt;
}

// ============================================================================
// HTTP
// ============================================================================

void UDataTableLLMParser::SendLLMRequest(const FString& Prompt, FOnDTParseComplete OnComplete)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();

	FString FullURL = FString::Printf(TEXT("%s:%d/api/generate"), *EndpointURL, EndpointPort);
	Request->SetURL(FullURL);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetTimeout(600.0f); // 10 minutes — large models generating many rows need time

	TSharedPtr<FJsonObject> RequestBody = MakeShareable(new FJsonObject());
	RequestBody->SetStringField(TEXT("model"), ModelName);
	RequestBody->SetStringField(TEXT("prompt"), Prompt);
	RequestBody->SetBoolField(TEXT("stream"), false);
	RequestBody->SetStringField(TEXT("format"), TEXT("json")); // Force valid JSON output grammar

	TSharedPtr<FJsonObject> Options = MakeShareable(new FJsonObject());
	Options->SetNumberField(TEXT("temperature"), 0.1);
	Options->SetNumberField(TEXT("top_p"), 0.9);
	Options->SetNumberField(TEXT("num_predict"), 4096); // Enough tokens for large schemas
	RequestBody->SetObjectField(TEXT("options"), Options);

	FString RequestString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&RequestString);
	FJsonSerializer::Serialize(RequestBody.ToSharedRef(), Writer);

	Request->SetContentAsString(RequestString);
	Request->OnProcessRequestComplete().BindUObject(this, &UDataTableLLMParser::OnHttpResponseReceived, OnComplete);

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Sending parse request to LLM at %s (model: %s, prompt length: %d)"),
		*FullURL, *ModelName, Prompt.Len());
	Request->ProcessRequest();
}

void UDataTableLLMParser::OnHttpResponseReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful, FOnDTParseComplete Callback)
{
	bParseInProgress = false;

	if (!bWasSuccessful || !Response.IsValid())
	{
		FString Error;
		if (!bWasSuccessful && Response.IsValid())
		{
			Error = FString::Printf(TEXT("HTTP request failed (status: %d). Possible timeout or connection issue."),
				Response->GetResponseCode());
		}
		else if (!Response.IsValid())
		{
			Error = TEXT("HTTP request failed — no response received. Possible timeout (try a smaller model or fewer rows).");
		}
		else
		{
			Error = TEXT("HTTP request failed. Is Ollama running?");
		}
		UE_LOG(LogDataTableStreamliner, Error, TEXT("%s"), *Error);
		Callback.ExecuteIfBound(false, Error);
		return;
	}

	if (Response->GetResponseCode() != 200)
	{
		FString Error = FString::Printf(TEXT("HTTP error: %d - %s"),
			Response->GetResponseCode(), *Response->GetContentAsString().Left(200));
		UE_LOG(LogDataTableStreamliner, Error, TEXT("%s"), *Error);
		Callback.ExecuteIfBound(false, Error);
		return;
	}

	// Parse Ollama response envelope
	TSharedPtr<FJsonObject> JsonResponse;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());

	if (!FJsonSerializer::Deserialize(Reader, JsonResponse))
	{
		Callback.ExecuteIfBound(false, TEXT("Failed to parse Ollama response JSON"));
		return;
	}

	FString ResponseText = JsonResponse->GetStringField(TEXT("response"));
	UE_LOG(LogDataTableStreamliner, Verbose, TEXT("LLM Response: %s"), *ResponseText);

	// Determine if we expect columns based on whether LastParsedSchema already has columns set
	// (Mode A won't have columns from LLM, Mode B will)
	bool bExpectColumns = true; // Will be adjusted by caller context in ParseJSONResponse

	FString ParseError;
	if (!ParseJSONResponse(ResponseText, bExpectColumns, ParseError))
	{
		UE_LOG(LogDataTableStreamliner, Error, TEXT("Failed to parse LLM output: %s"), *ParseError);
		Callback.ExecuteIfBound(false, ParseError);
		return;
	}

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Successfully parsed %d rows, %d columns from LLM response"),
		LastParsedSchema.Rows.Num(), LastParsedSchema.Columns.Num());

	Callback.ExecuteIfBound(true, TEXT(""));
}

// ============================================================================
// JSON Parsing
// ============================================================================

FString UDataTableLLMParser::SanitizeJSON(const FString& RawJSON)
{
	FString Result = RawJSON;

	// Remove trailing commas before } or ] (common LLM mistake)
	bool bChanged = true;
	while (bChanged)
	{
		bChanged = false;
		for (int32 i = 0; i < Result.Len() - 1; i++)
		{
			if (Result[i] == TEXT(','))
			{
				int32 j = i + 1;
				while (j < Result.Len() && FChar::IsWhitespace(Result[j]))
				{
					j++;
				}
				if (j < Result.Len() && (Result[j] == TEXT('}') || Result[j] == TEXT(']')))
				{
					Result.RemoveAt(i, 1);
					bChanged = true;
					break;
				}
			}
		}
	}

	// Fix missing { before "rowName" — common with small models
	// Pattern: },"rowName" should be },{"rowName"
	Result.ReplaceInline(TEXT("},\"rowName\""), TEXT("},{\"rowName\""));

	// Also fix the variant with whitespace: }, "rowName"
	Result.ReplaceInline(TEXT("}, \"rowName\""), TEXT("}, {\"rowName\""));

	// Replace single quotes with double quotes if no double quotes found
	// (some models output JSON with single quotes)
	if (!Result.Contains(TEXT("\"")))
	{
		Result.ReplaceInline(TEXT("'"), TEXT("\""));
	}

	return Result;
}

FString UDataTableLLMParser::ExtractJSONFromResponse(const FString& RawResponse)
{
	FString WorkingString = RawResponse;

	// Remove markdown code blocks if present
	if (WorkingString.Contains(TEXT("```json")))
	{
		int32 Start = WorkingString.Find(TEXT("```json"));
		int32 End = WorkingString.Find(TEXT("```"), ESearchCase::IgnoreCase, ESearchDir::FromStart, Start + 7);
		if (Start != INDEX_NONE && End != INDEX_NONE)
		{
			WorkingString = WorkingString.Mid(Start + 7, End - Start - 7);
		}
	}
	else if (WorkingString.Contains(TEXT("```")))
	{
		int32 Start = WorkingString.Find(TEXT("```"));
		int32 End = WorkingString.Find(TEXT("```"), ESearchCase::IgnoreCase, ESearchDir::FromStart, Start + 3);
		if (Start != INDEX_NONE && End != INDEX_NONE)
		{
			WorkingString = WorkingString.Mid(Start + 3, End - Start - 3);
		}
	}

	// Find matching braces using depth counting
	int32 StartIndex = WorkingString.Find(TEXT("{"));
	if (StartIndex == INDEX_NONE)
	{
		return FString();
	}

	int32 BraceCount = 0;
	int32 EndIndex = INDEX_NONE;
	bool bInsideString = false;
	TCHAR PrevChar = 0;
	for (int32 i = StartIndex; i < WorkingString.Len(); i++)
	{
		TCHAR c = WorkingString[i];
		if (c == TEXT('"') && PrevChar != TEXT('\\'))
		{
			bInsideString = !bInsideString;
		}
		else if (!bInsideString)
		{
			if (c == TEXT('{'))
			{
				BraceCount++;
			}
			else if (c == TEXT('}'))
			{
				BraceCount--;
				if (BraceCount == 0)
				{
					EndIndex = i;
					break;
				}
			}
		}
		PrevChar = c;
	}

	// If braces are unbalanced (truncated output), try closing them
	if (EndIndex == INDEX_NONE && BraceCount > 0)
	{
		// Take everything we have and close missing braces/brackets
		FString Partial = WorkingString.Mid(StartIndex);
		// Try to find the last complete row by looking for the last "}"
		int32 LastCloseBrace = Partial.Find(TEXT("}"), ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		if (LastCloseBrace > 0)
		{
			Partial = Partial.Left(LastCloseBrace + 1);
			// Close any remaining open brackets and braces
			int32 OpenBrackets = 0, OpenBraces = 0;
			bInsideString = false;
			PrevChar = 0;
			for (int32 i = 0; i < Partial.Len(); i++)
			{
				TCHAR ch = Partial[i];
				if (ch == TEXT('"') && PrevChar != TEXT('\\')) bInsideString = !bInsideString;
				else if (!bInsideString)
				{
					if (ch == TEXT('[')) OpenBrackets++;
					else if (ch == TEXT(']')) OpenBrackets--;
					else if (ch == TEXT('{')) OpenBraces++;
					else if (ch == TEXT('}')) OpenBraces--;
				}
				PrevChar = ch;
			}
			for (int32 i = 0; i < OpenBrackets; i++) Partial += TEXT("]");
			for (int32 i = 0; i < OpenBraces; i++) Partial += TEXT("}");
			UE_LOG(LogDataTableStreamliner, Warning, TEXT("JSON was truncated; attempted recovery by closing %d brackets and %d braces"), OpenBrackets, OpenBraces);
			return SanitizeJSON(Partial);
		}
		return FString();
	}

	if (EndIndex == INDEX_NONE)
	{
		return FString();
	}

	return SanitizeJSON(WorkingString.Mid(StartIndex, EndIndex - StartIndex + 1));
}

EDataTableColumnType UDataTableLLMParser::StringToColumnType(const FString& TypeStr)
{
	if (TypeStr.Equals(TEXT("Float"), ESearchCase::IgnoreCase)) return EDataTableColumnType::Float;
	if (TypeStr.Equals(TEXT("Int32"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("Int"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("Integer"), ESearchCase::IgnoreCase)) return EDataTableColumnType::Int32;
	if (TypeStr.Equals(TEXT("Bool"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("Boolean"), ESearchCase::IgnoreCase)) return EDataTableColumnType::Bool;
	if (TypeStr.Equals(TEXT("String"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("FString"), ESearchCase::IgnoreCase)) return EDataTableColumnType::String;
	if (TypeStr.Equals(TEXT("Name"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("FName"), ESearchCase::IgnoreCase)) return EDataTableColumnType::Name;
	if (TypeStr.Equals(TEXT("Text"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("FText"), ESearchCase::IgnoreCase)) return EDataTableColumnType::Text;
	if (TypeStr.Equals(TEXT("Vector"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("FVector"), ESearchCase::IgnoreCase)) return EDataTableColumnType::Vector;
	if (TypeStr.Equals(TEXT("Rotator"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("FRotator"), ESearchCase::IgnoreCase)) return EDataTableColumnType::Rotator;
	if (TypeStr.Equals(TEXT("LinearColor"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("FLinearColor"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("Color"), ESearchCase::IgnoreCase)) return EDataTableColumnType::LinearColor;
	if (TypeStr.Equals(TEXT("SoftObject"), ESearchCase::IgnoreCase) || TypeStr.Equals(TEXT("SoftObjectPath"), ESearchCase::IgnoreCase)) return EDataTableColumnType::SoftObject;

	return EDataTableColumnType::String; // default fallback
}

bool UDataTableLLMParser::ParseJSONResponse(const FString& JSONString, bool bExpectColumns, FString& OutError)
{
	FString CleanJSON = ExtractJSONFromResponse(JSONString);
	if (CleanJSON.IsEmpty())
	{
		OutError = TEXT("No valid JSON object found in LLM response");
		UE_LOG(LogDataTableStreamliner, Error, TEXT("Raw LLM response: %s"), *JSONString.Left(500));
		return false;
	}

	UE_LOG(LogDataTableStreamliner, Log, TEXT("Extracted JSON: %s"), *CleanJSON.Left(500));

	TSharedPtr<FJsonObject> JsonObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(CleanJSON);

	if (!FJsonSerializer::Deserialize(Reader, JsonObject))
	{
		OutError = FString::Printf(TEXT("Failed to parse JSON from LLM response. First 300 chars: %s"), *CleanJSON.Left(300));
		UE_LOG(LogDataTableStreamliner, Error, TEXT("JSON parse failure. Full extracted JSON: %s"), *CleanJSON);
		return false;
	}

	// Reset schema
	LastParsedSchema.Reset();

	// Parse table name
	LastParsedSchema.TableName = JsonObject->GetStringField(TEXT("tableName"));
	if (LastParsedSchema.TableName.IsEmpty())
	{
		LastParsedSchema.TableName = TEXT("GeneratedTable");
	}

	// Parse columns (Mode B only - Mode A gets columns from existing struct)
	const TArray<TSharedPtr<FJsonValue>>* ColumnsArray;
	if (JsonObject->TryGetArrayField(TEXT("columns"), ColumnsArray))
	{
		for (const TSharedPtr<FJsonValue>& ColValue : *ColumnsArray)
		{
			TSharedPtr<FJsonObject> ColObj = ColValue->AsObject();
			if (!ColObj.IsValid()) continue;

			FString ColName = ColObj->GetStringField(TEXT("name"));
			FString ColTypeStr = ColObj->GetStringField(TEXT("type"));
			FString DefaultVal;
			ColObj->TryGetStringField(TEXT("default"), DefaultVal);

			if (!ColName.IsEmpty())
			{
				EDataTableColumnType ColType = StringToColumnType(ColTypeStr);
				LastParsedSchema.Columns.Add(FDataTableColumnDefinition(ColName, ColType, DefaultVal));
			}
		}
	}

	// Parse rows
	const TArray<TSharedPtr<FJsonValue>>* RowsArray;
	if (!JsonObject->TryGetArrayField(TEXT("rows"), RowsArray))
	{
		OutError = TEXT("No 'rows' array found in JSON response");
		return false;
	}

	for (const TSharedPtr<FJsonValue>& RowValue : *RowsArray)
	{
		TSharedPtr<FJsonObject> RowObj = RowValue->AsObject();
		if (!RowObj.IsValid()) continue;

		FDataTableRowData RowData;
		RowData.RowName = RowObj->GetStringField(TEXT("rowName"));
		if (RowData.RowName.IsEmpty())
		{
			RowData.RowName = FString::Printf(TEXT("Row_%d"), LastParsedSchema.Rows.Num());
		}

		// Determine source of column values:
		// - Nested format: {"rowName":"X","values":{"Col":"val"}}
		// - Flat format:   {"rowName":"X","Col":"val"}
		const TSharedPtr<FJsonObject>* ValuesObj;
		TSharedPtr<FJsonObject> SourceObj;
		if (RowObj->TryGetObjectField(TEXT("values"), ValuesObj))
		{
			SourceObj = *ValuesObj;
		}
		else
		{
			// Flat format — all fields except "rowName" are column values
			SourceObj = RowObj;
		}

		for (const auto& Pair : SourceObj->Values)
		{
			// Skip the rowName field in flat format
			if (Pair.Key == TEXT("rowName")) continue;

			FString Value;
			if (Pair.Value->Type == EJson::String)
			{
				Value = Pair.Value->AsString();
			}
			else if (Pair.Value->Type == EJson::Number)
			{
				Value = FString::SanitizeFloat(Pair.Value->AsNumber());
			}
			else if (Pair.Value->Type == EJson::Boolean)
			{
				Value = Pair.Value->AsBool() ? TEXT("true") : TEXT("false");
			}
			else
			{
				TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&Value);
				FJsonSerializer::Serialize(Pair.Value.ToSharedRef(), TEXT(""), JsonWriter);
			}

			RowData.ColumnValues.Add(Pair.Key, Value);
		}

		LastParsedSchema.Rows.Add(RowData);
	}

	if (LastParsedSchema.Rows.Num() == 0)
	{
		OutError = TEXT("No rows were parsed from the LLM response");
		return false;
	}

	return true;
}
