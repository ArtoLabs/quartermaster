// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Crafting/QMCraftingComponent.h"

#include "Crafting/QMRecipe.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Inventory/QMInventoryComponent.h"
#include "Items/QMItemCondition.h"
#include "Items/QMItemDefinition.h"
#include "Items/QMItemRegistry.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "QMSettings.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "World/QMWorldItem.h"
#include "World/QMWorldSubsystem.h"

#define LOCTEXT_NAMESPACE "Quartermaster"

namespace
{
	constexpr int32 MaxQuantityPerJob = 999;
}

UQMCraftingComponent::UQMCraftingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UQMCraftingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQMCraftingComponent, Jobs);
	DOREPLIFETIME(UQMCraftingComponent, SpeedMultiplier);
}

void UQMCraftingComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	if (Owner->HasAuthority() && GetNetMode() != NM_Standalone && GetNetMode() != NM_Client && !Owner->GetIsReplicated())
	{
		Owner->SetReplicates(true);
	}
	if (UQMInventoryComponent* Inventory = GetStationInventory())
	{
		// Interacting with the station opens the crafting screen, which shows the station's storage as well.
		Inventory->ScreenSubject = this;
	}
}

void UQMCraftingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(JobTimer);

		// A station that is destroyed drops what was put into it.
		if (EndPlayReason == EEndPlayReason::Destroyed && GetOwner()->HasAuthority() && World->GetNetMode() != NM_Client && !World->bIsTearingDown)
		{
			while (Jobs.Num() > 0)
			{
				CancelJob(FMath::Abs(Jobs.Last().JobId));
			}
		}
	}
	Super::EndPlay(EndPlayReason);
}

bool UQMCraftingComponent::IsHandCrafting() const
{
	const AActor* Owner = GetOwner();
	return Owner && (Owner->IsA<APawn>() || Owner->IsA<AController>() || Owner->IsA<APlayerState>());
}

UQMInventoryComponent* UQMCraftingComponent::GetStationInventory() const
{
	return IsHandCrafting() ? nullptr : UQMInventoryComponent::FindOn(GetOwner());
}

FText UQMCraftingComponent::GetStationName() const
{
	if (!DisplayName.IsEmpty())
	{
		return DisplayName;
	}
	if (IsHandCrafting())
	{
		return LOCTEXT("HandCrafting", "Crafting");
	}
	if (const UQMInventoryComponent* Inventory = GetStationInventory())
	{
		return Inventory->GetInventoryName();
	}
	if (Stations.Num() > 0)
	{
		FString Name = Stations.First().ToString();
		int32 LastDot = INDEX_NONE;
		if (Name.FindLastChar(TEXT('.'), LastDot))
		{
			Name.RightChopInline(LastDot + 1);
		}
		return FText::FromString(FName::NameToDisplayString(Name, false));
	}
	return LOCTEXT("GenericStation", "Crafting Station");
}

// ---------------------------------------------------------------------------------------------------------------- Recipes

bool UQMCraftingComponent::IsOffered(const UQMRecipe& Recipe) const
{
	if (OnlyRecipes.Num() > 0)
	{
		return OnlyRecipes.Contains(&Recipe);
	}
	return Recipe.Station.IsValid() ? Stations.HasTag(Recipe.Station) : bOfferHandRecipes;
}

TArray<UQMRecipe*> UQMCraftingComponent::GetRecipes(const UQMInventoryComponent* Crafter) const
{
	TArray<UQMRecipe*> Result;
	const bool bChosen = OnlyRecipes.Num() > 0;
	for (UQMRecipe* Recipe : bChosen ? ObjectPtrDecay(OnlyRecipes) : UQMRecipe::GetAllRecipes())
	{
		if (!Recipe || !IsOffered(*Recipe))
		{
			continue;
		}
		// The examples of the plugin do not belong into a game that has not asked for them.
		const bool bKnownByEveryone = Recipe->bKnownFromStart && (bChosen || !UQMItemRegistry::IsSample(FSoftObjectPath(Recipe)));
		if (bKnownByEveryone || (Crafter && Crafter->KnowsRecipe(Recipe)))
		{
			Result.Add(Recipe);
		}
	}
	return Result;
}

