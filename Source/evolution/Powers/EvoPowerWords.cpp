// Evolution — numbers and short words shared by the tools.

#include "Powers/EvoPowerWords.h"

#define LOCTEXT_NAMESPACE "EvoPowers"

FText EvoPowerWords::Number(float Value, int32 Digits)
{
	FNumberFormattingOptions Options;
	Options.MinimumFractionalDigits = 0;
	Options.MaximumFractionalDigits = Digits;
	return FText::AsNumber(Value, &Options);
}

FText EvoPowerWords::Signed(float Value, int32 Digits)
{
	FNumberFormattingOptions Options;
	Options.AlwaysSign = true;
	Options.MinimumFractionalDigits = 0;
	Options.MaximumFractionalDigits = Digits;
	return FText::AsNumber(Value, &Options);
}

FText EvoPowerWords::Percent(float Value) { return FText::AsPercent(FMath::RoundToFloat(Value * 100.f) / 100.f); }

FText EvoPowerWords::Degrees(float Value, bool bSigned)
{
	const float Whole = FMath::RoundToFloat(Value);
	return FText::Format(LOCTEXT("Degrees", "{0}°"), bSigned && Whole != 0.f ? Signed(Whole) : Number(Whole));
}

FText EvoPowerWords::Times(float Value) { return FText::Format(LOCTEXT("LeverTimes", "×{0}"), Number(Value, 2)); }
FText EvoPowerWords::Minutes(float Seconds) { return FText::Format(LOCTEXT("SomeMinutes", "{0} min"), Number(Seconds / 60.f, 1)); }
FText EvoPowerWords::For(float Seconds) { return FText::Format(LOCTEXT("ForMinutes", "For {0}"), Minutes(Seconds)); }

FText EvoPowerWords::HeatWord(float Value)
{
	return Value < -12.f ? LOCTEXT("Freezing", "freezing") : Value < 3.f ? LOCTEXT("ColdWord", "chilly") : Value < 14.f ? LOCTEXT("Cool", "cool") : Value < 26.f ? LOCTEXT("Mild", "mild") : Value < 35.f ? LOCTEXT("HotWord", "hot") : LOCTEXT("Scorching", "scorching");
}

FText EvoPowerWords::MoistureWord(float Value)
{
	return Value < 0.18f ? LOCTEXT("VeryDry", "very dry") : Value < 0.4f ? LOCTEXT("Dry", "rather dry") : Value < 0.65f ? LOCTEXT("Moist", "moist") : Value < 0.85f ? LOCTEXT("Wet", "very moist") : LOCTEXT("Soaked", "soaked");
}

FText EvoPowerWords::ReliefWord(float Value)
{
	return Value < -0.45f ? LOCTEXT("Abyss", "deep sea") : Value < -0.12f ? LOCTEXT("OpenSea", "open sea") : Value < 0.f ? LOCTEXT("Shallows", "shallow sea")
		: Value < 0.03f ? LOCTEXT("Shore", "shore") : Value < 0.18f ? LOCTEXT("Plain", "plain") : Value < 0.4f ? LOCTEXT("Hills", "hills") : Value < 0.7f ? LOCTEXT("Mountain", "mountain") : LOCTEXT("Peaks", "peaks");
}

FEvoStakesChange EvoPowerWords::Change(const FText& Name, const FText& Before, const FText& After)
{
	FEvoStakesChange Out;
	Out.Name = Name;
	Out.Before = Before;
	Out.After = After;
	return Out;
}

FEvoStakesChange EvoPowerWords::Heat(float Before, float After, const FText& Name)
{
	FEvoStakesChange Out = Change(Name.IsEmpty() ? LOCTEXT("TemperatureName", "Temperature") : Name, Degrees(Before), Degrees(After));
	Out.Scale = EEvoReadingScale::Heat;
	Out.From = FMath::Clamp((Before + 30.f) / 75.f, 0.f, 1.f);
	Out.To = FMath::Clamp((After + 30.f) / 75.f, 0.f, 1.f);
	return Out;
}

FEvoStakesChange EvoPowerWords::Moisture(float Before, float After)
{
	FEvoStakesChange Out = Change(LOCTEXT("MoistureName", "Moisture"), Percent(Before), Percent(After));
	Out.Scale = EEvoReadingScale::Moisture;
	Out.From = FMath::Clamp(Before, 0.f, 1.f);
	Out.To = FMath::Clamp(After, 0.f, 1.f);
	return Out;
}

float EvoPowerWords::Mean(TConstArrayView<int32> Cells, TFunctionRef<float(int32)> Value)
{
	float Sum = 0.f;
	for (const int32 Cell : Cells) { Sum += Value(Cell); }
	return Cells.IsEmpty() ? 0.f : Sum / Cells.Num();
}

#undef LOCTEXT_NAMESPACE
