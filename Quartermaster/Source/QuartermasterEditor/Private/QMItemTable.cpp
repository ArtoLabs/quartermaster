// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMItemTable.h"

#include "GameplayTagContainer.h"
#include "Internationalization/TextNamespaceUtil.h"
#include "Internationalization/TextPackageNamespaceUtil.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "QMItemMaker.h"
#include "QuartermasterModule.h"
#include "ScopedTransaction.h"
#include "UObject/TextProperty.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	/** The columns of an exported table. Tables that are read may contain every property of an item. */
	const TArray<FName>& GetColumns()
	{
		static const TArray<FName> Columns =
		{
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, ItemId),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, DisplayName),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, Description),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, Category),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, Rarity),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, MaxStackSize),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, MaxCarried),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, Weight),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, Volume),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, GridSize),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, BaseValue),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bCanDrop),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bCanTrade),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bCanSell),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bCanDestroy),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, bAutoPickup),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, Icon),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, WorldMesh),
			GET_MEMBER_NAME_CHECKED(UQMItemDefinition, WorldActorClass),
		};
		return Columns;
	}

	bool IsStruct(const FProperty& Property, const UScriptStruct* Struct)
	{
		const FStructProperty* StructProperty = CastField<FStructProperty>(&Property);
		return StructProperty && StructProperty->Struct == Struct;
	}

	/** Values as people would write them, without the syntax of the engine. */
	FString ExportValue(const FProperty& Property, const void* Value)
	{
		if (const FTextProperty* Text = CastField<FTextProperty>(&Property))
		{
			return Text->GetPropertyValue(Value).ToString();
		}
		if (const FSoftObjectProperty* Reference = CastField<FSoftObjectProperty>(&Property))
		{
			return Reference->GetPropertyValue(Value).ToSoftObjectPath().ToString();
		}
		if (IsStruct(Property, FGameplayTag::StaticStruct()))
		{
			const FGameplayTag& Tag = *static_cast<const FGameplayTag*>(Value);
			return Tag.IsValid() ? Tag.ToString() : FString();
		}
		if (IsStruct(Property, TBaseStructure<FIntPoint>::Get()))
		{
			const FIntPoint& Point = *static_cast<const FIntPoint*>(Value);
			return FString::Printf(TEXT("%dx%d"), Point.X, Point.Y);
		}
		FString Result;
		Property.ExportTextItem_Direct(Result, Value, nullptr, nullptr, PPF_None);
		return Result;
	}

	bool ImportValue(UQMItemDefinition& Item, const FProperty& Property, void* Value, const FString& Text)
	{
		if (const FTextProperty* TextProperty = CastField<FTextProperty>(&Property))
		{
			TextProperty->SetPropertyValue(Value, QMItemTable::MakeText(Item, Text, TextProperty->GetPropertyValue(Value)));
			return true;
		}
		if (const FSoftObjectProperty* Reference = CastField<FSoftObjectProperty>(&Property))
		{
			const FSoftObjectPath Path(Text);
			if (Path.IsNull())
			{
				return false;
			}
			Reference->SetPropertyValue(Value, FSoftObjectPtr(Path));
			return true;
		}
		if (IsStruct(Property, FGameplayTag::StaticStruct()))
		{
			// The part that all tags of the plugin have in common may be left out.
			FGameplayTag Tag = FGameplayTag::RequestGameplayTag(*Text, false);
			for (const TCHAR* Group : { TEXT("Quartermaster.Category."), TEXT("Quartermaster.Rarity.") })
			{
				Tag = Tag.IsValid() ? Tag : FGameplayTag::RequestGameplayTag(*(Group + Text), false);
			}
			if (Tag.IsValid())
			{
				*static_cast<FGameplayTag*>(Value) = Tag;
			}
			return Tag.IsValid();
		}
		if (IsStruct(Property, TBaseStructure<FIntPoint>::Get()))
		{
			FString Width;
			FString Height;
			if (!Text.ToLower().Split(TEXT("x"), &Width, &Height) || !Width.TrimStartAndEnd().IsNumeric() || !Height.TrimStartAndEnd().IsNumeric())
			{
				return false;
			}
			*static_cast<FIntPoint*>(Value) = FIntPoint(FMath::Max(1, FCString::Atoi(*Width)), FMath::Max(1, FCString::Atoi(*Height)));
			return true;
		}
		return Property.ImportText_Direct(*Text, Value, &Item, PPF_None) != nullptr;
	}

	FString Quote(const FString& Value)
	{
		const bool bNeeded = Value.Contains(TEXT(",")) || Value.Contains(TEXT("\"")) || Value.Contains(TEXT("\n")) || Value.Contains(TEXT(";"));
		return bNeeded ? TEXT("\"") + Value.Replace(TEXT("\""), TEXT("\"\"")) + TEXT("\"") : Value;
	}

	/** Splits a table into cells. Spreadsheet programs use different separators, depending on the language of the computer. */
	TArray<TArray<FString>> ReadCells(const FString& Text)
	{
		int32 LineEnd = INDEX_NONE;
		Text.FindChar(TEXT('\n'), LineEnd);
		const FString FirstLine = LineEnd == INDEX_NONE ? Text : Text.Left(LineEnd);
		TCHAR Separator = TEXT(',');
		for (const TCHAR Candidate : { TEXT(';'), TEXT('\t') })
		{
			if (FirstLine.Contains(FString::Chr(Candidate)) && !FirstLine.Contains(TEXT(",")))
			{
				Separator = Candidate;
			}
		}

		TArray<TArray<FString>> Rows;
		TArray<FString> Row;
		FString Cell;
		bool bQuoted = false;
		for (int32 Index = 0; Index < Text.Len(); ++Index)
		{
			const TCHAR Letter = Text[Index];
			if (bQuoted)
			{
				if (Letter != TEXT('"'))
				{
					Cell.AppendChar(Letter);
				}
				else if (Index + 1 < Text.Len() && Text[Index + 1] == TEXT('"'))
				{
					Cell.AppendChar(Letter);
					++Index;
				}
				else
				{
					bQuoted = false;
				}
			}
			else if (Letter == TEXT('"') && Cell.IsEmpty())
			{
				bQuoted = true;
			}
			else if (Letter == Separator)
			{
				Row.Add(MoveTemp(Cell));
				Cell.Reset();
			}
			else if (Letter == TEXT('\n'))
			{
				Row.Add(MoveTemp(Cell));
				Cell.Reset();
				Rows.Add(MoveTemp(Row));
				Row.Reset();
			}
			else if (Letter != TEXT('\r'))
			{
				Cell.AppendChar(Letter);
			}
		}
		if (!Cell.IsEmpty() || Row.Num() > 0)
		{
			Row.Add(MoveTemp(Cell));
			Rows.Add(MoveTemp(Row));
		}
		return Rows;
	}
}

