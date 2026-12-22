// Evolution — the year ahead.

#include "UI/EvoYearCardWidget.h"
#include "UI/EvoUIStyle.h"
#include "Core/EvoPlayerController.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Powers/EvoPowerWords.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/TextBlock.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "EvoTray"

class SEvoYearBand : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvoYearBand) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UEvoYearBand* InOwner) { Owner = InOwner; SetCanTick(false); }
	virtual FVector2D ComputeDesiredSize(float) const override { return Owner.IsValid() ? FVector2D(120., Owner->NowHeight + Owner->Space + Owner->NextHeight) : FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const UEvoYearBand* Year = Owner.Get();
		if (!Year) { return Layer; }
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		const float Width = Geometry.GetLocalSize().X;
		auto Row = [&](const TArray<FLinearColor>& Months, float Top, float Height, float Opacity)
		{
			for (int32 I = 0; I < Months.Num(); ++I)
			{
				// Whole pixels: no seam between two months.
				const float From = FMath::RoundToFloat(Width * I / Months.Num()), To = FMath::RoundToFloat(Width * (I + 1) / Months.Num());
				FSlateDrawElement::MakeBox(Elements, Layer + 1, Geometry.ToPaintGeometry(FVector2f(To - From, Height), FSlateLayoutTransform(FVector2f(From, Top))), White, ESlateDrawEffect::None,
					Months[I] * Style.GetColorAndOpacityTint() * FLinearColor(1.f, 1.f, 1.f, Opacity));
			}
		};
		Row(Year->Now, 0.f, Year->NowHeight, 0.6f);
		Row(Year->Next, Year->NowHeight + Year->Space, Year->NextHeight, 1.f);
		return Layer + 1;
	}

private:
	TWeakObjectPtr<UEvoYearBand> Owner;
};

TSharedRef<SWidget> UEvoYearBand::RebuildWidget() { return SAssignNew(Band, SEvoYearBand, this); }

void UEvoYearBand::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Band.Reset();
}

void UEvoYearBand::SetMonths(const TArray<FLinearColor>& InNow, const TArray<FLinearColor>& InNext)
{
	if (Now == InNow && Next == InNext) { return; }
	Now = InNow;
	Next = InNext;
	if (Band) { Band->Invalidate(EInvalidateWidgetReason::Paint); }
}

// ------------------------------------------------------------------------------------------------

namespace
{
	/** Distance from the equator of the seasons (sine of the latitude) a band stands for, and where it begins. */
	struct FBand { float Side; float From; };
	constexpr FBand YearBands[] = { { 0.95f, 0.8f }, { 0.6f, 0.35f }, { 0.12f, 0.f } };
}

void UEvoYearCardWidget::NativeConstruct()
{
	for (int32 I = 0; I < Bands; ++I)
	{
		Years[I] = Cast<UEvoYearBand>(GetWidgetFromName(*FString::Printf(TEXT("Band%d"), I)));
		Life[I] = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("BandLife%d"), I)));
		Range[I] = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("BandRange%d"), I)));
	}
	SetVisibility(ESlateVisibility::Collapsed);
	Super::NativeConstruct();
}

float UEvoYearCardWidget::GetGrowth(const UEvoSimulationSubsystem& Simulation, int32 Month, float Side, float Tilt)
{
	// The year begins in spring: its lowest point is three quarters later.
	return Simulation.GetSeasonGrowth(Side, 0.75f + (Month + 0.5f) / 12.f, Tilt);
}

void UEvoYearCardWidget::Refresh()
{
	const UEvoSimulationSubsystem* Simulation = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoPowerDefinition* Tool = Controller ? Controller->GetSelectedPower() : nullptr;
	const auto* Sky = Tool ? Tool->FindAction<UEvoAction_SetSky>() : nullptr;
	if (!Simulation || !Sky || !HasAppeared()) { return; }
	float Tilt = 0.f, Day = 0.f, Year = 0.f;
	Sky->GetTargets(*Simulation, Tilt, Day, Year);
	int32 Count[Bands] = {};
	const TArray<float>& Sides = Simulation->GetWorldFields().SeasonLatitude;
	for (const FEvoCreature& C : Simulation->GetCreatures())
	{
		if (!C.bAlive || !Sides.IsValidIndex(C.Cell)) { continue; }
		const float Side = FMath::Abs(Sides[C.Cell]);
		++Count[Side >= YearBands[0].From ? 0 : Side >= YearBands[1].From ? 1 : 2];
	}
	// Colours over the widest swing the tool can give, so that two tilts can be compared.
	const float Swing = FMath::Max(0.05f, Simulation->GetSeasonGrowth(1.f, 0.25f, Sky->MaxTilt) - 1.f);
	const TArray<FLinearColor>& Colours = UEvoUIStyle::Get().GrowthScale;
	for (int32 I = 0; I < Bands; ++I)
	{
		TArray<FLinearColor> Now, Next;
		float Low = 1.f, High = 1.f;
		for (int32 Month = 0; Month < 12; ++Month)
		{
			const float Present = GetGrowth(*Simulation, Month, YearBands[I].Side, Simulation->GetSeasonTilt()), Ahead = GetGrowth(*Simulation, Month, YearBands[I].Side, Tilt);
			Now.Add(UEvoUIStyle::ReadScale(Colours, 0.5f + 0.5f * (Present - 1.f) / Swing));
			Next.Add(UEvoUIStyle::ReadScale(Colours, 0.5f + 0.5f * (Ahead - 1.f) / Swing));
			Low = FMath::Min(Low, Ahead);
			High = FMath::Max(High, Ahead);
		}
		if (Years[I]) { Years[I]->SetMonths(Now, Next); }
		SetText(Life[I], FText::Format(LOCTEXT("YearLife", "{0} {0}|plural(one=animal,other=animals)"), Count[I]));
		Low = FMath::RoundToFloat(Low * 10.f) / 10.f;
		High = FMath::RoundToFloat(High * 10.f) / 10.f;
		SetText(Range[I], High - Low < 0.05f ? LOCTEXT("YearEven", "the same all year") : FText::Format(LOCTEXT("YearRange", "from {0} to {1}"), EvoPowerWords::Times(Low), EvoPowerWords::Times(High)));
	}
	const FEvoStakes& Stakes = Controller->GetStakes();
	SetText(PossibleText, Stakes.Possible.IsEmpty() ? LOCTEXT("YearSame", "Move a slider, or turn the axis, to prepare another sky.") : FText::Join(FText::FromString(TEXT(" ")), Stakes.Possible));
}

#undef LOCTEXT_NAMESPACE
