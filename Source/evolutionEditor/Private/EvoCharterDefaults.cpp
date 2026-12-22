// Evolution — default sheets of the charters, forms and reference paths.

#include "EvoCharterDefaults.h"
#include "EvoContentBuilder.h"
#include "Charter/EvoCharterCatalog.h"
#include "Charter/EvoFormCatalog.h"
#include "Charter/EvoPathCatalog.h"
#include "Engine/DataAsset.h"

#define LOCTEXT_NAMESPACE "EvoCharters"

namespace EvoCharterDefaultsPrivate
{
	/** Adds the entries whose Id is missing; true if one was added. */
	template <typename T>
	static bool AddMissing(TArray<T>& Existing, const TArray<T>& Newer)
	{
		const int32 Before = Existing.Num();
		for (const T& Entry : Newer)
		{
			if (!Existing.ContainsByPredicate([&Entry](const T& E) { return E.Id == Entry.Id; })) { Existing.Add(Entry); }
		}
		return Existing.Num() != Before;
	}

	static FRuntimeFloatCurve Line(std::initializer_list<TPair<float, float>> Keys)
	{
		FRuntimeFloatCurve Curve;
		for (const TPair<float, float>& Key : Keys) { Curve.EditorCurveData.AddKey(Key.Key, Key.Value); }
		return Curve;
	}

	static FEvoPartContribution Effect(EEvoBodyMechanism Mechanism, const TCHAR* Quantity, bool bBenefit, const TCHAR* Unit, const TCHAR* Where)
	{
		FEvoPartContribution Out;
		Out.Mechanism = Mechanism;
		Out.Quantity = Quantity;
		Out.bBenefit = bBenefit;
		Out.Unit = Unit;
		Out.Where = Where;
		return Out;
	}

	static FEvoMeasurement Measured(float Value, const TCHAR* Seeds, const TCHAR* Load, const TCHAR* Evidence)
	{
		FEvoMeasurement Out;
		Out.bMeasured = true;
		Out.Value = Value;
		Out.Seeds = Seeds;
		Out.Load = Load;
		Out.Build = TEXT("c95d551, evolutionEditor Win64 Development, UE 5.9.0");
		Out.Machine = TEXT("Ryzen 7 9800X3D, 32 Go, Windows 11");
		Out.Date = TEXT("2026-12-20");
		Out.Evidence = Evidence;
		return Out;
	}

	static FEvoFormPredicate Is(const TCHAR* Quantity, float Min, float Max = 1.0e6f)
	{
		FEvoFormPredicate Out;
		Out.Quantity = Quantity;
		Out.Min = Min;
		Out.Max = Max;
		return Out;
	}
}

bool EvoCharterDefaults::Upgrade(UEvoPartCatalog& Catalog)
{
	using namespace EvoCharterDefaultsPrivate;
	constexpr int32 Version = 1;
	if (Catalog.DefaultsVersion >= Version) { return false; }
	TArray<FEvoPartSpec> Newer;
	if (Catalog.DefaultsVersion < 1)
	{
		// A complete sheet, from a structure the game already has: the model to duplicate.
		FEvoPartSpec& Legs = Newer.AddDefaulted_GetRef();
		Legs.Id = TEXT("Legs");
		Legs.Status = EEvoCharterStatus::Ready;
		Legs.DisplayName = LOCTEXT("PartLegs", "Bearing legs");
		Legs.Notes = TEXT("Fiche modèle : les pattes actuelles, de 0 à 4 paires. La 7B les remplacera par des membres qui grandissent un à un ; cette fiche servira alors de comparaison.");
		Legs.Anchor = TEXT("Trunk");
		Legs.MaxSlots = 4;
		FEvoPartExpression& Pairs = Legs.Expression.AddDefaulted_GetRef();
		Pairs.Module = TEXT("Legs");
		Pairs.Curve = Line({ { 0.f, 0.f }, { 4.f, 1.f } });
		FEvoPartExpression& Length = Legs.Expression.AddDefaulted_GetRef();
		Length.Gene = TEXT("Proportions");
		Length.Curve = Line({ { 0.f, 0.f }, { 1.f, 1.f } });
		Legs.Contributions = {
			Effect(EEvoBodyMechanism::Locomotion, TEXT("GroundGait"), true, TEXT("x corps par défaut"), TEXT("terrain découvert")),
			Effect(EEvoBodyMechanism::Support, TEXT("Grip"), true, TEXT("x corps par défaut"), TEXT("troncs et branches")),
			Effect(EEvoBodyMechanism::Stature, TEXT("Stature"), true, TEXT("x corps par défaut"), TEXT("voir loin, brouter haut")),
			Effect(EEvoBodyMechanism::Mass, TEXT("BaseBurn"), false, TEXT("énergie/s"), TEXT("partout, à chaque paire")),
			Effect(EEvoBodyMechanism::Locomotion, TEXT("BurrowGait"), false, TEXT("x corps par défaut"), TEXT("terriers : un corps sans pattes s'y glisse mieux")) };
		for (const TCHAR* Archetype : { TEXT("Herbivore"), TEXT("Carnivore") })
		{
			FEvoPartSignature& Signature = Legs.Signatures.AddDefaulted_GetRef();
			Signature.Archetype = Archetype;
			Signature.Piece = TEXT("Limb");
			Signature.Look = TEXT("Deux os et un pied par patte, posés sur le relief ; le corps rampe sans patte.");
		}
		Legs.PoseRole = EEvoPoseRole::Support;
		Legs.Near = EEvoPartDetail::Full;
		Legs.Far = EEvoPartDetail::Simple;
		Legs.Path = { TEXT("LegsReturn"), TEXT("FirstPair") };
		Legs.Cost.Target = 3.f;
		Legs.Cost.Unit = TEXT("µs par naissance (phénotype entier)");
		Legs.Cost.Last = Measured(1.f, TEXT("flux local 7"), TEXT("50 000 phénotypes de 256 génomes tirés au hasard, un seul fil"), TEXT("Tools/Scripts/witness_bodies.txt, evo.PhenotypeCost 50000"));

		// A sheet still being written: what phase 7B has to fill in.
		FEvoPartSpec& Bud = Newer.AddDefaulted_GetRef();
		Bud.Id = TEXT("ForelimbBud");
		Bud.DisplayName = LOCTEXT("PartBud", "Forelimb bud");
		Bud.Notes = TEXT("Brouillon pour la 7B. Manque : gène de croissance 0–1, traction en sous-bois, entretien par volume, pose passive dans le rendu, marche mesurable.");
		Bud.Anchor = TEXT("Trunk");
		Bud.MaxSlots = 1;
		Bud.PoseRole = EEvoPoseRole::Passive;
		Bud.Near = EEvoPartDetail::Simple;
		Bud.Far = EEvoPartDetail::Merged;
		Bud.Path = { TEXT("LegsReturn"), TEXT("Bud") };
	}
	AddMissing(Catalog.Parts, Newer);
	Catalog.DefaultsVersion = Version;
	return true;
}

