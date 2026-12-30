// Evolution — saves of every former version, and genomes found again by name when the genes have moved.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoSettings.h"
#include "Genetics/EvoGenomeConfig.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Save/EvoPlanets.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Simulation/EvoSimulation.h"
#include "Tests/EvoTestCompare.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FEvoMigrationSpec, "Evolution.Sauvegardes.AnciennesVersions", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;

	/** The witness saves are in the repository, not in a delivered game. */
	static FString GetWitness(int32 Version) { return FPaths::ProjectDir() / FString::Printf(TEXT("Tools/Fixtures/Saves/EvoV%d.sav"), Version); }

	UEvoSaveGame* Open(int32 Version)
	{
		TArray<uint8> Bytes;
		if (!TestTrue(FString::Printf(TEXT("Le témoin %s se lit"), *GetWitness(Version)), FFileHelper::LoadFileToArray(Bytes, *GetWitness(Version)))) { return nullptr; }
		UEvoSaveGame* Save = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
		return TestNotNull(TEXT("Contenu du témoin"), Save) ? Save : nullptr;
	}

	/** Each value of a genome with the name of its gene. */
	static TMap<FName, float> ReadByName(const FEvoGenome& Genome, TConstArrayView<FName> Layout)
	{
		TMap<FName, float> Out;
		for (int32 G = 0; G < Layout.Num() && G < EvoMaxGenes; ++G) { Out.Add(Layout[G], Genome.Genes[G]); }
		return Out;
	}
	void ExpectGenome(const FString& Whose, const FEvoGenome& Before, TConstArrayView<FName> LayoutBefore, const FEvoGenome& After, TConstArrayView<FName> LayoutAfter)
	{
		const TMap<FName, float> Old = ReadByName(Before, LayoutBefore), New = ReadByName(After, LayoutAfter);
		for (const TPair<FName, float>& Gene : Old)
		{
			const float* Found = New.Find(Gene.Key);
			if (!Found || !FMath::IsNearlyEqual(*Found, Gene.Value, 1e-4f))
			{
				AddError(FString::Printf(TEXT("%s, gène %s : attendu %.4f, obtenu %s"), *Whose, *Gene.Key.ToString(), Gene.Value, Found ? *FString::Printf(TEXT("%.4f"), *Found) : TEXT("rien")));
				return;
			}
		}
	}
END_DEFINE_SPEC(FEvoMigrationSpec)

void FEvoMigrationSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
	});

	for (int32 Version = 2; Version < FEvoSimulationSnapshot::CurrentVersion; ++Version)
	{
		It(FString::Printf(TEXT("Une partie en version %02d s'ouvre, vit, puis se relit dans la version courante"), Version), [this, Version]()
		{
			const TStrongObjectPtr<UEvoSaveGame> Old(Open(Version));
			if (!Old) { return; }
			TestEqual(TEXT("Version écrite dans le témoin"), Old->Simulation.Version, Version);
			EEvoReadResult Result = EEvoReadResult::Missing;
			if (!TestTrue(TEXT("Le jeu accepte le témoin"), Game->Saves().Check(Old.Get(), Result))) { return; }
			if (!TestTrue(TEXT("Le monde est remis en place"), Game->Saves().Restore(Game->GetWorld(), *Old))) { return; }
			TestEqual(TEXT("Graine"), Game->Simulation().GetSeed(), Old->Simulation.Seed);
			TestEqual(TEXT("Animaux vivants"), Game->Simulation().GetTotalPopulation(), Old->Simulation.Creatures.Num());
			TestEqual(TEXT("Espèces connues"), Game->Simulation().GetAllSpecies().Num(), Old->Simulation.Species.Num());
			const float Before = Game->Simulation().GetSimTime();
			TestNearlyEqual(TEXT("Heure du monde"), Before, static_cast<float>(Old->Simulation.SimTime), 0.01f);

			Game->Simulation().RunFor(20.f);
			TestNearlyEqual(TEXT("Le temps avance"), Game->Simulation().GetSimTime(), Before + 20.f, 0.2f);
			const TStrongObjectPtr<UEvoSaveGame> Now(EvoTest::WriteAndRead(*Game));
			if (!TestNotNull(TEXT("Partie écrite dans la version courante"), Now.Get())) { return; }
			TestEqual(TEXT("Version écrite"), Now->Simulation.Version, FEvoSimulationSnapshot::CurrentVersion);
			if (!TestTrue(TEXT("La partie convertie est remise en place"), Game->Saves().Restore(Game->GetWorld(), *Now))) { return; }
			const TStrongObjectPtr<UEvoSaveGame> Again(EvoTest::WriteAndRead(*Game));
			TestEqual(TEXT("Différence après une seconde lecture"), EvoTest::FindDifference(*Now, *Again, EvoTest::EPart::Life), FString());
		});
	}

	It(TEXT("Quand l'ordre des gènes change, le vivant, l'ancêtre et les témoins historiques gardent leurs caractères"), [this]()
	{
		// A save with witnesses of body forms and of changes of structure, made long before this test.
		const TStrongObjectPtr<UEvoSaveGame> Old(Open(18));
		if (!Old || !TestTrue(TEXT("Le témoin a des changements de forme et des jalons"), !Old->Simulation.Life.BodyChanges.IsEmpty() && !Old->Simulation.Life.Milestones.IsEmpty())) { return; }

		// The genes in another order, and one more than before.
		UEvoProjectSettings* Settings = GetMutableDefault<UEvoProjectSettings>();
		const TGuardValue<TSoftObjectPtr<UEvoGenomeConfig>> KeepConfig(Settings->GenomeConfig, Settings->GenomeConfig);
		const TStrongObjectPtr<UEvoGenomeConfig> Other(DuplicateObject<UEvoGenomeConfig>(UEvoProjectSettings::LoadRequired(Settings->GenomeConfig), GetTransientPackage()));
		Other->Genes.Swap(Other->FindGene(TEXT("Size")), Other->FindGene(TEXT("Vision")));
		FEvoGeneDefinition Added = Other->Genes[0];
		Added.Id = TEXT("GeneOfTomorrow");
		Added.DefaultValue = 0.25f;
		Other->Genes.Insert(Added, 3);
		Settings->GenomeConfig = Other.Get();

		const TArray<FName>& Before = Old->Simulation.GeneLayout;
		auto Compare = [&](const UEvoSaveGame& New, const TCHAR* When)
		{
			const FEvoSimulationSnapshot &A = Old->Simulation, &B = New.Simulation;
			if (!TestEqual(FString::Printf(TEXT("%s, gène ajouté"), When), B.GeneLayout.IndexOfByKey(FName(TEXT("GeneOfTomorrow"))), 3)) { return; }
			for (int32 I = 0; I < A.Creatures.Num(); ++I) { ExpectGenome(FString::Printf(TEXT("%s, animal %d"), When, A.Creatures[I].Id), A.Creatures[I].Genome, Before, B.Creatures[I].Genome, B.GeneLayout); }
			for (int32 I = 0; I < A.Species.Num(); ++I) { ExpectGenome(FString::Printf(TEXT("%s, fondateur de l'espèce %d"), When, I), A.Species[I].FounderGenome, Before, B.Species[I].FounderGenome, B.GeneLayout); }
			TestEqual(TEXT("Changements de forme gardés"), B.Life.BodyChanges.Num(), A.Life.BodyChanges.Num());
			for (int32 I = 0; I < A.Life.BodyChanges.Num(); ++I) { ExpectGenome(FString::Printf(TEXT("%s, changement de forme %d"), When, I), A.Life.BodyChanges[I].Genome, Before, B.Life.BodyChanges[I].Genome, B.GeneLayout); }
			TestEqual(TEXT("Jalons gardés"), B.Life.Milestones.Num(), A.Life.Milestones.Num());
			for (int32 I = 0; I < A.Life.Milestones.Num(); ++I) { ExpectGenome(FString::Printf(TEXT("%s, jalon %s"), When, *A.Life.Milestones[I].Id.ToString()), A.Life.Milestones[I].Genome, Before, B.Life.Milestones[I].Genome, B.GeneLayout); }
		};
		if (!TestTrue(TEXT("Le monde est remis en place"), Game->Saves().Restore(Game->GetWorld(), *Old))) { return; }
		const TStrongObjectPtr<UEvoSaveGame> Converted(EvoTest::WriteAndRead(*Game));
		Compare(*Converted, TEXT("À l'ouverture"));
		if (!TestTrue(TEXT("Le monde converti est remis en place"), Game->Saves().Restore(Game->GetWorld(), *Converted))) { return; }
		const TStrongObjectPtr<UEvoSaveGame> Again(EvoTest::WriteAndRead(*Game));
		Compare(*Again, TEXT("À la seconde ouverture"));
		// The world must not outlive the settings it was opened with.
		Game.Reset();
	});

	AfterEach([this]()
	{
		Game.Reset();
		Profile.Reset();
	});
}

#endif
