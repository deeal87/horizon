// HORIZON – Islands of Tomorrow
#pragma once

#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "HorizonGameData.generated.h"

class UStaticMesh;

USTRUCT(BlueprintType)
struct FHorizonItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	FGameplayTag ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame)
	int32 Count = 0;
};

USTRUCT()
struct FHorizonItemDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, meta = (Categories = "Item"))
	FGameplayTag Id;

	UPROPERTY(EditAnywhere)
	FText DisplayName;

	UPROPERTY(EditAnywhere, meta = (ClampMin = 1))
	int32 MaxStack = 99;

	/** UI swatch until icon textures exist. */
	UPROPERTY(EditAnywhere)
	FLinearColor IconColor = FLinearColor::White;
};

/** Colour for one named material slot of an authored mesh (slot names come from Tools/Blender). */
USTRUCT()
struct FHorizonSlotColor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	FName Slot;

	UPROPERTY(EditAnywhere)
	FLinearColor Color = FLinearColor::White;
};

/** One visual building block: an authored mesh, or a coloured primitive as fallback. */
USTRUCT()
struct FHorizonMeshPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere)
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere)
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere)
	FVector Scale = FVector::OneVector;

	UPROPERTY(EditAnywhere)
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere)
	bool bCollision = true;

	/** Per-slot colours; slots not listed use Color. */
	UPROPERTY(EditAnywhere)
	TArray<FHorizonSlotColor> SlotColors;

	/** 0 = used by every variant, n = only by visual variant n (see AssetVariants). */
	UPROPERTY(EditAnywhere, meta = (ClampMin = 0))
	int32 Variant = 0;
};

USTRUCT()
struct FHorizonResourceNodeDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, meta = (Categories = "Node"))
	FGameplayTag Id;

	UPROPERTY(EditAnywhere)
	FText DisplayName;

	UPROPERTY(EditAnywhere, meta = (Categories = "Item"))
	FGameplayTag YieldItem;

	UPROPERTY(EditAnywhere, meta = (ClampMin = 1))
	int32 YieldPerHit = 1;

	UPROPERTY(EditAnywhere, meta = (ClampMin = 1))
	int32 Hits = 4;

	/** Seconds until a depleted node is harvestable again. Simulated in world time, persisted. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = 0))
	float RegrowSeconds = 240.f;

	/** Relative spawn frequency on the home island. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = 0))
	float SpawnWeight = 1.f;

	/** Terrain height window (cm above sea level) where this node may spawn. */
	UPROPERTY(EditAnywhere)
	FVector2D SpawnHeightRange = FVector2D(80.f, 5000.f);

	/** Primitive composition used when the authored meshes are not imported. */
	UPROPERTY(EditAnywhere)
	TArray<FHorizonMeshPart> Parts;

	/** Authored meshes (Tools/Blender → /Game/Horizon/Meshes). Preferred when all of them load. */
	UPROPERTY(EditAnywhere)
	TArray<FHorizonMeshPart> AssetParts;

	/** Number of visual variants among AssetParts; each node picks one from its stable id. */
	UPROPERTY(EditAnywhere, meta = (ClampMin = 1))
	int32 AssetVariants = 1;
};

USTRUCT()
struct FHorizonBuildableDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, meta = (Categories = "Build"))
	FGameplayTag Id;

	UPROPERTY(EditAnywhere)
	FText DisplayName;

	UPROPERTY(EditAnywhere)
	TArray<FHorizonItemStack> Cost;

	UPROPERTY(EditAnywhere)
	TArray<FHorizonMeshPart> Parts;

	UPROPERTY(EditAnywhere)
	TArray<FHorizonMeshPart> AssetParts;

	/** Half size of the placement footprint box (local space, pivot at ground center). */
	UPROPERTY(EditAnywhere)
	FVector HalfExtent = FVector(150.f, 150.f, 150.f);

	UPROPERTY(EditAnywhere, meta = (ClampMin = 10))
	float GridSize = 100.f;

	UPROPERTY(EditAnywhere, meta = (ClampMin = 0, ClampMax = 60))
	float MaxSlopeDegrees = 30.f;
};

/**
 * Data-driven game content (Project Settings → Game → Horizon Game Data, stored in DefaultGame.ini).
 * Single lookup point: switching to Primary Data Assets later only changes this class.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Horizon Game Data"))
class HORIZON_API UHorizonGameData : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UHorizonGameData& Get() { return *GetDefault<UHorizonGameData>(); }

	const FHorizonItemDef* FindItem(const FGameplayTag& Id) const { return Items.FindByPredicate([&](const auto& D) { return D.Id == Id; }); }
	const FHorizonResourceNodeDef* FindNode(const FGameplayTag& Id) const { return ResourceNodes.FindByPredicate([&](const auto& D) { return D.Id == Id; }); }
	const FHorizonBuildableDef* FindBuildable(const FGameplayTag& Id) const { return Buildables.FindByPredicate([&](const auto& D) { return D.Id == Id; }); }

	FText GetItemName(const FGameplayTag& Id) const;

	/** Map that hosts gameplay. Engine's empty map by default; the world is generated at runtime. */
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath GameplayMap = FSoftObjectPath(TEXT("/Engine/Maps/Entry.Entry"));

	/** Map used by the main menu (character preview stage is spawned at runtime). */
	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath MenuMap = FSoftObjectPath(TEXT("/Engine/Maps/Entry.Entry"));

	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = 1, ClampMax = 4))
	int32 MaxPlayers = 4;

	UPROPERTY(Config, EditAnywhere, Category = "World", meta = (ClampMin = 10, ClampMax = 1000))
	int32 ResourceNodeCount = 140;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TArray<FHorizonItemDef> Items;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TArray<FHorizonResourceNodeDef> ResourceNodes;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TArray<FHorizonBuildableDef> Buildables;

	/** Items granted to a player entering a world for the first time. */
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TArray<FHorizonItemStack> StartingItems;
};
