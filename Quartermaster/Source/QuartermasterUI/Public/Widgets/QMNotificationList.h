// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "UObject/StrongObjectPtr.h"
#include "Widgets/QMWidget.h"
#include "QMNotificationList.generated.h"

class UQMItemDefinition;

/** Short messages that disappear by themselves, such as the items a player has received. */
UCLASS(meta = (DisplayName = "Quartermaster Notifications"))
class QUARTERMASTERUI_API UQMNotificationList : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Older messages disappear if there are more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster", meta = (ClampMin = "1"))
	int32 MaxMessages = 6;

	/** Messages appear at the upper edge and slide down, instead of coming in from the right at the lower edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	bool bFromTop = false;

	/** Adds up if the same item arrives again while its message is still visible. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ShowItem(UQMItemDefinition* Item, int32 Quantity);

	/** Showing the same message again only makes it stay longer. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ShowMessage(const FText& Message, EQMUIIcon Icon, FLinearColor Color, float Duration = 0.f);

	/** Removes a message before its time is over. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void RemoveMessage(const FText& Message);

	/** Continues to show the messages of another list. Received items are left out, the player has seen them by now. */
	void TakeMessages(UQMNotificationList& Other);

protected:
	virtual void BuildTree() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FMessage
	{
		TStrongObjectPtr<UQMItemDefinition> Item;
		int32 Quantity = 0;
		FText Text;
		EQMUIIcon Icon = EQMUIIcon::None;
		FLinearColor Color = FLinearColor::White;
		float Remaining = 0.f;
		/** Grows from 0 to 1 when the message appears. */
		float Appearance = 0.f;
	};

	FMessage& AddMessage();

	TArray<FMessage> Messages;
};