TArray<UQMInventoryComponent*> UQMCraftingComponent::GetSources(UQMInventoryComponent& Crafter) const
{
	TArray<UQMInventoryComponent*> Sources = { &Crafter };
	if (UQMInventoryComponent* StationInventory = GetStationInventory())
	{
		Sources.AddUnique(StationInventory);
	}
	if (bUseNearbyContainers)
	{
		if (const UQMWorldSubsystem* Subsystem = UQMWorldSubsystem::Get(this))
		{
			for (UQMInventoryComponent* Container : Subsystem->FindUsableContainers(Crafter, ContainerRadius, EQMAccess::Withdraw))
			{
				Sources.AddUnique(Container);
			}
		}
	}
	return Sources;
}

namespace
{
	/** Items that may be used up. Equipped, protected and filled items are left alone, but may serve as tools. */
	bool IsUsableAsMaterial(const UQMInventoryComponent& Inventory, const FQMInventoryEntry& Entry, const FQMIngredient& Ingredient)
	{
		if (!Ingredient.Accepts(Entry.Item) || Entry.Item.HasFlag(EQMItemFlags::Reserved))
		{
			return false;
		}
		if (Ingredient.bIsTool)
		{
			return !Entry.Item.IsBroken();
		}
		const bool bFilled = Inventory.GetEntries().ContainsByPredicate([&Entry](const FQMInventoryEntry& Other) { return Other.Slot.Container.OwnerItem == Entry.Item.Id; });
		return !bFilled && !Entry.Item.HasFlag(EQMItemFlags::Locked | EQMItemFlags::Favorite) && !Inventory.IsEquipped(Entry.Item.Id);
	}
}

TArray<FQMIngredientStatus> UQMCraftingComponent::GetIngredientStatus(const UQMRecipe* Recipe, UQMInventoryComponent* Crafter, int32 Quantity) const
{
	TArray<FQMIngredientStatus> Result;
	if (!Recipe || !Crafter)
	{
		return Result;
	}

	// Items that several ingredients could use are only counted once.
	const TArray<UQMInventoryComponent*> Sources = GetSources(*Crafter);
	TMap<FGuid, int32> Left;
	for (const UQMInventoryComponent* Source : Sources)
	{
		for (const FQMInventoryEntry& Entry : Source->GetEntries())
		{
			Left.Add(Entry.Item.Id, Entry.Item.Quantity);
		}
	}
	for (const FQMIngredient& Ingredient : Recipe->Ingredients)
	{
		FQMIngredientStatus& Status = Result.AddDefaulted_GetRef();
		Status.Required = Ingredient.bIsTool ? Ingredient.Quantity : static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Ingredient.Quantity) * FMath::Max(1, Quantity), MAX_int32));
		int64 Available = 0;
		int32 Reserved = 0;
		for (const UQMInventoryComponent* Source : Sources)
		{
			for (const FQMInventoryEntry& Entry : Source->GetEntries())
			{
				if (IsUsableAsMaterial(*Source, Entry, Ingredient))
				{
					int32& Units = Left.FindOrAdd(Entry.Item.Id);
					Available += Units;
					const int32 Used = Ingredient.bIsTool ? 0 : FMath::Min(Units, Status.Required - Reserved);
					Units -= Used;
					Reserved += Used;
				}
			}
		}
		Status.Available = static_cast<int32>(FMath::Min<int64>(Available, MAX_int32));
	}
	return Result;
}

int32 UQMCraftingComponent::GetMaxCraftable(const UQMRecipe* Recipe, UQMInventoryComponent* Crafter) const
{
	if (!Recipe || !Crafter || CanCraft(Recipe, Crafter, 1).Code != EQMResult::Success)
	{
		return 0;
	}
	int32 Low = 1;
	int32 High = MaxQuantityPerJob;
	while (Low < High)
	{
		const int32 Middle = (Low + High + 1) / 2;
		const bool bEnough = !GetIngredientStatus(Recipe, Crafter, Middle).ContainsByPredicate([](const FQMIngredientStatus& Status) { return Status.Available < Status.Required; });
		(bEnough ? Low : High) = bEnough ? Middle : Middle - 1;
	}
	return Low;
}

