// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "InputCoreTypes.h"
#include "Widgets/QMWidget.h"
#include "QMKeyHints.generated.h"

class UHorizontalBox;
struct FQMKeyBinding;

/** A key and what it does. */
USTRUCT(BlueprintType)
struct QUARTERMASTERUI_API FQMKeyHint
{
	GENERATED_BODY()

	FQMKeyHint() = default;
	FQMKeyHint(const FKey& InKey, const FText& InText) : Key(InKey), Text(InText) {}

	/** The key. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FKey Key;

	/** What it does. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quartermaster")
	FText Text;
};

/** The picture of a key. While a key has to be held, it shows the progress. */
UCLASS(meta = (DisplayName = "Quartermaster Key"))
class QUARTERMASTERUI_API UQMKeyCap : public UQMWidget
{
	GENERATED_BODY()

public:
	/** The key to show. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetKey(const FKey& NewKey);

	/** How long the key has been held, from 0 to 1. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetProgress(float NewProgress) { Progress = NewProgress; }

protected:
	virtual void BuildTree() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<class USizeBox> Frame;

	FKey Key;
	FString Name;
	float Progress = 0.f;
};

/** A line of keys with explanations. */
UCLASS(meta = (DisplayName = "Quartermaster Key Hints"))
class QUARTERMASTERUI_API UQMKeyHints : public UQMWidget
{
	GENERATED_BODY()

public:
	/** Replaces all hints. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void SetHints(const TArray<FQMKeyHint>& NewHints);

protected:
	virtual void BuildTree() override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> HintBox;

private:
	TArray<FQMKeyHint> Hints;
};
