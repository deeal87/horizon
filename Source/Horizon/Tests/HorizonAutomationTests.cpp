// HORIZON – Islands of Tomorrow
// Automation tests for the P0 systems. Run: Session Frontend → Automation → filter "Horizon", or
//   UnrealEditor-Cmd Horizon.uproject -ExecCmds="Automation RunTests Horizon; Quit" -unattended -nullrhi
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Building/HorizonBuildComponent.h"
#include "Building/HorizonBuildable.h"
#include "Core/HorizonGameState.h"
#include "Inventory/HorizonCrafting.h"
#include "Inventory/HorizonCraftingComponent.h"
#include "SaveSystem/HorizonWorldStateSubsystem.h"
#include "Character/HorizonAppearanceComponent.h"
#include "Character/HorizonCustomizationCatalog.h"
#include "Character/HorizonLocomotionAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/PackageName.h"
#include "Components/StaticMeshComponent.h"
#include "Core/HorizonGameData.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HorizonPersistence/SaveContainer.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SaveSystem/HorizonSaveCodec.h"
#include "SaveSystem/HorizonSaveGames.h"
#include "World/HorizonIsland.h"

namespace hp = horizon::persistence;

namespace HorizonTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext
		| EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter;

	FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound*/ false); }

	/** Throwaway game world with a physics scene. Actors are spawned but BeginPlay is not run. */
	struct FScopedTestWorld
	{
		UWorld* World = nullptr;

		FScopedTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false, TEXT("HorizonTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
		}

		~FScopedTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		/** Flushes pending physics state so scene queries see freshly created bodies. */
		void Tick() { World->Tick(LEVELTICK_All, 1.f / 60.f); }
	};

	/** Unique scratch directory under Saved/Automation, removed on destruction. */
	struct FScopedTempDir
	{
		FString Dir = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("HorizonSave"), FGuid::NewGuid().ToString());
		FScopedTempDir() { IFileManager::Get().MakeDirectory(*Dir, true); }
		~FScopedTempDir() { IFileManager::Get().DeleteDirectory(*Dir, false, true); }
	};

	UHorizonWorldSave* MakeSampleWorld()
	{
		UHorizonWorldSave* Save = NewObject<UHorizonWorldSave>();
		Save->WorldId = FGuid::NewGuid();
		Save->WorldName = TEXT("Prüfinsel ✓"); // non-ASCII on purpose
		Save->Seed = 424242;
		Save->CreatedUtc = FDateTime(2026, 11, 30, 12, 0, 0);
		Save->PlayTimeSeconds = 3725.5;

		FHorizonActorRecord Hut;
		Hut.Id = FGuid::NewGuid();
		Hut.Class = FSoftClassPath(TEXT("/Script/Horizon.HorizonBuildable"));
		Hut.Transform = FTransform(FRotator(0, 90, 0), FVector(1200, -340, 215));
		Hut.Data = {1, 2, 3, 250};
		Save->SpawnedActors.Add(Hut);
		Save->DestroyedActors.Add(FGuid::NewGuid());

		FHorizonPlayerRecord Player;
		Player.PlayerId = TEXT("LOCAL_abc#2");
		Player.DisplayName = TEXT("Ada");
		Player.bHasTransform = true;
		Player.Transform = FTransform(FVector(10, 20, 30));
		Player.ControlRotation = FRotator(-10, 45, 0);
		Player.Inventory = {{Tag(TEXT("Item.Resource.Wood")), 17}, {Tag(TEXT("Item.Resource.Stone")), 3}};
		Player.bReceivedStartingItems = true;
		Save->Players.Add(Player.PlayerId, Player);
		return Save;
	}

	hp::SaveDocument EncodeWorld(UHorizonWorldSave& Save)
	{
		hp::SaveDocument Doc;
		Doc.Header.Kind = hp::SaveKind::World;
		Doc.Header.SchemaVersion = uint32(Save.SchemaVersion);
		Doc.Meta.Set("Name", TCHAR_TO_UTF8(*Save.WorldName));
		HorizonSaveCodec::Encode(&Save, Doc);
		return Doc;
	}
}

using namespace HorizonTests;

