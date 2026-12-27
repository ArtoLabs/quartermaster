// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "QMEditorMenus.h"

#include "ActorFactories/ActorFactoryBlueprint.h"
#include "ActorFactories/ActorFactoryClass.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "ContentBrowserMenuContexts.h"
#include "ContentBrowserModule.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/Selection.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Framework/Notifications/NotificationManager.h"
#include "GameFramework/Actor.h"
#include "IContentBrowserSingleton.h"
#include "Inventory/QMInventoryComponent.h"
#include "IPlacementModeModule.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "Misc/CoreDelegates.h"
#include "Misc/PackageName.h"
#include "Misc/ScopedSlowTask.h"
#include "QMEditorLibrary.h"
#include "QMEditorStyle.h"
#include "QMVersion.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "ToolMenus.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/Text/STextBlock.h"
#include "World/QMWorldItem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	const FName PlacementCategory(TEXT("Quartermaster"));

	FSimpleMulticastDelegate& PostEngineInit()
	{
#if QM_UE_AT_LEAST(5, 8)
		return FCoreDelegates::GetOnPostEngineInit();
#else
		return FCoreDelegates::OnPostEngineInit;
#endif
	}

	void OpenAssets(const TArray<UObject*>& Assets)
	{
		if (GEditor && Assets.Num() > 0)
		{
			GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAssets(Assets);
		}
	}

	/** A message in the corner of the screen, with a link to the assets it is about. */
	void Notify(const FText& Message, const TArray<UObject*>& Assets = {}, const FText& Link = FText(), bool bSuccess = true)
	{
		FNotificationInfo Info(Message);
		Info.ExpireDuration = Assets.Num() > 0 ? 8.f : 5.f;
		Info.Image = FQMEditorStyle::Get().GetBrush("Quartermaster.Item");
		if (Assets.Num() > 0)
		{
			TArray<TWeakObjectPtr<UObject>> Targets;
			for (UObject* Asset : Assets)
			{
				Targets.Add(Asset);
			}
			Info.HyperlinkText = Link;
			Info.Hyperlink = FSimpleDelegate::CreateLambda([Targets]()
			{
				TArray<UObject*> Objects;
				for (const TWeakObjectPtr<UObject>& Target : Targets)
				{
					if (UObject* Object = Target.Get())
					{
						Objects.Add(Object);
					}
				}
				OpenAssets(Objects);
			});
		}
		if (const TSharedPtr<SNotificationItem> Notification = FSlateNotificationManager::Get().AddNotification(Info))
		{
			Notification->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
		}
	}

	/** Without collision, there is no prompt in the game. That is hard to find out, so say it right away and offer to fix it. */
	void CheckCollision(const TArray<UObject*>& AssetsOrActors)
	{
		TArray<TWeakObjectPtr<UStaticMesh>> Meshes;
		for (UObject* Object : AssetsOrActors)
		{
			for (UStaticMesh* Mesh : UQMEditorLibrary::GetMeshesWithoutCollision(Object))
			{
				Meshes.AddUnique(Mesh);
			}
		}
		if (Meshes.Num() == 0)
		{
			return;
		}
		FNotificationInfo Info(Meshes.Num() == 1 ? FText::Format(LOCTEXT("NoCollisionOne", "{0} has no collision. Players cannot find it in the game."), FText::FromString(Meshes[0]->GetName()))
			: FText::Format(LOCTEXT("NoCollisionSeveral", "{0} meshes have no collision. Players cannot find them in the game."), Meshes.Num()));
		Info.ExpireDuration = 20.f;
		Info.HyperlinkText = LOCTEXT("AddCollision", "Add collision");
		const TSharedRef<TWeakPtr<SNotificationItem>> Warning = MakeShared<TWeakPtr<SNotificationItem>>();
		Info.Hyperlink = FSimpleDelegate::CreateLambda([Meshes, Warning]()
		{
			if (const TSharedPtr<SNotificationItem> Shown = Warning->Pin())
			{
				Shown->SetExpireDuration(0.f);
				Shown->ExpireAndFadeout();
			}
			TArray<UObject*> Changed;
			for (const TWeakObjectPtr<UStaticMesh>& Mesh : Meshes)
			{
				if (UQMEditorLibrary::AddCollision(Mesh.Get()))
				{
					Changed.Add(Mesh.Get());
				}
			}
			if (Changed.Num() > 0)
			{
				Notify(FText::Format(LOCTEXT("AddedCollision", "{0} {0}|plural(one=mesh has, other=meshes have) collision now. Remember to save."), Changed.Num()), Changed, LOCTEXT("OpenMeshes", "Open"));
			}
		});
		if (const TSharedPtr<SNotificationItem> Notification = FSlateNotificationManager::Get().AddNotification(Info))
		{
			Notification->SetCompletionState(SNotificationItem::CS_Fail);
			*Warning = Notification;
		}
	}

	// --------------------------------------------------------------------------------------------------------- Commands

	void MarkAssets(const TArray<UObject*>& Assets)
	{
		TArray<UObject*> Items;
		FScopedSlowTask Task(static_cast<float>(Assets.Num()), LOCTEXT("Marking", "Creating inventory items..."));
		Task.MakeDialogDelayed(0.5f, true);
		for (UObject* Asset : Assets)
		{
			if (Task.ShouldCancel())
			{
				break;
			}
			Task.EnterProgressFrame(1.f, Asset ? FText::FromString(Asset->GetName()) : FText());
			if (UQMItemDefinition* Item = UQMEditorLibrary::MarkAsItem(Asset))
			{
				Items.AddUnique(Item);
			}
		}
		if (Items.Num() == 1)
		{
			const UQMItemDefinition* Item = CastChecked<UQMItemDefinition>(Items[0]);
			Notify(FText::Format(LOCTEXT("MarkedOne", "{0} is now an inventory item. It can be picked up in the game."), Item->DisplayName), Items, LOCTEXT("EditItem", "Edit item"));
		}
		else if (Items.Num() > 1)
		{
			Notify(FText::Format(LOCTEXT("MarkedSeveral", "{0} assets are now inventory items."), Items.Num()), Items, LOCTEXT("EditItems", "Edit items"));
		}
		else
		{
			Notify(LOCTEXT("MarkedNone", "The selection could not be marked."), {}, FText(), false);
		}
		CheckCollision(Assets);
	}

	void UnmarkAssets(const TArray<UObject*>& Assets)
	{
		int32 Count = 0;
		for (UObject* Asset : Assets)
		{
			Count += UQMEditorLibrary::RemoveItemMark(Asset) ? 1 : 0;
		}
		Notify(FText::Format(LOCTEXT("Unmarked", "{0} {0}|plural(one=asset is no longer an inventory item, other=assets are no longer inventory items). The settings are kept in case you mark {0}|plural(one=it, other=them) again."),
			Count));
	}

	void EditItems(const TArray<UObject*>& Assets)
	{
		TArray<UObject*> Items;
		for (UObject* Asset : Assets)
		{
			if (UQMItemDefinition* Item = UQMEditorLibrary::GetItemOfMarkedAsset(Asset))
			{
				Items.AddUnique(Item);
			}
		}
		OpenAssets(Items);
	}

	void RenderIcons(const TArray<UObject*>& Assets)
	{
		int32 Count = 0;
		FScopedSlowTask Task(static_cast<float>(Assets.Num()), LOCTEXT("RenderingIcons", "Rendering icons..."));
		Task.MakeDialogDelayed(0.5f, true);
		for (UObject* Asset : Assets)
		{
			if (Task.ShouldCancel())
			{
				break;
			}
			Task.EnterProgressFrame();
			Count += UQMEditorLibrary::RenderItemIcon(Cast<UQMItemDefinition>(Asset)) ? 1 : 0;
		}
		Notify(FText::Format(LOCTEXT("RenderedIcons", "{0} {0}|plural(one=icon was, other=icons were) rendered."), Count), {}, FText(), Count > 0);
	}

	void AddInventories(const TArray<UObject*>& Assets)
	{
		TArray<UObject*> Changed;
		for (UObject* Asset : Assets)
		{
			if (UQMEditorLibrary::AddInventoryToBlueprint(Cast<UBlueprint>(Asset)))
			{
				Changed.Add(Asset);
			}
		}
		if (Changed.Num() > 0)
		{
			Notify(FText::Format(LOCTEXT("AddedInventories", "{0} {0}|plural(one=Blueprint has, other=Blueprints have) an inventory now."), Changed.Num()), Changed, LOCTEXT("OpenBlueprints", "Open"));
		}
		else
		{
			Notify(LOCTEXT("AddedNoInventory", "The selected Blueprints have an inventory already."), {}, FText(), false);
		}
		CheckCollision(Changed);
	}

	void CreateStorages(const TArray<UObject*>& Assets)
	{
		TArray<UObject*> Created;
		for (UObject* Asset : Assets)
		{
			if (UBlueprint* Blueprint = UQMEditorLibrary::CreateStorageBlueprint(Asset))
			{
				Created.Add(Blueprint);
			}
		}
		if (Created.Num() > 0)
		{
			TArray<FAssetData> Selection;
			for (UObject* Asset : Created)
			{
				Selection.Emplace(Asset);
			}
			FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser")).Get().SyncBrowserToAssets(Selection);
			Notify(FText::Format(LOCTEXT("CreatedStorages", "{0} storage {0}|plural(one=Blueprint was, other=Blueprints were) created. Drag {0}|plural(one=it, other=them) into the level."), Created.Num()), Created,
				LOCTEXT("OpenBlueprints", "Open"));
			CheckCollision(Created);
		}
	}

	// ------------------------------------------------------------------------------------------------------------ Menus

	void AddCommand(FToolMenuSection& Section, FName Name, const FText& Label, const FText& ToolTip, FName Icon, const TArray<FAssetData>& Assets, void (*Command)(const TArray<UObject*>&))
	{
		Section.AddMenuEntry(Name, Label, ToolTip, FQMEditorStyle::GetIcon(Icon), FUIAction(FExecuteAction::CreateLambda([Assets, Command]()
		{
			TArray<UObject*> Objects;
			for (const FAssetData& Asset : Assets)
			{
				if (UObject* Object = Asset.GetAsset())
				{
					Objects.Add(Object);
				}
			}
			Command(Objects);
		})));
	}

	bool IsActorBlueprint(const FAssetData& Asset)
	{
		if (!Asset.IsInstanceOf(UBlueprint::StaticClass()))
		{
			return false;
		}
		FString ParentClass;
		Asset.GetTagValue(FBlueprintTags::NativeParentClassPath, ParentClass);
		const UClass* Class = FindObject<UClass>(nullptr, *FPackageName::ExportTextPathToObjectPath(ParentClass));
		return Class && Class->IsChildOf<AActor>();
	}

	void FillAssetSection(FToolMenuSection& Section)
	{
		const UContentBrowserAssetContextMenuContext* Context = Section.FindContext<UContentBrowserAssetContextMenuContext>();
		const UQMItemRegistry* Registry = UQMItemRegistry::Get();
		if (!Context || !Registry)
		{
			return;
		}
		TArray<FAssetData> Unmarked;
		TArray<FAssetData> Marked;
		TArray<FAssetData> Items;
		TArray<FAssetData> Blueprints;
		TArray<FAssetData> Meshes;
		for (const FAssetData& Asset : Context->SelectedAssets)
		{
			if (Asset.IsInstanceOf(UQMItemDefinition::StaticClass()))
			{
				Items.Add(Asset);
			}
			else if (UQMEditorLibrary::CanBeMarked(Asset))
			{
				(Registry->FindDefinitionPath(Asset.GetSoftObjectPath()).IsNull() ? Unmarked : Marked).Add(Asset);
			}
			if (IsActorBlueprint(Asset))
			{
				Blueprints.Add(Asset);
			}
			if (Asset.IsInstanceOf(UStaticMesh::StaticClass()) || Asset.IsInstanceOf(USkeletalMesh::StaticClass()))
			{
				Meshes.Add(Asset);
			}
		}
		if (Unmarked.Num() > 0)
		{
			AddCommand(Section, "QMMark", LOCTEXT("Mark", "Mark as Inventory Item"),
				LOCTEXT("MarkTip", "Creates an item definition for the asset, with an icon and estimated properties. Everything made from the asset can be picked up and stored then."), "Quartermaster.Item", Unmarked, &MarkAssets);
		}
		if (Marked.Num() > 0)
		{
			AddCommand(Section, "QMEdit", LOCTEXT("EditMark", "Edit Inventory Item"), LOCTEXT("EditMarkTip", "Opens the item definition of the asset."), "Quartermaster.Edit", Marked, &EditItems);
			AddCommand(Section, "QMUnmark", LOCTEXT("Unmark", "Remove Inventory Item Mark"),
				LOCTEXT("UnmarkTip", "The asset can no longer be picked up or stored. The item definition stays and can be used again later."), "Quartermaster.Remove", Marked, &UnmarkAssets);
		}
		if (Items.Num() > 0)
		{
			AddCommand(Section, "QMRender", LOCTEXT("RenderIcons", "Render Item Icon"), LOCTEXT("RenderIconsTip", "Makes a new icon from the mesh or the actor of the item."), "Quartermaster.Render", Items, &RenderIcons);
		}
		if (Blueprints.Num() > 0)
		{
			AddCommand(Section, "QMAddInventory", LOCTEXT("AddInventoryToBlueprint", "Add Inventory"),
				LOCTEXT("AddInventoryToBlueprintTip", "Gives the actor an inventory. Characters get a backpack and equipment, everything else becomes a storage that can be opened."), "Quartermaster.Inventory", Blueprints, &AddInventories);
		}
		if (Meshes.Num() > 0)
		{
			AddCommand(Section, "QMCreateStorage", LOCTEXT("CreateStorage", "Create Storage Blueprint"),
				LOCTEXT("CreateStorageTip", "Creates an actor Blueprint with this mesh and an inventory: a chest, a cupboard, a barrel, or whatever the mesh shows."), "Quartermaster.Storage", Meshes, &CreateStorages);
		}
	}

	TArray<AActor*> GetSelectedActors()
	{
		TArray<AActor*> Actors;
		if (GEditor)
		{
			GEditor->GetSelectedActors()->GetSelectedObjects<AActor>(Actors);
		}
		return Actors;
	}

	void FillActorSection(FToolMenuSection& Section)
	{
		TArray<FAssetData> Unmarked;
		TArray<FAssetData> Marked;
		bool bCanAddInventory = false;
		const UQMItemRegistry* Registry = UQMItemRegistry::Get();
		for (const AActor* Actor : GetSelectedActors())
		{
			UObject* Asset = UQMEditorLibrary::GetMarkableAssetOfActor(Actor);
			if (Asset && Registry && UQMEditorLibrary::CanBeMarked(FAssetData(Asset)))
			{
				(Registry->FindDefinitionPath(FSoftObjectPath(Asset)).IsNull() ? Unmarked : Marked).AddUnique(FAssetData(Asset));
			}
			bCanAddInventory |= !Actor->FindComponentByClass<UQMInventoryComponent>();
		}
		if (Unmarked.Num() > 0)
		{
			AddCommand(Section, "QMMark", LOCTEXT("Mark", "Mark as Inventory Item"),
				LOCTEXT("MarkActorTip", "Marks the Blueprint or the mesh of the actor, so that all actors made from it can be picked up and stored."), "Quartermaster.Item", Unmarked, &MarkAssets);
		}
		if (Marked.Num() > 0)
		{
			AddCommand(Section, "QMEdit", LOCTEXT("EditMark", "Edit Inventory Item"), LOCTEXT("EditMarkTip", "Opens the item definition of the asset."), "Quartermaster.Edit", Marked, &EditItems);
		}
		if (bCanAddInventory)
		{
			Section.AddMenuEntry("QMAddInventory", LOCTEXT("AddInventoryToActor", "Add Inventory"),
				LOCTEXT("AddInventoryToActorTip", "Turns this actor into a storage that players can open. Its size determines how much fits into it."), FQMEditorStyle::GetIcon("Quartermaster.Inventory"),
				FUIAction(FExecuteAction::CreateLambda([]()
				{
					TArray<UObject*> Changed;
					for (AActor* Actor : GetSelectedActors())
					{
						if (!Actor->FindComponentByClass<UQMInventoryComponent>() && UQMEditorLibrary::AddInventoryToActor(Actor))
						{
							Changed.Add(Actor);
						}
					}
					Notify(FText::Format(LOCTEXT("AddedToActors", "{0} {0}|plural(one=actor has, other=actors have) an inventory now. Its settings are in the details panel."), Changed.Num()));
					CheckCollision(Changed);
				})));
		}
	}
}

