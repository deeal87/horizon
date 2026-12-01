// HORIZON – Islands of Tomorrow · Station screen: hand crafting, settlement storage, production status
#include "Building/HorizonBuildable.h"
#include "Character/HorizonCharacter.h"
#include "Core/HorizonGameData.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/HorizonCrafting.h"
#include "Inventory/HorizonCraftingComponent.h"
#include "Inventory/HorizonInventoryComponent.h"
#include "UI/HorizonScreens.h"
#include "UI/HorizonStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "UI/SHorizonScreen.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"

#define LOCTEXT_NAMESPACE "HorizonStation"

using namespace HorizonUI;

namespace
{
	/** Weak access to everything the screen reads; all lambdas tolerate a vanished pawn or station. */
	struct FStationContext
	{
		TWeakObjectPtr<UHorizonUISubsystem> UI;
		TWeakObjectPtr<AHorizonBuildable> Station;

		AHorizonCharacter* Character() const
		{
			const APlayerController* PC = UI.IsValid() ? UI->GetPlayerController() : nullptr;
			return PC ? Cast<AHorizonCharacter>(PC->GetPawn()) : nullptr;
		}
		UHorizonInventoryComponent* Personal() const { const AHorizonCharacter* C = Character(); return C ? C->GetInventory() : nullptr; }
		UHorizonCraftingComponent* Crafting() const { const AHorizonCharacter* C = Character(); return C ? C->GetCrafting() : nullptr; }
		UHorizonInventoryComponent* Storage() const { return Station.IsValid() ? HorizonCrafting::GetSettlementStorage(Station->GetWorld()) : nullptr; }
	};

	FText StacksText(TConstArrayView<FHorizonItemStack> Stacks, const FStationContext* Ctx)
	{
		const UHorizonGameData& Data = UHorizonGameData::Get();
		TArray<FString> Parts;
		for (const FHorizonItemStack& S : HorizonCrafting::Normalize(Stacks))
		{
			Parts.Add(Ctx ? FString::Printf(TEXT("%s %d/%d"), *Data.GetItemName(S.ItemId).ToString(), HorizonCrafting::CountAvailable(S.ItemId, Ctx->Personal(), Ctx->Storage()), S.Count)
				: FString::Printf(TEXT("%d× %s"), S.Count, *Data.GetItemName(S.ItemId).ToString()));
		}
		return FText::FromString(FString::Join(Parts, TEXT("  ·  ")));
	}

