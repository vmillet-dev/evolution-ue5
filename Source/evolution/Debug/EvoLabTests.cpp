// Evolution — paired releases, temporary interventions and observation-only tools.
#include "Core/EvoPlayerController.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Narrative/EvoJournalSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Narrative/EvoDirectorSubsystem.h"
#include "Objectives/EvoLevelDefinition.h"
#include "Objectives/EvoObjective.h"
#include "Objectives/EvoObjectiveSubsystem.h"
#include "Planet/EvoHexGrid.h"
#include "Powers/EvoPowerDefinition.h"
#include "Powers/EvoPowerSubsystem.h"
#include "Simulation/EvoSimulationSubsystem.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoHeatmapPanelWidget.h"

#if !UE_BUILD_SHIPPING
namespace EvoLabTests
{
	static void Run(const TArray<FString>& Args, UWorld* World)
	{
		auto* Sim = UEvoSimulationSubsystem::Get(World);
		auto* Powers = UEvoPowerSubsystem::Get(World);
		auto* Director = UEvoDirectorSubsystem::Get(World);
		auto* Objectives = UEvoObjectiveSubsystem::Get(World);
		if (!Sim || !Sim->HasWorld() || !Powers || !Director || !Objectives) { return; }
		bool bSuccess = true;
		auto Check = [&](bool bOk, const TCHAR* Label)
		{
			bSuccess &= bOk;
			UE_LOG(LogEvolution, Display, TEXT("Lab %s: %s"), Label, bOk ? TEXT("PASS") : TEXT("FAILED"));
		};
		const FString Stage = Args.IsEmpty() ? TEXT("start") : Args[0];
		auto* Level = Sim->GetLevel();
		FEvoPopulationComparison Pair;
		if (Stage == TEXT("bookmarks"))
		{
			auto* Controller = Cast<AEvoPlayerController>(World->GetFirstPlayerController());
			auto* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
			auto* Journal = Hud ? Cast<UUserWidget>(Hud->GetWidgetFromName(TEXT("Journal"))) : nullptr;
			auto* Filter = Journal ? Cast<UButton>(Journal->GetWidgetFromName(TEXT("FilterButton"))) : nullptr;
			auto* Entries = Journal ? Cast<UScrollBox>(Journal->GetWidgetFromName(TEXT("EntryList"))) : nullptr;
			const auto* Meal = Sim->GetEvents().FindByPredicate([](const FEvoEvent& Event) { return Event.Type == EEvoEventType::NewFood; });
			Check(Sim->GetTimeSpeed() == EEvoTimeSpeed::VeryFast, TEXT("no forced pause at x100"));
			if (Filter) { Filter->OnClicked.Broadcast(); }
			bool bFound = false;
			if (Meal && Entries)
			{
				const FText Expected = UEvoJournalSubsystem::DescribeSimulationEvent(*Sim, *Meal);
				for (UWidget* Entry : Entries->GetAllChildren())
				{
					auto* Row = Cast<UUserWidget>(Entry);
					auto* Message = Row ? Cast<UTextBlock>(Row->GetWidgetFromName(TEXT("MessageText"))) : nullptr;
					auto* Go = Row ? Cast<UButton>(Row->GetWidgetFromName(TEXT("GoButton"))) : nullptr;
					if (Go && Go->IsVisible() && Message && Message->GetText().EqualTo(Expected))
					{
						Go->OnClicked.Broadcast();
						bFound = Controller->GetInspectedSpecies() == Meal->GetSpecies(EEvoEventRole::Subject);
						break;
					}
				}
			}
			Check(bFound, TEXT("meal visible and selectable in filtered journal"));
		}
		else if (Stage == TEXT("shores"))
		{
			// Same two sites and founders, once as a control, then with moisture as the only intervention.
			Sim->StartNewGame(Level, 64352);
			Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			Objectives->StartLevel(Level);
			Powers->InitializeForLevel(Level);
			const int32 A = Sim->GetCreatures()[0].Cell;
			int32 B = INDEX_NONE;
			float Best = MAX_flt;
			for (int32 Cell = 0; Cell < Sim->GetNumCells(); ++Cell)
			{
				if (!Sim->IsCellLayerOpen(Cell, 0) || (Sim->GetGrid().GetCellCenter(A) | Sim->GetGrid().GetCellCenter(Cell)) > 0.6f) { continue; }
				const float Difference = FMath::Abs(Sim->GetTemperatures()[Cell] - Sim->GetTemperatures()[A])
					+ 100.f * FMath::Abs(Sim->GetHumidities()[Cell] - Sim->GetHumidities()[A])
					+ FMath::Abs(Sim->GetBiomass()[Cell] - Sim->GetBiomass()[A]);
				if (Difference < Best) { B = Cell; Best = Difference; }
			}
			if (B == INDEX_NONE || Powers->GetAvailablePowers().Num() < 20) { Check(false, TEXT("shores unavailable")); return; }
			Sim->ReleasePair(0, A, B, 10);
			FEvoSimulationSnapshot Start;
			Sim->CaptureSnapshot(Start);
			float Baseline = 0.f;
			for (int32 Trial = 0; Trial < 2; ++Trial)
			{
				Sim->RestoreSnapshot(Level, Start);
				Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
				if (Trial)
				{
					FText Error;
					Check(Powers->ExecutePower(Powers->GetAvailablePowers()[17], A, Error), TEXT("water one shore"));
				}
				Sim->RunHeadless(120.f);
				Check(Sim->ComparePopulations(0, Pair), TEXT("shore comparison"));
				const float Moisture = Sim->GetHumidities()[A];
				if (!Trial) { Baseline = Moisture; }
				else { Check(Moisture > Baseline + 0.05f, TEXT("wet shore vs control")); }
				UE_LOG(LogEvolution, Display, TEXT("Lab shores trial %d at 120 s: cells %d/%d moisture %.3f/%.3f trees %.3f/%.3f grass %.1f/%.1f living %d/%d births %d/%d"),
					Trial, A, B, Moisture, Sim->GetHumidities()[B], Sim->GetTreeCover()[A], Sim->GetTreeCover()[B],
					Sim->GetBiomass()[A], Sim->GetBiomass()[B], Pair.A.Count, Pair.B.Count, Pair.A.History.Births, Pair.B.History.Births);
			}
			if (auto* C = Cast<AEvoPlayerController>(World->GetFirstPlayerController()); C && C->GetHUDWidget())
			{
				C->ClearPower();
				C->GetHUDWidget()->ShowComparison(0);
			}
		}
		else if (Stage == TEXT("cold"))
		{
			// Controlled cases on a test world. Adult introductions and warm maturation do not count.
			Sim->StartNewGame(Level, 64352);
			Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			FEvoSimulationSnapshot Data;
			Sim->CaptureSnapshot(Data);
			Data.SimTime = 120.f;
			for (auto& C : Data.Creatures)
			{
				Data.Temperature[C.Cell] = -10.f;
				C.Age = 40.f;
				C.Ecology.BirthTemperature = -10.f;
				C.Ecology.MaturityTemperature = -10.f;
				C.Ecology.BornAt = 60.f;
			}
			Sim->RestoreSnapshot(Level, Data);
			Objectives->StartLevel(Level, 1, 30.f);
			Check(!Objectives->IsLevelComplete() && Objectives->GetCurrentProgress() == 0.f, TEXT("cold founders excluded"));
			for (auto& C : Data.Creatures) { C.ParentId = 10000; C.Ecology.MaturityTemperature = -9.f; }
			Sim->RestoreSnapshot(Level, Data);
			Objectives->StartLevel(Level, 1, 30.f);
			Check(!Objectives->IsLevelComplete(), TEXT("warm maturation excluded"));
			for (auto& C : Data.Creatures) { C.Ecology.MaturityTemperature = -10.f; }
			Sim->RestoreSnapshot(Level, Data);
			Objectives->StartLevel(Level, 1);
			Check(!Objectives->IsLevelComplete(), TEXT("no instant second objective"));
			Objectives->StartLevel(Level, 1, 30.f);
			Check(Objectives->IsLevelComplete(), TEXT("cold natives"));
		}
		else if (Stage == TEXT("start"))
		{
			Sim->StartNewGame(Level, 64352);
			Sim->SetTimeSpeed(EEvoTimeSpeed::Paused);
			Powers->InitializeForLevel(Level);
			Objectives->StartLevel(Level);
			const auto& Available = Powers->GetAvailablePowers();
			if (Available.Num() < 20 || Sim->GetCreatures().IsEmpty())
			{
				Check(false, TEXT("missing assets"));
				return;
			}
			auto Use = [&](int32 Slot, int32 Cell)
			{
				FText Reason;
				Powers->AddEnergy(Available[Slot-1]->Cost);
				Check(Powers->ExecutePower(Available[Slot-1], Cell, Reason), *Available[Slot-1]->GetName());
			};
			const int32 A = Sim->GetCreatures()[0].Cell;
			int32 B = INDEX_NONE;
			float Best = -1.f;
			for (int32 Cell = 0; Cell < Sim->GetNumCells(); ++Cell)
			{
				if ((Sim->GetGrid().GetCellCenter(A) | Sim->GetGrid().GetCellCenter(Cell)) > 0.6f || !Sim->IsCellLayerOpen(Cell, 0)) { continue; }
				const float Score = Sim->GetBiomass()[Cell] + (Sim->GetLandId(A) != Sim->GetLandId(Cell) ? 100.f : 0.f);
				if (Score > Best) { B = Cell; Best = Score; }
			}
			if (B == INDEX_NONE) { Check(false, TEXT("second coast")); return; }
			UE_LOG(LogEvolution, Display, TEXT("Lab sites %d %d, lands %d %d"), A, B, Sim->GetLandId(A), Sim->GetLandId(B));
			Powers->FirstSite = A;
			Powers->ReleaseSpecies = 0;
			FText Error;
			const float Initial = Powers->GetEnergy();
			Check(!Powers->ExecutePower(Available[19], A, Error) && Powers->GetEnergy() == Initial, TEXT("invalid release free"));
			Use(20, B);
			Check(Sim->ComparePopulations(0, Pair) && Pair.A.Count == 10 && Pair.B.Count == 10 && Pair.Divergence == 0.f, TEXT("matched founders"));
			const float Before = Sim->GetTargetTemperature(A);
			Use(16, A);
			Check(Sim->GetTargetTemperature(A) < Before - 15.f, TEXT("glaciation"));
			Use(17, B);
			Check(Sim->HasCanopy(B), TEXT("forest"));
			Use(18, A);
			Use(14, A);
			Check(Sim->IsCellNight(A), TEXT("eclipse"));
			Use(15, B);
			Check(Sim->HuntingOpportunity(B) == 0.f, TEXT("sanctuary"));
			// The gesture itself is told in the chronicle: only the genomes must not move.
			auto Genomes = [Sim]()
			{
				uint32 Hash = 0;
				for (const FEvoCreature& C : Sim->GetCreatures())
				{
					Hash = FCrc::MemCrc32(C.Genome.Genes, sizeof(C.Genome.Genes), Hash);
					Hash = FCrc::MemCrc32(C.Genome.Latent, sizeof(C.Genome.Latent), Hash);
					Hash = FCrc::MemCrc32(C.Genome.Modules, sizeof(C.Genome.Modules), Hash);
				}
				return Hash;
			};
			const uint32 Unblessed = Genomes();
			Use(19, A);
			Check(Sim->GetBlessingsGranted() == 1 && Genomes() == Unblessed, TEXT("no genome edits"));
			Check(Sim->GetCreatures().ContainsByPredicate([Sim](const FEvoCreature& C) { return Sim->GetBlessingFactor(C) < 1.f; }), TEXT("selection on existing variation"));
			Sim->RunHeadless(65.f);
			const uint32 BeforeReading = Sim->ComputeStateChecksum();
			Director->Analyse();
			Check(!Director->GetActiveChallenges().IsEmpty() && Director->GetSignalCount() > 0, TEXT("contextual challenges"));
			for (auto Mode : {EEvoHeatmapSource::Potential, EEvoHeatmapSource::Refuges, EEvoHeatmapSource::Famine})
			{
				auto Values = Sim->GetEcologyMap(Mode);
				Check(Values.Num() == Sim->GetNumCells() && !Values.ContainsByPredicate([](float V){ return !(V >= 0.f && V <= 1.f); }), TEXT("map range"));
			}
			Check(BeforeReading == Sim->ComputeStateChecksum(), TEXT("read-only director and maps"));
			Check(Sim->GetEvents().ContainsByPredicate([](const FEvoEvent& E)
			{
				return E.Type == EEvoEventType::NewFood && E.Importance == EEvoEventImportance::Notable && E.Context.Cell != INDEX_NONE;
			}), TEXT("meal bookmark"));
		}
		else if (Stage == TEXT("end"))
		{
			Check(Sim->GetExperimentZones().IsEmpty() && Sim->GetBlessings().IsEmpty() && Sim->GetBlessingsGranted() == 1, TEXT("effects expired"));
		}
		else
		{
			Check(Sim->GetExperimentZones().Num() == 4 && Sim->GetBlessings().Num() == 1 && Sim->GetBlessingsGranted() == 1, TEXT("restored effects"));
			Check(!Director->GetActiveChallenges().IsEmpty(), TEXT("restored challenges"));
			Check(Sim->ComparePopulations(0, Pair), TEXT("restored pair"));
			for (const auto* Group : { &Pair.A, &Pair.B })
			{
				const auto& H = Group->History;
				UE_LOG(LogEvolution, Display, TEXT("Lab %s: %d alive, %d founders left, %d births, %d deaths, %d foods"),
					*Group->Place.ToString(), Group->Count, Group->SurvivingFounders, H.Births, H.Deaths, H.Meals.Num());
				Check(Group->Count == H.Founders + H.Births - H.Deaths && !H.Meals.IsEmpty(), TEXT("colony records"));
			}
			if (auto* C = Cast<AEvoPlayerController>(World->GetFirstPlayerController()); C && C->GetHUDWidget())
			{
				C->GetHUDWidget()->ShowComparison(0);
			}
		}
		UE_LOG(LogEvolution, Display, TEXT("evo.TestLab %s: %s"), *Stage, bSuccess ? TEXT("PASSED") : TEXT("FAILED"));
	}