FText QMItemTable::MakeText(UObject& Owner, const FString& Value, const FText& Previous)
{
	if (Value.IsEmpty() || Previous.ToString().Equals(Value, ESearchCase::CaseSensitive))
	{
		return Value.IsEmpty() ? FText() : Previous;
	}
	const TOptional<FString> PreviousKey = FTextInspector::GetKey(Previous);
	const FString Namespace = TextNamespaceUtil::BuildFullNamespace(TEXT(""), TextNamespaceUtil::EnsurePackageNamespace(&Owner), true);
	return FText::ChangeKey(Namespace, PreviousKey.IsSet() ? PreviousKey.GetValue() : FGuid::NewGuid().ToString(), FText::FromString(Value));
}

FString QMItemTable::Export()
{
	TArray<UQMItemDefinition*> Items = UQMItemRegistry::Get()->GetAllItems();
	Items.RemoveAll([](const UQMItemDefinition* Item) { return UQMItemRegistry::IsSample(FSoftObjectPath(Item)); });
	Items.Sort([](const UQMItemDefinition& A, const UQMItemDefinition& B) { return A.GetItemId().LexicalLess(B.GetItemId()); });

	FString Text = FString::JoinBy(GetColumns(), TEXT(","), [](FName Column) { return Column.ToString(); }) + LINE_TERMINATOR;
	for (const UQMItemDefinition* Item : Items)
	{
		TArray<FString> Cells;
		for (const FName Column : GetColumns())
		{
			const FProperty* Property = UQMItemDefinition::StaticClass()->FindPropertyByName(Column);
			Cells.Add(Quote(Column == GET_MEMBER_NAME_CHECKED(UQMItemDefinition, ItemId) ? Item->GetItemId().ToString() : ExportValue(*Property, Property->ContainerPtrToValuePtr<void>(Item))));
		}
		Text += FString::Join(Cells, TEXT(",")) + LINE_TERMINATOR;
	}
	return Text;
}

