// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "AssetRegistry/AssetRegistryModule.h"
#include "CoreGlobals.h"
#include "Crafting/QMRecipe.h"
#include "GameDelegates.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemDefinition.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "QMCookContent.h"
#include "QMDetails.h"
#include "QMEditorMenus.h"
#include "QMEditorStyle.h"
#include "QMThumbnailRenderers.h"
#include "SQMItemManager.h"
#include "ThumbnailRendering/ThumbnailManager.h"
#include "UObject/SoftObjectPath.h"

/** Everything the plugin adds to the editor. */
class FQuartermasterEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		if (IsRunningCookCommandlet())
		{
			FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get().OnFilesLoaded().AddStatic(&QMCookContent::AnnounceAssets);
		}
		else
		{
			CookHandle = FGameDelegates::Get().GetModifyCookDelegate().AddRaw(this, &FQuartermasterEditorModule::HandleCookInEditor);
		}
		if (IsRunningCommandlet())
		{
			return;
		}
		FQMEditorStyle::Register();
		SQMItemManager::RegisterTab();
		Menus.Register();

		FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyEditor.RegisterCustomClassLayout(UQMItemDefinition::StaticClass()->GetFName(), FOnGetDetailCustomizationInstance::CreateStatic(&FQMItemDetails::MakeInstance));
		PropertyEditor.RegisterCustomClassLayout(UQMInventoryComponent::StaticClass()->GetFName(), FOnGetDetailCustomizationInstance::CreateStatic(&FQMInventoryDetails::MakeInstance));
		for (const FName Name : FQMItemEntryDetails::GetStructNames())
		{
			PropertyEditor.RegisterCustomPropertyTypeLayout(Name, FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FQMItemEntryDetails::MakeInstance));
		}

		UThumbnailManager::Get().RegisterCustomRenderer(UQMItemDefinition::StaticClass(), UQMItemThumbnailRenderer::StaticClass());
		UThumbnailManager::Get().RegisterCustomRenderer(UQMRecipe::StaticClass(), UQMItemThumbnailRenderer::StaticClass());
		bRegistered = true;
	}

	virtual void ShutdownModule() override
	{
		FGameDelegates::Get().GetModifyCookDelegate().Remove(CookHandle);
		if (!bRegistered)
		{
			return;
		}
		if (UObjectInitialized())
		{
			UThumbnailManager::Get().UnregisterCustomRenderer(UQMItemDefinition::StaticClass());
			UThumbnailManager::Get().UnregisterCustomRenderer(UQMRecipe::StaticClass());
			if (FPropertyEditorModule* PropertyEditor = FModuleManager::GetModulePtr<FPropertyEditorModule>(TEXT("PropertyEditor")))
			{
				PropertyEditor->UnregisterCustomClassLayout(UQMItemDefinition::StaticClass()->GetFName());
				PropertyEditor->UnregisterCustomClassLayout(UQMInventoryComponent::StaticClass()->GetFName());
				for (const FName Name : FQMItemEntryDetails::GetStructNames())
				{
					PropertyEditor->UnregisterCustomPropertyTypeLayout(Name);
				}
			}
			Menus.Unregister();
		}
		SQMItemManager::UnregisterTab();
		FQMEditorStyle::Unregister();
	}

private:
	/** Games can also be cooked without starting a separate process, which is an experimental option of the editor. */
	void HandleCookInEditor(TConstArrayView<const ITargetPlatform*> Platforms, TArray<FName>& PackagesToCook, TArray<FName>& PackagesToNeverCook)
	{
		if (PackagesToCook.Num() > 0)
		{
			for (const FSoftObjectPath& Path : QMCookContent::FindAssets())
			{
				PackagesToCook.AddUnique(FName(Path.GetLongPackageName()));
			}
		}
	}

	FQMEditorMenus Menus;
	FDelegateHandle CookHandle;
	bool bRegistered = false;
};

IMPLEMENT_MODULE(FQuartermasterEditorModule, QuartermasterEditor)