bool EvoCharterDefaults::Upgrade(UEvoFieldSenseCatalog& Catalog)
{
	using namespace EvoCharterDefaultsPrivate;
	constexpr int32 Version = 2;
	if (Catalog.DefaultsVersion >= Version) { return false; }
	TArray<FEvoFieldSenseSpec> Newer;
	if (Catalog.DefaultsVersion < 1)
	{
		FEvoFieldSenseSpec& Heat = Newer.AddDefaulted_GetRef();
		Heat.Id = TEXT("Temperature");
		Heat.Status = EEvoCharterStatus::Ready;
		Heat.DisplayName = LOCTEXT("FieldTemperature", "Temperature");
		Heat.Notes = TEXT("Fiche modèle : le champ que le climat calcule déjà. L'Id est celui du facteur d'environnement, dont elle reprend la carte et la légende.");
		Heat.Unit = TEXT("°C");
		Heat.Range = FVector2D(-70.f, 80.f);
		Heat.Sources = { TEXT("Latitude"), TEXT("Altitude"), TEXT("Water"), TEXT("Powers"), TEXT("ClimateDrift") };
		Heat.IntervalSteps = 3;
		Heat.Spread = EEvoFieldSpread::Diffuse;
		Heat.SpreadRate = 0.08f;
		Heat.ResponseTime = 20.f;
		Heat.Effect = TEXT("Hors de sa plage de confort, l'animal dépense plus, puis perd de la santé. L'herbe, les arbres et plusieurs aliments poussent selon elle.");
		Heat.Consumers = { TEXT("Comfort"), TEXT("Plants"), TEXT("Trees"), TEXT("Foods"), TEXT("Biomes") };
		Heat.Path = { TEXT("Calibration"), TEXT("ColdCoat") };
		Heat.Cost.Target = 0.05f;
		Heat.Cost.Unit = TEXT("ms/pas (température et humidité)");
		Heat.Cost.Last = Measured(0.0325f, TEXT("8919"), TEXT("2 562 cases, 839 individus en moyenne, 1 200 pas après 30 min"), TEXT("Tools/Scripts/witness_bodies.txt, evo.StepCost 2, ligne climate"));

		FEvoFieldSenseSpec& Noise = Newer.AddDefaulted_GetRef();
		Noise.Id = TEXT("Noise");
		Noise.DisplayName = LOCTEXT("FieldNoise", "Noise");
		Noise.Notes = TEXT("Brouillon pour la 7E. Manque : sources réelles (pas, cris, pluie, vagues), masque ambiant distinct, oreille dessinée sur les deux apparences, carte et légende, coût mesuré.");
		Noise.Domain = EEvoFieldDomain::CellLayer;
		Noise.Unit = TEXT("intensité relative");
		Noise.Sources = { TEXT("Steps"), TEXT("Calls"), TEXT("Rain") };
		Noise.IntervalSteps = 5;
		Noise.Spread = EEvoFieldSpread::Distance;
		Noise.SpreadRate = 0.5f;
		Noise.Path = { TEXT("OtherSenses"), TEXT("Hearing") };
	}
	if (Catalog.DefaultsVersion < 2)
	{
		// Phase 7E-1: the fields of the world are computed, saved and mapped, but nothing biological reads them yet. They stay
		// drafts until their readers exist (7E-2 for wind, seasons, substrate and heat; 7F for the senses).
		auto Add = [&Newer](const TCHAR* Id, const FText& Name, const FText& Map, EEvoFieldDomain Domain, const TCHAR* Unit, FVector2D Range, std::initializer_list<FName> Sources,
			int32 Interval, EEvoFieldSpread Spread, float Rate, const TCHAR* Effect, const TCHAR* Notes) -> FEvoFieldSenseSpec&
		{
			FEvoFieldSenseSpec& Field = Newer.AddDefaulted_GetRef();
			Field.Id = Id;
			Field.DisplayName = Name;
			Field.MapName = Map;
			Field.Domain = Domain;
			Field.Unit = Unit;
			Field.Range = Range;
			Field.Sources = Sources;
			Field.IntervalSteps = Interval;
			Field.Spread = Spread;
			Field.SpreadRate = Rate;
			Field.Effect = Effect;
			Field.Notes = Notes;
			Field.Cost.Target = 0.05f;
			Field.Cost.Unit = TEXT("ms/pas (tous les champs, evo.StepCost, ligne fields)");
			return Field;
		};
		Add(TEXT("Light"), LOCTEXT("FieldLight", "Light"), LOCTEXT("FieldLightMap", "Daylight"), EEvoFieldDomain::CellLayer, TEXT("part du plein jour"), FVector2D(0.f, 1.f),
			{ TEXT("Sun"), TEXT("Weather"), TEXT("Trees"), TEXT("Water"), TEXT("ZoneDark") }, 1, EEvoFieldSpread::None, 0.f,
			TEXT("Jour du ciel par case, assombri sous les arbres, dans l'eau, noir au terrier. La nuit biologique (IsNight) reste celle d'avant la 7E."),
			TEXT("7E-1 : calculé à chaque pas, carte « Jour » et « Durée du jour ». Lecteurs : vue (7F), saisons (7E-2)."));
		Add(TEXT("Wind"), LOCTEXT("FieldWind", "Wind"), LOCTEXT("FieldWindMap", "Wind"), EEvoFieldDomain::Cell, TEXT("cases/s"), FVector2D(0.f, 1.f),
			{ TEXT("Latitude"), TEXT("Seasons"), TEXT("Seed"), TEXT("Relief") }, 10, EEvoFieldSpread::None, 0.f,
			TEXT("Porte les odeurs (déjà), aidera ou gênera le planage et le vol, refroidit (température ressentie), attisera le feu."),
			TEXT("7E-1 : fonction pure du pas, recalculée au chargement. Lecteurs : odeurs (transport) ; planage et feu en 7E-2."));
		Add(TEXT("Weather"), LOCTEXT("FieldWeather", "Weather"), LOCTEXT("FieldWeatherMap", "Weather"), EEvoFieldDomain::Cell, TEXT("brouillard, pluie, orage (0–1)"), FVector2D(0.f, 1.f),
			{ TEXT("Fronts"), TEXT("Humidity"), TEXT("Temperature"), TEXT("Wind") }, 10, EEvoFieldSpread::None, 0.f,
			TEXT("Lave les odeurs (déjà), assombrit le jour, couvre les bruits ; réduira la vue et l'odorat (7F)."),
			TEXT("7E-1 : fronts déterministes (graine, temps), valeurs publiées sauvées."));
		Add(TEXT("Scent"), LOCTEXT("FieldScent", "Scent"), LOCTEXT("FieldScentMap", "Scent"), EEvoFieldDomain::Cell, TEXT("intensité relative"), FVector2D(0.f, 1000.f),
			{ TEXT("Prey"), TEXT("Carcass"), TEXT("Mate"), TEXT("Territory") }, 4, EEvoFieldSpread::Wind, 0.05f,
			TEXT("Panaches et pistes : proies, charognes, partenaires, territoires. Lus par l'odorat (7F)."),
			TEXT("7E-1 : transport conservatif sous le vent, demi-vie, lessivage, plafond ; essais evo.TestFields."));
		Add(TEXT("Substrate"), LOCTEXT("FieldSubstrate", "Ground"), LOCTEXT("FieldSubstrateMap", "Ground"), EEvoFieldDomain::Cell, TEXT("part de chaque sol"), FVector2D(0.f, 1.f),
			{ TEXT("Slope"), TEXT("Shore"), TEXT("Altitude"), TEXT("Temperature"), TEXT("Humidity") }, 30, EEvoFieldSpread::None, 0.f,
			TEXT("Sable, roche, boue, neige, terre : coût de marche, terrier, empreintes et fond pour le camouflage (7E-2)."),
			TEXT("7E-1 : règles en données (FEvoFoodDriver), recalculé à chaque relief changé."));
		Add(TEXT("Heat"), LOCTEXT("FieldHeat", "Heat"), LOCTEXT("FieldHeatMap", "Felt temperature"), EEvoFieldDomain::CellLayer, TEXT("°C ressentis ; chaleur des corps"), FVector2D(-70.f, 80.f),
			{ TEXT("Temperature"), TEXT("Wind"), TEXT("Rain"), TEXT("Sun"), TEXT("Bodies") }, 3, EEvoFieldSpread::None, 0.f,
			TEXT("Température ressentie pour la régulation thermique (7E-2) ; signature des corps chauds pour les fossettes (7F)."),
			TEXT("7E-1 : ressentie tous les 3 pas, chaleur émise à chaque pas."));
	}
	AddMissing(Catalog.Entries, Newer);
	Catalog.DefaultsVersion = Version;
	return true;
}

