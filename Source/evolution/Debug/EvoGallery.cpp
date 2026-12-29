// Evolution — gallery of extremes: random genomes turned into bodies, every pose checked, costs, viability and form names.
// Random draws come from local streams: the world, its genomes and its random stream are never touched.

#include "Core/EvoTypes.h"
#include "Charter/EvoBodyQuantities.h"
#include "Charter/EvoFormCatalog.h"
#include "Planet/EvoOrbitCameraPawn.h"
#include "Game/EvoPlayerController.h"
#include "Creatures/EvoCreatureVisualSet.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Debug/EvoBodyProbe.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Simulation/EvoLevelDefinition.h"
#include "Simulation/EvoHexGrid.h"
#include "Planet/EvoPlanet.h"
#include "Planet/EvoSkyEnvironment.h"
#include "Simulation/EvoSimulationConfig.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include <limits>

#if !UE_BUILD_SHIPPING
namespace EvoGalleryTools
{
	enum class EStratum : uint8 { Corners, Uniform, Mutations, SingleExtreme, ShapeCorners, Count };
	static const TCHAR* StratumNames[] = { TEXT("corners"), TEXT("uniform"), TEXT("mutations"), TEXT("single"), TEXT("shape") };

	/** Genome number Index of a gallery: depends on the seed and the index only, so any failure can be played again alone. */
	static FEvoGenome MakeGenome(const UEvoGenomeConfig& Config, int32 Seed, int32 Index, EStratum& OutStratum, FString& OutHistory)
	{
		FRandomStream Random(static_cast<int32>(HashCombine(GetTypeHash(Seed), GetTypeHash(Index * 7919 + 13))));
		OutStratum = static_cast<EStratum>(Index % static_cast<int32>(EStratum::Count));
		FEvoGenome G = Config.MakeDefaultGenome();
		auto Extreme = [&Random](float Low, float High) { return Random.FRand() < 0.5f ? Low : High; };
		auto Level = [&](int32 M, bool bExtreme)
		{
			const FEvoModuleDefinition& Def = Config.Modules[M];
			G.SetModule(M, bExtreme ? (Random.FRand() < 0.5f ? Def.MinLevel : Def.MaxLevel) : Random.RandRange(Def.MinLevel, Def.MaxLevel));
		};
		switch (OutStratum)
		{
		case EStratum::Corners:
			for (int32 I = 0; I < Config.NumGenes(); ++I) { G.Genes[I] = Extreme(Config.Genes[I].MinValue, Config.Genes[I].MaxValue); }
			for (int32 M = 0; M < Config.NumModules(); ++M) { Level(M, true); }
			break;
		case EStratum::Uniform:
			for (int32 I = 0; I < Config.NumGenes(); ++I) { G.Genes[I] = Random.FRandRange(Config.Genes[I].MinValue, Config.Genes[I].MaxValue); }
			for (int32 M = 0; M < Config.NumModules(); ++M) { Level(M, false); }
			break;
		case EStratum::Mutations:
		{
			// Successive births with strong mutations (cosmic rays), the real mutation function.
			const int32 Births = 1 + Random.RandRange(0, 119);
			for (int32 B = 0; B < Births; ++B) { G = Config.Mutate(G, Random, 4.f); }
			OutHistory = FString::Printf(TEXT("%d births"), Births);
			break;
		}
		case EStratum::SingleExtreme:
		{
			const int32 Gene = Random.RandRange(0, Config.NumGenes() - 1);
			G.Genes[Gene] = Extreme(Config.Genes[Gene].MinValue, Config.Genes[Gene].MaxValue);
			const int32 Module = Random.RandRange(0, Config.NumModules() - 1);
			Level(Module, true);
			OutHistory = Config.Genes[Gene].Id.ToString() + TEXT(", ") + Config.Modules[Module].Id.ToString();
			break;
		}
		default:
			for (const FName Length : { Config.BodyPlan.BodyLengthTrait, Config.BodyPlan.NeckLengthTrait, Config.BodyPlan.TailLengthTrait, Config.BodyPlan.LegLengthTrait })
			{
				G.Set(Config.FindGene(Length), Extreme(0.f, 1.f));
			}
			for (const FName Module : { Config.LegsModule, Config.BodyPlan.TailModule }) { if (const int32 M = Config.FindModule(Module); M != INDEX_NONE) { Level(M, false); } }
			break;
		}
		Config.Sanitize(G);
		G.Hue = Random.FRand();
		return G;
	}

