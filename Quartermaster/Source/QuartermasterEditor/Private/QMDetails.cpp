// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMDetails.h"

#include "Crafting/QMRecipe.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Engine/World.h"
#include "IDetailChildrenBuilder.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Loot/QMLootTable.h"
#include "PropertyHandle.h"
#include "QMEditorLibrary.h"
#include "Trade/QMVendorComponent.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	template <typename ObjectType>
	TArray<TWeakObjectPtr<ObjectType>> GetCustomized(const IDetailLayoutBuilder& Layout)
	{
		TArray<TWeakObjectPtr<UObject>> Objects;
		Layout.GetObjectsBeingCustomized(Objects);
		TArray<TWeakObjectPtr<ObjectType>> Result;
		for (const TWeakObjectPtr<UObject>& Object : Objects)
		{
			if (ObjectType* Typed = Cast<ObjectType>(Object.Get()))
			{
				Result.Add(Typed);
			}
		}
		return Result;
	}

	FText ListContents(const UQMInventoryComponent& Inventory)
	{
		TArray<FString> Lines;
		for (const FQMInventoryEntry& Entry : Inventory.GetEntries())
		{
			Lines.Add(FString::Printf(TEXT("%s %d:  %d x %s"), *Entry.Slot.Container.Tag.ToString().RightChop(FString(TEXT("Quartermaster.Container.")).Len()), Entry.Slot.Index, Entry.Item.Quantity,
				*Entry.Item.GetDisplayName().ToString()));
		}
		Lines.Sort();
		return Lines.Num() > 0 ? FText::FromString(FString::Join(Lines, TEXT("\n"))) : LOCTEXT("NoContents", "Empty");
	}

	int32 GetNumber(const IPropertyHandle& Entry, FName Name, int32 Default)
	{
		const TSharedPtr<IPropertyHandle> Property = Entry.GetChildHandle(Name);
		int32 Number = Default;
		return Property && Property->GetValue(Number) == FPropertyAccess::Success ? Number : Default;
	}

	const UObject* GetAsset(const IPropertyHandle& Entry, FName Name)
	{
		const TSharedPtr<IPropertyHandle> Property = Entry.GetChildHandle(Name);
		UObject* Asset = nullptr;
		return Property && Property->GetValue(Asset) == FPropertyAccess::Success ? Asset : nullptr;
	}

	/** "2 - 5 x Gold Coin" */
	FText DescribeEntry(TSharedRef<IPropertyHandle> Entry)
	{
		FText Name;
		if (const UQMItemDefinition* Item = Cast<UQMItemDefinition>(GetAsset(*Entry, GET_MEMBER_NAME_CHECKED(FQMItemQuantity, Item))))
		{
			Name = Item->DisplayName.IsEmpty() ? FText::FromString(Item->GetName()) : Item->DisplayName;
		}
		else if (const UObject* Table = GetAsset(*Entry, GET_MEMBER_NAME_CHECKED(FQMLootEntry, Table)))
		{
			Name = FText::FromString(Table->GetName());
		}
		else
		{
			FString Tag;
			const TSharedPtr<IPropertyHandle> TagProperty = Entry->GetChildHandle(GET_MEMBER_NAME_CHECKED(FQMIngredient, AnyItemWithTag));
			const TSharedPtr<IPropertyHandle> TagName = TagProperty ? TagProperty->GetChildHandle(TEXT("TagName")) : nullptr;
			if (!TagName || TagName->GetValueAsDisplayString(Tag) != FPropertyAccess::Success || Tag.IsEmpty() || Tag == TEXT("None"))
			{
				return LOCTEXT("EmptyEntry", "Choose an item");
			}
			int32 LastDot = INDEX_NONE;
			Tag.FindLastChar(TEXT('.'), LastDot);
			Name = FText::Format(LOCTEXT("AnyEntry", "Any {0}"), FText::FromString(Tag.RightChop(LastDot + 1)));
		}
		const int32 Least = GetNumber(*Entry, GET_MEMBER_NAME_CHECKED(FQMLootEntry, MinQuantity), GetNumber(*Entry, GET_MEMBER_NAME_CHECKED(FQMItemQuantity, Quantity), 1));
		const int32 Most = GetNumber(*Entry, GET_MEMBER_NAME_CHECKED(FQMLootEntry, MaxQuantity), Least);
		return Most > Least ? FText::Format(LOCTEXT("EntryRange", "{0} - {1} x {2}"), Least, Most, Name) : FText::Format(LOCTEXT("EntryAmount", "{0} x {1}"), Least, Name);
	}
}