int32 QMItemTable::Import(const FString& Text)
{
	const TArray<TArray<FString>> Rows = ReadCells(Text);
	if (Rows.Num() == 0 || Rows[0].Num() == 0 || !Rows[0][0].TrimStartAndEnd().Equals(TEXT("ItemId"), ESearchCase::IgnoreCase))
	{
		UE_LOG(LogQuartermaster, Error, TEXT("The table cannot be read. Its first column has to be named ItemId."));
		return INDEX_NONE;
	}
	TArray<const FProperty*> Columns;
	for (const FString& Name : Rows[0])
	{
		const FProperty* Property = UQMItemDefinition::StaticClass()->FindPropertyByName(*Name.TrimStartAndEnd());
		if (!Property)
		{
			UE_LOG(LogQuartermaster, Warning, TEXT("Items have no property named '%s'. The column is ignored."), *Name);
		}
		Columns.Add(Property);
	}

	const FScopedTransaction Transaction(LOCTEXT("ImportItems", "Import Items"));
	UQMItemRegistry& Registry = *UQMItemRegistry::Get();
	int32 ChangedCount = 0;
	for (int32 RowIndex = 1; RowIndex < Rows.Num(); ++RowIndex)
	{
		const TArray<FString>& Row = Rows[RowIndex];
		const FName ItemId = *Row[0].TrimStartAndEnd();
		if (ItemId.IsNone())
		{
			continue;
		}
		UQMItemDefinition* Item = Registry.FindItemById(ItemId);
		const bool bNew = Item == nullptr;
		if (bNew)
		{
			Item = QMItemMaker::CreateDefinition(ItemId.ToString());
			if (!Item)
			{
				UE_LOG(LogQuartermaster, Error, TEXT("Row %d: the item '%s' cannot be created."), RowIndex + 1, *ItemId.ToString());
				continue;
			}
			Item->ItemId = ItemId;
			Item->DisplayName = MakeText(*Item, FName::NameToDisplayString(ItemId.ToString(), false));
		}

		bool bChanged = bNew;
		for (int32 Index = 1; Index < FMath::Min(Row.Num(), Columns.Num()); ++Index)
		{
			const FString Cell = Row[Index].TrimStartAndEnd();
			if (!Columns[Index] || Cell.IsEmpty())
			{
				continue;
			}
			void* Value = Columns[Index]->ContainerPtrToValuePtr<void>(Item);
			if (ExportValue(*Columns[Index], Value).Equals(Cell, ESearchCase::CaseSensitive))
			{
				continue;
			}
			if (!bChanged)
			{
				Item->Modify();
			}
			if (ImportValue(*Item, *Columns[Index], Value, Cell))
			{
				bChanged = true;
			}
			else
			{
				UE_LOG(LogQuartermaster, Error, TEXT("Row %d: '%s' is not a valid value for %s."), RowIndex + 1, *Cell, *Columns[Index]->GetName());
			}
		}
		if (bChanged)
		{
			QMItemMaker::ApplyChanges(*Item);
			++ChangedCount;
		}
	}
	return ChangedCount;
}

#undef LOCTEXT_NAMESPACE