	struct FEntry
	{
		int32 Index = 0;
		EStratum Stratum = EStratum::Corners;
		FString History;
		FEvoGenome Genome;
		FEvoPhenotype Phenotype;
		FEvoUpkeep Upkeep;
		TArray<FName> Forms;
		TArray<FString> Errors;
		int32 Beads = 0;
		float FootGap = 0.f, FootDepth = 0.f;
		/** Share of the dry cells of the world where it gains energy without harm, and the best balance found (energy/s). */
		float HomeShare = 0.f, BestBalance = 0.f;
		FString Refusal;
	};

	/** Cases kept to be looked at (evo.GalleryStage). */
	struct FShow { FString Title; int32 Index = 0; FEvoGenome Genome; };
	static TArray<FShow> Shows;

	/** A refusal by biology is a valid result, documented: no place of this world feeds or suits the body. */
	static void Judge(const UEvoSimulationSubsystem& Sim, FEntry& E)
	{
		int32 Dry = 0, Homes = 0, Safe = 0;
		E.BestBalance = -UE_BIG_NUMBER;
		for (int32 Cell = 0; Cell < Sim.GetNumCells(); ++Cell)
		{
			const FEvoHabitatPerformance P = Sim.EvaluatePerformance(E.Phenotype, 0, Cell);
			if (!P.bWalkable) { continue; }
			++Dry;
			Safe += P.HealthDamage <= 0.f;
			Homes += P.bViable;
			E.BestBalance = FMath::Max(E.BestBalance, P.EnergyBalance);
		}
		E.HomeShare = Dry > 0 ? static_cast<float>(Homes) / Dry : 0.f;
		if (Homes > 0) { return; }
		E.Refusal = Safe == 0 ? TEXT("no comfortable climate") : E.BestBalance <= 0.f ? TEXT("burns more than the ground feeds") : TEXT("food only where the climate harms it");
	}

	static bool CheckNumbers(const UEvoGenomeConfig& Config, FEntry& E)
	{
		for (const TConstArrayView<FName> Names : { TConstArrayView<FName>(EvoBody::GetBodyPlanNames()), EvoBody::GetPhysiologyNames() })
		{
			for (const FName Name : Names)
			{
				float Value = 0.f;
				EvoBody::Read(Name, Config, E.Genome, E.Phenotype, Value);
				if (!FMath::IsFinite(Value) || FMath::Abs(Value) > 1.0e6f) { E.Errors.Add(Name.ToString() + TEXT(" not finite")); }
			}
		}
		const FEvoPhenotype& P = E.Phenotype;
		if (P.BodyMass <= 0.f || P.BaseBurn <= 0.f || P.MaxEnergy <= 0.f || P.Speed <= 0.f || P.Lifespan <= 0.f || P.LitterSize < 1) { E.Errors.Add(TEXT("a vital number is zero or negative")); }
		if (P.Body.LegPairs > Config.Complexity.MaxAppendagePairs) { E.Errors.Add(TEXT("more pairs than the budget")); }
		return E.Errors.IsEmpty();
	}