void FQMEditorMenus::Register()
{
	StartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FQMEditorMenus::AddMenus));
	AddBadge();

	// The panel needs the actor factories, which do not exist yet while the editor starts.
	if (GEditor && GEditor->IsInitialized())
	{
		AddPlaceableObjects();
	}
	else
	{
		EngineHandle = PostEngineInit().AddStatic(&FQMEditorMenus::AddPlaceableObjects);
	}
}

void FQMEditorMenus::Unregister()
{
	PostEngineInit().Remove(EngineHandle);
	UToolMenus::UnRegisterStartupCallback(StartupHandle);
	UToolMenus::UnregisterOwner(this);
	if (FContentBrowserModule* ContentBrowser = FModuleManager::GetModulePtr<FContentBrowserModule>(TEXT("ContentBrowser")))
	{
		ContentBrowser->RemoveAssetViewExtraStateGenerator(BadgeHandle);
	}
	if (IPlacementModeModule::IsAvailable())
	{
		IPlacementModeModule::Get().UnregisterPlacementCategory(PlacementCategory);
	}
}

void FQMEditorMenus::AddMenus()
{
	FToolMenuOwnerScoped Owner(this);
	UToolMenu* AssetMenu = UToolMenus::Get()->ExtendMenu("ContentBrowser.AssetContextMenu");
	AssetMenu->AddSection("Quartermaster", LOCTEXT("MenuSection", "Quartermaster"), FToolMenuInsert("CommonAssetActions", EToolMenuInsertType::Before))
		.AddDynamicEntry("QuartermasterCommands", FNewToolMenuSectionDelegate::CreateStatic(&FillAssetSection));

	UToolMenu* ActorMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.ActorContextMenu");
	ActorMenu->AddSection("Quartermaster", LOCTEXT("MenuSection", "Quartermaster"), FToolMenuInsert("ActorOptions", EToolMenuInsertType::Before))
		.AddDynamicEntry("QuartermasterCommands", FNewToolMenuSectionDelegate::CreateStatic(&FillActorSection));
}

