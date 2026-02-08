// Copyright Epic Games, Inc. All Rights Reserved.

#include "SDataTableStreamlinerWidget.h"
#include "DataTableLLMParser.h"
#include "DataTableAssetGenerator.h"
#include "DataTableStreamlinerManager.h"
#include "DataTableStreamlinerModule.h"

#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/SHeaderRow.h"

#include "Engine/UserDefinedStruct.h"
#include "Engine/DataTable.h"
#include "UObject/UObjectIterator.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Editor.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SCheckBox.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "SDataTableStreamlinerWidget"

const FString SDataTableStreamlinerWidget::AISchemaOption = TEXT("[Let AI Define Schema]");

// ============================================================================
// Construction / Destruction
// ============================================================================

SDataTableStreamlinerWidget::~SDataTableStreamlinerWidget()
{
	if (LLMParser && LLMParser->IsRooted())
	{
		LLMParser->RemoveFromRoot();
	}
	if (AssetGenerator && AssetGenerator->IsRooted())
	{
		AssetGenerator->RemoveFromRoot();
	}
}

void SDataTableStreamlinerWidget::Construct(const FArguments& InArgs)
{
	// Create core objects
	LLMParser = NewObject<UDataTableLLMParser>();
	LLMParser->AddToRoot(); // prevent GC
	AssetGenerator = NewObject<UDataTableAssetGenerator>();
	AssetGenerator->AddToRoot();

	// Load saved settings
	if (UDataTableStreamlinerManager* Manager = GetManager())
	{
		const FDataTableStreamlinerConfiguration& Config = Manager->GetCurrentConfiguration();
		EndpointURL = Config.LLMEndpointURL;
		EndpointPort = Config.LLMEndpointPort;
		SelectedModel = Config.LLMModelName;
		OutputPath = Config.OutputPath;
		OutputTableName = Config.TableName;
		bAppendMode = Config.bAppendToExisting;

		// Restore selected DataTable if path is set
		if (!Config.ExistingDataTablePath.IsEmpty())
		{
			UDataTable* LoadedDT = LoadObject<UDataTable>(nullptr, *Config.ExistingDataTablePath);
			if (LoadedDT)
			{
				SelectedDataTable = LoadedDT;
			}
		}

		LLMParser->SetEndpoint(EndpointURL, EndpointPort);
		LLMParser->SetModel(SelectedModel);
	}

	// Initialize model list with the current model
	if (!SelectedModel.IsEmpty())
	{
		SelectedModelOption = MakeShared<FString>(SelectedModel);
		ModelOptions.Add(SelectedModelOption);
	}

	// Build struct picker options
	PopulateStructList();

	// Build the header row for preview
	PreviewHeaderRow = SNew(SHeaderRow);

	ChildSlot
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot()
		.Padding(8.0f)
		[
			SNew(SVerticalBox)

			// Title
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 8)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("Title", "DataTable Streamliner"))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 4)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("Subtitle", "Generate DataTables from natural language using a local Ollama LLM"))
				.ColorAndOpacity(FSlateColor(FLinearColor(0.5f, 0.5f, 0.5f)))
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4, 0, 4)
			[
				SNew(SSeparator)
			]

			// LLM Settings
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4)
			[
				BuildLLMSettingsSection()
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4, 0, 4)
			[
				SNew(SSeparator)
			]

			// Struct Picker
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4)
			[
				BuildStructPickerSection()
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4, 0, 4)
			[
				SNew(SSeparator)
			]

			// Description
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4)
			[
				BuildDescriptionSection()
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4, 0, 4)
			[
				SNew(SSeparator)
			]

			// Output Settings
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4)
			[
				BuildOutputSettingsSection()
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4, 0, 4)
			[
				SNew(SSeparator)
			]

			// Action Buttons
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4)
			[
				BuildActionButtonsSection()
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4, 0, 4)
			[
				SNew(SSeparator)
			]

			// Preview Panel
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			.Padding(0, 4)
			[
				BuildPreviewSection()
			]

			// Status Bar
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 4)
			[
				BuildStatusBar()
			]
		]
	];

	SetStatus(TEXT("Ready. Configure LLM settings and enter a description to get started."));
}

// ============================================================================
// UI Section Builders
// ============================================================================