	static FString BeadsToJson(const UEvoCreatureVisualSet& Set, const UEvoGenomeConfig& Config, const FEntry& E)
	{
		FEvoSkeletonPose Pose;
		EvoSkeleton::Build(Set.Skeleton, EvoProbe::MakeInput(Set, Config, E.Genome, E.Phenotype, EvoProbe::EAction::Rest, 0.f, true), Pose);
		FString Out = TEXT("[");
		for (const FEvoSkeletonBead& B : Pose.Beads)
		{
			// Side and top views of a box: centre, half sizes, direction of its long axis.
			const FVector X = B.Rotation.GetAxisX();
			Out += FString::Printf(TEXT("%s[%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f]"), Out.Len() > 1 ? TEXT(",") : TEXT(""), static_cast<int32>(B.Piece),
				B.Center.X, B.Center.Y, B.Center.Z, B.Extent.X, B.Extent.Y, B.Extent.Z, X.X, X.Y, X.Z);
		}
		return Out + TEXT("]");
	}

	static FString ToJson(const UEvoGenomeConfig& Config, const UEvoCreatureVisualSet& Set, const FEntry& E, bool bPose)
	{
		using EvoProbe::Json;
		FString Numbers;
		for (const TConstArrayView<FName> Names : { TConstArrayView<FName>(EvoBody::GetBodyPlanNames()), EvoBody::GetPhysiologyNames() })
		{
			for (const FName Name : Names)
			{
				float Value = 0.f;
				EvoBody::Read(Name, Config, E.Genome, E.Phenotype, Value);
				Numbers += FString::Printf(TEXT("%s%s:%.5g"), Numbers.IsEmpty() ? TEXT("") : TEXT(","), *Json(Name.ToString()), FMath::IsFinite(Value) ? Value : -1.f);
			}
		}
		FString Modules, Forms, Errors;
		for (int32 M = 0; M < Config.NumModules(); ++M) { Modules += FString::Printf(TEXT("%s%s:%d"), M ? TEXT(",") : TEXT(""), *Json(Config.Modules[M].Id.ToString()), E.Genome.GetModule(M)); }
		for (const FName Form : E.Forms) { Forms += (Forms.IsEmpty() ? TEXT("") : TEXT(",")) + Json(Form.ToString()); }
		for (const FString& Error : E.Errors) { Errors += (Errors.IsEmpty() ? TEXT("") : TEXT(",")) + Json(Error); }
		FString Out = FString::Printf(TEXT("{\"index\":%d,\"stratum\":%s,\"history\":%s,\"hue\":%.3f,\"numbers\":{%s},\"modules\":{%s},\"forms\":[%s],\"errors\":[%s],\"beads\":%d,\"footGap\":%.4f,\"footDepth\":%.4f,"),
			E.Index, *Json(StratumNames[static_cast<int32>(E.Stratum)]), *Json(E.History), E.Genome.Hue, *Numbers, *Modules, *Forms, *Errors, E.Beads, E.FootGap, E.FootDepth);
		Out += FString::Printf(TEXT("\"homeShare\":%.4f,\"bestBalance\":%.4f,\"refusal\":%s,\"upkeep\":{\"tissue\":%.4f,\"joints\":%.4f,\"organs\":%.4f,\"paid\":%.4f,\"missing\":%.4f}"),
			E.HomeShare, E.BestBalance, *Json(E.Refusal), E.Upkeep.Tissue, E.Upkeep.Joints, E.Upkeep.Organs, E.Upkeep.AlreadyPaid, E.Upkeep.Missing());
		if (bPose) { Out += TEXT(",\"pose\":") + BeadsToJson(Set, Config, E); }
		return Out + TEXT("}");
	}

