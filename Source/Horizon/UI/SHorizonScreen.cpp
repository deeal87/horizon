// HORIZON – Islands of Tomorrow
#include "UI/SHorizonScreen.h"

#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "UI/HorizonUISubsystem.h"
#include "Widgets/Layout/SBorder.h"

void SHorizonScreen::Construct(const FArguments&, UHorizonUISubsystem* InUI)
{
	UI = InUI;
	IntroCurve = Intro.AddCurve(0.f, 0.28f, ECurveEaseFunction::CubicOut);
}

void SHorizonScreen::SetContent(const TSharedRef<SWidget>& Content)
{
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
		.Padding(0.f)
		.ColorAndOpacity_Lambda([this] { return FLinearColor(1.f, 1.f, 1.f, IntroCurve.GetLerp()); })
		.RenderTransform_Lambda([this]() -> TOptional<FSlateRenderTransform> { return FSlateRenderTransform(FVector2D(0.f, (1.f - IntroCurve.GetLerp()) * 24.f)); })
		[Content]
	];
}

void SHorizonScreen::PlayIntro()
{
	Intro.Play(AsShared());
}

bool SHorizonScreen::OnBack()
{
	if (UI)
	{
		UI->PopScreen();
	}
	return true;
}

FReply SHorizonScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (FSlateApplication::Get().GetNavigationActionFromKey(InKeyEvent) == EUINavigationAction::Back || InKeyEvent.GetKey() == EKeys::Escape)
	{
		return OnBack() ? FReply::Handled() : FReply::Unhandled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}