TSharedRef<SWidget> SDataTableStreamlinerWidget::BuildLLMSettingsSection()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 0, 0, 4)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("LLMSettings", "LLM Settings"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
		]

		// Endpoint URL
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0, 0, 8, 0)
			[
				SNew(SBox)
				.WidthOverride(100)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("Endpoint", "Endpoint URL"))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			[
				SAssignNew(EndpointInput, SEditableTextBox)
				.Text(FText::FromString(EndpointURL))
				.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type)
				{
					EndpointURL = NewText.ToString();
					LLMParser->SetEndpoint(EndpointURL, EndpointPort);
				})
			]
		]

		// Port
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0, 0, 8, 0)
			[
				SNew(SBox)
				.WidthOverride(100)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("Port", "Port"))
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SBox)
				.WidthOverride(80)
				[
					SAssignNew(PortInput, SEditableTextBox)
					.Text(FText::AsNumber(EndpointPort))
					.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type)
					{
						EndpointPort = FCString::Atoi(*NewText.ToString());
						LLMParser->SetEndpoint(EndpointURL, EndpointPort);
					})
				]
			]
		]

		// Model Picker
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0, 0, 8, 0)
			[
				SNew(SBox)
				.WidthOverride(100)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("Model", "Model"))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			[
				SAssignNew(ModelComboBox, SComboBox<TSharedPtr<FString>>)
				.OptionsSource(&ModelOptions)
				.OnSelectionChanged(this, &SDataTableStreamlinerWidget::OnModelSelectionChanged)
				.OnGenerateWidget(this, &SDataTableStreamlinerWidget::OnGenerateModelComboItem)
				.InitiallySelectedItem(SelectedModelOption)
				[
					SNew(STextBlock)
					.Text(this, &SDataTableStreamlinerWidget::GetSelectedModelText)
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(4, 0, 0, 0)
			[
				SNew(SButton)
				.Text(LOCTEXT("RefreshModels", "Refresh"))
				.OnClicked(this, &SDataTableStreamlinerWidget::OnRefreshModelsClicked)
			]
		]

		// Test Connection button
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 4)
		[
			SNew(SButton)
			.Text(LOCTEXT("TestConnection", "Test Connection"))
			.OnClicked(this, &SDataTableStreamlinerWidget::OnTestConnectionClicked)
			.HAlign(HAlign_Center)
		];
}

TSharedRef<SWidget> SDataTableStreamlinerWidget::BuildStructPickerSection()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 0, 0, 4)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("StructPicker", "Row Struct"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0, 0, 8, 0)
			[
				SNew(SBox)
				.WidthOverride(100)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("Struct", "Struct"))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			[
				SNew(SComboBox<TSharedPtr<FString>>)
				.OptionsSource(&StructOptions)
				.OnSelectionChanged(this, &SDataTableStreamlinerWidget::OnStructSelectionChanged)
				.OnGenerateWidget(this, &SDataTableStreamlinerWidget::OnGenerateStructComboItem)
				.InitiallySelectedItem(SelectedStructOption)
				[
					SNew(STextBlock)
					.Text(this, &SDataTableStreamlinerWidget::GetSelectedStructText)
				]
			]
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("StructHint", "Select an existing FTableRowBase struct, or let the AI define the schema"))
			.ColorAndOpacity(FSlateColor(FLinearColor(0.5f, 0.5f, 0.5f)))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
		];
}

TSharedRef<SWidget> SDataTableStreamlinerWidget::BuildDescriptionSection()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 0, 0, 4)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("Description", "Description"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SBox)
			.MinDesiredHeight(100)
			.MaxDesiredHeight(200)
			[
				SAssignNew(DescriptionTextBox, SMultiLineEditableTextBox)
				.HintText(LOCTEXT("DescHint", "Describe the data you want to generate...\ne.g. \"5 medieval weapons with damage, weight, and rarity\""))
				.AutoWrapText(true)
			]
		];
}

TSharedRef<SWidget> SDataTableStreamlinerWidget::BuildOutputSettingsSection()
{
	// Build the Append DataTable row (visible when append mode is on)
	SAssignNew(AppendDataTableRow, SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0, 0, 8, 0)
		[
			SNew(SBox)
			.WidthOverride(100)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ExistingDT", "DataTable"))
			]
		]
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		[
			SAssignNew(DataTablePathInput, SEditableTextBox)
			.Text_Lambda([this]()
			{
				if (SelectedDataTable.IsValid())
				{
					return FText::FromString(SelectedDataTable->GetPathName());
				}
				return FText::FromString(TEXT("None"));
			})
			.IsReadOnly(true)
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(4, 0, 0, 0)
		[
			SNew(SButton)
			.Text(LOCTEXT("BrowseDT", "Browse..."))
			.OnClicked_Lambda([this]()
			{
				OnBrowseDataTableClicked();
				return FReply::Handled();
			})
		];

	// Build the Table Name row (visible when append mode is off)
	SAssignNew(TableNameRow, SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0, 0, 8, 0)
		[
			SNew(SBox)
			.WidthOverride(100)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("TableName", "Table Name"))
			]
		]
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		[
			SAssignNew(TableNameInput, SEditableTextBox)
			.Text(FText::FromString(OutputTableName))
			.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type)
			{
				OutputTableName = NewText.ToString();
			})
		];

	// Build the Output Path row (visible when append mode is off)
	SAssignNew(OutputPathRow, SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0, 0, 8, 0)
		[
			SNew(SBox)
			.WidthOverride(100)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("OutputPath", "Output Path"))
			]
		]
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		[
			SAssignNew(OutputPathInput, SEditableTextBox)
			.Text(FText::FromString(OutputPath))
			.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type)
			{
				OutputPath = NewText.ToString();
			})
		];

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 0, 0, 4)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("OutputSettings", "Output Settings"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
		]

		// Append to Existing checkbox
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SCheckBox)
				.IsChecked(bAppendMode ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
				.OnCheckStateChanged(this, &SDataTableStreamlinerWidget::OnAppendModeChanged)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(4, 0, 0, 0)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("AppendMode", "Append to Existing DataTable"))
			]
		]

		// Existing DataTable picker (visible when append mode on)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return bAppendMode ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				AppendDataTableRow.ToSharedRef()
			]
		]

		// Table Name (visible when append mode off)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return bAppendMode ? EVisibility::Collapsed : EVisibility::Visible; })
			[
				TableNameRow.ToSharedRef()
			]
		]

		// Output Path (visible when append mode off)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 2)
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return bAppendMode ? EVisibility::Collapsed : EVisibility::Visible; })
			[
				OutputPathRow.ToSharedRef()
			]
		];
}

