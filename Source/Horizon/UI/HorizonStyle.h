// HORIZON – Islands of Tomorrow
// Design system: one palette, one set of brushes and fonts, reusable widget builders.
#pragma once

#include "Framework/SlateDelegates.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"

class SWidget;
class SVerticalBox;

namespace HorizonUI
{
	struct FPalette
	{
		FLinearColor Backdrop;
		FLinearColor Panel;
		FLinearColor Surface;
		FLinearColor SurfaceHover;
		FLinearColor Accent;
		FLinearColor AccentStrong;
		FLinearColor Text;
		FLinearColor TextDim;
		FLinearColor Danger;
		FLinearColor Success;
	};

	/** Singleton holding brushes/styles with static lifetime (Slate references them by pointer). */
	class HORIZON_API FStyle
	{
	public:
		static const FStyle& Get();

		FPalette Colors;
		FSlateBrush PanelBrush;
		FSlateBrush SurfaceBrush;
		FSlateBrush PillBrush;
		FSlateBrush WhiteBrush;
		FSlateBrush CircleBrush;
		FButtonStyle Button;
		FEditableTextBoxStyle TextBox;
		FSliderStyle Slider;

		static FSlateFontInfo Font(int32 Size, bool bBold = false);

	private:
		FStyle();
	};

	enum class EButtonKind : uint8 { Primary, Secondary, Danger, Ghost };

	/** Rounded, focus-aware button (keyboard/gamepad focus shows the accent ring). */
	HORIZON_API TSharedRef<SWidget> Button(const FText& Label, FSimpleDelegate OnClick, EButtonKind Kind = EButtonKind::Secondary,
		TAttribute<bool> Enabled = true, float MinWidth = 260.f);

	HORIZON_API TSharedRef<SWidget> Title(const FText& Text, int32 Size = 34);
	HORIZON_API TSharedRef<SWidget> Label(const TAttribute<FText>& Text, int32 Size = 16, bool bDim = false, bool bBold = false);
	HORIZON_API TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content, const FMargin& Padding = FMargin(32.f));

	/** "<  Value  >" selector for discrete options. */
	HORIZON_API TSharedRef<SWidget> Stepper(const FText& Caption, const TAttribute<FText>& Value, FSimpleDelegate OnPrev, FSimpleDelegate OnNext);

	HORIZON_API TSharedRef<SWidget> Slider(const FText& Caption, TAttribute<float> Value, TFunction<void(float)> OnChanged, float Min, float Max);

	/** Row of colour swatches; the selected one is ringed. */
	HORIZON_API TSharedRef<SWidget> Swatches(const FText& Caption, TConstArrayView<FLinearColor> Palette, TFunction<FLinearColor()> Current,
		TFunction<void(const FLinearColor&)> OnPick);

	HORIZON_API TSharedRef<SWidget> TextField(const FText& Hint, const TAttribute<FText>& Value, TFunction<void(const FText&)> OnChanged, int32 MaxLength = 32);

	/** Small key glyph + action text ("[E] Ernten"). */
	HORIZON_API TSharedRef<SWidget> KeyHint(const FText& Key, const TAttribute<FText>& Action);

	HORIZON_API FText FormatPlayTime(double Seconds);

	/** Standard screen layout: dimmed backdrop, panel with title, scrollable body and footer row. */
	HORIZON_API TSharedRef<SWidget> Frame(const FText& Title, const TSharedRef<SWidget>& Body, const TSharedRef<SWidget>& Footer,
		EHorizontalAlignment Align = HAlign_Center, float Width = 720.f, bool bBackdrop = true);

	/** Vertical stack with uniform spacing. */
	HORIZON_API TSharedRef<SVerticalBox> Stack();
	HORIZON_API void AddToStack(const TSharedRef<SVerticalBox>& Stack, const TSharedRef<SWidget>& Widget, float Gap = 12.f);

	/** Section heading inside a panel. */
	HORIZON_API TSharedRef<SWidget> Section(const FText& Text);
}
