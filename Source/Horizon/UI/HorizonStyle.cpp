// HORIZON – Islands of Tomorrow
#include "UI/HorizonStyle.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "HorizonUI"

namespace HorizonUI
{
	namespace
	{
		FLinearColor Hex(const TCHAR* H, float Alpha = 1.f)
		{
			FLinearColor C(FColor::FromHex(H));
			C.A = Alpha;
			return C;
		}

		constexpr float CornerRadius = 14.f;
	}

	FStyle::FStyle()
	{
		Colors.Backdrop = Hex(TEXT("061018"), 0.55f);
		Colors.Panel = Hex(TEXT("0B1620"), 0.88f);
		Colors.Surface = Hex(TEXT("15232F"), 0.95f);
		Colors.SurfaceHover = Hex(TEXT("1E3341"), 1.f);
		Colors.Accent = Hex(TEXT("2FD3C6"));
		Colors.AccentStrong = Hex(TEXT("7CF2E6"));
		Colors.Text = Hex(TEXT("F1F6F8"));
		Colors.TextDim = Hex(TEXT("9DB0BC"));
		Colors.Danger = Hex(TEXT("FF6B5B"));
		Colors.Success = Hex(TEXT("6BE38E"));

		PanelBrush = FSlateRoundedBoxBrush(FLinearColor::White, 22.f);
		SurfaceBrush = FSlateRoundedBoxBrush(FLinearColor::White, CornerRadius);
		PillBrush = FSlateRoundedBoxBrush(FLinearColor::White, 8.f);
		WhiteBrush = FSlateRoundedBoxBrush(FLinearColor::White, 0.f);
		CircleBrush = FSlateRoundedBoxBrush(FLinearColor::White, 17.f);

		const FSlateRoundedBoxBrush Plain(FLinearColor::White, CornerRadius);
		Button = FButtonStyle()
			.SetNormal(Plain).SetHovered(Plain).SetPressed(Plain).SetDisabled(Plain)
			.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));

		const FSlateRoundedBoxBrush Field(Colors.Surface, 10.f, Colors.SurfaceHover, 1.f);
		const FSlateRoundedBoxBrush FieldFocus(Colors.Surface, 10.f, Colors.Accent, 2.f);
		TextBox = FEditableTextBoxStyle()
			.SetBackgroundImageNormal(Field).SetBackgroundImageHovered(Field)
			.SetBackgroundImageFocused(FieldFocus).SetBackgroundImageReadOnly(Field)
			.SetPadding(FMargin(14.f, 10.f));

		const FSlateRoundedBoxBrush Bar(Colors.SurfaceHover, 3.f);
		const FSlateRoundedBoxBrush Thumb(Colors.Accent, 9.f, Colors.AccentStrong, 2.f, FVector2D(18.f, 18.f));
		Slider = FSliderStyle()
			.SetNormalBarImage(Bar).SetHoveredBarImage(Bar).SetDisabledBarImage(Bar)
			.SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb).SetDisabledThumbImage(Thumb)
			.SetBarThickness(6.f);
	}

	const FStyle& FStyle::Get()
	{
		static const FStyle Instance;
		return Instance;
	}

	FSlateFontInfo FStyle::Font(int32 Size, bool bBold)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
	}

	TSharedRef<SWidget> Button(const FText& Label, FSimpleDelegate OnClick, EButtonKind Kind, TAttribute<bool> Enabled, float MinWidth)
	{
		const FStyle& S = FStyle::Get();
		const FPalette& C = S.Colors;
		const bool bPrimary = Kind == EButtonKind::Primary;

		TSharedRef<SButton> Btn = SNew(SButton)
			.ButtonStyle(&S.Button)
			.IsEnabled(Enabled)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.ContentPadding(FMargin(22.f, 12.f))
			.OnClicked_Lambda([OnClick] { OnClick.ExecuteIfBound(); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FStyle::Font(16, true))
				.ColorAndOpacity(bPrimary ? FLinearColor(0.02f, 0.06f, 0.08f) : C.Text)
			];

		const TWeakPtr<SButton> Weak = Btn;
		const auto IsActive = [Weak] { const TSharedPtr<SButton> B = Weak.Pin(); return B && (B->IsHovered() || B->HasKeyboardFocus()); };

		Btn->SetBorderBackgroundColor(TAttribute<FSlateColor>::CreateLambda([Weak, IsActive, Kind, C]
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			const bool bActive = IsActive();
			FLinearColor Base;
			switch (Kind)
			{
			case EButtonKind::Primary: Base = bActive ? C.AccentStrong : C.Accent; break;
			case EButtonKind::Danger: Base = bActive ? C.Danger : C.Danger * FLinearColor(0.55f, 0.55f, 0.55f, 0.9f); break;
			case EButtonKind::Ghost: Base = bActive ? C.SurfaceHover : FLinearColor::Transparent; break;
			default: Base = bActive ? C.SurfaceHover : C.Surface; break;
			}
			if (B && !B->IsEnabled())
			{
				Base.A *= 0.35f;
			}
			return FSlateColor(Base);
		}));
		Btn->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		Btn->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([Weak]() -> TOptional<FSlateRenderTransform>
		{
			const TSharedPtr<SButton> B = Weak.Pin();
			return FSlateRenderTransform(B && B->IsPressed() ? 0.97f : 1.f);
		}));

		static const FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, CornerRadius + 3.f, FStyle::Get().Colors.AccentStrong, 2.f);
		return SNew(SBox)
			.MinDesiredWidth(MinWidth)
			.MinDesiredHeight(50.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[Btn]
				+ SOverlay::Slot().Padding(-3.f)
				[
					SNew(SBorder)
					.BorderImage(&Ring)
					.Visibility_Lambda([Weak] { const TSharedPtr<SButton> B = Weak.Pin(); return B && B->HasKeyboardFocus() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
			];
	}

	TSharedRef<SWidget> Title(const FText& Text, int32 Size)
	{
		return SNew(STextBlock)
			.Text(Text)
			.Font(FStyle::Font(Size, true))
			.ColorAndOpacity(FStyle::Get().Colors.Text)
			.ShadowOffset(FVector2D(0.f, 2.f))
			.ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.35f));
	}

	TSharedRef<SWidget> Label(const TAttribute<FText>& Text, int32 Size, bool bDim, bool bBold)
	{
		const FPalette& C = FStyle::Get().Colors;
		return SNew(STextBlock)
			.Text(Text)
			.AutoWrapText(true)
			.Font(FStyle::Font(Size, bBold))
			.ColorAndOpacity(bDim ? C.TextDim : C.Text);
	}

	TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content, const FMargin& Padding)
	{
		return SNew(SBorder)
			.BorderImage(&FStyle::Get().PanelBrush)
			.BorderBackgroundColor(FStyle::Get().Colors.Panel)
			.Padding(Padding)
			[Content];
	}

	TSharedRef<SWidget> Stepper(const FText& Caption, const TAttribute<FText>& Value, FSimpleDelegate OnPrev, FSimpleDelegate OnNext)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Label(Caption, 15, true)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(FText::FromString(TEXT("‹")), OnPrev, EButtonKind::Ghost, true, 48.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(190.f).HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(Value).Font(FStyle::Font(15, true)).ColorAndOpacity(FStyle::Get().Colors.Text)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[Button(FText::FromString(TEXT("›")), OnNext, EButtonKind::Ghost, true, 48.f)];
	}

	TSharedRef<SWidget> Slider(const FText& Caption, TAttribute<float> Value, TFunction<void(float)> OnChanged, float Min, float Max)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Label(Caption, 15, true)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
			[
				SNew(SBox).WidthOverride(286.f)
				[
					SNew(SSlider)
					.Style(&FStyle::Get().Slider)
					.MinValue(Min)
					.MaxValue(Max)
					.Value(Value)
					.OnValueChanged_Lambda([OnChanged](float V) { OnChanged(V); })
				]
			];
	}

	TSharedRef<SWidget> Swatches(const FText& Caption, TConstArrayView<FLinearColor> Palette, TFunction<FLinearColor()> Current,
		TFunction<void(const FLinearColor&)> OnPick)
	{
		const FStyle& S = FStyle::Get();
		TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6.f, 6.f));
		for (const FLinearColor& Color : Palette)
		{
			Box->AddSlot()
			[
				SNew(SButton)
				.ButtonStyle(&S.Button)
				.ButtonColorAndOpacity_Lambda([Current, Color, &S]
				{
					return FSlateColor(Current().Equals(Color, 0.002f) ? S.Colors.AccentStrong : FLinearColor::Transparent);
				})
				.ContentPadding(FMargin(3.f))
				.OnClicked_Lambda([OnPick, Color] { OnPick(Color); return FReply::Handled(); })
				[
					SNew(SBox).WidthOverride(30.f).HeightOverride(30.f)
					[
						SNew(SBorder).BorderImage(&S.CircleBrush).BorderBackgroundColor(Color)
					]
				]
			];
		}
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[Label(Caption, 15, true)]
			+ SVerticalBox::Slot().AutoHeight()[Box];
	}

	TSharedRef<SWidget> TextField(const FText& Hint, const TAttribute<FText>& Value, TFunction<void(const FText&)> OnChanged, int32 MaxLength)
	{
		return SNew(SEditableTextBox)
			.Style(&FStyle::Get().TextBox)
			.Font(FStyle::Font(16))
			.ForegroundColor(FStyle::Get().Colors.Text)
			.HintText(Hint)
			.Text(Value)
			.OnTextChanged_Lambda([OnChanged, MaxLength](const FText& T)
			{
				const FString S = T.ToString();
				OnChanged(S.Len() > MaxLength ? FText::FromString(S.Left(MaxLength)) : T);
			});
	}

	TSharedRef<SWidget> KeyHint(const FText& Key, const TAttribute<FText>& Action)
	{
		const FStyle& S = FStyle::Get();
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBorder).BorderImage(&S.PillBrush).BorderBackgroundColor(S.Colors.SurfaceHover).Padding(FMargin(8.f, 3.f))
				[
					SNew(STextBlock).Text(Key).Font(FStyle::Font(12, true)).ColorAndOpacity(S.Colors.AccentStrong)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 16.f, 0.f)
			[
				SNew(STextBlock).Text(Action).Font(FStyle::Font(13)).ColorAndOpacity(S.Colors.Text)
			];
	}

	FText FormatPlayTime(double Seconds)
	{
		const int32 Total = FMath::FloorToInt32(Seconds / 60.0);
		return Total >= 60
			? FText::Format(LOCTEXT("PlayHours", "{0} Std {1} Min"), Total / 60, Total % 60)
			: FText::Format(LOCTEXT("PlayMinutes", "{0} Min"), Total);
	}

	TSharedRef<SWidget> Frame(const FText& InTitle, const TSharedRef<SWidget>& Body, const TSharedRef<SWidget>& Footer,
		EHorizontalAlignment Align, float Width, bool bBackdrop)
	{
		const FStyle& S = FStyle::Get();
		return SNew(SBorder)
			.BorderImage(&S.WhiteBrush)
			.BorderBackgroundColor(bBackdrop ? S.Colors.Backdrop : FLinearColor::Transparent)
			.Padding(FMargin(64.f, 48.f))
			.HAlign(Align)
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(Width)
				.MaxDesiredHeight(900.f)
				[
					Panel(
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 20.f)[Title(InTitle, 30)]
						+ SVerticalBox::Slot().FillHeight(1.f)
						[
							SNew(SScrollBox)
							.ScrollBarThickness(FVector2D(6.f, 6.f))
							+ SScrollBox::Slot().Padding(0.f, 0.f, 12.f, 0.f)[Body]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 22.f, 0.f, 0.f)[Footer])
				]
			];
	}

	TSharedRef<SVerticalBox> Stack()
	{
		return SNew(SVerticalBox);
	}

	void AddToStack(const TSharedRef<SVerticalBox>& InStack, const TSharedRef<SWidget>& Widget, float Gap)
	{
		const float Top = InStack->NumSlots() > 0 ? Gap : 0.f;
		InStack->AddSlot().AutoHeight().Padding(0.f, Top, 0.f, 0.f)[Widget];
	}

	TSharedRef<SWidget> Section(const FText& Text)
	{
		const FStyle& S = FStyle::Get();
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 6.f)
			[
				SNew(STextBlock).Text(Text).Font(FStyle::Font(13, true)).ColorAndOpacity(S.Colors.Accent)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(1.f)[SNew(SBorder).BorderImage(&S.WhiteBrush).BorderBackgroundColor(S.Colors.SurfaceHover)]
			];
	}
}

#undef LOCTEXT_NAMESPACE