void FQMEditorMenus::AddPlaceableObjects()
{
	IPlacementModeModule& Placement = IPlacementModeModule::Get();
	if (!GEditor || !Placement.RegisterPlacementCategory(FPlacementCategoryInfo(LOCTEXT("PlacementCategory", "Quartermaster"), FQMEditorStyle::GetIcon("Quartermaster.Inventory"), PlacementCategory, TEXT("PMQuartermaster"), 45, false)))
	{
		return;
	}
	int32 Order = 0;
	const auto Add = [&Placement, &Order](const TSubclassOf<UActorFactory>& Factory, const FAssetData& Asset, const FText& Name)
	{
		const TSharedRef<FPlaceableItem> Item = MakeShared<FPlaceableItem>(GEditor->FindActorFactoryByClass(Factory), Asset, Order++);
		Item->DisplayName = Name;
		Placement.RegisterPlaceableItem(PlacementCategory, Item);
	};
	Add(UActorFactoryClass::StaticClass(), FAssetData(AQMWorldItem::StaticClass()), LOCTEXT("PlaceItem", "Item or Loot"));

	const TPair<const TCHAR*, FText> Objects[] =
	{
		{ TEXT("BP_QM_Chest"), LOCTEXT("PlaceChest", "Chest") },
		{ TEXT("BP_QM_LockedChest"), LOCTEXT("PlaceLockedChest", "Locked Chest") },
		{ TEXT("BP_QM_Crate"), LOCTEXT("PlaceCrate", "Crate") },
		{ TEXT("BP_QM_Barrel"), LOCTEXT("PlaceBarrel", "Barrel") },
		{ TEXT("BP_QM_MarketStall"), LOCTEXT("PlaceMarketStall", "Market Stall") },
		{ TEXT("BP_QM_Workbench"), LOCTEXT("PlaceWorkbench", "Workbench") },
		{ TEXT("BP_QM_Forge"), LOCTEXT("PlaceForge", "Forge") },
		{ TEXT("BP_QM_AlchemyTable"), LOCTEXT("PlaceAlchemyTable", "Alchemy Table") },
		{ TEXT("BP_QM_Campfire"), LOCTEXT("PlaceCampfire", "Campfire") }
	};
	IAssetRegistry& Assets = IAssetRegistry::GetChecked();
	Assets.ScanPathsSynchronous({ TEXT("/Quartermaster/Blueprints") });
	for (const TPair<const TCHAR*, FText>& Object : Objects)
	{
		const FAssetData Asset = Assets.GetAssetByObjectPath(FSoftObjectPath(FString::Printf(TEXT("/Quartermaster/Blueprints/%s.%s"), Object.Key, Object.Key)));
		if (Asset.IsValid())
		{
			Add(UActorFactoryBlueprint::StaticClass(), Asset, Object.Value);
		}
	}
}