	/** The pose checks themselves: a sound pose passes, poses damaged on purpose are refused. */
	static bool TestChecks(const UEvoSimulationSubsystem& Sim, const UEvoGenomeConfig& Config, const UEvoCreatureVisualSet& Set)
	{
		using namespace EvoProbe;
		const FEvoGenome Genome = Config.MakeDefaultGenome();
		const FEvoPhenotype Phenotype = Sim.ComputePhenotype(Genome, 0);
		const FEvoSkeletonInput In = MakeInput(Set, Config, Genome, Phenotype, EAction::Rest, 0.f, true);
		FEvoSkeletonPose Sound;
		EvoSkeleton::Build(Set.Skeleton, In, Sound);
		auto Errors = [&](const FEvoSkeletonPose& Pose, int32 MaxBeads)
		{
			FPoseReport Report;
			CheckPose(Set.Skeleton, In, Pose, EAction::Rest, MaxBeads, Report);
			return Report.Errors;
		};
		auto First = [](FEvoSkeletonPose& Pose, EEvoSkeletonPiece Piece) -> FEvoSkeletonBead& { return *Pose.Beads.FindByPredicate([Piece](const FEvoSkeletonBead& B) { return B.Piece == Piece; }); };
		struct FDamage { const TCHAR* Name; TFunction<void(FEvoSkeletonPose&)> Do; };
		const FVector Far(0.0, 0.0, 3.0 * In.Scale * Set.Skeleton.GirthScale);
		const FDamage Damages[] = {
			{ TEXT("a number not finite"), [&](auto& P) { First(P, EEvoSkeletonPiece::Segment).Center.X = std::numeric_limits<double>::quiet_NaN(); } },
			{ TEXT("a rotation not normalised"), [&](auto& P) { First(P, EEvoSkeletonPiece::Foot).Rotation = FQuat(1.0, 1.0, 1.0, 1.0); } },
			{ TEXT("a flat piece"), [&](auto& P) { First(P, EEvoSkeletonPiece::Limb).Extent.Y = 0.0; } },
			{ TEXT("a missing foot"), [&](auto& P) { P.Beads.RemoveAt(P.Beads.IndexOfByPredicate([](const FEvoSkeletonBead& B) { return B.Piece == EEvoSkeletonPiece::Foot; })); } },
			{ TEXT("two heads"), [&](auto& P) { const FEvoSkeletonBead Head = First(P, EEvoSkeletonPiece::Head); P.Beads.Add(Head); } },
			{ TEXT("a leg away from the trunk"), [&](auto& P) { for (FEvoSkeletonBead& B : P.Beads) { if (B.Piece == EEvoSkeletonPiece::Limb) { B.Center += Far; } } } },
			{ TEXT("a broken knee"), [&](auto& P) { int32 Limb = 0; for (FEvoSkeletonBead& B : P.Beads) { if (B.Piece == EEvoSkeletonPiece::Limb && Limb++ % 2) { B.Center += 0.5 * Far; } } } },
			{ TEXT("a head away from the neck"), [&](auto& P) { P.Head.Origin += Far; } },
			{ TEXT("a left side unlike the right"), [&](auto& P) { First(P, EEvoSkeletonPiece::Foot).Center.X += 0.1 * Far.Z; } } };
		int32 Refused = 0;
		for (const FDamage& Damage : Damages)
		{
			FEvoSkeletonPose Pose = Sound;
			Damage.Do(Pose);
			const bool bRefused = !Errors(Pose, Config.Complexity.MaxBeadsNear).IsEmpty();
			Refused += bRefused;
			if (!bRefused) { UE_LOG(LogEvolution, Warning, TEXT("  pose check: %s was accepted"), Damage.Name); }
		}
		const int32 Total = UE_ARRAY_COUNT(Damages) + 1;
		Refused += !Errors(Sound, Sound.Beads.Num() - 1).IsEmpty();
		const bool bSound = Errors(Sound, Config.Complexity.MaxBeadsNear).IsEmpty();
		UE_LOG(LogEvolution, Display, TEXT("  pose checks: %d / %d damaged poses refused, the sound one %s"), Refused, Total, bSound ? TEXT("accepted") : TEXT("REFUSED"));
		return Refused == Total && bSound;
	}