TSharedRef<SWidget> SDataTableStreamlinerWidget::BuildActionButtonsSection()
{
	return SNew(SHorizontalBox)

		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		.Padding(0, 0, 4, 0)
		[
			SNew(SButton)
			.Text(LOCTEXT("Parse", "Parse (Send to LLM)"))
			.OnClicked(this, &SDataTableStreamlinerWidget::OnParseClicked)
			.HAlign(HAlign_Center)
			.IsEnabled_Lambda([this]() { return !LLMParser->IsParseInProgress(); })
		]

		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		.Padding(4, 0, 4, 0)
		[
			SNew(SButton)
			.Text(LOCTEXT("Generate", "Generate Assets"))
			.OnClicked(this, &SDataTableStreamlinerWidget::OnGenerateClicked)
			.HAlign(HAlign_Center)
			.IsEnabled_Lambda([this]() { return PreviewRows.Num() > 0; })
		]

		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(4, 0, 0, 0)
		[
			SNew(SButton)
			.Text(LOCTEXT("ClearPreview", "Clear"))
			.OnClicked(this, &SDataTableStreamlinerWidget::OnClearPreviewClicked)
			.HAlign(HAlign_Center)
		];
}

TSharedRef<SWidget> SDataTableStreamlinerWidget::BuildPreviewSection()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0, 0, 0, 4)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("Preview", "Preview"))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
		]

		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			SNew(SBox)
			.MinDesiredHeight(200)
			[
				SAssignNew(PreviewListView, SListView<TSharedPtr<FPreviewRow>>)
				.ListItemsSource(&PreviewRows)
				.OnGenerateRow(this, &SDataTableStreamlinerWidget::OnGeneratePreviewRow)
				.HeaderRow(PreviewHeaderRow)
				.SelectionMode(ESelectionMode::None)
			]
		];
}

TSharedRef<SWidget> SDataTableStreamlinerWidget::BuildStatusBar()
{
	return SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(FMargin(6, 4))
		[
			SAssignNew(StatusTextBlock, STextBlock)
			.Text(LOCTEXT("StatusReady", "Ready"))
		];
}

// ============================================================================
// Struct Picker
// ============================================================================

void SDataTableStreamlinerWidget::PopulateStructList()
{
	StructOptions.Empty();

	// First option: let AI define schema
	TSharedPtr<FString> AIOption = MakeShared<FString>(AISchemaOption);
	StructOptions.Add(AIOption);
	SelectedStructOption = AIOption; // default to Mode B

	// Find all C++ structs deriving from FTableRowBase
	for (TObjectIterator<UScriptStruct> It; It; ++It)
	{
		UScriptStruct* Struct = *It;
		if (Struct->IsChildOf(FTableRowBase::StaticStruct()) && Struct != FTableRowBase::StaticStruct())
		{
			StructOptions.Add(MakeShared<FString>(Struct->GetPathName()));
		}
	}

	// Find UUserDefinedStruct assets from the asset registry
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	TArray<FAssetData> StructAssets;
	AssetRegistryModule.Get().GetAssetsByClass(FTopLevelAssetPath(TEXT("/Script/Engine"), TEXT("UserDefinedStruct")), StructAssets);

	for (const FAssetData& AssetData : StructAssets)
	{
		StructOptions.Add(MakeShared<FString>(AssetData.GetObjectPathString()));
	}
}

TSharedRef<SWidget> SDataTableStreamlinerWidget::OnGenerateStructComboItem(TSharedPtr<FString> InItem)
{
	FString DisplayName = *InItem;
	// Shorten paths: just show the asset name for long paths
	if (DisplayName.Contains(TEXT("/")))
	{
		DisplayName = FPaths::GetBaseFilename(DisplayName);
	}

	return SNew(STextBlock).Text(FText::FromString(DisplayName));
}

void SDataTableStreamlinerWidget::OnStructSelectionChanged(TSharedPtr<FString> NewValue, ESelectInfo::Type SelectInfo)
{
	SelectedStructOption = NewValue;
}

FText SDataTableStreamlinerWidget::GetSelectedStructText() const
{
	if (SelectedStructOption.IsValid())
	{
		FString DisplayName = *SelectedStructOption;
		if (DisplayName.Contains(TEXT("/")))
		{
			DisplayName = FPaths::GetBaseFilename(DisplayName);
		}
		return FText::FromString(DisplayName);
	}
	return LOCTEXT("NoStruct", "Select struct...");
}

// ============================================================================
// Model Picker
// ============================================================================

TSharedRef<SWidget> SDataTableStreamlinerWidget::OnGenerateModelComboItem(TSharedPtr<FString> InItem)
{
	return SNew(STextBlock).Text(FText::FromString(*InItem));
}

void SDataTableStreamlinerWidget::OnModelSelectionChanged(TSharedPtr<FString> NewValue, ESelectInfo::Type SelectInfo)
{
	SelectedModelOption = NewValue;
	if (NewValue.IsValid())
	{
		SelectedModel = *NewValue;
		LLMParser->SetModel(SelectedModel);
	}
}

