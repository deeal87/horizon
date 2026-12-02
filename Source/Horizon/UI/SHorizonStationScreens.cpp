// HORIZON – Islands of Tomorrow · Crafting and settlement storage screens
#include "Building/HorizonBuildable.h"
#include "Core/HorizonGameData.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/HorizonEconomy.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "Player/HorizonPlayerController.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HorizonStations"

using namespace HorizonUI;

namespace
{
	FText ItemName(const FGameplayTag& Id) { return UHorizonGameData::Get().GetItemName(Id); }

	TSharedRef<SWidget> ItemSwatch(const FGameplayTag& Id)
	{
		const FHorizonItemDef* Def = UHorizonGameData::Get().FindItem(Id);
		return SNew(SBox).WidthOverride(16.f).HeightOverride(16.f)
			[
				SNew(SBorder).BorderImage(&FStyle::Get().CircleBrush).BorderBackgroundColor(Def ? Def->IconColor : FLinearColor::White)
			];
	}

	TSharedRef<SWidget> ListRow(const TSharedRef<SWidget>& Content)
	{
		const FStyle& S = FStyle::Get();
		return SNew(SBorder).BorderImage(&S.SurfaceBrush).BorderBackgroundColor(S.Colors.Surface).Padding(FMargin(16.f, 10.f))[Content];
	}

	// ------------------------------------------------------------ Crafting