EQMResult UQMCraftingComponent::CheckReach(const UQMInventoryComponent& Crafter) const
{
	if (IsHandCrafting())
	{
		return Crafter.GetAvatar() && (Crafter.GetOwner() == GetOwner() || Crafter.GetAvatar() == GetOwner()) ? EQMResult::Success : EQMResult::AccessDenied;
	}
	if (const UQMInventoryComponent* Inventory = GetStationInventory(); Inventory && Inventory->bLocked)
	{
		return EQMResult::ContainerLocked;
	}
	return UQMInventoryComponent::GetDistanceBetween(Crafter.GetAvatar(), GetOwner()) <= UQMSettings::Get().AccessDistance ? EQMResult::Success : EQMResult::OutOfRange;
}

FQMOperationResult UQMCraftingComponent::CanCraft(const UQMRecipe* Recipe, UQMInventoryComponent* Crafter, int32 Quantity) const
{
	if (!Recipe || !Crafter || Quantity <= 0 || Quantity > MaxQuantityPerJob || Recipe->Results.Num() == 0)
	{
		return FQMOperationResult(EQMResult::InvalidRequest, Quantity);
	}
	if (const EQMResult Reach = CheckReach(*Crafter); Reach != EQMResult::Success)
	{
		return FQMOperationResult(Reach, Quantity);
	}
	if (!IsOffered(*Recipe))
	{
		return FQMOperationResult(EQMResult::NotAccepted, Quantity);
	}
	if (!Recipe->bKnownFromStart && !Crafter->KnowsRecipe(Recipe))
	{
		return FQMOperationResult::Fail(EQMResult::RequirementsNotMet, LOCTEXT("RecipeUnknown", "You do not know this recipe"));
	}
	FText Unmet;
	if (!UQMItemCondition::AreAllMet(Recipe->Requirements, Crafter->GetAvatar(), Crafter, &Unmet))
	{
		return FQMOperationResult::Fail(EQMResult::RequirementsNotMet, FText::Format(LOCTEXT("RecipeRequires", "Requires {0}"), Unmet));
	}
	if (Jobs.Num() >= MaxJobs)
	{
		return FQMOperationResult::Fail(EQMResult::InUse, LOCTEXT("QueueFull", "Too many orders"));
	}
	const TArray<FQMIngredientStatus> Status = GetIngredientStatus(Recipe, Crafter, Quantity);
	for (int32 Index = 0; Index < Status.Num(); ++Index)
	{
		if (Status[Index].Available < Status[Index].Required)
		{
			return FQMOperationResult::Fail(EQMResult::NotEnoughItems, FText::Format(LOCTEXT("RecipeMissing", "Not enough {0}"), Recipe->Ingredients[Index].GetDisplayName()));
		}
	}
	return FQMOperationResult(EQMResult::Success, Quantity, Quantity);
}

// --------------------------------------------------------------------------------------------------------------- Crafting