FText SDataTableStreamlinerWidget::GetSelectedModelText() const
{
	if (SelectedModelOption.IsValid())
	{
		return FText::FromString(*SelectedModelOption);
	}
	return LOCTEXT("NoModel", "Select model...");
}

// ============================================================================
// Preview
// ============================================================================

TSharedRef<ITableRow> SDataTableStreamlinerWidget::OnGeneratePreviewRow(
	TSharedPtr<FPreviewRow> InRow,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	TSharedRef<SHorizontalBox> RowBox = SNew(SHorizontalBox);

	// Row name column
	RowBox->AddSlot()
		.AutoWidth()
		.Padding(4, 2)
		[
			SNew(SBox)
			.WidthOverride(120)
			[
				SNew(STextBlock)
				.Text(FText::FromString(InRow->RowName))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
			]
		];

	// Data columns
	for (const FString& ColName : PreviewColumnNames)
	{
		const FString* Value = InRow->Values.Find(ColName);
		FString DisplayValue = Value ? *Value : TEXT("-");

		RowBox->AddSlot()
			.FillWidth(1.0f)
			.Padding(4, 2)
			[
				SNew(STextBlock)
				.Text(FText::FromString(DisplayValue))
			];
	}

	return SNew(STableRow<TSharedPtr<FPreviewRow>>, OwnerTable)
		[
			RowBox
		];
}

void SDataTableStreamlinerWidget::RebuildPreviewColumns()
{
	if (!PreviewHeaderRow.IsValid()) return;

	// Clear existing columns
	PreviewHeaderRow->ClearColumns();

	// Row name column
	PreviewHeaderRow->AddColumn(
		SHeaderRow::Column(TEXT("RowName"))
		.DefaultLabel(LOCTEXT("RowNameCol", "Row Name"))
		.FixedWidth(120)
	);

	// Data columns
	for (const FString& ColName : PreviewColumnNames)
	{
		PreviewHeaderRow->AddColumn(
			SHeaderRow::Column(FName(*ColName))
			.DefaultLabel(FText::FromString(ColName))
			.FillWidth(1.0f)
		);
	}
}

void SDataTableStreamlinerWidget::PopulatePreviewFromSchema(const FParsedDataTableSchema& Schema)
{
	ClearPreview();

	// Build column names - from schema columns (Mode B) or from row data keys (Mode A)
	if (Schema.Columns.Num() > 0)
	{
		for (const FDataTableColumnDefinition& Col : Schema.Columns)
		{
			PreviewColumnNames.Add(Col.ColumnName);
		}
	}
	else if (Schema.Rows.Num() > 0)
	{
		// Infer columns from the first row's keys
		for (const auto& Pair : Schema.Rows[0].ColumnValues)
		{
			PreviewColumnNames.Add(Pair.Key);
		}
	}

	// Build preview rows
	for (const FDataTableRowData& RowData : Schema.Rows)
	{
		TSharedPtr<FPreviewRow> Row = MakeShared<FPreviewRow>();
		Row->RowName = RowData.RowName;
		Row->Values = RowData.ColumnValues;
		PreviewRows.Add(Row);
	}

	RebuildPreviewColumns();

	if (PreviewListView.IsValid())
	{
		PreviewListView->RequestListRefresh();
	}
}

void SDataTableStreamlinerWidget::ClearPreview()
{
	PreviewRows.Empty();
	PreviewColumnNames.Empty();

	if (PreviewHeaderRow.IsValid())
	{
		PreviewHeaderRow->ClearColumns();
	}

	if (PreviewListView.IsValid())
	{
		PreviewListView->RequestListRefresh();
	}
}

// ============================================================================
// Status
// ============================================================================

void SDataTableStreamlinerWidget::SetStatus(const FString& Text, FLinearColor Color)
{
	if (StatusTextBlock.IsValid())
	{
		StatusTextBlock->SetText(FText::FromString(Text));
		StatusTextBlock->SetColorAndOpacity(FSlateColor(Color));
	}
}

// ============================================================================
// Event Handlers
// ============================================================================

FReply SDataTableStreamlinerWidget::OnTestConnectionClicked()
{
	SetStatus(TEXT("Testing connection..."), FLinearColor::Yellow);

	LLMParser->SetEndpoint(EndpointURL, EndpointPort);

	TWeakPtr<SDataTableStreamlinerWidget> WeakSelf = SharedThis(this);
	LLMParser->CheckConnection(FOnConnectionTestComplete::CreateLambda(
		[WeakSelf](bool bSuccess, const FString& Error)
		{
			TSharedPtr<SDataTableStreamlinerWidget> Pinned = WeakSelf.Pin();
			if (Pinned.IsValid())
			{
				Pinned->OnConnectionTestResult(bSuccess, Error);
			}
		}));

	return FReply::Handled();
}

FReply SDataTableStreamlinerWidget::OnRefreshModelsClicked()
{
	SetStatus(TEXT("Fetching available models..."), FLinearColor::Yellow);

	LLMParser->SetEndpoint(EndpointURL, EndpointPort);

	TWeakPtr<SDataTableStreamlinerWidget> WeakSelf = SharedThis(this);
	LLMParser->FetchAvailableModels(FOnModelsReceived::CreateLambda(
		[WeakSelf](const TArray<FString>& ModelNames)
		{
			TSharedPtr<SDataTableStreamlinerWidget> Pinned = WeakSelf.Pin();
			if (Pinned.IsValid())
			{
				Pinned->OnModelsReceived(ModelNames);
			}
		}));

	return FReply::Handled();
}

