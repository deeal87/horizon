// HORIZON – Islands of Tomorrow
#include "Inventory/HorizonInventoryComponent.h"

#include "Algo/AllOf.h"
#include "Core/HorizonLog.h"
#include "Net/UnrealNetwork.h"

void FHorizonInventoryList::PostReplicatedAdd(const TArrayView<int32>&, int32)
{
	if (Owner) { Owner->BroadcastChanged(); }
}

void FHorizonInventoryList::PostReplicatedChange(const TArrayView<int32>&, int32)
{
	if (Owner) { Owner->BroadcastChanged(); }
}

void FHorizonInventoryList::PreReplicatedRemove(const TArrayView<int32>&, int32)
{
	if (Owner) { Owner->BroadcastChanged(); }
}

UHorizonInventoryComponent::UHorizonInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UHorizonInventoryComponent::OnRegister()
{
	Super::OnRegister();
	Items.Owner = this;
}

void UHorizonInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UHorizonInventoryComponent, Items, COND_OwnerOnly);
}

bool UHorizonInventoryComponent::HasAuthority() const
{
	return GetOwner() && GetOwner()->HasAuthority();
}

FHorizonInventoryEntry* UHorizonInventoryComponent::FindEntry(const FGameplayTag& ItemId)
{
	return Items.Entries.FindByPredicate([&](const FHorizonInventoryEntry& E) { return E.ItemId == ItemId; });
}

int32 UHorizonInventoryComponent::GetCount(const FGameplayTag& ItemId) const
{
	const FHorizonInventoryEntry* Entry = Items.Entries.FindByPredicate([&](const FHorizonInventoryEntry& E) { return E.ItemId == ItemId; });
	return Entry ? Entry->Count : 0;
}

bool UHorizonInventoryComponent::HasItems(TConstArrayView<FHorizonItemStack> Stacks) const
{
	return Algo::AllOf(Stacks, [this](const FHorizonItemStack& S) { return GetCount(S.ItemId) >= S.Count; });
}

int32 UHorizonInventoryComponent::AddItem(const FGameplayTag& ItemId, int32 Count, bool bNotifyOwner)
{
	if (!HasAuthority() || !ItemId.IsValid() || Count <= 0)
	{
		return 0;
	}
	const FHorizonItemDef* Def = UHorizonGameData::Get().FindItem(ItemId);
	if (!Def)
	{
		UE_LOG(LogHorizon, Warning, TEXT("AddItem: unknown item %s"), *ItemId.ToString());
		return 0;
	}

	FHorizonInventoryEntry* Entry = FindEntry(ItemId);
	if (!Entry)
	{
		Entry = &Items.Entries.AddDefaulted_GetRef();
		Entry->ItemId = ItemId;
	}
	const int32 Added = FMath::Min(Count, Def->MaxStack - Entry->Count);
	if (Added <= 0)
	{
		return 0;
	}
	Entry->Count += Added;
	Items.MarkItemDirty(*Entry);
	BroadcastChanged();
	if (bNotifyOwner)
	{
		ClientItemGained(ItemId, Added);
	}
	return Added;
}

bool UHorizonInventoryComponent::RemoveItems(TConstArrayView<FHorizonItemStack> Stacks)
{
	if (!HasAuthority() || !HasItems(Stacks))
	{
		return false;
	}
	for (const FHorizonItemStack& Stack : Stacks)
	{
		FHorizonInventoryEntry* Entry = FindEntry(Stack.ItemId);
		Entry->Count -= Stack.Count;
		Items.MarkItemDirty(*Entry);
	}
	const int32 Removed = Items.Entries.RemoveAll([](const FHorizonInventoryEntry& E) { return E.Count <= 0; });
	if (Removed > 0)
	{
		Items.MarkArrayDirty();
	}
	BroadcastChanged();
	return true;
}

TArray<FHorizonItemStack> UHorizonInventoryComponent::ToStacks() const
{
	TArray<FHorizonItemStack> Result;
	Result.Reserve(Items.Entries.Num());
	for (const FHorizonInventoryEntry& E : Items.Entries)
	{
		Result.Add({E.ItemId, E.Count});
	}
	return Result;
}

void UHorizonInventoryComponent::FromStacks(TConstArrayView<FHorizonItemStack> Stacks)
{
	if (!HasAuthority())
	{
		return;
	}
	Items.Entries.Reset();
	Items.MarkArrayDirty();
	for (const FHorizonItemStack& S : Stacks)
	{
		AddItem(S.ItemId, S.Count, false); // Re-validates against current item definitions.
	}
	BroadcastChanged();
}

void UHorizonInventoryComponent::ClientItemGained_Implementation(FGameplayTag ItemId, int32 Count)
{
	OnItemGained.Broadcast(ItemId, Count);
}

int32 UHorizonInventoryComponent::GetSpaceFor(const FGameplayTag& ItemId) const
{
	const FHorizonItemDef* Def = UHorizonGameData::Get().FindItem(ItemId);
	return Def ? FMath::Max(0, Def->MaxStack - GetCount(ItemId)) : 0;
}

bool UHorizonInventoryComponent::CanAdd(TConstArrayView<FHorizonItemStack> Stacks) const
{
	TMap<FGameplayTag, int32> Needed;
	for (const FHorizonItemStack& S : Stacks)
	{
		Needed.FindOrAdd(S.ItemId) += S.Count;
	}
	for (const TPair<FGameplayTag, int32>& N : Needed)
	{
		if (GetSpaceFor(N.Key) < N.Value)
		{
			return false;
		}
	}
	return true;
}

void UHorizonSharedInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// The settlement storage belongs to everyone: replicate to all connections, not only the owner.
	ResetReplicatedLifetimeProperty(StaticClass(), UHorizonInventoryComponent::StaticClass(), FName(TEXT("Items")), COND_None, OutLifetimeProps);
}