bool UQMCraftingComponent::TakeMaterials(const UQMRecipe& Recipe, const TArray<UQMInventoryComponent*>& Sources, FQMCraftingMaterials& OutMaterials) const
{
	for (const FQMIngredient& Ingredient : Recipe.Ingredients)
	{
		int32 Remaining = Ingredient.Quantity;
		for (UQMInventoryComponent* Source : Sources)
		{
			// Small stacks first, which frees slots.
			TArray<FQMInventoryEntry> Entries = Source->GetEntries().FilterByPredicate([&](const FQMInventoryEntry& Entry) { return IsUsableAsMaterial(*Source, Entry, Ingredient); });
			Entries.Sort([](const FQMInventoryEntry& A, const FQMInventoryEntry& B) { return A.Item.Quantity != B.Item.Quantity ? A.Item.Quantity < B.Item.Quantity : A.Slot.Index > B.Slot.Index; });
			for (const FQMInventoryEntry& Entry : Entries)
			{
				if (Remaining <= 0)
				{
					break;
				}
				const int32 Units = FMath::Min(Remaining, Entry.Item.Quantity);
				Remaining -= Units;
				if (Ingredient.bIsTool)
				{
					if (Ingredient.ToolWear > 0.f)
					{
						Source->ModifyDurability(Entry.Item.Id, -Ingredient.ToolWear);
					}
					continue;
				}
				if (Source->RemoveItem(Entry.Item.Id, Units).Processed != Units)
				{
					return false;
				}
				OutMaterials.Items.Add_GetRef(Entry.Item).Quantity = Units;
			}
		}
		if (Remaining > 0)
		{
			return false;
		}
	}
	return true;
}

FQMOperationResult UQMCraftingComponent::Craft(UQMRecipe* Recipe, UQMInventoryComponent* Crafter, int32 Quantity)
{
	if (!GetOwner()->HasAuthority() || GetNetMode() == NM_Client)
	{
		return FQMOperationResult(EQMResult::NotAuthority, Quantity);
	}
	const FQMOperationResult Check = CanCraft(Recipe, Crafter, Quantity);
	if (!Check.Succeeded())
	{
		return Check;
	}

	const TArray<UQMInventoryComponent*> Sources = GetSources(*Crafter);
	FQMCraftingStock Stock;
	{
		FQMInventoryTransaction Transaction({});
		for (UQMInventoryComponent* Source : Sources)
		{
			Transaction.Enlist(Source);
		}
		for (int32 Unit = 0; Unit < Quantity; ++Unit)
		{
			if (!TakeMaterials(*Recipe, Sources, Stock.Units.AddDefaulted_GetRef()))
			{
				return FQMOperationResult(EQMResult::NotEnoughItems, Quantity);
			}
		}
		Transaction.Commit();
	}

	FQMCraftingJob& Job = Jobs.AddDefaulted_GetRef();
	Job.JobId = NextJobId++;
	Job.Recipe = Recipe;
	Job.Crafter = Crafter;
	Job.Remaining = Quantity;
	Job.Duration = Recipe->CraftTime / FMath::Max(0.01f, SpeedMultiplier);
	Materials.Add(Job.JobId, MoveTemp(Stock));
	if (Jobs.Num() == 1)
	{
		StartNextJob();
	}
	NotifyQueueChanged();
	return FQMOperationResult(EQMResult::Success, Quantity, Quantity);
}

void UQMCraftingComponent::StartNextJob()
{
	// Recipes that take no time are finished right here, one after the other.
	while (Jobs.Num() > 0 && Jobs[0].Duration <= 0.f)
	{
		const int32 JobId = Jobs[0].JobId;
		FinishCurrentUnit();
		if (Jobs.Num() > 0 && Jobs[0].JobId == JobId && Jobs[0].Duration > 0.f)
		{
			break;
		}
	}
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(JobTimer);
	if (Jobs.Num() > 0)
	{
		const UQMInventoryComponent* Clock = Jobs[0].Crafter;
		// A start time of 0 means that a job is still waiting.
		Jobs[0].StartTime = FMath::Max(Clock ? Clock->GetServerTime() : GetWorld()->GetTimeSeconds(), UE_DOUBLE_KINDA_SMALL_NUMBER);
		Timers.SetTimer(JobTimer, FTimerDelegate::CreateWeakLambda(this, [this]
		{
			FinishCurrentUnit();
			StartNextJob();
			NotifyQueueChanged();
		}), Jobs[0].Duration, false);
	}
}