FReply SDataTableStreamlinerWidget::OnParseClicked()
{
	if (!DescriptionTextBox.IsValid()) return FReply::Handled();

	FString Description = DescriptionTextBox->GetText().ToString();
	if (Description.IsEmpty())
	{
		SetStatus(TEXT("Please enter a description first."), FLinearColor::Red);
		return FReply::Handled();
	}

	SetStatus(TEXT("Sending to LLM... this may take a moment."), FLinearColor::Yellow);

	// Update LLM settings
	LLMParser->SetEndpoint(EndpointURL, EndpointPort);
	LLMParser->SetModel(SelectedModel);

	bool bIsAISchema = SelectedStructOption.IsValid() && *SelectedStructOption == AISchemaOption;

	TWeakPtr<SDataTableStreamlinerWidget> WeakSelf = SharedThis(this);
	FOnDTParseComplete ParseCallback = FOnDTParseComplete::CreateLambda(
		[WeakSelf](bool bSuccess, const FString& Error)
		{
			TSharedPtr<SDataTableStreamlinerWidget> Pinned = WeakSelf.Pin();
			if (Pinned.IsValid())
			{
				Pinned->OnParseComplete(bSuccess, Error);
			}
		});

	if (bAppendMode && SelectedDataTable.IsValid())
	{
		// Append mode: always use the target DataTable's RowStruct (Mode A)
		const UScriptStruct* AppendStruct = SelectedDataTable->RowStruct;
		if (!AppendStruct)
		{
			SetStatus(TEXT("Selected DataTable has no RowStruct."), FLinearColor::Red);
			return FReply::Handled();
		}

		// Collect existing row names so the LLM avoids duplicates
		TArray<FName> ExistingRowNames;
		ExistingRowNames.Reserve(SelectedDataTable->GetRowMap().Num());
		for (const auto& Pair : SelectedDataTable->GetRowMap())
		{
			ExistingRowNames.Add(Pair.Key);
		}

		LLMParser->ParseWithExistingStruct(Description, AppendStruct, ExistingRowNames, ParseCallback);
	}
	else if (bIsAISchema)
	{
		// Mode B: let AI define schema
		LLMParser->ParseWithAIStruct(Description, ParseCallback);
	}
	else
	{
		// Mode A: use existing struct
		const UScriptStruct* FoundStruct = FindSelectedStruct();
		if (!FoundStruct)
		{
			SetStatus(TEXT("Could not find selected struct. Please re-select."), FLinearColor::Red);
			return FReply::Handled();
		}

		LLMParser->ParseWithExistingStruct(Description, FoundStruct, ParseCallback);
	}

	// Save description to config
	if (UDataTableStreamlinerManager* Manager = GetManager())
	{
		FDataTableStreamlinerConfiguration& Config = Manager->GetMutableConfiguration();
		Config.LastDescription = Description;
		Config.LLMEndpointURL = EndpointURL;
		Config.LLMEndpointPort = EndpointPort;
		Config.LLMModelName = SelectedModel;
		Config.OutputPath = OutputPath;
		Config.TableName = OutputTableName;
		Config.bUseExistingStruct = !bIsAISchema;
		Config.bAppendToExisting = bAppendMode;
		Config.ExistingDataTablePath = SelectedDataTable.IsValid() ? SelectedDataTable->GetPathName() : TEXT("");
		if (SelectedStructOption.IsValid())
		{
			Config.SelectedStructPath = *SelectedStructOption;
		}
		Manager->SaveConfiguration();
	}

	return FReply::Handled();
}

FReply SDataTableStreamlinerWidget::OnGenerateClicked()
{
	if (PreviewRows.Num() == 0)
	{
		SetStatus(TEXT("No preview data. Parse a description first."), FLinearColor::Red);
		return FReply::Handled();
	}

	SetStatus(TEXT("Generating assets..."), FLinearColor::Yellow);

	const FParsedDataTableSchema& Schema = LLMParser->GetLastParsedSchema();
	FString Error;
	UDataTable* Result = nullptr;

	// Read current values from UI
	if (TableNameInput.IsValid())
	{
		OutputTableName = TableNameInput->GetText().ToString();
	}
	if (OutputPathInput.IsValid())
	{
		OutputPath = OutputPathInput->GetText().ToString();
	}

	// Append mode flow
	if (bAppendMode && SelectedDataTable.IsValid())
	{
		FRowConflictInfo Conflicts = AssetGenerator->CheckRowConflicts(
			SelectedDataTable.Get(), Schema);

		if (Conflicts.ConflictingRowNames.Num() > 0)
		{
			ShowConflictDialog(Conflicts, Schema);
			return FReply::Handled();
		}

		// No conflicts — append directly
		ExecuteAppend(false);
		return FReply::Handled();
	}

	// Standard create-new flow
	bool bIsAISchema = SelectedStructOption.IsValid() && *SelectedStructOption == AISchemaOption;

	if (bIsAISchema)
	{
		// Mode B
		Result = AssetGenerator->GenerateDataTableWithAIStruct(Schema, OutputPath, OutputTableName, Error);
	}
	else
	{
		// Mode A
		const UScriptStruct* FoundStruct = FindSelectedStruct();
		if (!FoundStruct)
		{
			SetStatus(TEXT("Could not find selected struct."), FLinearColor::Red);
			return FReply::Handled();
		}

		Result = AssetGenerator->GenerateDataTableWithExistingStruct(Schema, FoundStruct, OutputPath, OutputTableName, Error);
	}

	if (Result)
	{
		FString SuccessMsg = FString::Printf(TEXT("Successfully created DataTable: %s (%d rows)"),
			*Result->GetPathName(), Schema.Rows.Num());
		SetStatus(SuccessMsg, FLinearColor::Green);
		UE_LOG(LogDataTableStreamliner, Log, TEXT("%s"), *SuccessMsg);
	}
	else
	{
		FString FailMsg = FString::Printf(TEXT("Failed to generate DataTable: %s"), *Error);
		SetStatus(FailMsg, FLinearColor::Red);
		UE_LOG(LogDataTableStreamliner, Error, TEXT("%s"), *FailMsg);
	}

	return FReply::Handled();
}

