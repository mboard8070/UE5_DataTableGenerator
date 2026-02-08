// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/SHeaderRow.h"
#include "DataTableColumnDefinition.h"

class UDataTable;
class UDataTableLLMParser;
class UDataTableAssetGenerator;
class UDataTableStreamlinerManager;
struct FRowConflictInfo;

/**
 * Represents a single row in the preview list view
 */
struct FPreviewRow
{
	FString RowName;
	TMap<FString, FString> Values;
};

/**
 * Pure Slate widget for the DataTable Streamliner tool
 * Registered as a nomad tab via FGlobalTabmanager
 */
class SDataTableStreamlinerWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDataTableStreamlinerWidget) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SDataTableStreamlinerWidget();

private:
	// ==================== UI Construction ====================

	TSharedRef<SWidget> BuildLLMSettingsSection();
	TSharedRef<SWidget> BuildStructPickerSection();
	TSharedRef<SWidget> BuildDescriptionSection();
	TSharedRef<SWidget> BuildOutputSettingsSection();
	TSharedRef<SWidget> BuildActionButtonsSection();
	TSharedRef<SWidget> BuildPreviewSection();
	TSharedRef<SWidget> BuildStatusBar();

	// ==================== Event Handlers ====================

	FReply OnTestConnectionClicked();
	FReply OnRefreshModelsClicked();
	FReply OnParseClicked();
	FReply OnGenerateClicked();
	FReply OnClearPreviewClicked();

	// ==================== Struct Picker ====================

	void PopulateStructList();
	TSharedRef<SWidget> OnGenerateStructComboItem(TSharedPtr<FString> InItem);
	void OnStructSelectionChanged(TSharedPtr<FString> NewValue, ESelectInfo::Type SelectInfo);
	FText GetSelectedStructText() const;

	// ==================== Model Picker ====================

	TSharedRef<SWidget> OnGenerateModelComboItem(TSharedPtr<FString> InItem);
	void OnModelSelectionChanged(TSharedPtr<FString> NewValue, ESelectInfo::Type SelectInfo);
	FText GetSelectedModelText() const;

	// ==================== Preview ====================

	TSharedRef<ITableRow> OnGeneratePreviewRow(TSharedPtr<FPreviewRow> InRow, const TSharedRef<STableViewBase>& OwnerTable);
	void RebuildPreviewColumns();
	void PopulatePreviewFromSchema(const FParsedDataTableSchema& Schema);
	void ClearPreview();

	// ==================== Status ====================

	void SetStatus(const FString& Text, FLinearColor Color = FLinearColor::White);

	// ==================== LLM Callbacks ====================

	void OnConnectionTestResult(bool bSuccess, const FString& Error);
	void OnModelsReceived(const TArray<FString>& ModelNames);
	void OnParseComplete(bool bSuccess, const FString& Error);

	// ==================== Append Mode ====================

	void OnAppendModeChanged(ECheckBoxState NewState);
	void OnBrowseDataTableClicked();
	void OnDataTableSelected(const FAssetData& AssetData);
	void ShowConflictDialog(const FRowConflictInfo& Conflicts, const FParsedDataTableSchema& Schema);
	void ExecuteAppend(bool bOverwriteConflicts);
	void ExecuteGenerateSeparate();

	// ==================== Helpers ====================

	const UScriptStruct* FindSelectedStruct() const;
	UDataTableStreamlinerManager* GetManager() const;

	// ==================== State ====================

	/** Prevent GC via AddToRoot/RemoveFromRoot in Construct/destructor */
	UDataTableLLMParser* LLMParser = nullptr;
	UDataTableAssetGenerator* AssetGenerator = nullptr;

	// LLM settings
	FString EndpointURL = TEXT("http://localhost");
	int32 EndpointPort = 11434;
	FString SelectedModel;

	// Struct picker
	TArray<TSharedPtr<FString>> StructOptions;
	TSharedPtr<FString> SelectedStructOption;
	static const FString AISchemaOption;

	// Model picker
	TArray<TSharedPtr<FString>> ModelOptions;
	TSharedPtr<FString> SelectedModelOption;
	TSharedPtr<SComboBox<TSharedPtr<FString>>> ModelComboBox;

	// Output settings
	FString OutputTableName = TEXT("Generated");
	FString OutputPath = TEXT("/Game/DataTables");

	// Append mode
	bool bAppendMode = false;
	TWeakObjectPtr<UDataTable> SelectedDataTable;
	TSharedPtr<SEditableTextBox> DataTablePathInput;
	TSharedPtr<SWidget> AppendDataTableRow;
	TSharedPtr<SWidget> TableNameRow;
	TSharedPtr<SWidget> OutputPathRow;

	// Preview data
	TArray<TSharedPtr<FPreviewRow>> PreviewRows;
	TArray<FString> PreviewColumnNames;
	TSharedPtr<SHeaderRow> PreviewHeaderRow;
	TSharedPtr<SListView<TSharedPtr<FPreviewRow>>> PreviewListView;

	// Status
	TSharedPtr<STextBlock> StatusTextBlock;

	// Description
	TSharedPtr<SMultiLineEditableTextBox> DescriptionTextBox;

	// Port input
	TSharedPtr<SEditableTextBox> PortInput;
	TSharedPtr<SEditableTextBox> EndpointInput;
	TSharedPtr<SEditableTextBox> TableNameInput;
	TSharedPtr<SEditableTextBox> OutputPathInput;
};
