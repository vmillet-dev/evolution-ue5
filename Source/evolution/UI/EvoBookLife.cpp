// Evolution — the book of the planet: life sheet of an individual (family, origin of its genes, needs, fit to the place).

#include "UI/EvoBookWidget.h"
#include "UI/EvoNeedWidget.h"
#include "Core/EvoPlayerController.h"
#include "Creatures/EvoSpeciesArchetype.h"
#include "Environment/EvoEnvironmentFactor.h"
#include "Ecology/EvoFoodResource.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Simulation/EvoBiomeSet.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"

#define LOCTEXT_NAMESPACE "EvoBook"

namespace
{
	FText Rounded(float Value, int32 Decimals = 1)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Decimals;
		return FText::AsNumber(Value, &Options);
	}
	FText Joined(const TArray<FText>& Parts) { return FText::Join(FText::FromString(TEXT(" · ")), Parts); }
}

void UEvoBookWidget::ReadLife()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const AEvoPlayerController* Controller = GetEvoController();
	const UEvoGenomeConfig* Genome = Sim->GetGenomeConfig();
	const FEvoLifeRegistry& Life = Sim->GetLifeRegistry();
	int32& Current = Subjects[static_cast<int32>(EEvoBookPage::Life)];
	// The followed animal by default, otherwise one of the species being inspected.
	if (Life.Find(Current) == INDEX_NONE)
	{
		Current = Controller ? Controller->GetFollowedCreature() : INDEX_NONE;
		if (!Sim->FindCreature(Current))
		{
			const int32 Wanted = Controller ? Controller->GetInspectedSpecies() : 0;
			const FEvoCreature* Any = Sim->GetCreatures().FindByPredicate([Wanted](const FEvoCreature& C) { return C.bAlive && C.SpeciesId == Wanted; });
			Current = Any ? Any->Id : Sim->GetCreatures().IsEmpty() ? INDEX_NONE : Sim->GetCreatures()[0].Id;
		}
	}
	const int32 Self = Life.Find(Current);
	if (Self == INDEX_NONE)
	{
		HeadingText = LOCTEXT("LifeTitle", "Life sheet");
		Write(ELine::Body, LOCTEXT("LifeEmpty", "No animal to read about. Follow one with a double click on the planet."));
		return;
	}
	const FEvoCreature* C = Sim->FindCreature(Current);
	const FEvoSpecies* Species = Sim->FindSpecies(Life.Species[Self]);
	const FEvoFamily Family = Sim->GetFamily(Current);
	HeadingText = FText::Format(LOCTEXT("LifeHeading", "{0} no. {1}"), Species ? Species->Name : FText::GetEmpty(), FText::AsNumber(Current, &FNumberFormattingOptions::DefaultNoGrouping()));
	const float Age = C ? C->Age : FMath::Max(0.f, Life.Died[Self] - Life.Born[Self]);
	if (C)
	{
		SummaryText = FText::Format(LOCTEXT("LifeSummary", "Generation {0} · {1} s old, may live {2} s · {3} · {4}"), Life.Generations[Self], FMath::RoundToInt(Age), FMath::RoundToInt(C->Phenotype.Lifespan),
			Age < C->Phenotype.MaturityAge ? LOCTEXT("Young", "young") : LOCTEXT("Adult", "adult"), Sim->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(Sim->GetBiomes()[C->Cell])));
	}
	else
	{
		SummaryText = FText::Format(LOCTEXT("LifeDead", "Generation {0} · lived {1} s · died at {2}: {3}"), Life.Generations[Self], FMath::RoundToInt(Age), UEvoJournalSubsystem::FormatSimTime(Life.Died[Self]), Sim->GetDeathCauseName(Life.Causes[Self]));
	}

	// Family on the left: a click goes from one relative to the next, dead included.
	auto Relative = [&](int32 Index, const FText& Role)
	{
		if (Index == INDEX_NONE || Entries.Num() > 80) { return; }
		FEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Id = Life.Ids[Index];
		const bool bDead = Life.Died[Index] >= 0.f;
		const FText Id = FText::AsNumber(Life.Ids[Index], &FNumberFormattingOptions::DefaultNoGrouping());
		Entry.Label = FText::Format(bDead ? LOCTEXT("RelativeDead", "{0} · {1} †") : LOCTEXT("RelativeAlive", "{0} · {1}"), Role, Id);
		Entry.Tone = bDead ? 1 : 0;
	};
	Relative(Self, LOCTEXT("RoleSelf", "This animal"));
	Relative(Family.Mother, LOCTEXT("RoleMother", "Mother"));
	Relative(Family.Father, LOCTEXT("RoleFather", "Father"));
	for (const int32 I : Family.Grandparents) { Relative(I, LOCTEXT("RoleGrandparent", "Grandparent")); }
	for (const int32 I : Family.Children) { Relative(I, LOCTEXT("RoleChild", "Child")); }
	for (const int32 I : Family.Siblings) { Relative(I, LOCTEXT("RoleSibling", "Sibling")); }
	for (const int32 I : Family.HalfSiblings) { Relative(I, LOCTEXT("RoleHalf", "Half sibling")); }

	const int32 Depth = ReadingLevel;
	if (C)
	{
		Portraits.Add(C->Genome);
		Needs = Sim->GetNeeds(Current);
		Write(ELine::Accent, Sim->DescribeIntention(*C));
		Write(ELine::Body, Joined({ FText::Format(LOCTEXT("LifeEnergy", "Energy {0}"), FText::AsPercent(C->Energy / FMath::Max(C->Phenotype.MaxEnergy, 1.f))), FText::Format(LOCTEXT("LifeHealth", "Health {0}"), FText::AsPercent(C->Health)),
			C->Ecology.Fever > 0.f ? FText::Format(LOCTEXT("LifeFever", "Fever for {0} s more"), FMath::RoundToInt(C->Ecology.Fever)) : C->Ecology.Immunity > 0.f ? LOCTEXT("LifeImmune", "Immune for now") : LOCTEXT("LifeSound", "Not ill") }));
	}

	// Family in words.
	Write(ELine::Title, LOCTEXT("FamilyTitle", "Family"));
	if (Life.Mothers[Self] <= 0)
	{
		Write(ELine::Body, LOCTEXT("FamilyFounder", "Founder: placed on the planet, without parents."));
	}
	else
	{
		auto Name = [&](int32 Id) { return FText::AsNumber(Id, &FNumberFormattingOptions::DefaultNoGrouping()); };
		Write(ELine::Mother, FText::Format(LOCTEXT("FamilyMother", "Mother {0}"), Name(Life.Mothers[Self])));
		Write(ELine::Father, Life.Fathers[Self] != INDEX_NONE ? FText::Format(LOCTEXT("FamilyFather", "Father {0}"), Name(Life.Fathers[Self])) : LOCTEXT("FamilyAlone", "No father: its mother bore it alone"));
	}
	Write(ELine::Body, FText::Format(LOCTEXT("FamilyCount", "{0} {0}|plural(one=sibling,other=siblings) · {1} half · {2} {2}|plural(one=child,other=children) · {3} {3}|plural(one=grandchild,other=grandchildren) · {4} descendants alive"),
		Family.Siblings.Num(), Family.HalfSiblings.Num(), FMath::Max(Family.Children.Num(), C ? C->Offspring : 0), Family.Grandchildren, Family.LivingDescendants));
	if (!C)
	{
		Write(ELine::Dim, LOCTEXT("DeadGenes", "Its genes are no longer kept: only remarkable animals keep theirs, in the codex."));
		return;
	}

	ReadGenes(*C, Depth);
	ReadFit(*C, Depth);
	if (Depth >= 2)
	{
		Write(ELine::Title, LOCTEXT("BodyTitle", "Body"));
		const FEvoPhenotype& P = C->Phenotype;
		Write(ELine::Body, Joined({ FText::Format(LOCTEXT("BodyMass", "mass {0}"), Rounded(P.BodyMass, 2)), FText::Format(LOCTEXT("BodySpeed", "speed {0} cells/s"), Rounded(P.Speed, 2)), FText::Format(LOCTEXT("BodyBurn", "burns {0} per s at rest"), Rounded(P.BaseBurn, 2)),
			FText::Format(LOCTEXT("BodyReserve", "reserve {0}"), FMath::RoundToInt(P.MaxEnergy)), FText::Format(LOCTEXT("BodyVision", "sees {0} cells away"), P.VisionRings), FText::Format(LOCTEXT("BodyLitter", "{0} young per birth"), P.LitterSize),
			FText::Format(LOCTEXT("BodyMaturity", "adult at {0} s"), FMath::RoundToInt(P.MaturityAge)), FText::Format(LOCTEXT("BodyDefence", "defence {0}"), FText::AsPercent(P.Defense)), FText::Format(LOCTEXT("BodyResistance", "resistance to illness {0}"), FText::AsPercent(P.Resistance)) }));
		TArray<FText> Foods;
		for (int32 F = 0; F < Sim->GetNumFoods(); ++F)
		{
			const float Value = Sim->GetFoodValue(P, C->Archetype, F);
			if (Value > 0.f) { Foods.Add(FText::Format(LOCTEXT("BodyFood", "{0} ×{1}"), Sim->GetFood(F)->DisplayName, Rounded(Value, 2))); }
		}
		Write(ELine::Body, Foods.IsEmpty() ? LOCTEXT("BodyNoFood", "Digests none of the foods of the land: it hunts.") : FText::Format(LOCTEXT("BodyFoods", "Energy per mouthful: {0}"), Joined(Foods)));
	}
}