FReply SDataTableStreamlinerWidget::OnClearPreviewClicked()
{
	ClearPreview();
	SetStatus(TEXT("Preview cleared."));
	return FReply::Handled();
}

// ============================================================================
// LLM Callbacks
// ============================================================================

void SDataTableStreamlinerWidget::OnConnectionTestResult(bool bSuccess, const FString& Error)
{
	if (bSuccess)
	{
		SetStatus(TEXT("Connection successful! Ollama is running."), FLinearColor::Green);

		// Also fetch models on successful connection
		TWeakPtr<SDataTableStreamlinerWidget> WeakSelf = SharedThis(this);
		LLMParser->FetchAvailableModels(FOnModelsReceived::CreateLambda(
			[WeakSelf](const TArray<FString>& ModelNames)
			{
				TSharedPtr<SDataTableStreamlinerWidget> Pinned = WeakSelf.Pin();
				if (Pinned.IsValid())
				{
					Pinned->OnModelsReceived(ModelNames);
				}
			}));
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Connection failed: %s"), *Error), FLinearColor::Red);
	}
}

void SDataTableStreamlinerWidget::OnModelsReceived(const TArray<FString>& ModelNames)
{
	ModelOptions.Empty();

	for (const FString& Name : ModelNames)
	{
		TSharedPtr<FString> Option = MakeShared<FString>(Name);
		ModelOptions.Add(Option);

		// Restore selection if model matches
		if (Name == SelectedModel)
		{
			SelectedModelOption = Option;
		}
	}

	if (ModelNames.Num() == 0)
	{
		SetStatus(TEXT("No models found. Pull a model with 'ollama pull <model>'"), FLinearColor::Yellow);
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Found %d models"), ModelNames.Num()), FLinearColor::Green);

		// If no model was previously selected, select the first one
		if (!SelectedModelOption.IsValid() && ModelOptions.Num() > 0)
		{
			SelectedModelOption = ModelOptions[0];
			SelectedModel = *SelectedModelOption;
			LLMParser->SetModel(SelectedModel);
		}
	}

	// Refresh the combo box widget so the new options are visible
	if (ModelComboBox.IsValid())
	{
		ModelComboBox->RefreshOptions();
		if (SelectedModelOption.IsValid())
		{
			ModelComboBox->SetSelectedItem(SelectedModelOption);
		}
	}
}

void SDataTableStreamlinerWidget::OnParseComplete(bool bSuccess, const FString& Error)
{
	if (bSuccess)
	{
		const FParsedDataTableSchema& Schema = LLMParser->GetLastParsedSchema();
		PopulatePreviewFromSchema(Schema);

		// Update table name from LLM if user hasn't customized it
		if (OutputTableName == TEXT("Generated") && !Schema.TableName.IsEmpty())
		{
			OutputTableName = Schema.TableName;
			if (TableNameInput.IsValid())
			{
				TableNameInput->SetText(FText::FromString(OutputTableName));
			}
		}

		FString Msg = FString::Printf(TEXT("Parsed %d rows, %d columns. Review and click Generate."),
			Schema.Rows.Num(), Schema.Columns.Num() > 0 ? Schema.Columns.Num() : PreviewColumnNames.Num());
		SetStatus(Msg, FLinearColor::Green);
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Parse failed: %s"), *Error), FLinearColor::Red);
	}
}

// ============================================================================
// Helpers
// ============================================================================

const UScriptStruct* SDataTableStreamlinerWidget::FindSelectedStruct() const
{
	if (!SelectedStructOption.IsValid() || *SelectedStructOption == AISchemaOption)
	{
		return nullptr;
	}

	FString StructPath = *SelectedStructOption;

	// Try finding as a C++ struct first
	UScriptStruct* Found = FindObject<UScriptStruct>(nullptr, *StructPath);
	if (Found)
	{
		return Found;
	}

	// Try loading as an asset (UUserDefinedStruct)
	UObject* LoadedObj = StaticLoadObject(UScriptStruct::StaticClass(), nullptr, *StructPath);
	if (UScriptStruct* LoadedStruct = Cast<UScriptStruct>(LoadedObj))
	{
		return LoadedStruct;
	}

	UE_LOG(LogDataTableStreamliner, Warning, TEXT("Could not find struct at path: %s"), *StructPath);
	return nullptr;
}