void FQMItemDetails::CustomizeDetails(IDetailLayoutBuilder& Layout)
{
	const TArray<TWeakObjectPtr<UQMItemDefinition>> Items = GetCustomized<UQMItemDefinition>(Layout);
	const auto MakeButton = [Items](const FText& Label, const FText& ToolTip, void (*Command)(UQMItemDefinition*))
	{
		return SNew(SButton).Text(Label).ToolTipText(ToolTip).OnClicked_Lambda([Items, Command]()
		{
			for (const TWeakObjectPtr<UQMItemDefinition>& Item : Items)
			{
				Command(Item.Get());
			}
			return FReply::Handled();
		});
	};
	IDetailCategoryBuilder& Category = Layout.EditCategory("Inventory Item", FText(), ECategoryPriority::Important);
	Category.AddCustomRow(LOCTEXT("ItemTools", "Tools Render Icon Estimate Outline")).WholeRowContent()
	[
		SNew(SBox).Padding(FMargin(0.f, 4.f))
		[
			SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4.0, 4.0))
			+ SWrapBox::Slot()
			[
				MakeButton(LOCTEXT("ButtonRender", "Render Icon"), LOCTEXT("ButtonRenderTip", "Makes a new icon from the mesh or the actor."), [](UQMItemDefinition* Item) { UQMEditorLibrary::RenderItemIcon(Item); })
			]
			+ SWrapBox::Slot()
			[
				MakeButton(LOCTEXT("ButtonEstimate", "Estimate Weight and Size"), LOCTEXT("ButtonEstimateTip", "Sets weight, volume and grid size from the shape of the marked asset."),
					[](UQMItemDefinition* Item) { UQMEditorLibrary::EstimateItemProperties(Item); })
			]
			+ SWrapBox::Slot()
			[
				MakeButton(LOCTEXT("ButtonOutline", "Outline from Icon"), LOCTEXT("ButtonOutlineTip", "Leaves out the grid cells in which the icon is empty, so that items can be packed more tightly."),
					[](UQMItemDefinition* Item) { UQMEditorLibrary::OutlineItemFromIcon(Item); })
			]
		]
	];
}

void FQMInventoryDetails::CustomizeDetails(IDetailLayoutBuilder& Layout)
{
	const TArray<TWeakObjectPtr<UQMInventoryComponent>> Inventories = GetCustomized<UQMInventoryComponent>(Layout);
	if (Inventories.Num() != 1 || !Inventories[0]->GetWorld() || !Inventories[0]->GetWorld()->IsGameWorld())
	{
		return;
	}
	const TWeakObjectPtr<UQMInventoryComponent> Inventory = Inventories[0];
	Layout.EditCategory("Contents", LOCTEXT("Contents", "Contents"), ECategoryPriority::Important).AddCustomRow(LOCTEXT("Contents", "Contents")).WholeRowContent()
	[
		SNew(STextBlock).Font(IDetailLayoutBuilder::GetDetailFont()).Text_Lambda([Inventory]() { return Inventory.IsValid() ? ListContents(*Inventory) : FText(); })
	];
}

TArray<FName> FQMItemEntryDetails::GetStructNames()
{
	return { FQMItemQuantity::StaticStruct()->GetFName(), FQMIngredient::StaticStruct()->GetFName(), FQMRecipeResult::StaticStruct()->GetFName(), FQMLootEntry::StaticStruct()->GetFName(), FQMVendorGood::StaticStruct()->GetFName() };
}

void FQMItemEntryDetails::CustomizeHeader(TSharedRef<IPropertyHandle> Handle, FDetailWidgetRow& Row, IPropertyTypeCustomizationUtils& Utils)
{
	Row.NameContent()
	[
		Handle->CreatePropertyNameWidget()
	]
	.ValueContent()
	.MaxDesiredWidth(400.f)
	.VAlign(VAlign_Center)
	[
		SNew(SBox).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Font(IDetailLayoutBuilder::GetDetailFont()).Text_Lambda([Handle]() { return Handle->IsValidHandle() ? DescribeEntry(Handle) : FText(); })
		]
	];
}

void FQMItemEntryDetails::CustomizeChildren(TSharedRef<IPropertyHandle> Handle, IDetailChildrenBuilder& Children, IPropertyTypeCustomizationUtils& Utils)
{
	uint32 Count = 0;
	Handle->GetNumChildren(Count);
	for (uint32 Index = 0; Index < Count; ++Index)
	{
		Children.AddProperty(Handle->GetChildHandle(Index).ToSharedRef());
	}
}

#undef LOCTEXT_NAMESPACE