	static FAutoConsoleCommandWithWorldAndArgs UICommand(TEXT("evo.TestUI"), TEXT("evo.TestUI cell|clear|long|pause|aim [cell]|noaim|tool <asset>|sea <level>|<HUD button name>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			auto* Controller = World ? Cast<AEvoPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Hud = Controller ? Controller->GetHUDWidget() : nullptr;
			auto* Sim = UEvoSimulationSubsystem::Get(World);
			if (!Hud || !Sim || Args.IsEmpty()) { return; }
			auto* Maps = Cast<UEvoHeatmapPanelWidget>(Hud->GetWidgetFromName(TEXT("HeatmapPanel")));
			if (Args[0] == TEXT("long"))
			{
				Sim->RenameSpecies(0, FText::AsCultureInvariant(TEXT("Pimulis sylvestris des hautes terres boréales")));
				Controller->SetInspectedSpecies(0);
			}
			else if (Args[0] == TEXT("ObserveButton") || Args[0] == TEXT("GenesButton") || Args[0] == TEXT("NeedsButton"))
			{
				auto* Panel = Cast<UUserWidget>(Hud->GetWidgetFromName(Args[0] == TEXT("ObserveButton") ? TEXT("PowerBar") : TEXT("Inspector")));
				auto* Button = Panel ? Cast<UButton>(Panel->GetWidgetFromName(*Args[0])) : nullptr;
				if (Button) { Button->OnClicked.Broadcast(); }
				else { UE_LOG(LogEvolution, Error, TEXT("Missing button %s"), *Args[0]); }
			}
			else if (Args[0] == TEXT("pause")) { Controller->TogglePauseMenu(); }
			else if (Args[0] == TEXT("aim"))
			{
				// Hovers the shore nearest to the herd, as the mouse would: the stakes of the active tool show up.
				int32 Cell = Sim->GetCreatures().Num() ? Sim->GetCreatures()[0].Cell : 0;
				if (Args.IsValidIndex(1)) { Cell = FCString::Atoi(*Args[1]); }
				Controller->SetTestCell(Cell);
				Controller->FocusCell(Cell);
			}
			else if (Args[0] == TEXT("noaim")) { Controller->SetTestCell(INDEX_NONE); }
			else if (Args[0] == TEXT("tool") && Args.IsValidIndex(1))
			{
				const auto* Powers = UEvoPowerSubsystem::Get(World);
				Controller->ClearPower();
				for (int32 I = 0; I < Powers->GetAvailablePowers().Num(); ++I)
				{
					if (Powers->GetToolKey(I).Contains(Args[1])) { Controller->SelectPower(I); break; }
				}
			}
			else if (Args[0] == TEXT("sea") && Args.IsValidIndex(1)) { UEvoPowerSubsystem::Get(World)->SetSeaTarget(FCString::Atof(*Args[1])); }
			else if (Maps && Args[0] == TEXT("clear")) { Maps->PreviewCell = INDEX_NONE; }
			else if (Maps && Args[0] == TEXT("cell"))
			{
				Maps->PreviewCell = Sim->GetCreatures().Num() ? Sim->GetCreatures()[0].Cell : 0;
				for (int32 I = 0; I < Sim->GetNumCells(); ++I)
				{
					if (Sim->FindZoneAt(I) && Sim->GetBiomass()[I] > 0) { Maps->PreviewCell = I; break; }
				}
			}
			else if (auto* Button = Cast<UButton>(Hud->GetWidgetFromName(*Args[0]))) { Button->OnClicked.Broadcast(); }
			else { UE_LOG(LogEvolution, Error, TEXT("Unknown UI action %s"), *Args[0]); }
		}));

	static FAutoConsoleCommandWithWorldAndArgs Command(TEXT("evo.TestLab"), TEXT("evo.TestLab start|load|end|cold|shores|bookmarks (restarts the test world)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