void UEvoBookWidget::ReadGenes(const FEvoCreature& C, int32 Depth)
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const UEvoGenomeConfig* Genome = Sim->GetGenomeConfig();
	const FEvoGeneOrigins& O = C.Origins;
	Write(ELine::Title, LOCTEXT("GenesTitle", "What it received"));
	if (!O.bKnown)
	{
		Write(ELine::Body, LOCTEXT("OriginsUnknown", "Founder or animal of an older game: the origin of its genes is unknown."));
		if (Depth == 0) { return; }
	}
	int32 Mother = 0, Father = 0, Own = 0;
	for (int32 G = 0; G < Genome->NumGenes(); ++G) { ++(O.IsMutated(G) ? Own : O.IsFather(G) ? Father : Mother); }
	if (O.bKnown)
	{
		Write(ELine::Mother, FText::Format(LOCTEXT("FromMother", "{0} genes from its mother"), Mother));
		if (C.OtherParentId != INDEX_NONE) { Write(ELine::Father, FText::Format(LOCTEXT("FromFather", "{0} genes from its father"), Father)); }
		Write(ELine::Mutation, Own > 0 ? FText::Format(LOCTEXT("FromItself", "{0} {0}|plural(one=gene,other=genes) of its own, changed at birth: in neither parent"), Own) : LOCTEXT("NoMutation", "No mutation of its own"));
	}
	if (Depth == 0) { return; }
	// Details: its own mutations, then the genes that set it apart from its species. Expert: every gene and structure.
	const FEvoSpecies* Species = Sim->FindSpecies(C.SpeciesId);
	TArray<int32> Order;
	for (int32 G = 0; G < Genome->NumGenes(); ++G) { Order.Add(G); }
	auto Apart = [&](int32 G) { return Species ? FMath::Abs(C.Genome.Genes[G] - Species->GeneMean.Values[G]) : 0.f; };
	Order.StableSort([&](int32 A, int32 B) { return O.IsMutated(A) != O.IsMutated(B) ? O.IsMutated(A) : Apart(A) > Apart(B); });
	const int32 Shown = Depth >= 2 ? Order.Num() : FMath::Min(Order.Num(), FMath::Max(Own, 0) + 8);
	for (int32 I = 0; I < Shown; ++I)
	{
		const int32 G = Order[I];
		const ELine Style = !O.bKnown ? ELine::Body : O.IsMutated(G) ? ELine::Mutation : O.IsFather(G) ? ELine::Father : ELine::Mother;
		const FText From = !O.bKnown ? FText::GetEmpty() : O.IsMutated(G) ? LOCTEXT("OriginOwn", "its own") : O.IsFather(G) ? LOCTEXT("OriginFather", "father") : LOCTEXT("OriginMother", "mother");
		FText Line = FText::Format(LOCTEXT("GeneLine", "{0} {1} (species {2}) · {3}"), Genome->Genes[G].DisplayName, FText::AsPercent(C.Genome.Genes[G]), FText::AsPercent(Species ? Species->GeneMean.Values[G] : C.Genome.Genes[G]), From);
		if (Depth >= 2 && C.Genome.Latent[G] >= 0.f && Genome->Genes[G].bDiploid) { Line = FText::Format(LOCTEXT("GeneLatent", "{0} · hidden copy {1}"), Line, FText::AsPercent(C.Genome.Latent[G])); }
		Write(Style, Line);
	}
	for (int32 M = 0; M < Genome->NumModules(); ++M)
	{
		const int32 Built = C.Genome.GetModule(M);
		if (Depth < 2 && !O.IsModuleMutated(M)) { continue; }
		const ELine Style = !O.bKnown ? ELine::Body : O.IsModuleMutated(M) ? ELine::Mutation : O.IsModuleFather(M) ? ELine::Father : ELine::Mother;
		Write(Style, FText::Format(LOCTEXT("ModuleLine", "{0}: level {1}"), Genome->Modules[M].DisplayName, Built));
	}
}