	static void Extremes(const TArray<FString>& Args, UWorld* World)
	{
		const auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		const UEvoFormCatalog* Catalog = Config ? Config->FormCatalog.LoadSynchronous() : nullptr;
		const UEvoSpeciesArchetype* First = Sim ? Sim->GetArchetype(0) : nullptr;
		if (!Config || !Catalog || !First || !First->Visuals || !Sim->HasWorld()) { UE_LOG(LogEvolution, Display, TEXT("evo.GalleryExtremes: FAILED (no world or no form catalogue)")); return; }
		const int32 Count = Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 1000;
		const int32 Seed = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 7;
		const int32 Only = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : INDEX_NONE;
		const uint32 Before = Sim->ComputeStateChecksum();
		const double Start = FPlatformTime::Seconds();
		const bool bChecks = TestChecks(*Sim, *Config, *First->Visuals);

		TArray<FEntry> Entries;
		int32 Invalid = 0, Refused = 0, MaxBeads = 0;
		float MaxGap = 0.f, MaxDepth = 0.f;
		for (int32 I = Only == INDEX_NONE ? 0 : Only; I < (Only == INDEX_NONE ? Count : Only + 1); ++I)
		{
			FEntry& E = Entries.AddDefaulted_GetRef();
			E.Index = I;
			E.Genome = MakeGenome(*Config, Seed, I, E.Stratum, E.History);
			// Every appearance must hold together, on the body its archetype gives the genome.
			for (int32 A = Sim->GetNumArchetypes() - 1; A >= 0; --A)
			{
				const UEvoSpeciesArchetype* Archetype = Sim->GetArchetype(A);
				if (!Archetype || !Archetype->Visuals) { continue; }
				E.Phenotype = Sim->ComputePhenotype(E.Genome, A);
				CheckNumbers(*Config, E);
				const EvoProbe::FPoseReport Report = EvoProbe::CheckBody(*Archetype->Visuals, *Config, E.Genome, E.Phenotype);
				for (const FString& Error : Report.Errors) { E.Errors.AddUnique(Archetype->Id.ToString() + TEXT(": ") + Error); }
				E.Beads = FMath::Max(E.Beads, Report.Beads);
				E.FootGap = FMath::Max(E.FootGap, Report.FootGap);
				E.FootDepth = FMath::Max(E.FootDepth, Report.FootDepth);
			}
			E.Upkeep = EvoBody::ComputeUpkeep(Config->Complexity, *Config, E.Genome, E.Phenotype);
			E.Forms = EvoForms::Classify(*Catalog, *Config, { &E.Genome, &E.Phenotype });
			Judge(*Sim, E);
			Invalid += E.Errors.Num() > 0;
			Refused += !E.Refusal.IsEmpty();
			MaxBeads = FMath::Max(MaxBeads, E.Beads);
			MaxGap = FMath::Max(MaxGap, E.FootGap);
			MaxDepth = FMath::Max(MaxDepth, E.FootDepth);
			for (const FString& Error : E.Errors) { UE_LOG(LogEvolution, Warning, TEXT("  gallery %d (%s): %s  -> evo.GalleryExtremes %d %d %d"), I, StratumNames[static_cast<int32>(E.Stratum)], *Error, Count, Seed, I); }
		}

		// The bodies at both ends of what matters to see.
		Shows.Reset();
		TMap<int32, FString> Titles;
		TArray<int32> Order;
		auto Keep = [&](int32 At, const FString& Title)
		{
			if (!Titles.Contains(At)) { Order.Add(At); }
			FString& Text = Titles.FindOrAdd(At);
			Text += (Text.IsEmpty() ? TEXT("") : TEXT(", ")) + Title;
		};
		auto Extreme = [&](TFunctionRef<float(const FEntry&)> Value, const TCHAR* Least, const TCHAR* Most)
		{
			int32 Low = 0, High = 0;
			for (int32 I = 1; I < Entries.Num(); ++I)
			{
				if (Value(Entries[I]) < Value(Entries[Low])) { Low = I; }
				if (Value(Entries[I]) > Value(Entries[High])) { High = I; }
			}
			if (Least) { Keep(Low, Least); }
			if (Most) { Keep(High, Most); }
		};
		Extreme([](const FEntry& E) { return E.Phenotype.BodyMass; }, TEXT("le plus léger"), TEXT("le plus lourd"));
		Extreme([](const FEntry& E) { return E.Phenotype.Body.Stature; }, TEXT("le plus bas"), TEXT("le plus haut"));
		Extreme([](const FEntry& E) { return E.Phenotype.Body.TotalLength; }, TEXT("le plus court"), TEXT("le plus long"));
		Extreme([](const FEntry& E) { return E.Phenotype.Speed; }, TEXT("le plus lent"), TEXT("le plus rapide"));
		Extreme([](const FEntry& E) { return E.Phenotype.BaseBurn; }, TEXT("le plus sobre"), TEXT("le plus dépensier"));
		Extreme([](const FEntry& E) { return E.Upkeep.Missing(); }, nullptr, TEXT("structure la moins payée"));
		Extreme([](const FEntry& E) { return E.HomeShare; }, nullptr, TEXT("le plus à l'aise ici"));
		Extreme([](const FEntry& E) { return E.FootGap; }, nullptr, TEXT("pieds les moins posés"));
		for (const int32 At : Order) { Shows.Add({ Titles[At], Entries[At].Index, Entries[At].Genome }); }

		TMap<FName, int32> FormCounts;
		TMap<FString, int32> Refusals;
		for (const FEntry& E : Entries)
		{
			for (const FName Form : E.Forms) { ++FormCounts.FindOrAdd(Form); }
			if (!E.Refusal.IsEmpty()) { ++Refusals.FindOrAdd(E.Refusal); }
		}
		FString Forms, Reasons, Catalogue;
		for (const FEvoFormRule& Rule : Catalog->Rules)
		{
			Forms += FString::Printf(TEXT(" %s=%d"), *Rule.Id.ToString(), FormCounts.FindRef(Rule.Id));
			Catalogue += FString::Printf(TEXT("%s%s:{\"name\":%s,\"count\":%d,\"draft\":%s}"), Catalogue.IsEmpty() ? TEXT("") : TEXT(","), *EvoProbe::Json(Rule.Id.ToString()), *EvoProbe::Json(Rule.DisplayName.ToString()), FormCounts.FindRef(Rule.Id), Rule.bDraft ? TEXT("true") : TEXT("false"));
		}
		for (const TPair<FString, int32>& Reason : Refusals) { Reasons += FString::Printf(TEXT(" %s=%d;"), *Reason.Key, Reason.Value); }

		const FString Folder = FPaths::ProjectSavedDir() / TEXT("Gallery");
		if (Only == INDEX_NONE)
		{
			FString Out = FString::Printf(TEXT("{\"seed\":%d,\"count\":%d,\"worldSeed\":%d,\"forms\":{%s},\n\"shows\":["), Seed, Count, Sim->GetSeed(), *Catalogue);
			for (int32 I = 0; I < Order.Num(); ++I)
			{
				Out += FString::Printf(TEXT("%s\n{\"title\":%s,\"entry\":%s}"), I ? TEXT(",") : TEXT(""), *EvoProbe::Json(Titles[Order[I]]), *ToJson(*Config, *First->Visuals, Entries[Order[I]], true));
			}
			Out += TEXT("],\n\"entries\":[");
			for (int32 I = 0; I < Entries.Num(); ++I) { Out += (I ? TEXT(",\n") : TEXT("\n")) + ToJson(*Config, *First->Visuals, Entries[I], false); }
			Out += TEXT("]}\n");
			FFileHelper::SaveStringToFile(Out, *(Folder / TEXT("manifest.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
		else
		{
			UE_LOG(LogEvolution, Display, TEXT("  %s"), *ToJson(*Config, *First->Visuals, Entries[0], false));
		}
		const bool bUntouched = Sim->ComputeStateChecksum() == Before;
		UE_LOG(LogEvolution, Display, TEXT("evo.GalleryExtremes: %s (%d genomes, seed %d, %d looks, %d invalid, world %s) in %.1f s -> %s"), Invalid == 0 && bUntouched && bChecks ? TEXT("PASSED") : TEXT("FAILED"),
			Entries.Num(), Seed, Sim->GetNumArchetypes(), Invalid, bUntouched ? TEXT("untouched") : TEXT("CHANGED"), FPlatformTime::Seconds() - Start, *FPaths::ConvertRelativePathToFull(Folder));
		UE_LOG(LogEvolution, Display, TEXT("  pieces: %d at most (budget %d near, %d far); feet at rest up to %.1f %% of the leg above the ground, %.1f %% under it"), MaxBeads, Config->Complexity.MaxBeadsNear, Config->Complexity.MaxBeadsFar, 100.f * MaxGap, 100.f * MaxDepth);
		UE_LOG(LogEvolution, Display, TEXT("  biology (plant eater, on the ground of world %d): %d bodies without any home:%s"), Sim->GetSeed(), Refused, *Reasons);
		UE_LOG(LogEvolution, Display, TEXT("  forms:%s"), *Forms);
		UE_LOG(LogEvolution, Display, TEXT("  %d extreme cases to look at (evo.GalleryStage 0..%d)"), Shows.Num(), Shows.Num() - 1);
	}

	/** Puts an extreme body on a living adult and looks at it (disposable world). */
	static void Stage(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const int32 Wanted = Args.Num() ? FCString::Atoi(*Args[0]) : 0;
		if (!Sim || !Shows.IsValidIndex(Wanted)) { return; }
		const FEvoCreature* Model = nullptr;
		for (const FEvoCreature& C : Sim->GetCreatures())
		{
			if (!C.bAlive || C.Archetype != 0 || C.Layer != static_cast<uint8>(EEvoHabitatLayer::Ground)) { continue; }
			// In the open and away from the shore, so nothing hides the body.
			auto Cover = [Sim](const FEvoCreature& Who)
			{
				float Sum = 4.f * Sim->GetTreeCover()[Who.Cell];
				for (const int32 Near : Sim->GetGrid().GetNeighbors(Who.Cell)) { Sum += Sim->GetTreeCover()[Near] + (Sim->GetAltitudes()[Near] < 0.f ? 0.5f : 0.f); }
				return Sum;
			};
			if (!Model || Cover(C) < Cover(*Model)) { Model = &C; }
		}
		AEvoPlanet* Planet = nullptr;
		for (TActorIterator<AEvoPlanet> It(World); It; ++It) { Planet = *It; }
		if (!Model || !Planet) { return; }
		const int32 Id = Model->Id, Cell = Model->Cell;
		Sim->DevSetGenome(Id, Shows[Wanted].Genome);
		const FVector Direction = Planet->GetCellNormal(Cell);
		for (TActorIterator<AEvoSkyEnvironment> It(World); It; ++It) { It->PointSunAt((Direction + FVector(0.f, 0.f, 0.35f)).GetSafeNormal()); }
		if (AEvoPlayerController* Controller = Cast<AEvoPlayerController>(World->GetFirstPlayerController()))
		{
			if (AEvoOrbitCameraPawn* Camera = Cast<AEvoOrbitCameraPawn>(Controller->GetPawn())) { Camera->JumpTo(Direction, Args.IsValidIndex(1) ? FCString::Atof(*Args[1]) : 0.022f); }
			Controller->FollowCreature(Id);
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.GalleryStage %d: genome %d on creature %d (%s)"), Wanted, Shows[Wanted].Index, Id, *Shows[Wanted].Title);
	}

	/** Names read the body and nothing else: same world with and without them, and a history where one is needed. */
	static void TestForms(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = World ? World->GetSubsystem<UEvoSimulationSubsystem>() : nullptr;
		const UEvoGenomeConfig* Config = Sim ? Sim->GetGenomeConfig() : nullptr;
		const UEvoFormCatalog* Catalog = Config ? Config->FormCatalog.LoadSynchronous() : nullptr;
		if (!Catalog || !Sim->GetLevel()) { UE_LOG(LogEvolution, Display, TEXT("evo.TestForms: FAILED (no form catalogue)")); return; }
		bool bOK = true;
		auto Check = [&bOK](bool bCondition, const TCHAR* What) { if (!bCondition) { bOK = false; UE_LOG(LogEvolution, Warning, TEXT("  forms: %s"), What); } };
		// Legs lost then found again, against the histories that must not count.
		const int32 Legs = Config->FindModule(Config->LegsModule);
		FEvoGenome Walker = Config->MakeDefaultGenome(), Crawler = Walker;
		Walker.SetModule(Legs, 2);
		Crawler.SetModule(Legs, 0);
		const FEvoPhenotype WalkerBody = Sim->ComputePhenotype(Walker, 0), CrawlerBody = Sim->ComputePhenotype(Crawler, 0);
		const FEvoFormSubject W{ &Walker, &WalkerBody }, C{ &Crawler, &CrawlerBody };
		const FName Regained = TEXT("LegsRegained");
		if (Catalog->Find(Regained))
		{
			Check(EvoForms::Classify(*Catalog, *Config, W, { W, C }).Contains(Regained), TEXT("legs lost then found again are not recognised"));
			Check(!EvoForms::Classify(*Catalog, *Config, W, { W, W }).Contains(Regained), TEXT("legs never lost are called regained"));
			Check(!EvoForms::Classify(*Catalog, *Config, W, { C, C }).Contains(Regained), TEXT("first legs are called regained"));
			Check(!EvoForms::Classify(*Catalog, *Config, C, { W, C }).Contains(Regained), TEXT("a legless body has regained legs"));
			Check(!EvoForms::Classify(*Catalog, *Config, W).Contains(Regained), TEXT("regained legs without any history"));
		}
		for (const FEvoFormRule& Rule : Catalog->Rules) { if (Rule.bDraft) { Check(!EvoForms::Classify(*Catalog, *Config, W).Contains(Rule.Id), TEXT("a draft form applies")); } }
		int32 Named = 0;
		auto Play = [&](bool bName)
		{
			Sim->StartNewGame(Sim->GetLevel(), 8919);
			Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			for (int32 I = 0; I < 30; ++I)
			{
				Sim->RunHeadless(10.f);
				if (!bName) { continue; }
				for (const FEvoCreature& Creature : Sim->GetCreatures()) { Named += EvoForms::Classify(*Catalog, *Config, { &Creature.Genome, &Creature.Phenotype }).Num(); }
			}
			return Sim->ComputeStateChecksum();
		};
		const int32 Seed = Sim->GetSeed();
		const uint32 With = Play(true), Without = Play(false);
		Check(With == Without && Named > 0, TEXT("naming the forms changed the world"));
		Sim->StartNewGame(Sim->GetLevel(), Seed);
		UE_LOG(LogEvolution, Display, TEXT("evo.TestForms: %s (%d names given in 5 minutes, checksum %08x with, %08x without)"), bOK ? TEXT("PASSED") : TEXT("FAILED"), Named, With, Without);
	}

	static FAutoConsoleCommandWithWorldAndArgs ExtremesCommand(TEXT("evo.GalleryExtremes"), TEXT("evo.GalleryExtremes [count] [seed] [index]: random genomes turned into bodies, every pose checked, costs, viability and form names in Saved/Gallery/manifest.json (index: only that one, logged)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Extremes));
	static FAutoConsoleCommandWithWorldAndArgs StageCommand(TEXT("evo.GalleryStage"), TEXT("evo.GalleryStage <case> [altitude]: gives an extreme body of the last gallery to a living adult and follows it (disposable world)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Stage));
	static FAutoConsoleCommandWithWorldAndArgs FormsCommand(TEXT("evo.TestForms"), TEXT("evo.TestForms: form names change nothing in the world, and regained legs need a real history"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TestForms));
}
#endif