	class SCrafting final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SCrafting) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI, AActor* InStation)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			Station = InStation;
			const AHorizonBuildable* Building = Cast<AHorizonBuildable>(InStation);
			const FHorizonBuildableDef* StationDef = Building ? Building->GetDef() : nullptr;
			const FGameplayTag StationId = StationDef ? StationDef->Id : FGameplayTag();

			const TSharedRef<SVerticalBox> Body = Stack();
			AddToStack(Body, Label(StationDef ? LOCTEXT("AtStation", "Rezepte der Werkbank und Handwerk. Fehlendes Material wird aus dem Siedlungslager genommen.")
				: LOCTEXT("ByHand", "Handwerk unterwegs. Für Werkzeuge und Bretter brauchst du eine Werkbank."), 14, true));
			for (const FHorizonRecipeDef& Recipe : UHorizonGameData::Get().Recipes)
			{
				const bool bAvailable = !Recipe.Station.IsValid() || Recipe.Station == StationId;
				AddToStack(Body, RecipeRow(Recipe, bAvailable), 8.f);
			}

			UHorizonUISubsystem* LocalUI = UI;
			TSharedRef<SWidget> Close = Button(LOCTEXT("Close", "Schließen"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }), EButtonKind::Ghost, true, 160.f);
			InitialFocus = Close;
			SetContent(Frame(StationDef ? StationDef->DisplayName : LOCTEXT("Crafting", "Herstellen"), Body,
				SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1.f) + SHorizontalBox::Slot().AutoWidth()[Close], HAlign_Center, 760.f));
		}

	private:
		APawn* Pawn() const { const APlayerController* PC = UI ? UI->GetPlayerController() : nullptr; return PC ? PC->GetPawn() : nullptr; }

		TSharedRef<SWidget> RecipeRow(const FHorizonRecipeDef& Recipe, bool bAvailable)
		{
			const FGameplayTag Id = Recipe.Id;
			const TArray<FHorizonItemStack> Inputs = Recipe.Inputs;
			auto Affordable = [this, Inputs] { return HorizonEconomy::CanAfford(Pawn(), Inputs); };
			auto Craft = [this, Id](int32 Count)
			{
				if (AHorizonPlayerController* PC = Cast<AHorizonPlayerController>(UI->GetPlayerController()))
				{
					PC->ServerCraft(Id, Count, Station.Get());
				}
			};
			const FText Title = FText::Format(LOCTEXT("Output", "{0}× {1}"), Recipe.Output.Count, ItemName(Recipe.Output.ItemId));
			const FHorizonBuildableDef* Needed = UHorizonGameData::Get().FindBuildable(Recipe.Station);
			const FText Where = bAvailable || !Needed ? FText::GetEmpty() : FText::Format(LOCTEXT("NeedsStation", "  (an: {0})"), Needed->DisplayName);
			return ListRow(
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)[ItemSwatch(Recipe.Output.ItemId)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Label(FText::Format(LOCTEXT("TitleWhere", "{0}{1}"), Title, Where), 17, !bAvailable, true)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)
					[
						Label(TAttribute<FText>::CreateLambda([this, Inputs]
						{
							TArray<FString> Parts;
							for (const FHorizonItemStack& In : Inputs)
							{
								Parts.Add(FString::Printf(TEXT("%s %d/%d"), *ItemName(In.ItemId).ToString(), HorizonEconomy::CountAvailable(Pawn(), In.ItemId), In.Count));
							}
							return FText::FromString(FString::Join(Parts, TEXT("  ·  ")));
						}), 13, true)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
				[
					Button(LOCTEXT("Make1", "1×"), FSimpleDelegate::CreateLambda([Craft] { Craft(1); }), EButtonKind::Primary,
						TAttribute<bool>::CreateLambda([Affordable, bAvailable] { return bAvailable && Affordable(); }), 70.f)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
				[
					Button(LOCTEXT("Make5", "5×"), FSimpleDelegate::CreateLambda([Craft] { Craft(5); }), EButtonKind::Secondary,
						TAttribute<bool>::CreateLambda([Affordable, bAvailable] { return bAvailable && Affordable(); }), 70.f)
				]);
		}

		TWeakObjectPtr<AActor> Station;
	};

	// ------------------------------------------------------------ Settlement storage

	class SStorage final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SStorage) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI, AActor* InStorage)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			StorageActor = InStorage;
			const TSharedRef<SVerticalBox> Body = Stack();
			AddToStack(Body, Label(LOCTEXT("StorageHint", "Das Siedlungslager gehört allen Spielern. Bauen und Herstellen bedienen sich automatisch daraus."), 14, true));
			for (const FHorizonItemDef& Item : UHorizonGameData::Get().Items)
			{
				AddToStack(Body, ItemRow(Item.Id), 8.f);
			}
			UHorizonUISubsystem* LocalUI = UI;
			TSharedRef<SWidget> DepositAll = Button(LOCTEXT("DepositAll", "Alles einlagern"), FSimpleDelegate::CreateLambda([this]
			{
				for (const FHorizonItemDef& Item : UHorizonGameData::Get().Items)
				{
					Transfer(Item.Id, 9999, true);
				}
			}), EButtonKind::Primary, true, 220.f);
			InitialFocus = DepositAll;
			const TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Close", "Schließen"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }), EButtonKind::Ghost, true, 160.f)]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				+ SHorizontalBox::Slot().AutoWidth()[DepositAll];
			SetContent(Frame(LOCTEXT("Title", "Siedlungslager"), Body, Footer, HAlign_Center, 760.f));
		}

	private:
		void Transfer(const FGameplayTag& Item, int32 Count, bool bToStorage)
		{
			AHorizonPlayerController* PC = Cast<AHorizonPlayerController>(UI->GetPlayerController());
			const UHorizonInventoryComponent* Pouch = HorizonEconomy::GetPouch(PC ? PC->GetPawn() : nullptr);
			const UHorizonInventoryComponent* Storage = HorizonEconomy::GetStorage(PC);
			const int32 Have = bToStorage ? (Pouch ? Pouch->GetCount(Item) : 0) : (Storage ? Storage->GetCount(Item) : 0);
			if (PC && Have > 0)
			{
				PC->ServerTransfer(Item, FMath::Min(Count, Have), bToStorage, StorageActor.Get());
			}
		}

		TSharedRef<SWidget> ItemRow(const FGameplayTag& Item)
		{
			auto Count = [this, Item](bool bStorage)
			{
				const APlayerController* PC = UI->GetPlayerController();
				const UHorizonInventoryComponent* Inv = bStorage ? HorizonEconomy::GetStorage(PC) : HorizonEconomy::GetPouch(PC ? PC->GetPawn() : nullptr);
				return Inv ? Inv->GetCount(Item) : 0;
			};
			return ListRow(
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)[ItemSwatch(Item)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Label(ItemName(Item), 16, false, true)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
				[
					SNew(SBox).WidthOverride(150.f)
					[
						Label(TAttribute<FText>::CreateLambda([Count] { return FText::Format(LOCTEXT("Pouch", "Rucksack {0}"), Count(false)); }), 14, true)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
				[
					SNew(SBox).WidthOverride(130.f)
					[
						Label(TAttribute<FText>::CreateLambda([Count] { return FText::Format(LOCTEXT("Store", "Lager {0}"), Count(true)); }), 14, false)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
				[
					Button(LOCTEXT("In", "Einlagern"), FSimpleDelegate::CreateLambda([this, Item] { Transfer(Item, 9999, true); }), EButtonKind::Secondary,
						TAttribute<bool>::CreateLambda([Count] { return Count(false) > 0; }), 120.f)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
				[
					Button(LOCTEXT("Out", "10 nehmen"), FSimpleDelegate::CreateLambda([this, Item] { Transfer(Item, 10, false); }), EButtonKind::Ghost,
						TAttribute<bool>::CreateLambda([Count] { return Count(true) > 0; }), 120.f)
				]);
		}

		TWeakObjectPtr<AActor> StorageActor;
	};
}

namespace HorizonScreens
{
	TSharedRef<SHorizonScreen> Crafting(UHorizonUISubsystem& UI, AActor* Station) { return SNew(SCrafting, &UI, Station); }
	TSharedRef<SHorizonScreen> Storage(UHorizonUISubsystem& UI, AActor* StorageActor) { return SNew(SStorage, &UI, StorageActor); }
}

#undef LOCTEXT_NAMESPACE