// ============================================================================ Save

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonSaveRoundtripTest, "Horizon.Save.WorldRoundtrip", HorizonTests::Flags)
bool FHorizonSaveRoundtripTest::RunTest(const FString&)
{
	FScopedTempDir Temp;
	const std::filesystem::path Path = HorizonSaveCodec::ToStdPath(FPaths::Combine(Temp.Dir, TEXT("Wörld"), TEXT("world.hzs")));
	std::error_code Ec;
	std::filesystem::create_directories(Path.parent_path(), Ec);

	UHorizonWorldSave* Original = MakeSampleWorld();
	hp::SaveDocument Doc = EncodeWorld(*Original);
	TestTrue(TEXT("Payload encoded"), !Doc.Payload.empty());

	const hp::WriteResult W = hp::Write(Path, std::move(Doc));
	TestTrue(FString::Printf(TEXT("Write ok (%hs)"), W.Error.c_str()), W.bOk);

	const hp::LoadResult L = hp::Load(Path, hp::SaveKind::World);
	if (!TestTrue(TEXT("Load ok"), L.Ok()))
	{
		return false;
	}
	TestFalse(TEXT("Not recovered"), L.Recovered());
	TestEqual(TEXT("Meta name"), FString(UTF8_TO_TCHAR(L.Document.Meta.Get("Name").c_str())), Original->WorldName);

	const UHorizonWorldSave* Loaded = Cast<UHorizonWorldSave>(HorizonSaveCodec::Decode(L.Document));
	if (!TestNotNull(TEXT("Decoded"), Loaded))
	{
		return false;
	}
	TestEqual(TEXT("Schema"), Loaded->SchemaVersion, Original->SchemaVersion);
	TestEqual(TEXT("WorldId"), Loaded->WorldId, Original->WorldId);
	TestEqual(TEXT("Name"), Loaded->WorldName, Original->WorldName);
	TestEqual(TEXT("Seed"), Loaded->Seed, Original->Seed);
	TestEqual(TEXT("Created"), Loaded->CreatedUtc, Original->CreatedUtc);
	TestEqual(TEXT("PlayTime"), Loaded->PlayTimeSeconds, Original->PlayTimeSeconds);
	TestEqual(TEXT("Destroyed"), Loaded->DestroyedActors, Original->DestroyedActors);

	if (TestEqual(TEXT("Spawned count"), Loaded->SpawnedActors.Num(), 1))
	{
		const FHorizonActorRecord& A = Loaded->SpawnedActors[0];
		const FHorizonActorRecord& B = Original->SpawnedActors[0];
		TestEqual(TEXT("Actor id"), A.Id, B.Id);
		TestEqual(TEXT("Actor class"), A.Class, B.Class);
		TestTrue(TEXT("Actor transform"), A.Transform.Equals(B.Transform));
		TestEqual(TEXT("Actor data"), A.Data, B.Data);
	}

	const FHorizonPlayerRecord* P = Loaded->Players.Find(TEXT("LOCAL_abc#2"));
	if (TestNotNull(TEXT("Player record"), P))
	{
		const FHorizonPlayerRecord& O = Original->Players[TEXT("LOCAL_abc#2")];
		TestEqual(TEXT("Player name"), P->DisplayName, O.DisplayName);
		TestTrue(TEXT("Player has transform"), P->bHasTransform);
		TestTrue(TEXT("Player transform"), P->Transform.Equals(O.Transform));
		TestEqual(TEXT("Player control rotation"), P->ControlRotation, O.ControlRotation);
		TestTrue(TEXT("Starting items flag"), P->bReceivedStartingItems);
		if (TestEqual(TEXT("Inventory size"), P->Inventory.Num(), 2))
		{
			TestEqual(TEXT("Wood tag"), P->Inventory[0].ItemId, O.Inventory[0].ItemId);
			TestEqual(TEXT("Wood count"), P->Inventory[0].Count, 17);
			TestEqual(TEXT("Stone count"), P->Inventory[1].Count, 3);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonSaveCompressionTest, "Horizon.Save.CompressedPayload", HorizonTests::Flags)
bool FHorizonSaveCompressionTest::RunTest(const FString&)
{
	UHorizonWorldSave* Save = MakeSampleWorld();
	for (int32 I = 0; I < 2000; ++I) // highly repetitive → must compress
	{
		Save->DestroyedActors.Add(FGuid(1, 2, 3, uint32(I)));
	}
	hp::SaveDocument Doc = EncodeWorld(*Save);
	TestTrue(TEXT("Compressed flag"), (Doc.Header.Flags & hp::FlagCompressed) != 0);
	TestTrue(TEXT("Smaller than raw"), Doc.Payload.size() < Doc.Header.RawPayloadSize);

	const UHorizonWorldSave* Loaded = Cast<UHorizonWorldSave>(HorizonSaveCodec::Decode(Doc));
	if (TestNotNull(TEXT("Decoded"), Loaded))
	{
		TestEqual(TEXT("Destroyed list"), Loaded->DestroyedActors, Save->DestroyedActors);
	}

	hp::SaveDocument Broken = Doc;
	Broken.Payload.resize(Broken.Payload.size() / 2);
	AddExpectedError(TEXT("FCompression::UncompressMemory"), EAutomationExpectedErrorFlags::Contains, 0); // 0 = one or more
	TestNull(TEXT("Truncated payload rejected"), HorizonSaveCodec::Decode(Broken));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonSaveRecoveryTest, "Horizon.Save.RecoverFromBackup", HorizonTests::Flags)
bool FHorizonSaveRecoveryTest::RunTest(const FString&)
{
	FScopedTempDir Temp;
	const FString File = FPaths::Combine(Temp.Dir, TEXT("world.hzs"));
	const std::filesystem::path Path = HorizonSaveCodec::ToStdPath(File);

	UHorizonWorldSave* Save = MakeSampleWorld();
	Save->WorldName = TEXT("First");
	TestTrue(TEXT("Write 1"), hp::Write(Path, EncodeWorld(*Save)).bOk);
	Save->WorldName = TEXT("Second");
	TestTrue(TEXT("Write 2"), hp::Write(Path, EncodeWorld(*Save)).bOk);

	// Flip one byte inside the body: header stays valid, CRC must catch it.
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Read primary"), FFileHelper::LoadFileToArray(Bytes, *File)) || !TestTrue(TEXT("Has body"), Bytes.Num() > int32(hp::kHeaderSize) + 8))
	{
		return false;
	}
	Bytes[Bytes.Num() - 5] ^= 0x5A;
	TestTrue(TEXT("Write corrupt primary"), FFileHelper::SaveArrayToFile(Bytes, *File));

	const hp::LoadResult L = hp::Load(Path, hp::SaveKind::World);
	if (!TestTrue(TEXT("Load ok"), L.Ok()))
	{
		return false;
	}
	TestTrue(TEXT("Recovered from backup"), L.Recovered());
	TestEqual(TEXT("Backup index"), L.BackupIndex, 1);
	const UHorizonWorldSave* Loaded = Cast<UHorizonWorldSave>(HorizonSaveCodec::Decode(L.Document));
	if (TestNotNull(TEXT("Decoded"), Loaded))
	{
		TestEqual(TEXT("Previous state restored"), Loaded->WorldName, FString(TEXT("First")));
	}

	TestFalse(TEXT("Wrong kind rejected"), hp::Load(Path, hp::SaveKind::Profile).Ok());
	return true;
}

// ============================================================================ Inventory

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonInventoryTest, "Horizon.Inventory.Rules", HorizonTests::Flags)
bool FHorizonInventoryTest::RunTest(const FString&)
{
	const FGameplayTag Wood = Tag(TEXT("Item.Resource.Wood"));
	const FGameplayTag Stone = Tag(TEXT("Item.Resource.Stone"));
	const FHorizonItemDef* WoodDef = UHorizonGameData::Get().FindItem(Wood);
	if (!TestNotNull(TEXT("Wood defined in game data"), WoodDef) || !TestNotNull(TEXT("Stone defined"), UHorizonGameData::Get().FindItem(Stone)))
	{
		return false;
	}

	FScopedTestWorld TW;
	AActor* Owner = TW.World->SpawnActor<AActor>();
	UHorizonInventoryComponent* Inv = NewObject<UHorizonInventoryComponent>(Owner);
	Inv->RegisterComponent();
	int32 ChangedCount = 0;
	Inv->OnChanged.AddLambda([&ChangedCount] { ++ChangedCount; });

	// Add
	TestEqual(TEXT("Add wood"), Inv->AddItem(Wood, 5, false), 5);
	TestEqual(TEXT("Add stone"), Inv->AddItem(Stone, 2, false), 2);
	TestEqual(TEXT("Wood count"), Inv->GetCount(Wood), 5);
	TestTrue(TEXT("OnChanged fired"), ChangedCount >= 2);

	// Invalid input
	TestEqual(TEXT("Invalid tag"), Inv->AddItem(FGameplayTag(), 3, false), 0);
	TestEqual(TEXT("Zero count"), Inv->AddItem(Wood, 0, false), 0);
	TestEqual(TEXT("Negative count"), Inv->AddItem(Wood, -4, false), 0);
	TestEqual(TEXT("Unknown item"), Inv->AddItem(Tag(TEXT("Node.Rock")), 1, false), 0);
	TestEqual(TEXT("Wood unchanged"), Inv->GetCount(Wood), 5);

	// Stack cap
	TestEqual(TEXT("Clamped to MaxStack"), Inv->AddItem(Wood, WoodDef->MaxStack + 50, false), WoodDef->MaxStack - 5);
	TestEqual(TEXT("At cap"), Inv->GetCount(Wood), WoodDef->MaxStack);
	TestEqual(TEXT("Full stack adds nothing"), Inv->AddItem(Wood, 1, false), 0);

	// Remove is all-or-nothing
	const FHorizonItemStack TooMuch[] = {{Wood, 3}, {Stone, 5}};
	TestFalse(TEXT("HasItems false"), Inv->HasItems(TooMuch));
	TestFalse(TEXT("Remove refused"), Inv->RemoveItems(TooMuch));
	TestEqual(TEXT("Wood untouched after refusal"), Inv->GetCount(Wood), WoodDef->MaxStack);
	TestEqual(TEXT("Stone untouched after refusal"), Inv->GetCount(Stone), 2);

	const FHorizonItemStack Cost[] = {{Wood, 10}, {Stone, 2}};
	TestTrue(TEXT("HasItems true"), Inv->HasItems(Cost));
	TestTrue(TEXT("Remove ok"), Inv->RemoveItems(Cost));
	TestEqual(TEXT("Wood reduced"), Inv->GetCount(Wood), WoodDef->MaxStack - 10);
	TestEqual(TEXT("Stone empty"), Inv->GetCount(Stone), 0);
	TestEqual(TEXT("Empty entries pruned"), Inv->GetEntries().Num(), 1);

	// Persistence bridge
	Inv->AddItem(Stone, 7, false);
	const TArray<FHorizonItemStack> Stacks = Inv->ToStacks();
	UHorizonInventoryComponent* Restored = NewObject<UHorizonInventoryComponent>(Owner);
	Restored->RegisterComponent();
	Restored->FromStacks(Stacks);
	TestEqual(TEXT("Restored wood"), Restored->GetCount(Wood), Inv->GetCount(Wood));
	TestEqual(TEXT("Restored stone"), Restored->GetCount(Stone), 7);
	TestEqual(TEXT("Restored entry count"), Restored->GetEntries().Num(), Inv->GetEntries().Num());

	// Clients never mutate
	Owner->SetRole(ROLE_SimulatedProxy);
	TestEqual(TEXT("Client add refused"), Inv->AddItem(Stone, 1, false), 0);
	const FHorizonItemStack One[] = {{Stone, 1}};
	TestFalse(TEXT("Client remove refused"), Inv->RemoveItems(One));
	TestEqual(TEXT("Stone unchanged on client"), Inv->GetCount(Stone), 7);
	return true;
}

// ============================================================================ Building

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonBuildValidationTest, "Horizon.Building.PlacementValidation", HorizonTests::Flags)
bool FHorizonBuildValidationTest::RunTest(const FString&)
{
	const FHorizonBuildableDef* Floor = UHorizonGameData::Get().FindBuildable(Tag(TEXT("Build.Floor")));
	if (!TestNotNull(TEXT("Build.Floor defined"), Floor))
	{
		return false;
	}

	constexpr int32 Seed = 1337;
	FScopedTestWorld TW;
	AHorizonIsland* Island = TW.World->SpawnActor<AHorizonIsland>();
	Island->Build(Seed);
	TW.Tick();

	const FVector Spawn = AHorizonIsland::FindSpawnPoint(Seed, 0);
	const FVector Site(Spawn.X, Spawn.Y, AHorizonIsland::SampleHeight(Seed, FVector2D(Spawn)));
	FText Reason;

	// Valid: dry, flat beach; snaps to ground.
	FTransform T(FVector(Site.X, Site.Y, Site.Z + 150.f));
	const bool bValid = UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, nullptr, nullptr, Reason);
	TestTrue(FString::Printf(TEXT("Valid on beach (%s)"), *Reason.ToString()), bValid);
	TestTrue(TEXT("Snapped to ground"), FMath::IsNearlyEqual(T.GetLocation().Z, Site.Z, 40.f));

	// Open sea: no island ground or too close to water.
	T = FTransform(FVector(AHorizonIsland::TerrainExtent * 2.f, 0.f, 0.f));
	TestFalse(TEXT("Rejected on open sea"), UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, nullptr, nullptr, Reason));

	// Builder too far away.
	AStaticMeshActor* Builder = TW.World->SpawnActor<AStaticMeshActor>(Site + FVector(UHorizonBuildComponent::MaxBuildDistance + 400.f, 0.f, 100.f), FRotator::ZeroRotator);
	Builder->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	T = FTransform(Site);
	TestFalse(TEXT("Rejected when too far"), UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, Builder, nullptr, Reason));
	TestEqual(TEXT("Too-far reason"), Reason.ToString(), FString(TEXT("Zu weit entfernt")));
	Builder->SetActorLocation(Site + FVector(300.f, 300.f, 100.f));
	T = FTransform(Site);
	TestTrue(TEXT("Valid when builder is near"), UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, Builder, nullptr, Reason));

	// Occupied by another object; ignored when relocating that same object.
	AStaticMeshActor* Blocker = TW.World->SpawnActor<AStaticMeshActor>(Site + FVector(0.f, 0.f, 50.f), FRotator::ZeroRotator);
	Blocker->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Blocker->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Blocker->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	TW.Tick();
	T = FTransform(Site);
	// Object right under the cursor: the ground trace hits it first, so the reason is "no ground" – still rejected.
	TestFalse(TEXT("Rejected on top of object"), UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, nullptr, nullptr, Reason));
	T = FTransform(Site);
	TestTrue(TEXT("Ignored actor does not block (relocate)"), UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, nullptr, Blocker, Reason));

	// Object inside the footprint but off-center: ground is found, footprint overlap rejects it.
	Blocker->SetActorLocation(Site + FVector(100.f, 0.f, 50.f));
	TW.Tick();
	T = FTransform(Site);
	TestFalse(TEXT("Rejected when footprint occupied"), UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, nullptr, nullptr, Reason));
	TestEqual(TEXT("Occupied reason"), Reason.ToString(), FString(TEXT("Platz ist belegt")));

	// Touching neighbour is allowed: blocker just outside the shrunken footprint.
	Blocker->SetActorLocation(Site + FVector(Floor->HalfExtent.X + 50.f + 2.f, 0.f, 50.f));
	TW.Tick();
	T = FTransform(Site);
	TestTrue(FString::Printf(TEXT("Adjacent object allowed (%s)"), *Reason.ToString()), UHorizonBuildComponent::ValidatePlacement(TW.World, *Floor, T, nullptr, nullptr, Reason));
	return true;
}