void UQMCraftingComponent::FinishCurrentUnit()
{
	if (Jobs.Num() == 0)
	{
		return;
	}
	FQMCraftingJob& Job = Jobs[0];
	UQMRecipe* Recipe = Job.Recipe;
	UQMInventoryComponent* Crafter = Job.Crafter;
	if (FQMCraftingStock* Stock = Materials.Find(Job.JobId); Stock && Stock->Units.Num() > 0)
	{
		Stock->Units.Pop();
	}
	if (--Job.Remaining <= 0)
	{
		Materials.Remove(Job.JobId);
		Jobs.RemoveAt(0);
	}
	if (Recipe)
	{
		ProduceResults(*Recipe, IsValid(Crafter) ? Crafter : nullptr);
	}
}

void UQMCraftingComponent::ProduceResults(const UQMRecipe& Recipe, UQMInventoryComponent* Crafter)
{
	FRandomStream Random(FMath::Rand());
	TArray<FQMItemInstance> Results;
	for (const FQMRecipeResult& Result : Recipe.Results)
	{
		if (Result.Item && Result.Quantity > 0 && (Result.Chance >= 1.f || Random.FRand() < Result.Chance))
		{
			const int32 UnitsPerInstance = Result.Item->GetMaxStackSize() > 1 ? Result.Quantity : 1;
			for (int32 Made = 0; Made < Result.Quantity; Made += UnitsPerInstance)
			{
				Results.Add(Result.Item->CreateInstance(UnitsPerInstance, 0, Random));
			}
		}
	}
	for (const FQMItemInstance& Result : Results)
	{
		Deliver(Result, Crafter, EQMAcquireReason::Crafted);
	}
	OnCrafted.Broadcast(this, const_cast<UQMRecipe*>(&Recipe), Crafter, Results);
}

void UQMCraftingComponent::Deliver(const FQMItemInstance& Item, UQMInventoryComponent* Crafter, EQMAcquireReason Reason)
{
	// Straight to the player who ordered it, if that player is still around.
	if (Crafter && Crafter->HasInventoryAuthority() && CheckReach(*Crafter) == EQMResult::Success)
	{
		Crafter->GiveItem(Item, Reason);
		return;
	}
	FQMItemInstance Rest = Item;
	if (UQMInventoryComponent* StationInventory = GetStationInventory(); StationInventory && !GetOwner()->IsActorBeingDestroyed())
	{
		Rest.Quantity = StationInventory->AddItemInstance(Rest).GetRemainder();
	}
	if (Rest.Quantity > 0 && GetWorld())
	{
		// Next to the station.
		const FBox Bounds = QMInteraction::GetBounds(GetOwner());
		const FVector Center = Bounds.IsValid ? Bounds.GetCenter() : GetOwner()->GetActorLocation();
		const double Radius = Bounds.IsValid ? Bounds.GetExtent().Size2D() : 0.0;
		const FVector Direction = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();
		const FVector Location(FVector2D(Center + Direction * (Radius + 30.0)), Bounds.IsValid ? Bounds.Min.Z + 2.0 : Center.Z);
		if (AQMWorldItem* WorldItem = AQMWorldItem::Spawn(*GetWorld(), FTransform(Location)))
		{
			Rest.Id = FGuid::NewGuid();
			WorldItem->GetInventory()->AddItemInstance(Rest);
			WorldItem->PlayToss(Center);
		}
	}
}

bool UQMCraftingComponent::CancelJob(int32 JobId)
{
	const int32 Index = Jobs.IndexOfByPredicate([JobId](const FQMCraftingJob& Job) { return Job.JobId == JobId; });
	if (Index == INDEX_NONE || !GetOwner()->HasAuthority() || GetNetMode() == NM_Client)
	{
		return false;
	}
	UQMInventoryComponent* Crafter = IsValid(Jobs[Index].Crafter) ? ToRawPtr(Jobs[Index].Crafter) : nullptr;
	FQMCraftingStock Stock;
	Materials.RemoveAndCopyValue(JobId, Stock);
	Jobs.RemoveAt(Index);

	// Hand back equal materials as one stack.
	TArray<FQMItemInstance> Returned;
	for (const FQMCraftingMaterials& Unit : Stock.Units)
	{
		for (const FQMItemInstance& Item : Unit.Items)
		{
			FQMItemInstance* Same = Item.Definition && Item.Definition->GetMaxStackSize() > 1 ? Returned.FindByPredicate([&Item](const FQMItemInstance& Other) { return Other.CanStackWith(Item); }) : nullptr;
			if (Same)
			{
				Same->Quantity += Item.Quantity;
			}
			else
			{
				Returned.Add(Item);
			}
		}
	}
	for (const FQMItemInstance& Item : Returned)
	{
		Deliver(Item, Crafter, EQMAcquireReason::Refunded);
	}
	if (Index == 0)
	{
		StartNextJob();
	}
	NotifyQueueChanged();
	return true;
}

