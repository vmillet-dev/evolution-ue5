// Evolution — lenses.

#include "Planet/EvoLensSet.h"
#include "Core/EvoDataCheck.h"
#include "Core/EvoSettings.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "EvoLens"

namespace
{
	FLinearColor Hex(const TCHAR* Code) { return FLinearColor::FromSRGBColor(FColor::FromHex(Code)); }
}

UEvoLensSet::UEvoLensSet()
{
	auto Add = [this](const TCHAR* Id, EEvoLensFamily Family, const FText& Word, const FText& Note, const FText& Low = FText::GetEmpty(), const FText& High = FText::GetEmpty(),
		TArray<FLinearColor> Colours = {}, bool bOverRelief = true)
	{
		FEvoLensDefinition& Lens = Lenses.AddDefaulted_GetRef();
		Lens.Id = Id;
		Lens.Family = Family;
		Lens.Word = Word;
		Lens.Note = Note;
		Lens.Low = Low;
		Lens.High = High;
		Lens.Colours = MoveTemp(Colours);
		Lens.bOverRelief = bOverRelief;
	};
	// On a light relief the most is the darkest or the most vivid: nothing of a scale goes back to a pale grey, except heat and moisture, which have a middle.
	const FLinearColor None = FLinearColor::White;
	const TArray<FLinearColor> Heat = { Hex(TEXT("2F5F96")), Hex(TEXT("7DB8D2")), Hex(TEXT("E6ECE4")), Hex(TEXT("E3AE62")), Hex(TEXT("BE4630")) };
	const TArray<FLinearColor> Blues = { None, Hex(TEXT("8CCAD6")), Hex(TEXT("2F86AC")), Hex(TEXT("1F2F6E")) };
	const TArray<FLinearColor> Warm = { None, Hex(TEXT("F2C879")), Hex(TEXT("E0703F")), Hex(TEXT("8E1F2A")) };
	const TArray<FLinearColor> Greens = { None, Hex(TEXT("B9C77E")), Hex(TEXT("5E9A45")), Hex(TEXT("1E5A2C")) };
	const TArray<FLinearColor> Golds = { None, Hex(TEXT("E9D08A")), Hex(TEXT("CB9434")), Hex(TEXT("7A4A14")) };
	const TArray<FLinearColor> Seas = { None, Hex(TEXT("8FD3BE")), Hex(TEXT("2E9C86")), Hex(TEXT("0F5A58")) };
	const FText Nothing = LOCTEXT("None", "nothing"), Plenty = LOCTEXT("Plenty", "plenty"), Silence = LOCTEXT("Silence", "silence"), Loud = LOCTEXT("Loud", "loud");
	const FText WhoStands = LOCTEXT("WhoStands", "Who stands what");

	using F = EEvoLensFamily;
	Add(TEXT("Biomes"), F::Land, LOCTEXT("Natural", "Natural"), LOCTEXT("NaturalNote", "The planet as it is"));
	Add(TEXT("Temperature"), F::Land, LOCTEXT("Temperature", "Temperature"), WhoStands, FText::GetEmpty(), FText::GetEmpty(), Heat, false);
	Add(TEXT("FeltTemperature"), F::Land, LOCTEXT("Felt", "Felt"), LOCTEXT("FeltNote", "Temperature with the wind, the rain and the sun"), FText::GetEmpty(), FText::GetEmpty(), Heat, false);
	Add(TEXT("Humidity"), F::Land, LOCTEXT("Moisture", "Moisture"), WhoStands, FText::GetEmpty(), FText::GetEmpty(),
		{ Hex(TEXT("B9792F")), Hex(TEXT("DDBE86")), Hex(TEXT("E6ECE4")), Hex(TEXT("7FB4D0")), Hex(TEXT("2F5F96")) }, false);
	Add(TEXT("Altitude"), F::Land, LOCTEXT("Altitude", "Altitude"), WhoStands, FText::GetEmpty(), FText::GetEmpty(), { Hex(TEXT("5F8450")), Hex(TEXT("C9BD86")), Hex(TEXT("94745A")), Hex(TEXT("F1F4F3")) }, false);
	Add(TEXT("Substrate"), F::Land, LOCTEXT("Ground", "Ground"), LOCTEXT("GroundNote", "What is walked on and dug: it slows, tires, keeps tracks"));
	Add(TEXT("Trees"), F::Land, LOCTEXT("Forests", "Forests"), LOCTEXT("ForestsNote", "Shade for the grass, fruit and shelter for those that climb"), LOCTEXT("Bare", "bare"), LOCTEXT("Dense", "dense canopy"), Greens);

	Add(TEXT("Food"), F::Food, LOCTEXT("Grass", "Grass"), LOCTEXT("GrassNote", "Eaten by every grazer, it grows back on its own"), Nothing, Plenty, Greens);
	Add(TEXT("Leaves"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Greens);
	Add(TEXT("Seeds"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Golds);
	Add(TEXT("Insects"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Golds);
	Add(TEXT("Tubers"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Warm);
	Add(TEXT("Mushrooms"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Warm);
	Add(TEXT("Lichen"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Greens);
	Add(TEXT("Cacti"), F::Food, LOCTEXT("Cacti", "Cacti"), FText::GetEmpty(), Nothing, Plenty, Greens);
	Add(TEXT("Algae"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Seas);
	Add(TEXT("Kelp"), F::Food, FText::GetEmpty(), FText::GetEmpty(), Nothing, Plenty, Seas);

	Add(TEXT("Density"), F::Life, LOCTEXT("Crowds", "Crowds"), LOCTEXT("CrowdsNote", "How many animals share each place"), LOCTEXT("Empty", "empty"), LOCTEXT("Crowded", "crowded"), Warm);
	Add(TEXT("Predators"), F::Life, LOCTEXT("Hunters", "Hunters"), LOCTEXT("HuntersNote", "Where they are now"), Nothing, LOCTEXT("Several", "several"), { None, Hex(TEXT("EDA48A")), Hex(TEXT("B3261E")) });
	Add(TEXT("Famine"), F::Life, LOCTEXT("Famine", "Famine"), LOCTEXT("FamineNote", "What hunters would find there: look before releasing some"), LOCTEXT("PreyClose", "prey close by"), LOCTEXT("NoPrey", "no prey at all"),
		{ Hex(TEXT("4E9A54")), Hex(TEXT("E4D59A")), Hex(TEXT("B3261E")) }, false);
	Add(TEXT("Refuges"), F::Life, LOCTEXT("Refuges", "Refuges"), LOCTEXT("RefugesNote", "Where prey escape: trees, burrows, water, sanctuaries"), LOCTEXT("Exposed", "exposed"), LOCTEXT("Safe", "safe"), Greens);
	Add(TEXT("Potential"), F::Life, LOCTEXT("Potentials", "Potentials"), LOCTEXT("PotentialsNote", "Food or prey nobody uses yet, crowd and cost of the place counted"), LOCTEXT("NoRoom", "no room"), LOCTEXT("RoomLeft", "room to take"),
		{ None, Hex(TEXT("7FC7C0")), Hex(TEXT("D9A02E")) });
	Add(TEXT("Carcass"), F::Life, FText::GetEmpty(), FText::GetEmpty(), Nothing, LOCTEXT("Many", "many"), { None, Hex(TEXT("C99A7C")), Hex(TEXT("6E2420")) });
	Add(TEXT("Health"), F::Life, LOCTEXT("Health", "Health"), LOCTEXT("HealthNote", "Where animals are ill"));
	Add(TEXT("Migration"), F::Life, LOCTEXT("Journeys", "Journeys"), LOCTEXT("JourneysNote", "The last migrations, from their start to their end"), LOCTEXT("Departure", "departure"), LOCTEXT("Arrival", "arrival"), { Hex(TEXT("2B6FB8")), Hex(TEXT("E0A02A")) });
	Add(TEXT("Mutation"), F::Life, LOCTEXT("Mutations", "Mutations"), LOCTEXT("MutationsNote", "Where rays make them more frequent"), LOCTEXT("AsUsual", "as usual"), LOCTEXT("MuchMore", "much more"), { None, Hex(TEXT("BDA2E0")), Hex(TEXT("5B2C9A")) });
	Add(TEXT("BodyHeat"), F::Life, LOCTEXT("BodyHeat", "Body heat"), LOCTEXT("BodyHeatNote", "What warm bodies give off around them"), Nothing, LOCTEXT("Strong", "a lot"), Warm);

	Add(TEXT("Wind"), F::Air, LOCTEXT("Wind", "Wind"), LOCTEXT("WindNote", "The arrows show where it blows: glides, fires and scents go with it"), LOCTEXT("Calm", "calm"), LOCTEXT("Gale", "storm wind"), Blues);
	Add(TEXT("Weather"), F::Air, LOCTEXT("Weather", "Weather"), LOCTEXT("WeatherNote", "Fog and rain shorten the sight of the hunters"));
	Add(TEXT("Daylight"), F::Air, LOCTEXT("Light", "Light"), LOCTEXT("LightNote", "Light of the sky, dimmed by the clouds"), LOCTEXT("Night", "night"), LOCTEXT("FullSun", "full sun"), { Hex(TEXT("101C33")), Hex(TEXT("4E6E96")), Hex(TEXT("F2D58C")), Hex(TEXT("FFF6DC")) }, false);
	Add(TEXT("Photoperiod"), F::Air, LOCTEXT("DayLength", "Day length"), LOCTEXT("DayLengthNote", "Share of the day in sunlight, which makes the seasons"), LOCTEXT("ShortDays", "short days"), LOCTEXT("LongDays", "long days"),
		{ Hex(TEXT("22365C")), Hex(TEXT("7C93AE")), Hex(TEXT("F2D58C")) }, false);
	Add(TEXT("NoiseEmitted"), F::Air, LOCTEXT("AnimalNoise", "Animal noise"), LOCTEXT("AnimalNoiseNote", "Steps and calls, heard by those that hunt and those that flee"), Silence, Loud, Blues);
	Add(TEXT("NoiseAmbient"), F::Air, LOCTEXT("OtherNoise", "Other noise"), LOCTEXT("OtherNoiseNote", "Waves, rain and thunder, which cover the steps"), Silence, Loud, Blues);
	for (const TPair<const TCHAR*, FText>& Scent : TArray<TPair<const TCHAR*, FText>>{ { TEXT("Scent.Prey"), LOCTEXT("ScentPrey", "Scent of prey") }, { TEXT("Scent.Carcass"), LOCTEXT("ScentCarcass", "Scent of carcasses") },
		{ TEXT("Scent.Mate"), LOCTEXT("ScentMate", "Scent of mates") }, { TEXT("Scent.Territory"), LOCTEXT("ScentTerritory", "Scent of territories") } })
	{
		Add(Scent.Key, F::Air, Scent.Value, LOCTEXT("ScentNote", "Left behind, carried by the wind, washed away by the rain"), Nothing, LOCTEXT("Strong", "a lot"), { None, Hex(TEXT("E3B7D3")), Hex(TEXT("A8508E")), Hex(TEXT("4E1D55")) });
	}
}

const UEvoLensSet& UEvoLensSet::Get()
{
	const UEvoLensSet* Chosen = UEvoProjectSettings::Get().Lenses.LoadSynchronous();
	return Chosen ? *Chosen : *GetDefault<UEvoLensSet>();
}

const FEvoLensDefinition* UEvoLensSet::Find(FName Id) const
{
	return Lenses.FindByPredicate([Id](const FEvoLensDefinition& Lens) { return Lens.Id == Id; });
}

TArray<FEvoLens> UEvoLensSet::Arrange(const TArray<FEvoHeatmapLayer>& Maps) const
{
	TArray<FEvoLens> Out;
	auto Put = [&](int32 Map, EEvoLensFamily Family, const FEvoLensDefinition* Lens)
	{
		FEvoLens& One = Out.AddDefaulted_GetRef();
		One.Map = Map;
		One.Family = Family;
		One.Word = Lens && !Lens->Word.IsEmpty() ? Lens->Word : Maps[Map].Name;
		One.Note = Lens && !Lens->Note.IsEmpty() ? Lens->Note : Maps[Map].Legend;
		const TObjectPtr<UTexture2D>* Picture = Pictures.Find(Maps[Map].Id);
		One.Picture = Picture && *Picture ? Picture->Get() : OtherPicture.Get();
	};
	TSet<int32> Placed;
	for (const FEvoLensDefinition& Lens : Lenses)
	{
		const int32 Map = Maps.IndexOfByPredicate([&Lens](const FEvoHeatmapLayer& One) { return One.Id == Lens.Id; });
		if (Map != INDEX_NONE && !Placed.Contains(Map)) { Placed.Add(Map); Put(Map, Lens.Family, &Lens); }
	}
	for (int32 Map = 0; Map < Maps.Num(); ++Map)
	{
		if (Placed.Contains(Map)) { continue; }
		const EEvoHeatmapSource Source = Maps[Map].Source;
		Put(Map, Source == EEvoHeatmapSource::Factor ? EEvoLensFamily::Land : Source == EEvoHeatmapSource::FoodResource ? EEvoLensFamily::Food : Source == EEvoHeatmapSource::WorldField ? EEvoLensFamily::Air : EEvoLensFamily::Life, nullptr);
	}
	Out.StableSort([](const FEvoLens& A, const FEvoLens& B) { return A.Family < B.Family; });
	return Out;
}

int32 UEvoLensSet::GetNext(const TArray<FEvoHeatmapLayer>& Maps, int32 Shown) const
{
	const TArray<FEvoLens> All = Arrange(Maps);
	const int32 Place = All.IndexOfByPredicate([Shown](const FEvoLens& One) { return One.Map == Shown; });
	return All.IsEmpty() ? 0 : All[(Place + 1) % All.Num()].Map;
}

FText UEvoLensSet::GetFamilyName(EEvoLensFamily Family)
{
	switch (Family)
	{
	case EEvoLensFamily::Land: return LOCTEXT("FamilyLand", "Terrain");
	case EEvoLensFamily::Food: return LOCTEXT("FamilyFood", "What is eaten");
	case EEvoLensFamily::Life: return LOCTEXT("FamilyLife", "Animals");
	default: return LOCTEXT("FamilyAir", "Air");
	}
}

FLinearColor UEvoLensSet::GetRelief(float Altitude) const
{
	return Altitude >= 0.f ? FMath::Lerp(LowLand, HighLand, FMath::Clamp(Altitude * 1.4f, 0.f, 1.f)) : FMath::Lerp(ShallowSea, DeepSea, FMath::Clamp(-Altitude * 1.6f, 0.f, 1.f));
}

#if WITH_EDITOR
EDataValidationResult UEvoLensSet::IsDataValid(FDataValidationContext& Context) const
{
	FEvoDataCheck Check(*this, Context);
	Check.Ids(Lenses, TEXT("Lenses"));
	TMap<EEvoLensFamily, int32> Counts;
	for (int32 Index = 0; Index < Lenses.Num(); ++Index)
	{
		const FEvoLensDefinition& Lens = Lenses[Index];
		Check.Must(Lens.Low.IsEmpty() == Lens.High.IsEmpty(), FEvoDataCheck::At(TEXT("Lenses"), Index, TEXT("Low")), TEXT("one end only"), TEXT("a word at both ends of the scale, or at none"));
		Check.Must(Lens.Colours.Num() != 1, FEvoDataCheck::At(TEXT("Lenses"), Index, TEXT("Colours")), TEXT("one colour"), TEXT("two colours or more, or none"));
		Check.Must(++Counts.FindOrAdd(Lens.Family) <= MaxPerFamily, FEvoDataCheck::At(TEXT("Lenses"), Index, TEXT("Family")), GetFamilyName(Lens.Family).ToString(), FString::Printf(TEXT("a family with room left: %d maps each"), MaxPerFamily));
	}
	return Check.GetResult(Super::IsDataValid(Context));
}
#endif

#undef LOCTEXT_NAMESPACE
