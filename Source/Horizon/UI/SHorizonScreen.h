// HORIZON – Islands of Tomorrow
#pragma once

#include "Animation/CurveSequence.h"
#include "Widgets/SCompoundWidget.h"

class UHorizonUISubsystem;

/**
 * Base for full-screen menus: fade/slide-in, gamepad/Escape "back", initial focus.
 * Subclasses build their content in Construct via SetContent().
 */
class HORIZON_API SHorizonScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHorizonScreen) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UHorizonUISubsystem* InUI);

	/** Return true if handled. Default pops the screen. */
	virtual bool OnBack();

	/** Widget focused when the screen opens (gamepad needs a starting point). */
	virtual TSharedPtr<SWidget> GetInitialFocus() const { return InitialFocus; }

	void PlayIntro();

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }

protected:
	void SetContent(const TSharedRef<SWidget>& Content);

	UHorizonUISubsystem* UI = nullptr;
	TSharedPtr<SWidget> InitialFocus;

private:
	FCurveSequence Intro;
	FCurveHandle IntroCurve;
};
