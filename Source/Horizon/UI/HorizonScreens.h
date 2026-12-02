// HORIZON – Islands of Tomorrow
// Screen factories. Each screen lives in its own translation unit; only these entry points are public.
#pragma once

#include "Templates/SharedPointer.h"
#include "Templates/Function.h"

class AActor;
class SHorizonScreen;
class SWidget;
class UHorizonUISubsystem;

namespace HorizonScreens
{
	TSharedRef<SHorizonScreen> MainMenu(UHorizonUISubsystem& UI);
	TSharedRef<SHorizonScreen> CharacterCreator(UHorizonUISubsystem& UI);
	TSharedRef<SHorizonScreen> WorldBrowser(UHorizonUISubsystem& UI, bool bHost);
	TSharedRef<SHorizonScreen> NewWorld(UHorizonUISubsystem& UI, bool bHost);
	TSharedRef<SHorizonScreen> Join(UHorizonUISubsystem& UI);
	TSharedRef<SHorizonScreen> Settings(UHorizonUISubsystem& UI);
	TSharedRef<SHorizonScreen> Pause(UHorizonUISubsystem& UI);
	TSharedRef<SHorizonScreen> Message(UHorizonUISubsystem& UI, const FText& Title, const FText& Body, const FText& ActionLabel, TFunction<void()> Action);
	TSharedRef<SWidget> HUD(UHorizonUISubsystem& UI);

	/** Station = workbench actor (station + hand recipes) or nullptr (hand recipes only). */
	TSharedRef<SHorizonScreen> Crafting(UHorizonUISubsystem& UI, AActor* Station);
	TSharedRef<SHorizonScreen> Storage(UHorizonUISubsystem& UI, AActor* StorageActor);
}