UDataTableStreamlinerManager* SDataTableStreamlinerWidget::GetManager() const
{
	if (GEditor)
	{
		return GEditor->GetEditorSubsystem<UDataTableStreamlinerManager>();
	}
	return nullptr;
}

// ============================================================================
// Append Mode
// ============================================================================

void SDataTableStreamlinerWidget::OnAppendModeChanged(ECheckBoxState NewState)
{
	bAppendMode = (NewState == ECheckBoxState::Checked);

	// When switching to append mode with a selected DataTable, update struct info
	if (bAppendMode && SelectedDataTable.IsValid() && SelectedDataTable->RowStruct)
	{
		FString StructPath = SelectedDataTable->RowStruct->GetPathName();
		// Update the struct picker to match the DataTable's struct
		for (const TSharedPtr<FString>& Option : StructOptions)
		{
			if (*Option == StructPath)
			{
				SelectedStructOption = Option;
				break;
			}
		}
	}
}

void SDataTableStreamlinerWidget::OnBrowseDataTableClicked()
{
	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");

	FOpenAssetDialogConfig DialogConfig;
	DialogConfig.DialogTitleOverride = LOCTEXT("SelectDataTable", "Select DataTable to Append To");
	DialogConfig.AssetClassNames.Add(UDataTable::StaticClass()->GetClassPathName());
	DialogConfig.bAllowMultipleSelection = false;

	TArray<FAssetData> SelectedAssets = ContentBrowserModule.Get().CreateModalOpenAssetDialog(DialogConfig);

	if (SelectedAssets.Num() > 0)
	{
		OnDataTableSelected(SelectedAssets[0]);
	}
}

void SDataTableStreamlinerWidget::OnDataTableSelected(const FAssetData& AssetData)
{
	UDataTable* LoadedTable = Cast<UDataTable>(AssetData.GetAsset());
	if (!LoadedTable)
	{
		SetStatus(TEXT("Failed to load selected DataTable."), FLinearColor::Red);
		return;
	}

	SelectedDataTable = LoadedTable;

	// Auto-detect the RowStruct and update the struct picker
	if (LoadedTable->RowStruct)
	{
		FString StructPath = LoadedTable->RowStruct->GetPathName();
		bool bFound = false;
		for (const TSharedPtr<FString>& Option : StructOptions)
		{
			if (*Option == StructPath)
			{
				SelectedStructOption = Option;
				bFound = true;
				break;
			}
		}

		// If not in the list, add it
		if (!bFound)
		{
			TSharedPtr<FString> NewOption = MakeShared<FString>(StructPath);
			StructOptions.Add(NewOption);
			SelectedStructOption = NewOption;
		}

		FString StructName = LoadedTable->RowStruct->GetName();
		SetStatus(FString::Printf(TEXT("Selected: %s (RowStruct: %s, %d existing rows)"),
			*LoadedTable->GetName(), *StructName, LoadedTable->GetRowMap().Num()), FLinearColor::Green);
	}
	else
	{
		SetStatus(FString::Printf(TEXT("Selected: %s (no RowStruct detected)"),
			*LoadedTable->GetName()), FLinearColor::Yellow);
	}
}

void SDataTableStreamlinerWidget::ShowConflictDialog(const FRowConflictInfo& Conflicts, const FParsedDataTableSchema& Schema)
{
	// Build the conflicting row names list (show up to 10)
	FString ConflictList;
	int32 ShowCount = FMath::Min(Conflicts.ConflictingRowNames.Num(), 10);
	for (int32 i = 0; i < ShowCount; i++)
	{
		ConflictList += FString::Printf(TEXT("  - %s\n"), *Conflicts.ConflictingRowNames[i].ToString());
	}
	if (Conflicts.ConflictingRowNames.Num() > 10)
	{
		ConflictList += FString::Printf(TEXT("  ... and %d more\n"),
			Conflicts.ConflictingRowNames.Num() - 10);
	}

	FString DTName = SelectedDataTable.IsValid() ? SelectedDataTable->GetName() : TEXT("Unknown");

	FString Message = FString::Printf(
		TEXT("%d of %d rows conflict with existing rows in %s:\n%s\nWhat would you like to do?"),
		Conflicts.ConflictingRowNames.Num(),
		Conflicts.NewRowCount,
		*DTName,
		*ConflictList);

	// Create a custom dialog window
	TSharedRef<SWindow> DialogWindow = SNew(SWindow)
		.Title(LOCTEXT("ConflictDialogTitle", "Row Name Conflicts Detected"))
		.SizingRule(ESizingRule::Autosized)
		.AutoCenter(EAutoCenter::PreferredWorkArea)
		.SupportsMaximize(false)
		.SupportsMinimize(false);

	TWeakPtr<SWindow> WeakDialogWindow = DialogWindow;
	TWeakPtr<SDataTableStreamlinerWidget> WeakSelf = SharedThis(this);

	DialogWindow->SetContent(
		SNew(SBox)
		.Padding(16.0f)
		.MinDesiredWidth(400.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 16)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Message))
				.AutoWrapText(true)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.Padding(0, 0, 4, 0)
				[
					SNew(SButton)
					.Text(LOCTEXT("Overwrite", "Overwrite"))
					.HAlign(HAlign_Center)
					.OnClicked_Lambda([WeakSelf, WeakDialogWindow]()
					{
						if (TSharedPtr<SWindow> Window = WeakDialogWindow.Pin())
						{
							Window->RequestDestroyWindow();
						}
						if (TSharedPtr<SDataTableStreamlinerWidget> Self = WeakSelf.Pin())
						{
							Self->ExecuteAppend(true);
						}
						return FReply::Handled();
					})
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.Padding(4, 0, 4, 0)
				[
					SNew(SButton)
					.Text(LOCTEXT("GenerateSeparate", "Generate Separate"))
					.HAlign(HAlign_Center)
					.OnClicked_Lambda([WeakSelf, WeakDialogWindow]()
					{
						if (TSharedPtr<SWindow> Window = WeakDialogWindow.Pin())
						{
							Window->RequestDestroyWindow();
						}
						if (TSharedPtr<SDataTableStreamlinerWidget> Self = WeakSelf.Pin())
						{
							Self->ExecuteGenerateSeparate();
						}
						return FReply::Handled();
					})
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.Padding(4, 0, 0, 0)
				[
					SNew(SButton)
					.Text(LOCTEXT("Cancel", "Cancel"))
					.HAlign(HAlign_Center)
					.OnClicked_Lambda([WeakDialogWindow, WeakSelf]()
					{
						if (TSharedPtr<SWindow> Window = WeakDialogWindow.Pin())
						{
							Window->RequestDestroyWindow();
						}
						if (TSharedPtr<SDataTableStreamlinerWidget> Self = WeakSelf.Pin())
						{
							Self->SetStatus(TEXT("Append cancelled."));
						}
						return FReply::Handled();
					})
				]
			]
		]
	);

	FSlateApplication::Get().AddModalWindow(DialogWindow, SharedThis(this));
}

