// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Widgets/QMWidget.h"
#include "QMHud.generated.h"

class UQMKeyCap;
class UQMNotificationList;
class UQMPrompt;
class UQMQuickBar;
class UTextBlock;

/**
 * What is visible while playing: the quick slots, a prompt for the thing in front of the character, and messages.
 * Everything except the messages disappears while the inventory screen is open.
 */
UCLASS(meta = (DisplayName = "Quartermaster HUD"))
class QUARTERMASTERUI_API UQMHud : public UQMWidget
{
	GENERATED_BODY()

public:
	/** The list of messages. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UQMNotificationList* GetNotifications() const { return Notifications; }

	/** The inventory screen has been opened or closed. */
	void SetScreenOpen(bool bOpen);

	/** Asks the player to answer an invitation. An empty text hides it. */
	void SetInvitation(const FText& Text);

protected:
	virtual void BuildTree() override;
	virtual void HandleTreeReady() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMQuickBar> QuickBar;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMPrompt> Prompt;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMNotificationList> Notifications;

	/** Tells the player that the character is carrying too much, or that something did not fit. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	/** Hidden while there is no invitation. */
	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> InvitationBox;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> InvitationText;

	UPROPERTY(BlueprintReadOnly, Category = "Quartermaster", meta = (BindWidgetOptional))
	TObjectPtr<UQMKeyCap> InvitationKey;

private:
	void UpdateParts();
	FText GetStatus() const;

	bool bScreenOpen = false;
	bool bInvited = false;
	float TimeSinceStatus = 1.f;
};