bool EvoCharterDefaults::Upgrade(UEvoFormCatalog& Catalog)
{
	using namespace EvoCharterDefaultsPrivate;
	constexpr int32 Version = 2;
	if (Catalog.DefaultsVersion >= Version) { return false; }
	TArray<FEvoFormRule> Newer;
	auto Add = [&Newer](const TCHAR* Id, const FText& Name, const FText& Text, const TCHAR* Parent, std::initializer_list<FEvoFormPredicate> Conditions) -> FEvoFormRule&
	{
		FEvoFormRule& Rule = Newer.AddDefaulted_GetRef();
		Rule.Id = Id;
		Rule.DisplayName = Name;
		Rule.Description = Text;
		Rule.Parent = Parent ? FName(Parent) : NAME_None;
		Rule.Conditions = Conditions;
		return Rule;
	};
	if (Catalog.DefaultsVersion < 1)
	{
		Add(TEXT("Limbless"), LOCTEXT("FormLimbless", "Limbless"), LOCTEXT("FormLimblessDesc", "No leg carries the body: it lies on its belly."), nullptr, { Is(TEXT("LegPairs"), 0.f, 0.f) });
		Add(TEXT("Ophidian"), LOCTEXT("FormOphidian", "Ophidian"), LOCTEXT("FormOphidianDesc", "Long, undulating and legless, like a snake."), TEXT("Limbless"), { Is(TEXT("Elongation"), 4.8f), Is(TEXT("Undulation"), 0.3f) });
		Add(TEXT("Legged"), LOCTEXT("FormLegged", "Legged"), LOCTEXT("FormLeggedDesc", "At least one pair of legs carries the body."), nullptr, { Is(TEXT("LegPairs"), 1.f) });
		Add(TEXT("Biped"), LOCTEXT("FormBiped", "Biped"), LOCTEXT("FormBipedDesc", "One pair of legs carries the whole body."), TEXT("Legged"), { Is(TEXT("LegPairs"), 1.f, 1.f) });
		Add(TEXT("Erect"), LOCTEXT("FormErect", "Erect"), LOCTEXT("FormErectDesc", "A biped balanced by its tail, its head well above the grass."), TEXT("Biped"), { Is(TEXT("Balance"), 0.85f), Is(TEXT("Stature"), 1.1f) });
		Add(TEXT("Quadruped"), LOCTEXT("FormQuadruped", "Quadruped"), LOCTEXT("FormQuadrupedDesc", "Two pairs of legs."), TEXT("Legged"), { Is(TEXT("LegPairs"), 2.f, 2.f) });
		Add(TEXT("Saurian"), LOCTEXT("FormSaurian", "Saurian"), LOCTEXT("FormSaurianDesc", "A low quadruped with a long body and a long tail, like a lizard."), TEXT("Quadruped"), { Is(TEXT("Stature"), -1.0e6f, 0.95f), Is(TEXT("Elongation"), 2.8f), Is(TEXT("TailLength"), 1.6f) });
		Add(TEXT("ManyLegged"), LOCTEXT("FormManyLegged", "Many-legged"), LOCTEXT("FormManyLeggedDesc", "Three pairs of legs or more."), TEXT("Legged"), { Is(TEXT("LegPairs"), 3.f) });
		Add(TEXT("LongNecked"), LOCTEXT("FormLongNecked", "Long-necked"), LOCTEXT("FormLongNeckedDesc", "The neck lifts the head far above the back."), nullptr, { Is(TEXT("NeckLength"), 1.5f), Is(TEXT("Stature"), 1.15f) });
		Add(TEXT("Armoured"), LOCTEXT("FormArmoured", "Armoured"), LOCTEXT("FormArmouredDesc", "A shell covers the back."), nullptr, { Is(TEXT("Module.Shell"), 1.f) });
		Add(TEXT("Climber"), LOCTEXT("FormClimber", "Climber"), LOCTEXT("FormClimberDesc", "Grips well enough to live in the trees."), nullptr, { Is(TEXT("Climbing"), 0.15f) });
		Add(TEXT("Membraned"), LOCTEXT("FormMembraned", "Winged skin"), LOCTEXT("FormMembranedDesc", "Folds of skin stretch along the flanks."), nullptr, { Is(TEXT("Module.Membrane"), 1.f) });
		Add(TEXT("Finned"), LOCTEXT("FormFinned", "Finned"), LOCTEXT("FormFinnedDesc", "Fins push the body through water."), nullptr, { Is(TEXT("Module.Fins"), 1.f) });
		Add(TEXT("Digger"), LOCTEXT("FormDigger", "Digger"), LOCTEXT("FormDiggerDesc", "Strong claws open the ground."), nullptr, { Is(TEXT("Module.Claws"), 1.f) });
		Add(TEXT("LegsRegained"), LOCTEXT("FormLegsRegained", "Legs regained"), LOCTEXT("FormLegsRegainedDesc", "Its ancestors had legs, lost them, and found them again."), TEXT("Legged"), { Is(TEXT("LegPairs"), 1.f) })
			.LostThrough = { Is(TEXT("LegPairs"), 0.f, 0.f) };
		// Needs the hands of phase 7D: the quantity does not exist yet.
		Add(TEXT("Prehensile"), LOCTEXT("FormPrehensile", "Prehensile"), LOCTEXT("FormPrehensileDesc", "Its forelimbs grasp and hold."), nullptr, { Is(TEXT("Grasp"), 0.5f) }).bDraft = true;
	}
	AddMissing(Catalog.Rules, Newer);
	// Version 2 (phase 7D-1): the quantity exists. A hand (digits and a thumb) that holds; the draft as delivered is replaced.
	if (Catalog.DefaultsVersion < 2)
	{
		FEvoFormRule* Rule = Catalog.Rules.FindByPredicate([](const FEvoFormRule& R) { return R.Id == TEXT("Prehensile"); });
		if (Rule && Rule->bDraft)
		{
			Rule->bDraft = false;
			Rule->Description = LOCTEXT("FormPrehensileDesc2", "At least one pair of limbs ends in a hand (separate digits, an opposed thumb) that holds.");
			Rule->Conditions = { Is(TEXT("Hands"), 1.f), Is(TEXT("Grasp"), 0.2f) };
		}
	}
	Catalog.DefaultsVersion = Version;
	return true;
}

