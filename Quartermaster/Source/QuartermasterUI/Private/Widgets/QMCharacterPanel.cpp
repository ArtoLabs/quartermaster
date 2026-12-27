// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Widgets/QMCharacterPanel.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Inventory/QMInventoryComponent.h"
#include "QMSettings.h"
#include "QMUITheme.h"
#include "Widgets/QMContainerView.h"
#include "Widgets/QMPreviewView.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	const FQMContainerConfig* FindEquipment(const UQMInventoryComponent* Inventory)
	{
		return IsValid(Inventory) ? Inventory->GetLayout().Containers.FindByPredicate([](const FQMContainerConfig& Config)
		{
			return Config.bIsEquipment && !Config.bHiddenInUI && Config.Layout == EQMContainerLayout::Slots;
		}) : nullptr;
	}
}

bool UQMCharacterPanel::HasEquipment(const UQMInventoryComponent* Inventory)
{
	return FindEquipment(Inventory) != nullptr;
}

void UQMCharacterPanel::BuildTree()
{
	UVerticalBox* Box = Make<UVerticalBox>();
	Add(Box, MakeText(LOCTEXT("Character", "Character"), EQMTextStyle::Title));

	UHorizontalBox* Row = Make<UHorizontalBox>();
	LeftSlots = Make<UQMContainerView>();
	Add(Row, LeftSlots, 0.f, FMargin(0.f), VAlign_Center);
	Preview = Make<UQMPreviewView>();
	Add(Row, Preview, 1.f, FMargin(4.f, 0.f), VAlign_Fill);
	RightSlots = Make<UQMContainerView>();
	Add(Row, RightSlots, 0.f, FMargin(0.f), VAlign_Center);
	Add(Box, Row, 1.f, FMargin(0.f, 12.f, 0.f, 0.f));

	StatBox = Make<UVerticalBox>();
	Add(Box, StatBox, 0.f, FMargin(0.f, 12.f, 0.f, 0.f));
	WidgetTree->RootWidget = MakePanel(Box);
}

void UQMCharacterPanel::NativeConstruct()
{
	Super::NativeConstruct();
	SetInventory(GetPlayerInventory());
}

void UQMCharacterPanel::NativeDestruct()
{
	SetInventory(nullptr);
	Super::NativeDestruct();
}

void UQMCharacterPanel::SetInventory(UQMInventoryComponent* NewInventory)
{
	if (IsValid(Inventory))
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQMCharacterPanel::HandleInventoryChanged);
		Inventory->OnLayoutChanged.RemoveDynamic(this, &UQMCharacterPanel::HandleInventoryChanged);
	}
	Inventory = NewInventory;
	bDirty = true;
	SlotCount = INDEX_NONE;
	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &UQMCharacterPanel::HandleInventoryChanged);
		Inventory->OnLayoutChanged.AddDynamic(this, &UQMCharacterPanel::HandleInventoryChanged);
		if (Preview)
		{
			Preview->ShowActor(Inventory->GetAvatar());
		}
		RefreshSlots();
		RefreshStats();
	}
}

void UQMCharacterPanel::HandleInventoryChanged(UQMInventoryComponent* ChangedInventory)
{
	bDirty = true;
}

void UQMCharacterPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Inventory != GetPlayerInventory())
	{
		SetInventory(GetPlayerInventory());
	}
	if (bDirty && IsValid(Inventory))
	{
		bDirty = false;
		RefreshSlots();
		RefreshStats();
	}
}

void UQMCharacterPanel::RefreshSlots()
{
	const FQMContainerConfig* Config = FindEquipment(Inventory);
	if (!Config || !LeftSlots || !RightSlots)
	{
		return;
	}
	const FQMContainerId Container(Config->Tag);
	const int32 Count = Inventory->GetSlotCount(Container);
	if (SlotCount == Count && LeftSlots->GetContainer() == Container)
	{
		return;
	}
	SlotCount = Count;
	TArray<int32> Left;
	TArray<int32> Right;
	const int32 Half = FMath::DivideAndRoundUp(Count, 2);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		(Index < Half ? Left : Right).Add(Index);
	}
	// More than seven slots below each other would not fit.
	const int32 Columns = FMath::DivideAndRoundUp(Half, 7);
	LeftSlots->SetSlots(Left, FMath::Max(1, Columns));
	LeftSlots->SetContainer(Inventory, Container);
	RightSlots->SetSlots(Right.Num() > 0 ? Right : TArray<int32>({ INDEX_NONE }), FMath::Max(1, Columns));
	RightSlots->SetContainer(Inventory, Container);
	SetShown(RightSlots, Right.Num() > 0, ESlateVisibility::Visible);
}