void UEvoBookWidget::ReadFit(const FEvoCreature& C, int32 Depth)
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	Write(ELine::Title, LOCTEXT("FitTitle", "What suits it here"));
	for (const FEvoFactorFit& Fit : Sim->GetFactorFit(C.Phenotype, C.Cell))
	{
		const UEvoEnvironmentFactor* Factor = Sim->GetFactor(Fit.Factor);
		const FText Range = Fit.bHasLow && Fit.bHasHigh ? FText::Format(LOCTEXT("RangeBoth", "{0} to {1}"), Factor->FormatValue(Fit.Low), Factor->FormatValue(Fit.High))
			: Fit.bHasLow ? FText::Format(LOCTEXT("RangeLow", "above {0}"), Factor->FormatValue(Fit.Low)) : FText::Format(LOCTEXT("RangeHigh", "below {0}"), Factor->FormatValue(Fit.High));
		const FText Verdict = Fit.Stress <= 0.f ? LOCTEXT("FitGood", "suits it") : Fit.Damage > 0.004f ? LOCTEXT("FitHarm", "harms it") : LOCTEXT("FitPoor", "costs it energy");
		const ELine Style = Fit.Stress <= 0.f ? ELine::Body : ELine::Warning;
		FText Line = FText::Format(LOCTEXT("FitLine", "{0} {1} · comfort {2} · {3}"), Factor->DisplayName, Factor->FormatValue(Fit.Value), Range, Verdict);
		if (Depth >= 1 && Fit.Burn > 0.f) { Line = FText::Format(LOCTEXT("FitCost", "{0} ({1} energy/s)"), Line, Rounded(Fit.Burn, 2)); }
		Write(Style, Line);
	}
	if (Depth < 1) { return; }
	// The other lands, judged with the same measure of performance: the share of their cells where it would gain energy.
	int32 Cells[EvoBiomeCount] = {}, Viable[EvoBiomeCount] = {};
	float Balance[EvoBiomeCount] = {};
	for (int32 Cell = 0; Cell < Sim->GetNumCells(); Cell += 3)
	{
		const FEvoHabitatPerformance P = Sim->EvaluatePerformance(C.Phenotype, C.Archetype, Cell);
		const int32 Land = static_cast<int32>(P.Biome);
		++Cells[Land];
		Viable[Land] += P.bViable;
		Balance[Land] += P.EnergyBalance;
	}
	TArray<FText> Good, Bad;
	for (int32 Land = 1; Land < EvoBiomeCount; ++Land)
	{
		if (Cells[Land] == 0) { continue; }
		const float Share = float(Viable[Land]) / Cells[Land];
		const FText Name = Sim->GetBiomeSet()->GetBiomeName(static_cast<EEvoBiome>(Land));
		(Share >= 0.4f ? Good : Bad).Add(Depth >= 2 ? FText::Format(LOCTEXT("LandShare", "{0} {1} (balance {2}/s)"), Name, FText::AsPercent(Share), Rounded(Balance[Land] / Cells[Land], 2)) : FText::Format(LOCTEXT("LandShort", "{0} {1}"), Name, FText::AsPercent(Share)));
	}
	if (!Good.IsEmpty()) { Write(ELine::Body, FText::Format(LOCTEXT("LandsGood", "Would live well in: {0}"), Joined(Good))); }
	if (!Bad.IsEmpty()) { Write(ELine::Dim, FText::Format(LOCTEXT("LandsBad", "Hardly or not at all in: {0}"), Joined(Bad))); }
	Write(ELine::Dim, LOCTEXT("LandsHelp", "Share of the cells where grazing pays for living. Hunting, fruit, water and burrows are not counted."));
}

