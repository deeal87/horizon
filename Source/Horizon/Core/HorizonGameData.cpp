// HORIZON – Islands of Tomorrow
#include "Core/HorizonGameData.h"

FText UHorizonGameData::GetItemName(const FGameplayTag& Id) const
{
	const FHorizonItemDef* Def = FindItem(Id);
	return Def ? Def->DisplayName : FText::FromName(Id.GetTagName());
}