void UQMCharacterPanel::RefreshStats()
{
	if (!StatBox)
	{
		return;
	}
	TArray<FQMStatModifier> Modifiers;
	Inventory->GetEquipmentModifiers(Modifiers);

	struct FLine
	{
		FGameplayTag Stat;
		float Added = 0.f;
		float Percent = 0.f;
		float Factor = 1.f;
	};
	TArray<FLine> Lines;
	for (const FQMStatModifier& Modifier : Modifiers)
	{
		FLine* Line = Lines.FindByPredicate([&Modifier](const FLine& Candidate) { return Candidate.Stat == Modifier.Stat; });
		if (!Line)
		{
			Line = &Lines.AddDefaulted_GetRef();
			Line->Stat = Modifier.Stat;
		}
		Line->Added += Modifier.Operation == EQMModifierOp::Add ? Modifier.Value : 0.f;
		Line->Percent += Modifier.Operation == EQMModifierOp::Percent ? Modifier.Value : 0.f;
		Line->Factor *= Modifier.Operation == EQMModifierOp::Multiply ? Modifier.Value : 1.f;
	}

	// In the order of the project settings.
	const UQMSettings& Settings = UQMSettings::Get();
	const auto GetOrder = [&Settings](const FGameplayTag& Stat)
	{
		const int32 Index = Settings.Stats.IndexOfByPredicate([&Stat](const FQMStatDisplay& Display) { return Display.Stat == Stat; });
		return Index == INDEX_NONE ? MAX_int32 : Index;
	};
	Lines.StableSort([&GetOrder](const FLine& A, const FLine& B) { return GetOrder(A.Stat) < GetOrder(B.Stat); });

	TArray<TPair<FText, FText>> Texts;
	FString Signature;
	for (const FLine& Line : Lines)
	{
		TArray<FText> Values;
		const auto AddValue = [&](EQMModifierOp Operation, float Value)
		{
			FQMStatModifier Modifier;
			Modifier.Stat = Line.Stat;
			Modifier.Operation = Operation;
			Modifier.Value = Value;
			Values.Add(Settings.FormatModifierValue(Modifier));
		};
		if (!FMath::IsNearlyZero(Line.Added))
		{
			AddValue(EQMModifierOp::Add, Line.Added);
		}
		if (!FMath::IsNearlyZero(Line.Percent))
		{
			AddValue(EQMModifierOp::Percent, Line.Percent);
		}
		if (!FMath::IsNearlyEqual(Line.Factor, 1.f))
		{
			AddValue(EQMModifierOp::Multiply, Line.Factor);
		}
		if (Values.Num() > 0)
		{
			Texts.Emplace(Settings.GetStatName(Line.Stat), FText::Join(INVTEXT("  "), Values));
			Signature += Texts.Last().Key.ToString() + Texts.Last().Value.ToString();
		}
	}
	if (Signature == ShownStats && StatBox->GetChildrenCount() > 0)
	{
		return;
	}
	ShownStats = Signature;
	StatBox->ClearChildren();
	if (Texts.Num() == 0)
	{
		Add(StatBox, MakeText(LOCTEXT("NoStats", "Equipment adds its stats here"), EQMTextStyle::Small, true), 0.f, FMargin(0.f), HAlign_Center);
		return;
	}
	// Two columns save space.
	for (int32 Index = 0; Index < Texts.Num(); Index += 2)
	{
		UHorizontalBox* Row = Make<UHorizontalBox>();
		for (int32 Column = 0; Column < 2; ++Column)
		{
			UHorizontalBox* Half = Make<UHorizontalBox>();
			if (Texts.IsValidIndex(Index + Column))
			{
				Add(Half, MakeText(Texts[Index + Column].Key, EQMTextStyle::Body, true), 1.f);
				Add(Half, MakeText(Texts[Index + Column].Value, EQMTextStyle::Body));
			}
			Add(Row, Half, 1.f, FMargin(Column * 24.f, 0.f, 0.f, 0.f));
		}
		Add(StatBox, Row, 0.f, FMargin(0.f, 2.f));
	}
}

UQMWidget* UQMCharacterPanel::GetFirstView() const
{
	return LeftSlots;
}

#undef LOCTEXT_NAMESPACE