float UQMCraftingComponent::GetJobProgress(int32 JobId) const
{
	const FQMCraftingJob* Job = Jobs.FindByPredicate([JobId](const FQMCraftingJob& Candidate) { return Candidate.JobId == JobId; });
	if (!Job || Job->StartTime <= 0.0 || Job->Duration <= 0.f)
	{
		return 0.f;
	}
	const double Now = Job->Crafter ? Job->Crafter->GetServerTime() : GetWorld()->GetTimeSeconds();
	return FMath::Clamp(static_cast<float>(Now - Job->StartTime) / Job->Duration, 0.f, 1.f);
}

void UQMCraftingComponent::PlayWorkSound()
{
	const double WorkTime = Jobs.Num() > 0 ? Jobs[0].StartTime : 0.0;
	if (WorkSound && WorkTime > 0.0 && WorkTime != LastWorkTime && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WorkSound, GetOwner()->GetActorLocation());
	}
	LastWorkTime = WorkTime;
}

void UQMCraftingComponent::NotifyQueueChanged()
{
	PlayWorkSound();
	OnQueueChanged.Broadcast(this);
	if (GetNetMode() != NM_Standalone)
	{
		GetOwner()->ForceNetUpdate();
	}
}

void UQMCraftingComponent::OnRep_Jobs()
{
	PlayWorkSound();
	OnQueueChanged.Broadcast(this);
}

// ------------------------------------------------------------------------------------------------ Interaction and requests

bool UQMCraftingComponent::GetInteraction_Implementation(UQMInventoryComponent* User, FQMInteractionInfo& Info) const
{
	if (IsHandCrafting())
	{
		return false;
	}
	Info.Action = LOCTEXT("ActionUseStation", "Use");
	Info.Name = GetStationName();
	return true;
}

FQMOperationResult UQMCraftingComponent::Interact_Implementation(UQMInventoryComponent* User, bool bAlternate)
{
	if (!User || IsHandCrafting())
	{
		return FQMOperationResult(EQMResult::InvalidRequest);
	}
	if (UQMInventoryComponent* StationInventory = GetStationInventory(); StationInventory && StationInventory->bCanBeOpened)
	{
		return StationInventory->OpenFor(User);
	}
	User->OpenScreen(this);
	return FQMOperationResult(EQMResult::Success, 1, 1);
}

FQMOperationResult UQMCraftingComponent::HandleRequest(UQMInventoryComponent& Requester, const FQMRequest& Request)
{
	if (Request.Type == EQMRequestType::Craft)
	{
		return Craft(Cast<UQMRecipe>(Request.Asset), &Requester, FMath::Max(1, Request.Quantity));
	}
	if (Request.Type == EQMRequestType::CancelCraft)
	{
		const FQMCraftingJob* Job = Jobs.FindByPredicate([&Request](const FQMCraftingJob& Candidate) { return Candidate.JobId == Request.Parameter; });
		if (!Job || Job->Crafter != &Requester)
		{
			// Nobody can cancel the orders of others.
			return FQMOperationResult(Job ? EQMResult::AccessDenied : EQMResult::ItemNotFound);
		}
		return FQMOperationResult(CancelJob(Request.Parameter) ? EQMResult::Success : EQMResult::InvalidRequest);
	}
	return FQMOperationResult(EQMResult::InvalidRequest);
}

#undef LOCTEXT_NAMESPACE
