// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMUISettings.h"

#include "Materials/MaterialInterface.h"
#include "QMPreviewStage.h"
#include "QMUITheme.h"
#include "Widgets/QMHud.h"
#include "Widgets/QMScreen.h"

UQMUISettings::UQMUISettings()
	: Theme(FSoftObjectPath(TEXT("/Quartermaster/UI/Themes/DA_QM_Theme_Slate.DA_QM_Theme_Slate")))
	, ScreenClass(UQMScreen::StaticClass())
	, HudClass(UQMHud::StaticClass())
	, PreviewStageClass(AQMPreviewStage::StaticClass())
	, PreviewMaterial(FSoftObjectPath(TEXT("/Quartermaster/UI/Materials/M_QM_Preview.M_QM_Preview")))
	, CloseKey(EKeys::Escape, EKeys::Gamepad_FaceButton_Right)
	, PrimaryKey(EKeys::E, EKeys::Gamepad_FaceButton_Bottom)
	, TransferKey(EKeys::T, EKeys::Gamepad_FaceButton_Left)
	, MenuKey(EKeys::M, EKeys::Gamepad_FaceButton_Top)
	, MoveKey(EKeys::SpaceBar, EKeys::Gamepad_RightTrigger)
	, RotateKey(EKeys::R, EKeys::Gamepad_RightShoulder)
	, SplitKey(EKeys::X, EKeys::Gamepad_LeftTrigger)
	, DropKey(EKeys::Q, EKeys::Gamepad_RightThumbstick)
	, FavoriteKey(EKeys::F, EKeys::Gamepad_LeftThumbstick)
	, NextTabKey(EKeys::Tab, EKeys::Gamepad_LeftShoulder)
{
}