	TSharedRef<SWidget> ShowIf(TFunction<bool()> Predicate, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBox)
			.Visibility_Lambda([Predicate = MoveTemp(Predicate)] { return Predicate() ? EVisibility::Visible : EVisibility::Collapsed; })
			[Content];
	}

	class SStation final : public SHorizonScreen
	{
	public:
		SLATE_BEGIN_ARGS(SStation) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UHorizonUISubsystem* InUI, AHorizonBuildable* InStation)
		{
			SHorizonScreen::Construct(SHorizonScreen::FArguments(), InUI);
			const FStationContext Ctx{InUI, InStation};
			const FHorizonBuildableDef* Def = InStation ? InStation->GetDef() : nullptr;
			const TSharedRef<SVerticalBox> Body = Stack();
			UHorizonUISubsystem* LocalUI = UI;

			if (Def && Def->ProductionRecipe.IsValid())
			{
				AddProduction(Body, Ctx);
			}
			if (Def && !Def->Recipes.IsEmpty())
			{
				AddRecipes(Body, Ctx, Def->Recipes);
			}
			if (Def && Def->bSettlementStorage)
			{
				AddStorage(Body, Ctx);
			}

			TSharedRef<SWidget> Close = Button(LOCTEXT("Close", "Schließen"), FSimpleDelegate::CreateLambda([LocalUI] { LocalUI->PopScreen(); }), EButtonKind::Primary);
			InitialFocus = Close;
			SetContent(Frame(Def ? Def->DisplayName : FText::GetEmpty(), Body, Close, HAlign_Center, 820.f));
		}

	private:
		static void AddProduction(const TSharedRef<SVerticalBox>& Body, const FStationContext& Ctx)
		{
			const FHorizonRecipeDef* Recipe = Ctx.Station->GetProductionRecipe();
			AddToStack(Body, Section(LOCTEXT("Production", "PRODUKTION")));
			if (Recipe)
			{
				AddToStack(Body, Label(FText::Format(LOCTEXT("Cycle", "{0} → {1}  ·  {2} s pro Durchgang, aus dem Siedlungslager"),
					StacksText(Recipe->Inputs, nullptr), StacksText(Recipe->Outputs, nullptr), FText::AsNumber(FMath::RoundToInt(Recipe->Seconds))), 14, true), 6.f);
			}
			AddToStack(Body, Label(TAttribute<FText>::CreateLambda([Ctx]
			{
				if (!Ctx.Station.IsValid())
				{
					return FText::GetEmpty();
				}
				switch (Ctx.Station->GetProductionState())
				{
				case EHorizonProductionState::Working: return FText::Format(LOCTEXT("Working", "Arbeitet … {0}"), FText::AsPercent(Ctx.Station->GetProductionProgress()));
				case EHorizonProductionState::WaitingForInput: return LOCTEXT("Waiting", "Wartet auf Material im Siedlungslager");
				case EHorizonProductionState::StorageFull: return LOCTEXT("StorageFull", "Siedlungslager voll");
				case EHorizonProductionState::Paused: return LOCTEXT("Paused", "Pausiert");
				default: return FText::GetEmpty();
				}
			}), 16, false, true), 8.f);
			AddToStack(Body, SNew(SBox).HeightOverride(10.f)
				[
					SNew(SProgressBar).Percent_Lambda([Ctx] { return TOptional<float>(Ctx.Station.IsValid() ? Ctx.Station->GetProductionProgress() : 0.f); })
				], 6.f);
			auto Enabled = [Ctx] { return Ctx.Station.IsValid() && Ctx.Station->IsProductionEnabled(); };
			auto Toggle = [Ctx](bool bOn)
			{
				return FSimpleDelegate::CreateLambda([Ctx, bOn]
				{
					if (UHorizonCraftingComponent* C = Ctx.Crafting())
					{
						C->RequestSetProduction(Ctx.Station.Get(), bOn);
					}
				});
			};
			AddToStack(Body, SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[ShowIf(Enabled, Button(LOCTEXT("Pause", "Pausieren"), Toggle(false), EButtonKind::Secondary, true, 200.f))]
				+ SHorizontalBox::Slot().AutoWidth()[ShowIf([Enabled] { return !Enabled(); }, Button(LOCTEXT("Resume", "Fortsetzen"), Toggle(true), EButtonKind::Primary, true, 200.f))], 10.f);
		}

		static void AddRecipes(const TSharedRef<SVerticalBox>& Body, const FStationContext& Ctx, TConstArrayView<FGameplayTag> RecipeIds)
		{
			AddToStack(Body, Section(LOCTEXT("Crafting", "HERSTELLEN")), 18.f);
			AddToStack(Body, Label(LOCTEXT("CraftHint", "Material aus Inventar und Siedlungslager"), 13, true), 4.f);
			for (const FGameplayTag& Id : RecipeIds)
			{
				const FHorizonRecipeDef* Recipe = UHorizonGameData::Get().FindRecipe(Id);
				if (!Recipe)
				{
					continue;
				}
				auto CanCraft = [Ctx, Id]
				{
					const FHorizonRecipeDef* R = UHorizonGameData::Get().FindRecipe(Id);
					FText Reason;
					return R && UHorizonCraftingComponent::CanCraft(*R, Ctx.Personal(), Ctx.Storage(), Reason);
				};
				AddToStack(Body, SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[Label(FText::Format(LOCTEXT("Makes", "{0}  ({1})"), Recipe->DisplayName, StacksText(Recipe->Outputs, nullptr)), 17, false, true)]
						+ SVerticalBox::Slot().AutoHeight()[Label(TAttribute<FText>::CreateLambda([Ctx, Id]
						{
							const FHorizonRecipeDef* R = UHorizonGameData::Get().FindRecipe(Id);
							return R ? StacksText(R->Inputs, &Ctx) : FText::GetEmpty();
						}), 14, true)]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						Button(LOCTEXT("Craft", "Herstellen"), FSimpleDelegate::CreateLambda([Ctx, Id]
						{
							if (UHorizonCraftingComponent* C = Ctx.Crafting())
							{
								C->RequestCraft(Ctx.Station.Get(), Id);
							}
						}), EButtonKind::Primary, TAttribute<bool>::CreateLambda(CanCraft), 180.f)
					], 10.f);
			}
		}

		static void AddStorage(const TSharedRef<SVerticalBox>& Body, const FStationContext& Ctx)
		{
			auto Transfer = [Ctx](const FGameplayTag& Item, int32 Count, bool bDeposit)
			{
				return FSimpleDelegate::CreateLambda([Ctx, Item, Count, bDeposit]
				{
					if (UHorizonCraftingComponent* C = Ctx.Crafting())
					{
						C->RequestTransfer(Ctx.Station.Get(), Item, Count, bDeposit);
					}
				});
			};
			AddToStack(Body, Section(LOCTEXT("Storage", "SIEDLUNGSLAGER")), 18.f);
			AddToStack(Body, Label(LOCTEXT("StorageHint", "Gemeinsam für alle Spieler · Bauen und Herstellen nutzen es automatisch"), 13, true), 4.f);
			AddToStack(Body, Button(LOCTEXT("DepositAll", "Alles einlagern"), Transfer(FGameplayTag(), 0, true), EButtonKind::Primary, true, 220.f), 8.f);
			for (const FHorizonItemDef& Item : UHorizonGameData::Get().Items)
			{
				const FGameplayTag Id = Item.Id;
				auto Own = [Ctx, Id] { const UHorizonInventoryComponent* P = Ctx.Personal(); return P ? P->GetCount(Id) : 0; };
				auto Stored = [Ctx, Id] { const UHorizonInventoryComponent* S = Ctx.Storage(); return S ? S->GetCount(Id) : 0; };
				AddToStack(Body, ShowIf([Own, Stored] { return Own() + Stored() > 0; },
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						Label(TAttribute<FText>::CreateLambda([Own, Stored, Name = Item.DisplayName]
						{
							return FText::Format(LOCTEXT("ItemRow", "{0}   Du: {1}  ·  Lager: {2}"), Name, Own(), Stored());
						}), 15)
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f)
					[
						Button(LOCTEXT("In", "Einlagern"), Transfer(Id, MAX_int32, true), EButtonKind::Secondary, TAttribute<bool>::CreateLambda([Own] { return Own() > 0; }), 150.f)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						Button(LOCTEXT("Out", "Entnehmen 10"), Transfer(Id, 10, false), EButtonKind::Secondary, TAttribute<bool>::CreateLambda([Stored] { return Stored() > 0; }), 170.f)
					]), 6.f);
			}
		}
	};
}

namespace HorizonScreens
{
	TSharedRef<SHorizonScreen> Station(UHorizonUISubsystem& UI, AHorizonBuildable* InStation) { return SNew(SStation, &UI, InStation); }
}

#undef LOCTEXT_NAMESPACE