// ============================================================================ Customization

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonCatalogTest, "Horizon.Customization.Catalog", HorizonTests::Flags)
bool FHorizonCatalogTest::RunTest(const FString&)
{
	UHorizonCustomizationCatalog* Defaults = NewObject<UHorizonCustomizationCatalog>();
	Defaults->ResetToPrototypeDefaults();
	TArray<FText> Errors;
	TestTrue(TEXT("Prototype defaults valid"), Defaults->Validate(Errors));
	for (const FText& E : Errors)
	{
		AddError(E.ToString());
	}

	// Active catalog (asset if present) must be valid and append-only relative to the defaults.
	const UHorizonCustomizationCatalog& Active = UHorizonCustomizationCatalog::Get();
	Errors.Reset();
	TestTrue(FString::Printf(TEXT("Active catalog valid (%s)"), *Active.GetPathName()), Active.Validate(Errors));
	for (int32 I = 0; I < int32(EHorizonAppearanceSlot::Count); ++I)
	{
		const EHorizonAppearanceSlot Slot = EHorizonAppearanceSlot(I);
		TestTrue(FString::Printf(TEXT("Slot %d keeps saved indices"), I), Active.GetOptionCount(Slot) >= Defaults->GetOptionCount(Slot));
		for (int32 O = 0; O < Defaults->GetOptionCount(Slot); ++O)
		{
			const FHorizonAppearanceOption* A = Active.GetOption(Slot, O);
			const FHorizonAppearanceOption* D = Defaults->GetOption(Slot, O);
			if (A && D)
			{
				TestEqual(TEXT("Option order unchanged"), A->Id, D->Id);
			}
		}
	}

	// Every visible option has geometry (Voice and "no accessory" are allowed to be empty).
	for (int32 I = 0; I < int32(EHorizonAppearanceSlot::Count); ++I)
	{
		const EHorizonAppearanceSlot Slot = EHorizonAppearanceSlot(I);
		if (Slot == EHorizonAppearanceSlot::Voice)
		{
			continue;
		}
		for (int32 O = 0; O < Defaults->GetOptionCount(Slot); ++O)
		{
			const FHorizonAppearanceOption* Option = Defaults->GetOption(Slot, O);
			if (!(Slot == EHorizonAppearanceSlot::Accessory && O == 0))
			{
				TestFalse(FString::Printf(TEXT("%s has parts"), *Option->Id.ToString()), Option->Parts.IsEmpty());
			}
		}
	}

	// Validation catches broken content.
	UHorizonCustomizationCatalog* Broken = DuplicateObject(Defaults, GetTransientPackage());
	Broken->Slots.RemoveAll([](const FHorizonAppearanceSlotDef& S) { return S.Slot == EHorizonAppearanceSlot::Eyes; });
	Errors.Reset();
	TestFalse(TEXT("Missing slot rejected"), Broken->Validate(Errors));
	Broken = DuplicateObject(Defaults, GetTransientPackage());
	Broken->Slots[1].Options[1].Id = Broken->Slots[0].Options[0].Id;
	TestFalse(TEXT("Duplicate id rejected"), Broken->Validate(Errors));
	Broken = DuplicateObject(Defaults, GetTransientPackage());
	Broken->ColorSlots[0].Palette.Reset();
	TestFalse(TEXT("Empty palette rejected"), Broken->Validate(Errors));

	// Sanitize clamps untrusted indices into the catalog range.
	FHorizonAppearance Look;
	Look.Options.Init(250, int32(EHorizonAppearanceSlot::Count));
	Look.Sanitize();
	for (int32 I = 0; I < int32(EHorizonAppearanceSlot::Count); ++I)
	{
		TestTrue(TEXT("Option clamped"), int32(Look.Options[I]) < Active.GetOptionCount(EHorizonAppearanceSlot(I)));
	}
	Look.SetOption(EHorizonAppearanceSlot::HairStyle, -1);
	TestEqual(TEXT("Stepper wraps backwards"), int32(Look.GetOption(EHorizonAppearanceSlot::HairStyle)), Active.GetOptionCount(EHorizonAppearanceSlot::HairStyle) - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonAppearanceBuildTest, "Horizon.Customization.AppearanceComponent", HorizonTests::Flags)
bool FHorizonAppearanceBuildTest::RunTest(const FString&)
{
	FScopedTestWorld TW;
	AActor* Owner = TW.World->SpawnActor<AActor>();
	UHorizonAppearanceComponent* Body = NewObject<UHorizonAppearanceComponent>(Owner);
	Owner->SetRootComponent(Body);
	Body->RegisterComponent();

	const UHorizonCustomizationCatalog& Catalog = UHorizonCustomizationCatalog::Get();
	for (int32 Seed : {1, 2, 3, 42, 1337})
	{
		const FHorizonAppearance Look = FHorizonAppearance::MakeRandom(Seed);
		Body->ApplyAppearance(Look);

		TArray<FHorizonAppearancePart> Parts;
		// Skeletal body replaces the base parts; the proxy builds them from primitives.
		Catalog.GatherParts(Body->GetAppearance(), Parts, /*bIncludeBase*/ Body->GetBodyMesh() == nullptr);
		int32 Expected = 0;
		for (const FHorizonAppearancePart& P : Parts)
		{
			const int32 Limbs = (P.Joint == EHorizonBodyJoint::Arms || P.Joint == EHorizonBodyJoint::Legs) ? 2 : 1;
			Expected += Limbs * (P.bMirrorY ? 2 : 1);
		}
		TArray<UStaticMeshComponent*> Meshes;
		Owner->GetComponents(Meshes);
		TestEqual(FString::Printf(TEXT("Seed %d: one mesh per catalog part"), Seed), Meshes.Num(), Expected);
		TestTrue(TEXT("All meshes resolved"), Meshes.FindByPredicate([](const UStaticMeshComponent* M) { return !M->GetStaticMesh(); }) == nullptr);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonSkeletalBodyTest, "Horizon.Customization.SkeletalBody", HorizonTests::Flags)
bool FHorizonSkeletalBodyTest::RunTest(const FString&)
{
	const UHorizonCustomizationCatalog& Catalog = UHorizonCustomizationCatalog::Get();
	if (Catalog.Body.Mesh.IsNull() || !FPackageName::DoesPackageExist(Catalog.Body.Mesh.ToSoftObjectPath().GetLongPackageName()))
	{
		AddWarning(TEXT("Skeletal body asset missing - run Tools/Unreal/import_character.py. Proxy body is used."));
		return true;
	}

	FScopedTestWorld TW;
	AActor* Owner = TW.World->SpawnActor<AActor>();
	UHorizonAppearanceComponent* Body = NewObject<UHorizonAppearanceComponent>(Owner);
	Owner->SetRootComponent(Body);
	Body->RegisterComponent();

	for (const float BodyBuild : {0.f, 3.f / 7.f, 1.f}) // slim, neutral (W = 1), sturdy
	{
		FHorizonAppearance Look = FHorizonAppearance::MakeRandom(7);
		Look.BodyBuild = BodyBuild;
		Look.Height = 1.f;
		Body->ApplyAppearance(Look);
		const float W = HorizonBody::BuildFactor(BodyBuild);
		const FString Ctx = FString::Printf(TEXT("build %.2f"), W);

		USkeletalMeshComponent* Mesh = Body->GetBodyMesh();
		if (!TestNotNull(*(Ctx + TEXT(": skeletal body created")), Mesh))
		{
			return false;
		}
		TestTrue(*(Ctx + TEXT(": locomotion anim instance")), Cast<UHorizonLocomotionAnimInstance>(Mesh->GetAnimInstance()) != nullptr);
		TestTrue(*(Ctx + TEXT(": mesh has morph targets")), Mesh->GetSkeletalMeshAsset()->GetMorphTargets().Num() >= 2);

		// Evaluate one idle frame; bones must sit on the proxy joints (catalog parts depend on it).
		Mesh->TickAnimation(0.f, false);
		Mesh->RefreshBoneTransforms();
		auto BoneInBody = [&](const TCHAR* Bone) { return Body->GetComponentTransform().InverseTransformPosition(Mesh->GetSocketLocation(FName(Bone))); };
		auto Near = [&](const TCHAR* Bone, const FVector& Expected, float Tolerance)
		{
			const FVector Actual = BoneInBody(Bone);
			TestTrue(FString::Printf(TEXT("%s: %s at %s (expected %s)"), *Ctx, Bone, *Actual.ToCompactString(), *Expected.ToCompactString()), Actual.Equals(Expected, Tolerance));
		};
		Near(TEXT("spine_01"), {0, 0, -30}, 1.5f);
		Near(TEXT("head"), {0, 0, 30}, 2.5f);
		Near(TEXT("upperarm_l"), {0, -21.f * W, 12}, 2.5f);
		Near(TEXT("upperarm_r"), {0, 21.f * W, 12}, 2.5f);
		Near(TEXT("thigh_l"), {0, -9.f * W, -31}, 1.5f);
		Near(TEXT("thigh_r"), {0, 9.f * W, -31}, 1.5f);
		Near(TEXT("foot_l"), {0, -9.f * W, -80}, 3.f);

		// Facing: face parts (eyes, nose, mouth) ride on the head bone and must point along +X.
		float MaxFaceX = -1000.f;
		TArray<UStaticMeshComponent*> PartComps;
		Owner->GetComponents(PartComps);
		for (const UStaticMeshComponent* Part : PartComps)
		{
			if (Part->GetAttachSocketName() == TEXT("head"))
			{
				MaxFaceX = FMath::Max(MaxFaceX, float(Body->GetComponentTransform().InverseTransformPosition(Part->GetComponentLocation()).X));
			}
		}
		TestTrue(FString::Printf(TEXT("%s: face points forward (max x %.1f)"), *Ctx, MaxFaceX), MaxFaceX > 12.f);
	}
	return true;
}

// ============================================================================ Production chain

namespace HorizonTests
{
	UHorizonInventoryComponent* MakeInventory(UWorld* World)
	{
		AActor* Owner = World->SpawnActor<AActor>();
		UHorizonInventoryComponent* Inv = NewObject<UHorizonInventoryComponent>(Owner);
		Inv->RegisterComponent();
		return Inv;
	}

	AHorizonGameState* MakeGameState(UWorld* World)
	{
		AHorizonGameState* GS = World->SpawnActor<AHorizonGameState>();
		World->SetGameState(GS);
		return GS;
	}

	AHorizonBuildable* SpawnBuildable(UWorld* World, const TCHAR* Id)
	{
		AHorizonBuildable* B = World->SpawnActorDeferred<AHorizonBuildable>(AHorizonBuildable::StaticClass(), FTransform::Identity);
		B->InitBuildable(Tag(Id), TEXT("test"));
		B->FinishSpawning(FTransform::Identity);
		return B;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonProductionDataTest, "Horizon.Production.Data", HorizonTests::Flags)
bool FHorizonProductionDataTest::RunTest(const FString&)
{
	const UHorizonGameData& Data = UHorizonGameData::Get();
	TestTrue(TEXT("Recipes defined"), Data.Recipes.Num() >= 4);
	for (const FHorizonRecipeDef& R : Data.Recipes)
	{
		TestTrue(FString::Printf(TEXT("%s has inputs and outputs"), *R.Id.ToString()), !R.Inputs.IsEmpty() && !R.Outputs.IsEmpty());
		for (const FHorizonItemStack& S : R.Inputs)
		{
			TestNotNull(*FString::Printf(TEXT("%s input %s exists"), *R.Id.ToString(), *S.ItemId.ToString()), Data.FindItem(S.ItemId));
		}
		for (const FHorizonItemStack& S : R.Outputs)
		{
			TestNotNull(*FString::Printf(TEXT("%s output %s exists"), *R.Id.ToString(), *S.ItemId.ToString()), Data.FindItem(S.ItemId));
		}
	}
	for (const FHorizonBuildableDef& B : Data.Buildables)
	{
		for (const FGameplayTag& R : B.Recipes)
		{
			TestNotNull(*FString::Printf(TEXT("%s recipe %s exists"), *B.Id.ToString(), *R.ToString()), Data.FindRecipe(R));
		}
		if (B.ProductionRecipe.IsValid())
		{
			TestNotNull(*FString::Printf(TEXT("%s production recipe exists"), *B.Id.ToString()), Data.FindRecipe(B.ProductionRecipe));
		}
	}
	for (const FHorizonResourceNodeDef& N : Data.ResourceNodes)
	{
		if (N.ToolItem.IsValid())
		{
			TestNotNull(*FString::Printf(TEXT("%s tool exists"), *N.Id.ToString()), Data.FindItem(N.ToolItem));
		}
	}
	// The vertical-slice chain must be reachable: sawmill produces planks, workbench turns them into the axe.
	const FHorizonBuildableDef* Sawmill = Data.FindBuildable(Tag(TEXT("Build.Sawmill")));
	const FHorizonBuildableDef* Workbench = Data.FindBuildable(Tag(TEXT("Build.Workbench")));
	TestTrue(TEXT("Sawmill produces planks"), Sawmill && Sawmill->ProductionRecipe == Tag(TEXT("Recipe.Planks")));
	TestTrue(TEXT("Workbench crafts the axe"), Workbench && Workbench->Recipes.Contains(Tag(TEXT("Recipe.Axe"))));

	const FHorizonResourceNodeDef* Palm = Data.FindNode(Tag(TEXT("Node.Tree.Palm")));
	TestTrue(TEXT("Axe speeds up palms"), Palm && Palm->ToolItem == Tag(TEXT("Item.Tool.Axe")) && Palm->ToolBonusYield > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonCraftingRulesTest, "Horizon.Production.CraftingRules", HorizonTests::Flags)
bool FHorizonCraftingRulesTest::RunTest(const FString&)
{
	const FGameplayTag Wood = Tag(TEXT("Item.Resource.Wood"));
	const FGameplayTag Stone = Tag(TEXT("Item.Resource.Stone"));
	const FGameplayTag Fiber = Tag(TEXT("Item.Resource.Fiber"));
	const FGameplayTag Planks = Tag(TEXT("Item.Material.Planks"));
	const FGameplayTag Axe = Tag(TEXT("Item.Tool.Axe"));
	const FHorizonRecipeDef* AxeRecipe = UHorizonGameData::Get().FindRecipe(Tag(TEXT("Recipe.Axe")));
	if (!TestNotNull(TEXT("Axe recipe"), AxeRecipe))
	{
		return false;
	}

	FScopedTestWorld TW;
	UHorizonInventoryComponent* Personal = MakeInventory(TW.World);
	UHorizonInventoryComponent* Storage = MakeInventory(TW.World);

	// Combined affordability and personal-first consumption.
	Personal->AddItem(Wood, 3, false);
	Storage->AddItem(Wood, 4, false);
	const FHorizonItemStack Cost[] = {{Wood, 5}, {Wood, 1}}; // duplicates are merged: 6
	TestEqual(TEXT("Available"), HorizonCrafting::CountAvailable(Wood, Personal, Storage), 7);
	TestTrue(TEXT("Affordable combined"), HorizonCrafting::CanAfford(Cost, Personal, Storage));
	TestFalse(TEXT("Not affordable alone"), HorizonCrafting::CanAfford(Cost, Personal, nullptr));
	TestTrue(TEXT("Consume"), HorizonCrafting::Consume(Cost, Personal, Storage));
	TestEqual(TEXT("Personal used first"), Personal->GetCount(Wood), 0);
	TestEqual(TEXT("Remainder from storage"), Storage->GetCount(Wood), 1);
	const FHorizonItemStack TooMuch[] = {{Wood, 2}};
	TestFalse(TEXT("Consume refuses"), HorizonCrafting::Consume(TooMuch, Personal, Storage));
	TestEqual(TEXT("Nothing taken on refusal"), Storage->GetCount(Wood), 1);

	// Crafting a tool: inputs from both inventories, output into the pouch; tools stack to 1.
	FText Reason;
	TestFalse(TEXT("Axe not craftable without planks"), UHorizonCraftingComponent::CanCraft(*AxeRecipe, Personal, Storage, Reason));
	Personal->AddItem(Planks, 2, false);
	Storage->AddItem(Planks, 4, false);
	Storage->AddItem(Stone, 6, false);
	Personal->AddItem(Fiber, 4, false);
	TestTrue(TEXT("Axe craftable"), UHorizonCraftingComponent::CanCraft(*AxeRecipe, Personal, Storage, Reason));
	TestTrue(TEXT("Craft axe"), UHorizonCraftingComponent::ExecuteCraft(*AxeRecipe, *Personal, Storage, Reason));
	TestEqual(TEXT("Axe in pouch"), Personal->GetCount(Axe), 1);
	TestEqual(TEXT("Planks left: 6 - 3"), Personal->GetCount(Planks) + Storage->GetCount(Planks), 3);
	TestEqual(TEXT("Own planks used first"), Personal->GetCount(Planks), 0);
	TestFalse(TEXT("Second axe does not fit"), UHorizonCraftingComponent::ExecuteCraft(*AxeRecipe, *Personal, Storage, Reason));
	TestEqual(TEXT("Second craft took nothing"), Personal->GetCount(Planks) + Storage->GetCount(Planks), 3);

	// Transfers.
	Personal->AddItem(Wood, 12, false);
	TestEqual(TEXT("Deposit 5 wood"), UHorizonCraftingComponent::ExecuteTransfer(*Personal, *Storage, Wood, 5), 5);
	TestTrue(TEXT("Deposit all moves something"), UHorizonCraftingComponent::ExecuteTransfer(*Personal, *Storage, FGameplayTag(), 0) > 0);
	TestEqual(TEXT("Pouch empty after deposit-all"), Personal->GetEntries().Num(), 0);
	TestEqual(TEXT("Withdraw capped by stock"), UHorizonCraftingComponent::ExecuteTransfer(*Storage, *Personal, Axe, 10), 1);
	TestEqual(TEXT("Nothing left to withdraw"), UHorizonCraftingComponent::ExecuteTransfer(*Storage, *Personal, Axe, 10), 0);
	Storage->AddItem(Axe, 1, false);
	TestEqual(TEXT("Withdraw capped by space"), UHorizonCraftingComponent::ExecuteTransfer(*Storage, *Personal, Axe, 10), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHorizonSawmillTest, "Horizon.Production.SawmillCycle", HorizonTests::Flags)
bool FHorizonSawmillTest::RunTest(const FString&)
{
	const FGameplayTag Wood = Tag(TEXT("Item.Resource.Wood"));
	const FGameplayTag Planks = Tag(TEXT("Item.Material.Planks"));
	FScopedTestWorld TW;
	AHorizonGameState* GS = MakeGameState(TW.World);
	UHorizonInventoryComponent* Storage = GS->GetSettlementStorage();
	TestTrue(TEXT("Settlement storage found"), HorizonCrafting::GetSettlementStorage(TW.World) == Storage);

	AHorizonBuildable* Mill = SpawnBuildable(TW.World, TEXT("Build.Sawmill"));
	const FHorizonRecipeDef* Recipe = Mill->GetProductionRecipe();
	if (!TestNotNull(TEXT("Sawmill recipe"), Recipe))
	{
		return false;
	}
	const float Cycle = Recipe->Seconds;
	using EState = EHorizonProductionState;

	Mill->TickProduction(0.f);
	TestTrue(TEXT("Waits without wood"), Mill->GetProductionState() == EState::WaitingForInput);

	Storage->AddItem(Wood, 5, false);
	Mill->TickProduction(0.f);
	TestTrue(TEXT("Starts"), Mill->GetProductionState() == EState::Working);
	TestEqual(TEXT("Inputs taken at cycle start"), Storage->GetCount(Wood), 3);
	Mill->TickProduction(Cycle * 0.5f);
	TestEqual(TEXT("No output mid-cycle"), Storage->GetCount(Planks), 0);
	Mill->TickProduction(Cycle * 0.5f + 0.01f);
	TestEqual(TEXT("Output after cycle"), Storage->GetCount(Planks), 1);
	TestEqual(TEXT("Next cycle started"), Storage->GetCount(Wood), 1);
	Mill->TickProduction(Cycle + 0.01f);
	TestEqual(TEXT("Second output"), Storage->GetCount(Planks), 2);
	TestTrue(TEXT("Waits again"), Mill->GetProductionState() == EState::WaitingForInput);

	// Pause keeps resources; resume continues.
	Storage->AddItem(Wood, 1, false); // 2 wood
	Mill->SetProductionEnabled(false);
	TestTrue(TEXT("Paused"), Mill->GetProductionState() == EState::Paused);
	Mill->TickProduction(Cycle * 3.f);
	TestEqual(TEXT("No consumption while paused"), Storage->GetCount(Wood), 2);
	Mill->SetProductionEnabled(true);
	TestTrue(TEXT("Resumes"), Mill->GetProductionState() == EState::Working);

	// Save mid-cycle, restore into a fresh building, finish there.
	Mill->TickProduction(Cycle * 0.5f);
	const TArray<uint8> Saved = UHorizonWorldStateSubsystem::SerializeSaveGameProperties(Mill);
	Mill->Destroy();
	AHorizonBuildable* Restored = SpawnBuildable(TW.World, TEXT("Build.Sawmill"));
	UHorizonWorldStateSubsystem::DeserializeSaveGameProperties(Restored, Saved);
	Restored->TickProduction(Cycle * 0.5f + 0.01f);
	TestEqual(TEXT("Restored cycle finishes without new input"), Storage->GetCount(Planks), 3);
	TestEqual(TEXT("Wood not taken twice"), Storage->GetCount(Wood), 0);

	// Full storage: output waits, then flushes once there is room.
	Storage->AddItem(Planks, Storage->GetSpaceFor(Planks), false);
	Storage->AddItem(Wood, 2, false);
	Restored->TickProduction(0.f);
	Restored->TickProduction(Cycle + 0.01f);
	TestTrue(TEXT("Blocked by full storage"), Restored->GetProductionState() == EState::StorageFull);
	const FHorizonItemStack One[] = {{Planks, 1}};
	Storage->RemoveItems(One);
	Restored->TickProduction(0.f);
	TestEqual(TEXT("Pending output delivered"), Storage->GetSpaceFor(Planks), 0);
	TestTrue(TEXT("Back to waiting"), Restored->GetProductionState() == EState::WaitingForInput);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