void SDataTableStreamlinerWidget::ExecuteAppend(bool bOverwriteConflicts)
{
	if (!SelectedDataTable.IsValid())
	{
		SetStatus(TEXT("Selected DataTable is no longer valid."), FLinearColor::Red);
		return;
	}

	const FParsedDataTableSchema& Schema = LLMParser->GetLastParsedSchema();
	FString Error;
	bool bOk = AssetGenerator->AppendRowsToDataTable(
		SelectedDataTable.Get(), Schema, bOverwriteConflicts, Error);

	if (bOk)
	{
		FString SuccessMsg = FString::Printf(TEXT("Successfully appended rows to %s (%d total rows)"),
			*SelectedDataTable->GetName(), SelectedDataTable->GetRowMap().Num());
		SetStatus(SuccessMsg, FLinearColor::Green);
		UE_LOG(LogDataTableStreamliner, Log, TEXT("%s"), *SuccessMsg);
	}
	else
	{
		FString FailMsg = FString::Printf(TEXT("Failed to append rows: %s"), *Error);
		SetStatus(FailMsg, FLinearColor::Red);
		UE_LOG(LogDataTableStreamliner, Error, TEXT("%s"), *FailMsg);
	}
}

void SDataTableStreamlinerWidget::ExecuteGenerateSeparate()
{
	// Fall through to standard create-new flow
	const FParsedDataTableSchema& Schema = LLMParser->GetLastParsedSchema();
	FString Error;
	UDataTable* Result = nullptr;

	if (TableNameInput.IsValid())
	{
		OutputTableName = TableNameInput->GetText().ToString();
	}
	if (OutputPathInput.IsValid())
	{
		OutputPath = OutputPathInput->GetText().ToString();
	}

	// Use the target DataTable's struct if available
	if (SelectedDataTable.IsValid() && SelectedDataTable->RowStruct)
	{
		Result = AssetGenerator->GenerateDataTableWithExistingStruct(
			Schema, SelectedDataTable->RowStruct, OutputPath, OutputTableName, Error);
	}
	else
	{
		bool bIsAISchema = SelectedStructOption.IsValid() && *SelectedStructOption == AISchemaOption;
		if (bIsAISchema)
		{
			Result = AssetGenerator->GenerateDataTableWithAIStruct(Schema, OutputPath, OutputTableName, Error);
		}
		else
		{
			const UScriptStruct* FoundStruct = FindSelectedStruct();
			if (FoundStruct)
			{
				Result = AssetGenerator->GenerateDataTableWithExistingStruct(Schema, FoundStruct, OutputPath, OutputTableName, Error);
			}
			else
			{
				Error = TEXT("Could not find struct for separate generation.");
			}
		}
	}

	if (Result)
	{
		FString SuccessMsg = FString::Printf(TEXT("Generated separate DataTable: %s (%d rows)"),
			*Result->GetPathName(), Schema.Rows.Num());
		SetStatus(SuccessMsg, FLinearColor::Green);
		UE_LOG(LogDataTableStreamliner, Log, TEXT("%s"), *SuccessMsg);
	}
	else
	{
		FString FailMsg = FString::Printf(TEXT("Failed to generate separate DataTable: %s"), *Error);
		SetStatus(FailMsg, FLinearColor::Red);
		UE_LOG(LogDataTableStreamliner, Error, TEXT("%s"), *FailMsg);
	}
}

#undef LOCTEXT_NAMESPACE
