// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Engine/LocalPlayer.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateUser.h"
#include "QMUISubsystem.h"

/** Notices whether the player uses a gamepad or the mouse and the keyboard. Never consumes any input. */
class FQMInputDeviceWatcher : public IInputProcessor
{
public:
	explicit FQMInputDeviceWatcher(UQMUISubsystem& InOwner)
		: Owner(&InOwner)
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		Report(InKeyEvent, InKeyEvent.GetKey().IsGamepadKey());
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		// Sticks are never completely still.
		if (FMath::Abs(InAnalogInputEvent.GetAnalogValue()) > 0.35f)
		{
			Report(InAnalogInputEvent, InAnalogInputEvent.GetKey().IsGamepadKey());
		}
		return false;
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (!MouseEvent.GetCursorDelta().IsNearlyZero(1.0))
		{
			Report(MouseEvent, false);
		}
		return false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		Report(MouseEvent, false);
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("Quartermaster"); }

private:
	void Report(const FInputEvent& Event, bool bGamepad) const
	{
		UQMUISubsystem* UI = Owner.Get();
		const ULocalPlayer* Player = UI ? UI->GetLocalPlayer() : nullptr;
		const TSharedPtr<const FSlateUser> User = Player ? Player->GetSlateUser() : nullptr;
		if (User && static_cast<uint32>(User->GetUserIndex()) == Event.GetUserIndex())
		{
			UI->HandleInputDevice(bGamepad);
		}
	}

	TWeakObjectPtr<UQMUISubsystem> Owner;
};