void FQMEditorMenus::AddBadge()
{
	// The badge appears as soon as the asset is marked, even if the Content Browser is open already.
	const auto IsMarked = [](const FAssetData& Asset)
	{
		const FSoftObjectPath Path = Asset.GetSoftObjectPath();
		return TAttribute<EVisibility>::CreateLambda([Path]()
		{
			const UQMItemRegistry* Registry = UQMItemRegistry::Get();
			const FSoftObjectPath Definition = Registry ? Registry->FindDefinitionPath(Path) : FSoftObjectPath();
			return Definition.IsNull() || Definition == Path ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
		});
	};
	BadgeHandle = FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser")).AddAssetViewExtraStateGenerator(FAssetViewExtraStateGenerator(
		FOnGenerateAssetViewExtraStateIndicators::CreateLambda([IsMarked](const FAssetData& Asset) -> TSharedRef<SWidget>
		{
			if (!UQMEditorLibrary::CanBeMarked(Asset))
			{
				return SNullWidget::NullWidget;
			}
			return SNew(SImage).Image(FQMEditorStyle::Get().GetBrush("Quartermaster.Marked")).Visibility(IsMarked(Asset));
		}),
		FOnGenerateAssetViewExtraStateIndicators::CreateLambda([IsMarked](const FAssetData& Asset) -> TSharedRef<SWidget>
		{
			if (!UQMEditorLibrary::CanBeMarked(Asset))
			{
				return SNullWidget::NullWidget;
			}
			return SNew(STextBlock).Text(LOCTEXT("BadgeTip", "Inventory item: can be picked up and stored")).Visibility(IsMarked(Asset));
		})));
}

#undef LOCTEXT_NAMESPACE