void UEvoBookWidget::LifeActions()
{
	const UEvoSimulationSubsystem* Sim = GetSimulation();
	const int32 Current = GetSubject();
	const FText Levels[] = { LOCTEXT("LevelSummary", "Summary"), LOCTEXT("LevelDetails", "Details"), LOCTEXT("LevelExpert", "Expert") };
	for (int32 I = 0; I < 3; ++I) { Actions.Add({ Levels[I], TEXT("Level"), I, true, ReadingLevel == I }); }
	const int32 Index = Sim->GetLifeRegistry().Find(Current);
	if (Sim->FindCreature(Current)) { Actions.Add({ LOCTEXT("FollowIt", "Follow it"), TEXT("Follow"), Current }); }
	if (Index != INDEX_NONE) { Actions.Add({ LOCTEXT("ItsSpecies", "Its species"), TEXT("Codex"), Sim->GetLifeRegistry().Species[Index] }); }
}

void UEvoBookWidget::ShowNeeds()
{
	const bool bShow = Page == EEvoBookPage::Life && !Needs.IsEmpty() && NeedClass;
	NeedBox->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow) { return; }
	if (NeedBox->GetChildrenCount() != Needs.Num())
	{
		NeedBox->ClearChildren();
		for (int32 I = 0; I < Needs.Num(); ++I) { NeedBox->AddChildToWrapBox(CreateWidget<UEvoNeedWidget>(this, NeedClass))->SetPadding(FMargin(0, 0, 8, 4)); }
	}
	for (int32 I = 0; I < Needs.Num(); ++I) { CastChecked<UEvoNeedWidget>(NeedBox->GetChildAt(I))->Setup(Needs[I].Id, Needs[I].Label, Needs[I].Urgency); }
}

#undef LOCTEXT_NAMESPACE