bool EvoCharterDefaults::Upgrade(UEvoPathCatalog& Catalog)
{
	using namespace EvoCharterDefaultsPrivate;
	constexpr int32 Version = 6;
	if (Catalog.DefaultsVersion >= Version) { return false; }
	TArray<FEvoPath> Newer;
	using Genes = TMap<FName, float>;
	using Modules = TMap<FName, int32>;
	auto Variant = [](Genes InGenes, Modules InModules = {}) { FEvoPathVariant Out; Out.Genes = MoveTemp(InGenes); Out.Modules = MoveTemp(InModules); return Out; };
	auto Place = [](const TCHAR* Name, float Temperature, float Humidity, float Fertility, int32 Hunters = 0)
	{
		FEvoPathEnvironment Out;
		Out.Name = Name;
		Out.Temperature = Temperature;
		Out.Humidity = Humidity;
		Out.Fertility = Fertility;
		Out.Hunters = Hunters;
		return Out;
	};
	auto Step = [](FEvoPath& Path, const TCHAR* Id, const TCHAR* Title, FEvoPathVariant A, FEvoPathVariant B, FEvoPathEnvironment Target, FEvoPathEnvironment Control, const TCHAR* Effect) -> FEvoPathStep&
	{
		FEvoPathStep& Out = Path.Steps.AddDefaulted_GetRef();
		Out.Id = Id;
		Out.Title = Title;
		Out.A = MoveTemp(A);
		Out.B = MoveTemp(B);
		Out.Target = MoveTemp(Target);
		Out.Control = MoveTemp(Control);
		Out.Effect = Effect;
		return Out;
	};
	auto Waiting = [](FEvoPath& Path, const TCHAR* Id, const TCHAR* Title, const TCHAR* Target, const TCHAR* Control, const TCHAR* Missing)
	{
		FEvoPathStep& Out = Path.Steps.AddDefaulted_GetRef();
		Out.Id = Id;
		Out.Title = Title;
		Out.Target.Name = Target;
		Out.Control.Name = Control;
		Out.Waiting = Missing;
	};
	if (Catalog.DefaultsVersion < 1)
	{
		const FEvoPathEnvironment Meadow = Place(TEXT("prairie tempérée"), 16.f, 0.45f, 0.8f);
		const FEvoPathEnvironment Bare = Place(TEXT("plaine rase"), 17.f, 0.33f, 0.6f);
		const FEvoPathEnvironment Forest = Place(TEXT("forêt dense"), 17.f, 0.8f, 0.9f);

		FEvoPath& Check = Newer.AddDefaulted_GetRef();
		Check.Id = TEXT("Calibration");
		Check.Title = TEXT("Étalonnage du banc : ce qu'il doit trouver avant qu'on le croie");
		{
			FEvoPathStep& Same = Step(Check, TEXT("Same"), TEXT("A = B, mêmes tirages"), {}, {}, Meadow, Bare, TEXT("BaseBurn"));
			Same.ExpectedTarget = Same.ExpectedControl = EEvoPathOutcome::Neutral;
			FEvoPathStep& Noise = Step(Check, TEXT("SameNoise"), TEXT("A = B, tirages séparés : le bruit du banc"), {}, {}, Meadow, Bare, TEXT("BaseBurn"));
			Noise.ExpectedTarget = Noise.ExpectedControl = EEvoPathOutcome::Any;
			Noise.bSeparateDraws = true;
			FEvoPathStep& Useless = Step(Check, TEXT("UselessArmour"), TEXT("Une cuirasse sans chasseur ne fait que coûter"), Variant({ { TEXT("Defense"), 0.05f } }), Variant({ { TEXT("Defense"), 0.7f } }), Meadow, Bare, TEXT("BaseBurn"));
			Useless.ExpectedTarget = EEvoPathOutcome::Disadvantage;
			Useless.ExpectedControl = EEvoPathOutcome::NeutralOrWorse;
			Step(Check, TEXT("ColdCoat"), TEXT("Une fourrure sert au froid, pas au chaud"), Variant({ { TEXT("ColdTolerance"), 0.f }, { TEXT("Fur"), 0.f } }), Variant({ { TEXT("ColdTolerance"), 0.6f }, { TEXT("Fur"), 0.6f } }),
				Place(TEXT("froid sous le confort de A"), 0.f, 0.6f, 1.f), Place(TEXT("climat doux"), 20.f, 0.6f, 1.f), TEXT("BaseBurn"));
		}

		FEvoPath& Legs = Newer.AddDefaulted_GetRef();
		Legs.Id = TEXT("LegsReturn");
		Legs.Title = TEXT("Serpent ↔ quadrupède : perdre ses pattes, puis les retrouver");
		{
			const FEvoPathVariant LongBody = Variant({ { TEXT("BodyLength"), 0.7f }, { TEXT("TailLength"), 0.6f }, { TEXT("Proportions"), 0.3f } });
			const FEvoPathEnvironment Soft = Place(TEXT("sol meuble et chasseurs"), 18.f, 0.5f, 1.f, 8);
			Step(Legs, TEXT("LastPairLost"), TEXT("Une paire → aucune : se glisser sous terre et dans l'herbe"), Variant({}, { { TEXT("Legs"), 1 } }), Variant({}, { { TEXT("Legs"), 0 } }), Soft, Bare, TEXT("BurrowGait")).Background = LongBody;
			Waiting(Legs, TEXT("Bud"), TEXT("Aucune → bourgeon : un peu de prise"), TEXT("sous-bois"), TEXT("plaine rase"), TEXT("7B : croissance continue d'une paire et traction sans portance"));
			Waiting(Legs, TEXT("Auxiliary"), TEXT("Bourgeon → patte auxiliaire : pousse sans porter"), TEXT("pente rocheuse"), TEXT("plaine rase"), TEXT("7B : charge portée calculée par membre"));
			Step(Legs, TEXT("FirstPair"), TEXT("Aucune → une paire qui porte"), Variant({}, { { TEXT("Legs"), 0 } }), Variant({}, { { TEXT("Legs"), 1 } }), Forest, Soft, TEXT("GroundGait")).Background = LongBody;
			Step(Legs, TEXT("SecondPair"), TEXT("Une paire → deux : porter le tronc aux deux bouts"), Variant({}, { { TEXT("Legs"), 1 } }), Variant({}, { { TEXT("Legs"), 2 } }), Forest, Bare, TEXT("Grip")).Background = LongBody;
		}

		FEvoPath& Upright = Newer.AddDefaulted_GetRef();
		Upright.Id = TEXT("Upright");
		Upright.Title = TEXT("Quadrupède → bipède dressé");
		{
			Waiting(Upright, TEXT("HipLoad"), TEXT("La charge passe vers le bassin"), TEXT("longues traversées"), TEXT("forêt dense"), TEXT("7B : part de la charge portée par chaque membre"));
			Step(Upright, TEXT("StandUp"), TEXT("Deux paires → une, longue queue en contrepoids"), Variant({}, { { TEXT("Legs"), 2 } }), Variant({}, { { TEXT("Legs"), 1 } }),
				Place(TEXT("herbe haute et chasseurs"), 16.f, 0.39f, 1.f, 8), Forest, TEXT("Stature")).Background = Variant({ { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f } });
			Waiting(Upright, TEXT("FreeHands"), TEXT("Les membres avant quittent le sol"), TEXT("herbe haute"), TEXT("forêt dense"), TEXT("7D : usages partagés d'un même membre"));
		}

		FEvoPath& Hand = Newer.AddDefaulted_GetRef();
		Hand.Id = TEXT("Hand");
		Hand.Title = TEXT("Membre avant → main");
		{
			Step(Hand, TEXT("DiggingClaws"), TEXT("Griffes fouisseuses : les tubercules du sol"), Variant({}, { { TEXT("Claws"), 0 } }), Variant({}, { { TEXT("Claws"), 1 } }),
				Place(TEXT("sol à tubercules"), 18.f, 0.45f, 1.f), Place(TEXT("plaine sans tubercules"), 18.f, 0.45f, 1.f), TEXT("BaseBurn")).Control.Settings.Add(TEXT("Food.Tubers.Capacity"), 0.f);
			Waiting(Hand, TEXT("Grasp"), TEXT("Griffe de prise"), TEXT("fruits en cime"), TEXT("forêt sans fruits hauts"), TEXT("7D : prise et charge"));
			Waiting(Hand, TEXT("Digits"), TEXT("Doigts"), TEXT("fruits en cime"), TEXT("forêt sans fruits hauts"), TEXT("7D : doigts"));
			Waiting(Hand, TEXT("Opposition"), TEXT("Pouce opposé"), TEXT("fruits en cime"), TEXT("plaine sans tubercules"), TEXT("7D : opposition"));
		}

		FEvoPath& Eye = Newer.AddDefaulted_GetRef();
		Eye.Id = TEXT("Eye");
		Eye.Title = TEXT("Œil : tache → fossette → lentille, puis réduction");
		{
			Step(Eye, TEXT("FurtherSight"), TEXT("Voir plus loin : le gène actuel"), Variant({ { TEXT("Vision"), 0.2f } }), Variant({ { TEXT("Vision"), 0.55f } }),
				Place(TEXT("prairie et chasseurs"), 16.f, 0.38f, 0.8f, 8), Meadow, TEXT("Perception")).ExpectedControl = EEvoPathOutcome::Any;
			Waiting(Eye, TEXT("Spot"), TEXT("Tache sensible à la lumière"), TEXT("jour et nuit"), TEXT("noir permanent"), TEXT("7E : champ de lumière ; 7F : organe"));
			Waiting(Eye, TEXT("Cup"), TEXT("Fossette : d'où vient la lumière"), TEXT("jour et nuit"), TEXT("noir permanent"), TEXT("7F : direction"));
			Waiting(Eye, TEXT("Lens"), TEXT("Lentille : une image au loin"), TEXT("jour et nuit"), TEXT("noir permanent"), TEXT("7F : portée et netteté"));
			Waiting(Eye, TEXT("Reduction"), TEXT("Perdre un œil inutile"), TEXT("obscurité"), TEXT("plein jour"), TEXT("7F : coût de l'organe"));
		}

		FEvoPath& Senses = Newer.AddDefaulted_GetRef();
		Senses.Id = TEXT("OtherSenses");
		Senses.Title = TEXT("Sans la vue : ouïe, odorat, chaleur");
		{
			Step(Senses, TEXT("Antennae"), TEXT("Antennes : l'organe actuel"), Variant({}, { { TEXT("Sensors"), 0 } }), Variant({}, { { TEXT("Sensors"), 1 } }),
				Place(TEXT("prairie et chasseurs"), 16.f, 0.38f, 0.8f, 8), Meadow, TEXT("Perception")).ExpectedControl = EEvoPathOutcome::Any;
			Waiting(Senses, TEXT("Hearing"), TEXT("Ouïe"), TEXT("nuit et brouillard"), TEXT("bruit masquant"), TEXT("7E : champ de bruit ; 7F : oreille"));
			Waiting(Senses, TEXT("Smell"), TEXT("Odorat"), TEXT("nuit et brouillard"), TEXT("vent contraire"), TEXT("7E : odeurs et vent ; 7F : narines"));
			Waiting(Senses, TEXT("Heat"), TEXT("Chaleur"), TEXT("abri sombre, proie chaude"), TEXT("proie froide"), TEXT("7E : chaleur des corps ; 7F : fossettes"));
		}

		FEvoPath& Warmth = Newer.AddDefaulted_GetRef();
		Warmth.Id = TEXT("Warmth");
		Warmth.Title = TEXT("Ectotherme ↔ endotherme");
		{
			Step(Warmth, TEXT("FasterMetabolism"), TEXT("Brûler plus pour aller plus vite : le gène actuel"), Variant({ { TEXT("Metabolism"), 0.35f } }), Variant({ { TEXT("Metabolism"), 0.6f } }),
				Place(TEXT("prairie riche"), 16.f, 0.6f, 1.f), Bare, TEXT("Speed"));
			Waiting(Warmth, TEXT("Weak"), TEXT("Régulation faible"), TEXT("nuits froides, nourriture abondante"), TEXT("milieu chaud ou pauvre"), TEXT("7E : température interne"));
			Waiting(Warmth, TEXT("Medium"), TEXT("Régulation intermédiaire"), TEXT("nuits froides, nourriture abondante"), TEXT("milieu chaud ou pauvre"), TEXT("7E : température interne"));
			Waiting(Warmth, TEXT("Strong"), TEXT("Régulation forte"), TEXT("nuits froides, nourriture abondante"), TEXT("milieu chaud ou pauvre"), TEXT("7E : température interne"));
			Waiting(Warmth, TEXT("Return"), TEXT("Retour à la sobriété"), TEXT("milieu chaud et pauvre"), TEXT("nuits froides"), TEXT("7E : température interne"));
		}
	}
	AddMissing(Catalog.Paths, Newer);

	// Version 2 (phase 7B-1): the bud and the auxiliary leg can be run. A step still waiting as it was delivered becomes its
	// runnable version; a step the owner already changed (no longer waiting) is kept as it is.
	if (Catalog.DefaultsVersion < 2)
	{
		const FEvoPathVariant LongBody = Variant({ { TEXT("BodyLength"), 0.7f }, { TEXT("TailLength"), 0.6f }, { TEXT("Proportions"), 0.3f } });
		const FEvoPathEnvironment Bare = Place(TEXT("plaine rase"), 17.f, 0.33f, 0.6f);
		FEvoPathEnvironment Rock = Place(TEXT("pente rocheuse"), 14.f, 0.45f, 0.8f);
		Rock.Altitude = 0.15f;
		Rock.Relief = 0.12f;
		auto Limb = [](float Growth) { FEvoPathAppendage Out; Out.Position = 0.34f; Out.Identity = EEvoAppendageIdentity::Leg; Out.Growth = Growth; return Out; };
		FEvoPath Steps;
		FEvoPathVariant None = Variant({}, { { TEXT("Legs"), 0 } });
		FEvoPathVariant Bud = None;
		Bud.Appendages.Add(Limb(0.15f));
		FEvoPathVariant Auxiliary = None;
		Auxiliary.Appendages.Add(Limb(0.45f));
		// The understory only takes bodies of 0.95 at most: a long legless herbivore is heavier, so its bud is tried on rock.
		Step(Steps, TEXT("Bud"), TEXT("Aucune → bourgeon antérieur : un peu de prise sur la roche"), None, Bud, Rock, Bare, TEXT("Traction")).Background = LongBody;
		Step(Steps, TEXT("Auxiliary"), TEXT("Bourgeon → patte auxiliaire : pousse sans porter"), Bud, Auxiliary, Rock, Bare, TEXT("Traction")).Background = LongBody;
		if (FEvoPath* Legs = Catalog.Paths.FindByPredicate([](const FEvoPath& P) { return P.Id == TEXT("LegsReturn"); }))
		{
			for (FEvoPathStep& Existing : Legs->Steps)
			{
				const FEvoPathStep* Runnable = Steps.Find(Existing.Id);
				if (Runnable && !Existing.Waiting.IsEmpty()) { Existing = *Runnable; }
			}
		}
	}
	// Version 3 (phase 7B-2): a lighter long body (mass about 1.3) can reach the burrows its limbs open, the auxiliary leg is
	// tried where burrows exist (soft fertile soil) against a soil too poor for them. Steps the owner retitled are kept.
	if (Catalog.DefaultsVersion < 3)
	{
		const FEvoPathVariant LightBody = Variant({ { TEXT("BodyLength"), 0.7f }, { TEXT("TailLength"), 0.6f }, { TEXT("Proportions"), 0.3f }, { TEXT("Size"), 0.15f } });
		const FEvoPathEnvironment Bare = Place(TEXT("plaine rase"), 17.f, 0.33f, 0.6f);
		FEvoPathEnvironment Rock = Place(TEXT("pente rocheuse"), 14.f, 0.45f, 0.8f);
		Rock.Altitude = 0.15f;
		Rock.Relief = 0.12f;
		const FEvoPathEnvironment Soft = Place(TEXT("sol meuble"), 18.f, 0.5f, 1.f);
		const FEvoPathEnvironment Poor = Place(TEXT("sol trop pauvre pour un terrier"), 18.f, 0.5f, 0.2f);
		auto Limb = [](float Growth) { FEvoPathAppendage Out; Out.Position = 0.34f; Out.Identity = EEvoAppendageIdentity::Leg; Out.Growth = Growth; return Out; };
		FEvoPath Steps;
		FEvoPathVariant None = Variant({}, { { TEXT("Legs"), 0 } });
		FEvoPathVariant Bud = None;
		Bud.Appendages.Add(Limb(0.15f));
		FEvoPathVariant Auxiliary = None;
		Auxiliary.Appendages.Add(Limb(0.45f));
		Step(Steps, TEXT("Bud"), TEXT("Aucune → bourgeon antérieur : un peu de prise sur la roche"), None, Bud, Rock, Bare, TEXT("Traction")).Background = LightBody;
		Step(Steps, TEXT("Auxiliary"), TEXT("Bourgeon → patte auxiliaire : creuser un terrier sans porter"), Bud, Auxiliary, Soft, Poor, TEXT("Traction")).Background = LightBody;
		static const TCHAR* Delivered[] = { TEXT("Aucune → bourgeon antérieur : un peu de prise sur la roche"), TEXT("Bourgeon → patte auxiliaire : pousse sans porter") };
		if (FEvoPath* Legs = Catalog.Paths.FindByPredicate([](const FEvoPath& P) { return P.Id == TEXT("LegsReturn"); }))
		{
			for (FEvoPathStep& Existing : Legs->Steps)
			{
				const FEvoPathStep* Runnable = Steps.Find(Existing.Id);
				const bool bAsDelivered = Existing.Title == Delivered[0] || Existing.Title == Delivered[1] || !Existing.Waiting.IsEmpty();
				if (Runnable && bAsDelivered) { Existing = *Runnable; }
			}
		}
	}
	// Version 4 (phase 7D-1): the tips of the limbs. A biped balanced by its tail, whose forelimbs no longer walk (free arms),
	// climbs for the fruit: a grasping claw, then digits, then a thumb. Control: the same forest without fruit up high
	// (the thumb: a plain without tubers either). Steps the owner already changed (no longer waiting) are kept.
	if (Catalog.DefaultsVersion < 4)
	{
		const FEvoPathEnvironment Fruit = Place(TEXT("forêt à fruits hauts"), 17.f, 0.8f, 0.9f);
		// The control removes every food the step could reach better: fruit up high, and tubers a claw pulls out.
		FEvoPathEnvironment NoFruit = Place(TEXT("forêt sans fruits hauts ni tubercules"), 17.f, 0.8f, 0.9f);
		NoFruit.Settings.Add(TEXT("FruitCapacity"), 0.f);
		NoFruit.Settings.Add(TEXT("Food.Tubers.Capacity"), 0.f);
		auto Arm = [](bool bChange, float Claw, float Dexterity, int32 Digits, float Opposition)
		{
			FEvoPathAppendage Out;
			Out.Position = 0.34f;
			Out.Identity = EEvoAppendageIdentity::Arm;
			Out.Growth = 0.7f;
			Out.bChangeExisting = bChange;
			Out.Claw = Claw;
			Out.Dexterity = Dexterity;
			Out.Digits = Digits;
			Out.Opposition = Opposition;
			return Out;
		};
		FEvoPathVariant Biped = Variant({ { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f }, { TEXT("Climbing"), 0.6f }, { TEXT("FruitDiet"), 0.5f } }, { { TEXT("Legs"), 1 } });
		Biped.Appendages.Add(Arm(false, 0.f, 0.f, 0, 0.f));
		FEvoPathVariant Plain, Claw, Digits, Thumb;
		Plain.Appendages.Add(Arm(true, 0.f, 0.f, 0, 0.f));
		Claw.Appendages.Add(Arm(true, 0.5f, 0.35f, 0, 0.f));
		Digits.Appendages.Add(Arm(true, 0.5f, 0.35f, 4, 0.f));
		Thumb.Appendages.Add(Arm(true, 0.5f, 0.35f, 4, 0.6f));
		FEvoPath Steps;
		Step(Steps, TEXT("Grasp"), TEXT("Bras libre → griffe de prise : cueillir en cime"), Plain, Claw, Fruit, NoFruit, TEXT("Grasp")).Background = Biped;
		Step(Steps, TEXT("Digits"), TEXT("Griffe de prise → doigts séparés"), Claw, Digits, Fruit, NoFruit, TEXT("Grasp")).Background = Biped;
		Step(Steps, TEXT("Opposition"), TEXT("Doigts → pouce opposé"), Digits, Thumb, Fruit, NoFruit, TEXT("Grasp")).Background = Biped;
		if (FEvoPath* Hand = Catalog.Paths.FindByPredicate([](const FEvoPath& P) { return P.Id == TEXT("Hand"); }))
		{
			for (FEvoPathStep& Existing : Hand->Steps)
			{
				const FEvoPathStep* Runnable = Steps.Find(Existing.Id);
				if (Runnable && !Existing.Waiting.IsEmpty()) { Existing = *Runnable; }
			}
		}
	}
	// Version 5 (phase 7D-2): the forelimbs of an upright biped leave the ground. The same pair with the same grasping tips walks
	// on its knuckles (A: it touches the ground, pushes, holds nothing on the move) or is free (B: it carries food away and holds
	// a young out of the hunters' reach). Target: tall grass with one hunter (with more, the island collapses and nothing is decided);
	// control: a bare plain without hunters, where neither a young nor a meal needs carrying. Steps the owner changed are kept.
	if (Catalog.DefaultsVersion < 5)
	{
		auto Front = [](EEvoAppendageIdentity Identity)
		{
			FEvoPathAppendage Out;
			Out.Position = 0.34f;
			Out.Identity = Identity;
			Out.Growth = 0.7f;
			Out.bChangeExisting = true;
			Out.Claw = 0.3f;
			Out.Dexterity = 0.5f;
			Out.Digits = 4;
			Out.Opposition = 0.5f;
			return Out;
		};
		FEvoPathVariant Upright = Variant({ { TEXT("TailLength"), 0.85f }, { TEXT("Proportions"), 0.7f } }, { { TEXT("Legs"), 1 } });
		FEvoPathAppendage Arms = Front(EEvoAppendageIdentity::Arm);
		Arms.bChangeExisting = false;
		Upright.Appendages.Add(Arms);
		FEvoPathVariant Knuckles, Free;
		Knuckles.Appendages.Add(Front(EEvoAppendageIdentity::Leg));
		Free.Appendages.Add(Front(EEvoAppendageIdentity::Arm));
		FEvoPath Steps;
		Step(Steps, TEXT("FreeHands"), TEXT("Les membres avant quittent le sol : porter la nourriture et les petits"), Knuckles, Free,
			Place(TEXT("herbe haute et un chasseur"), 16.f, 0.39f, 1.f, 1), Place(TEXT("plaine rase"), 17.f, 0.33f, 0.6f), TEXT("CarryGrasp")).Background = Upright;
		if (FEvoPath* Path = Catalog.Paths.FindByPredicate([](const FEvoPath& P) { return P.Id == TEXT("Upright"); }))
		{
			for (FEvoPathStep& Existing : Path->Steps)
			{
				const FEvoPathStep* Runnable = Steps.Find(Existing.Id);
				if (Runnable && !Existing.Waiting.IsEmpty()) { Existing = *Runnable; }
			}
		}
	}
	// Version 6 (phase 7E-3): the regulation of heat exists since 7E-2 (gene Thermoregulation, trait Regulation). The steps of the
	// warmth path can be run: more regulation against less in a cold land with plenty of food (target) and in a mild, poor one
	// (control), then the way back to sobriety the other way round. The regulation only acts below the comfort range: the founders
	// of the archetype are at ease down to about -11 degrees (coat and cold tolerance), so the path is run on bare bodies (comfort
	// from about +1 degree), and the grass of the cold land stands the cold (a first run at +2 degrees with the founders' coat felt
	// no cold at all: regulation was a pure cost there). Steps the owner changed are kept.
	if (Catalog.DefaultsVersion < 6)
	{
		// Activity is worth something where speed is: a hunter on the island. The control is the same land without the cold.
		FEvoPathEnvironment ColdHunted = Place(TEXT("froid, nourriture abondante, un chasseur"), -3.f, 0.6f, 1.f, 1);
		ColdHunted.Settings.Add(TEXT("PlantTemperatureTolerance"), 40.f);
		FEvoPathEnvironment MildHunted = Place(TEXT("doux, nourriture abondante, un chasseur"), 16.f, 0.6f, 1.f, 1);
		MildHunted.Settings.Add(TEXT("PlantTemperatureTolerance"), 40.f);
		const FEvoPathEnvironment MildPoor = Place(TEXT("doux et pauvre"), 16.f, 0.45f, 0.15f);
		const FEvoPathVariant Bare = Variant({ { TEXT("ColdTolerance"), 0.05f }, { TEXT("Fur"), 0.1f } });
		auto Regulation = [&Variant](float Value) { return Variant({ { TEXT("Thermoregulation"), Value } }); };
		FEvoPath Steps;
		Step(Steps, TEXT("Weak"), TEXT("Régulation faible : rester assez vif pour fuir quand le froid tombe"), Regulation(0.1f), Regulation(0.35f), ColdHunted, MildHunted, TEXT("Trait.Regulation")).Background = Bare;
		Step(Steps, TEXT("Medium"), TEXT("Régulation intermédiaire"), Regulation(0.35f), Regulation(0.6f), ColdHunted, MildHunted, TEXT("Trait.Regulation")).Background = Bare;
		Step(Steps, TEXT("Strong"), TEXT("Régulation forte : actif par grand froid, mais coûteux"), Regulation(0.6f), Regulation(0.9f), ColdHunted, MildHunted, TEXT("Trait.Regulation")).Background = Bare;
		Step(Steps, TEXT("Return"), TEXT("Retour à la sobriété : moins réguler quand la nourriture manque"), Regulation(0.6f), Regulation(0.3f), MildPoor, ColdHunted, TEXT("Trait.Regulation")).Background = Bare;
		if (FEvoPath* Path = Catalog.Paths.FindByPredicate([](const FEvoPath& P) { return P.Id == TEXT("Warmth"); }))
		{
			for (FEvoPathStep& Existing : Path->Steps)
			{
				const FEvoPathStep* Runnable = Steps.Find(Existing.Id);
				if (Runnable && !Existing.Waiting.IsEmpty()) { Existing = *Runnable; }
			}
		}
	}
	Catalog.DefaultsVersion = Version;
	return true;
}

// ------------------------------------------------------------------------------------------------ Content builder step

void FEvoContentBuilder::BuildCharters()
{
	auto Build = [this]<typename T>(const TCHAR* Name, T*)
	{
		// Outside the generated folders: -Force never deletes what the owner wrote there.
		const FString Path = FString(TEXT("/Game/Charters/")) + Name;
		const bool bExists = AssetExists(Path);
		T* Catalog = bExists ? LoadAsset<T>(Path) : NewObject<T>(CreatePackage(*Path), Name, RF_Public | RF_Standalone);
		if (!Catalog) { ++Errors; return; }
		if (EvoCharterDefaults::Upgrade(*Catalog) || !bExists) { SaveAsset(Catalog); }
	};
	Build(TEXT("DA_PartCharter"), static_cast<UEvoPartCatalog*>(nullptr));
	Build(TEXT("DA_FieldSenseCharter"), static_cast<UEvoFieldSenseCatalog*>(nullptr));
	Build(TEXT("DA_FormCatalog"), static_cast<UEvoFormCatalog*>(nullptr));
	Build(TEXT("DA_PathCatalog"), static_cast<UEvoPathCatalog*>(nullptr));
}

#undef LOCTEXT_NAMESPACE
