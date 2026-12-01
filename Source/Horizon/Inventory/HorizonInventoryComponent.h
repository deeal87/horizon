// HORIZON – Islands of Tomorrow
#pragma once

#include "Components/ActorComponent.h"
#include "Core/HorizonGameData.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "HorizonInventoryComponent.generated.h"

class UHorizonInventoryComponent;

USTRUCT()
struct FHorizonInventoryEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY()
	FGameplayTag ItemId;

	UPROPERTY()
	int32 Count = 0;
};

USTRUCT()
struct FHorizonInventoryList : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FHorizonInventoryEntry> Entries;

	/** Not a UPROPERTY on purpose: must never be copied from an archetype. Set in OnRegister. */
	UHorizonInventoryComponent* Owner = nullptr;

	void PostReplicatedAdd(const TArrayView<int32>& AddedIndices, int32 FinalSize);
	void PostReplicatedChange(const TArrayView<int32>& ChangedIndices, int32 FinalSize);
	void PreReplicatedRemove(const TArrayView<int32>& RemovedIndices, int32 FinalSize);

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FHorizonInventoryEntry, FHorizonInventoryList>(Entries, DeltaParms, *this);
	}
};

template <>
struct TStructOpsTypeTraits<FHorizonInventoryList> : public TStructOpsTypeTraitsBase2<FHorizonInventoryList>
{
	enum { WithNetDeltaSerializer = true };
};

DECLARE_MULTICAST_DELEGATE(FOnHorizonInventoryChanged);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnHorizonItemGained, const FGameplayTag& /*ItemId*/, int32 /*Count*/);

/**
 * Resource-pouch inventory: one entry per item type, capped by the item's MaxStack.
 * Server-authoritative, replicated to the owner only (FastArray delta replication).
 */
UCLASS(ClassGroup = (Horizon), meta = (BlueprintSpawnableComponent))
class HORIZON_API UHorizonInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHorizonInventoryComponent();

	int32 GetCount(const FGameplayTag& ItemId) const;
	bool HasItems(TConstArrayView<FHorizonItemStack> Stacks) const;

	/** How many more of ItemId fit (MaxStack - current). 0 for unknown items. */
	int32 GetSpaceFor(const FGameplayTag& ItemId) const;

	/** True if all stacks fit completely (all-or-nothing adds, e.g. crafting outputs). */
	bool CanAdd(TConstArrayView<FHorizonItemStack> Stacks) const;
	const TArray<FHorizonInventoryEntry>& GetEntries() const { return Items.Entries; }

	/** Authority only. Returns the amount actually added (clamped by MaxStack). */
	int32 AddItem(const FGameplayTag& ItemId, int32 Count, bool bNotifyOwner = true);

	/** Authority only. All-or-nothing. */
	bool RemoveItems(TConstArrayView<FHorizonItemStack> Stacks);

	/** Authority only. Persistence bridge. */
	TArray<FHorizonItemStack> ToStacks() const;
	void FromStacks(TConstArrayView<FHorizonItemStack> Stacks);

	FOnHorizonInventoryChanged OnChanged;
	FOnHorizonItemGained OnItemGained;

	void BroadcastChanged() { OnChanged.Broadcast(); }

protected:
	virtual void OnRegister() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Client, Unreliable)
	void ClientItemGained(FGameplayTag ItemId, int32 Count);

protected:
	UPROPERTY(Replicated)
	FHorizonInventoryList Items;

private:
	FHorizonInventoryEntry* FindEntry(const FGameplayTag& ItemId);
	bool HasAuthority() const;
};

/**
 * Settlement storage shared by all players (lives on AHorizonGameState). Same rules as the personal inventory,
 * but replicated to every client so stations can show and use it.
 */
UCLASS(ClassGroup = (Horizon))
class HORIZON_API UHorizonSharedInventoryComponent : public UHorizonInventoryComponent
{
	GENERATED_BODY()

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
