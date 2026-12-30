// Evolution — a keeping that goes wrong: the game dies, the disk is full, a file is damaged. The last whole moment is always there, and the player is told.

#include "Tests/EvoTestGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/EvoProfile.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Save/EvoMomentFile.h"
#include "Save/EvoPack.h"
#include "Save/EvoPlanetFace.h"
#include "Save/EvoPlanetSubsystem.h"
#include "Save/EvoSaveGame.h"
#include "Save/EvoSaveSubsystem.h"
#include "Save/EvoStore.h"
#include "Simulation/EvoSimulation.h"
#include "UObject/UObjectGlobals.h"

BEGIN_DEFINE_SPEC(FEvoDiskSpec, "Evolution.Sauvegardes.Disque", EvoTest::Quick)
	TUniquePtr<FEvoTestProfile> Profile;
	TUniquePtr<FEvoTestGame> Game;
	/** The planet on the screen, once kept. */
	uint32 Id = 0;

	UEvoSimulation& Sim() const { return Game->Simulation(); }
	UEvoPlanetSubsystem& Planets() const { return Game->Planets(); }
	/** The game stops there, whatever it had not written, and starts again on a disk that writes. */
	void Launch()
	{
		Game.Reset();
		Mend();
		Game = MakeUnique<FEvoTestGame>();
	}
	bool Keep(EEvoMomentKind Kind = EEvoMomentKind::Auto) { return Planets().KeepNow(Game->GetWorld(), Kind); }
	const FEvoMomentCard& GetNewest() const { return *Planets().Find(Id)->GetNewest(); }

	/** From that many bytes on, this step fails that way. */
	static void Break(EEvoDiskStep Step, EEvoDiskFault How, int64 From = 0)
	{
		EvoStore::Fault = [Step, How, From](EEvoDiskStep At, const FString&, int64 Bytes) { return At == Step && Bytes >= From ? How : EEvoDiskFault::None; };
	}
	static void Mend() { EvoStore::Fault = nullptr; }

	/** The world of a moment, put on the planet: its checksum (0: it could not be read). */
	uint32 Load(uint32 Planet, int32 Number)
	{
		EEvoReadResult Result = EEvoReadResult::Missing;
		const UEvoSaveGame* Save = Planets().Open(Planet, Number, Result);
		return Save && Game->Saves().Restore(Game->GetWorld(), *Save) ? Sim().ComputeStateChecksum() : 0;
	}
	/** Every moment has its file, every file its moment, no draft anywhere. */
	void ExpectTidy(const FString& When)
	{
		int32 Moments = 0, Missing = 0;
		for (const bool bTrashed : { false, true })
		{
			for (const FEvoPlanetEntry* P : Planets().GetPlanets(bTrashed)) { for (const FEvoMomentCard& M : P->Moments) { ++Moments; Missing += !IFileManager::Get().FileExists(*Planets().GetPath(P->Id, M.Number)); } }
		}
		TArray<FString> Files, Drafts;
		IFileManager::Get().FindFilesRecursive(Files, *Planets().GetRoot(), TEXT("*.evo"), true, false);
		IFileManager::Get().FindFilesRecursive(Drafts, *Planets().GetRoot(), TEXT("*.tmp"), true, false);
		const int32 Worlds = Files.FilterByPredicate([](const FString& F) { return !FPaths::GetCleanFilename(F).StartsWith(TEXT("index_")) && !FPaths::GetCleanFilename(F).StartsWith(TEXT("records")); }).Num();
		TestEqual(When + TEXT(" : moments sans fichier"), Missing, 0);
		TestEqual(When + TEXT(" : fichiers, contre les moments de la liste"), Worlds, Moments);
		TestEqual(When + TEXT(" : brouillons laissés"), Drafts.Num(), 0);
	}
	EEvoReadResult Read(uint32 Planet, int32 Number) const
	{
		EEvoReadResult Result = EEvoReadResult::Read;
		return Planets().Open(Planet, Number, Result) ? EEvoReadResult::Read : Result;
	}
END_DEFINE_SPEC(FEvoDiskSpec)

void FEvoDiskSpec::Define()
{
	BeforeEach([this]()
	{
		Profile = MakeUnique<FEvoTestProfile>();
		Game = MakeUnique<FEvoTestGame>();
		Game->Start(EvoTest::Sandbox, 1000);
		Sim().RunFor(20.f);
		Id = TestTrue(TEXT("Le premier moment est gardé"), Keep(EEvoMomentKind::Kept)) ? Planets().GetCurrent()->Id : 0;
		// The list is refused on purpose here and there: the game says so in its log too.
		AddExpectedMessage(TEXT("the list could not be written"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
		AddExpectedMessage(TEXT("records could not be written"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
	});

	Describe(TEXT("Le jeu meurt pendant qu'il garde un moment"), [this]()
	{
		struct FStep { EEvoDiskStep Step; const TCHAR* Name; };
		static const FStep Steps[] = { { EEvoDiskStep::Open, TEXT("à l'ouverture du fichier") }, { EEvoDiskStep::Write, TEXT("à l'écriture") }, { EEvoDiskStep::Flush, TEXT("en vidant la mémoire du système") },
			{ EEvoDiskStep::Check, TEXT("à la relecture") }, { EEvoDiskStep::Rename, TEXT("au moment de donner son nom") }, { EEvoDiskStep::Index, TEXT("à l'écriture de la liste") }, { EEvoDiskStep::Remove, TEXT("en retirant un ancien moment") } };
		for (const FStep& One : Steps)
		{
			It(FString::Printf(TEXT("%s : au lancement suivant, le dernier moment entier est là"), One.Name), [this, One]()
			{
				// Enough of them for one to leave at the next keeping: the last step is met too.
				for (int32 I = 0; I < 3; ++I) { Sim().RunFor(1.f); Keep(); }
				const uint32 Good = Sim().ComputeStateChecksum();
				const int32 Last = GetNewest().Number;
				Sim().RunFor(3.f);
				const uint32 Next = Sim().ComputeStateChecksum();
				Break(One.Step, EEvoDiskFault::Stop);
				Planets().Keep(Game->GetWorld(), EEvoMomentKind::Auto);
				Planets().Settle();
				TestTrue(TEXT("Le jeu est bien mort à cette étape"), EvoStore::IsDead());
				Mend();
				Planets().Reopen();
				ExpectTidy(TEXT("Au lancement suivant"));
				if (!TestNotNull(TEXT("La planète"), Planets().Find(Id))) { return; }
				// Once it has its name the file is whole: it is found again, even if the list never knew it.
				const bool bWritten = One.Step > EEvoDiskStep::Rename;
				TestEqual(TEXT("Un nouveau moment est là"), GetNewest().Number != Last, bWritten);
				TestEqual(TEXT("Monde du dernier moment"), Load(Id, GetNewest().Number), bWritten ? Next : Good);
				Planets().Resume(Game->GetWorld(), Id, GetNewest().Number);
				TestTrue(TEXT("La planète se garde de nouveau"), Keep());
				ExpectTidy(TEXT("Une fois gardée de nouveau"));
			});
		}
	});

	Describe(TEXT("Le disque refuse"), [this]()
	{
		It(TEXT("plein au début, au milieu ou à la fin : c'est dit, et rien n'est abîmé"), [this]()
		{
			const uint32 Good = Sim().ComputeStateChecksum();
			const int32 Number = GetNewest().Number;
			const int64 Size = GetNewest().Bytes;
			Sim().RunFor(5.f);
			for (const float Part : { 0.f, 0.5f, 0.95f })
			{
				const FString When = FString::Printf(TEXT("Plein à %.0f %%"), 100.f * Part);
				Break(EEvoDiskStep::Write, EEvoDiskFault::Full, int64(Part * Size));
				TestTrue(When + TEXT(" : le refus est dit, avec sa raison"), !Keep() && Planets().GetKeeping() == EEvoKeeping::Refused && !Planets().GetRefusal().IsEmpty());
				Mend();
				ExpectTidy(When);
			}
			TestEqual(TEXT("Moments de la planète"), Planets().Find(Id)->Moments.Num(), 1);
			const uint32 Now = Sim().ComputeStateChecksum();
			TestTrue(TEXT("La place revenue, la planète se garde"), Keep());
			TestEqual(TEXT("Monde gardé ensuite"), Load(Id, GetNewest().Number), Now);
			TestEqual(TEXT("Monde du premier moment"), Load(Id, Number), Good);
		});

		It(TEXT("à chaque étape jusqu'au nom du fichier : aucun moment n'est annoncé"), [this]()
		{
			for (const EEvoDiskStep Step : { EEvoDiskStep::Open, EEvoDiskStep::Write, EEvoDiskStep::Flush, EEvoDiskStep::Check, EEvoDiskStep::Rename })
			{
				const FString When = FString::Printf(TEXT("Refus à l'étape %d"), static_cast<int32>(Step));
				Break(Step, EEvoDiskFault::Refuse);
				TestFalse(When + TEXT(" : gardé"), Keep());
				Mend();
				ExpectTidy(When);
			}
			TestEqual(TEXT("Moments de la planète"), Planets().Find(Id)->Moments.Num(), 1);
		});

		It(TEXT("plein quand le joueur demande : le plus ancien moment automatique laisse sa place"), [this]()
		{
			for (int32 I = 0; I < 2; ++I) { Sim().RunFor(1.f); Keep(); }
			const int32 Before = Planets().Find(Id)->Moments.Num();
			int32 Tries = 0;
			EvoStore::Fault = [&Tries](EEvoDiskStep At, const FString&, int64) { return At == EEvoDiskStep::Open && ++Tries == 1 ? EEvoDiskFault::Full : EEvoDiskFault::None; };
			TestTrue(TEXT("Le moment demandé est gardé"), Keep(EEvoMomentKind::Kept));
			Mend();
			TestEqual(TEXT("Moments de la planète"), Planets().Find(Id)->Moments.Num(), Before);
			ExpectTidy(TEXT("Une fois la place faite"));
		});

		It(TEXT("une panne qui dure n'est annoncée qu'une fois, et jamais en double de ce que le joueur a demandé"), [this]()
		{
			auto IsTold = [this](EEvoMomentKind Kind) { Planets().Keep(Game->GetWorld(), Kind); Planets().Settle(); return Planets().TakeWarning(); };
			TestFalse(TEXT("Annonce sans panne"), IsTold(EEvoMomentKind::Auto));
			Break(EEvoDiskStep::Open, EEvoDiskFault::Refuse);
			TestFalse(TEXT("Annonce pour un moment demandé (le joueur a déjà sa réponse)"), IsTold(EEvoMomentKind::Kept));
			TestTrue(TEXT("Annonce pour un moment automatique"), IsTold(EEvoMomentKind::Auto));
			TestFalse(TEXT("Seconde annonce de la même panne"), IsTold(EEvoMomentKind::Auto) || IsTold(EEvoMomentKind::Born));
			Mend();
			TestFalse(TEXT("Annonce quand le disque écrit de nouveau"), IsTold(EEvoMomentKind::Auto));
			Break(EEvoDiskStep::Write, EEvoDiskFault::Full);
			TestTrue(TEXT("Annonce d'une nouvelle panne, plus tard"), IsTold(EEvoMomentKind::Auto));
		});
	});

	Describe(TEXT("La fin d'une partie"), [this]()
	{
		It(TEXT("refusée par le disque à la fermeture, juste après une sauvegarde réussie, laisse la dernière copie et se sait au lancement suivant"), [this]()
		{
			Sim().RunFor(10.f);
			TestTrue(TEXT("La sauvegarde automatique réussit"), Keep(EEvoMomentKind::Auto));
			const uint32 Good = Sim().ComputeStateChecksum();
			const int32 Last = GetNewest().Number;
			Sim().RunFor(60.f);
			Break(EEvoDiskStep::Write, EEvoDiskFault::Refuse);
			TestFalse(TEXT("La planète est gardée telle qu'on la quitte"), Keep(EEvoMomentKind::Left));
			Launch();
			TestEqual(TEXT("Dernier moment de la liste"), GetNewest().Number, Last);
			TestEqual(TEXT("Monde de ce moment"), Load(Id, Last), Good);
			Planets().Resume(Game->GetWorld(), Id, Last);
			TestTrue(TEXT("La fin manquante est dite"), Planets().TakeInterruption());
			TestFalse(TEXT("Elle est dite deux fois"), Planets().TakeInterruption());

			TestTrue(TEXT("Cette fois la planète est gardée telle qu'on la quitte"), Keep(EEvoMomentKind::Left));
			Launch();
			Planets().Resume(Game->GetWorld(), Id, GetNewest().Number);
			TestFalse(TEXT("Une partie bien fermée laisse croire qu'il en manque la fin"), Planets().TakeInterruption());
		});

		It(TEXT("perdue dans un arrêt brutal se sait aussi, sauf si le joueur revient exprès à un jour plus ancien"), [this]()
		{
			const int32 First = GetNewest().Number;
			Sim().RunFor(10.f);
			TestTrue(TEXT("La sauvegarde automatique réussit"), Keep(EEvoMomentKind::Auto));
			Sim().RunFor(60.f);
			Launch();
			Planets().Resume(Game->GetWorld(), Id, First);
			TestFalse(TEXT("Un jour plus ancien, choisi, est annoncé comme une perte"), Planets().TakeInterruption());
			Launch();
			Planets().Resume(Game->GetWorld(), Id, GetNewest().Number);
			TestTrue(TEXT("La fin manquante est dite"), Planets().TakeInterruption());
		});
	});

	Describe(TEXT("Un fichier"), [this]()
	{
		It(TEXT("rend le monde, la carte et l'aperçu qu'on lui a donnés, et chaque octet compte"), [this]()
		{
			const FString Root = FEvoProfile::GetFolder(TEXT("Fichier"));
			const FString Path = Root / TEXT("0000000a/000007.evo");
			TArray<uint8> World;
			for (int32 Index = 0; Index < 40000; ++Index)
			{
				World.Add(static_cast<uint8>((Index * Index) >> 5));
			}
			FEvoMomentCard Card;
			Card.Planet = 10;
			Card.Number = 7;
			Card.Year = 12;
			Card.Word = FText::AsCultureInvariant(TEXT("Un mot"));
			FEvoPlanetFace Face;
			Face.Subdivisions = 1;
			Face.Cells = { 1, 2, 3 };
			int64 Size = 0;
			if (!TestTrue(TEXT("Le fichier s'écrit"), static_cast<bool>(EvoMomentFile::Write(Root, Path, Card, EvoPack::Pack(Face), World, Size))))
			{
				return;
			}
			FEvoMomentCard CardAgain;
			TArray<uint8> WorldAgain;
			TestTrue(TEXT("La carte est la même"), EvoMomentFile::ReadCard(Path, CardAgain) && CardAgain.Year == 12 && CardAgain.Word.ToString() == TEXT("Un mot") && CardAgain.Bytes == Size);
			TestTrue(TEXT("Le monde est le même"), EvoMomentFile::ReadWorld(Path, WorldAgain) == EEvoReadResult::Read && WorldAgain == World);
			const TSharedPtr<FEvoPlanetFace> FaceAgain = EvoMomentFile::ReadFace(Path);
			TestTrue(TEXT("L'aperçu est le même"), FaceAgain && FaceAgain->Cells == Face.Cells);

			TArray<uint8> Whole;
			FFileHelper::LoadFileToArray(Whole, *Path);
			TestEqual(TEXT("Taille annoncée"), static_cast<int64>(Whole.Num()), Size);
			// The head, the card, the face, the world: whatever is touched, one of the three readings says so.
			for (int32 At = 0; At < Whole.Num(); At += FMath::Max(1, Whole.Num() / 60))
			{
				TArray<uint8> Changed = Whole;
				Changed[At] ^= 0x10;
				FFileHelper::SaveArrayToFile(Changed, *Path);
				const bool bSeen = EvoMomentFile::ReadWorld(Path, WorldAgain) != EEvoReadResult::Read || !EvoMomentFile::ReadCard(Path, CardAgain) || !EvoMomentFile::ReadFace(Path);
				TestTrue(FString::Printf(TEXT("L'octet %d changé se voit"), At), bSeen);
			}
			TestTrue(TEXT("Sans fichier, il manque"), EvoMomentFile::ReadWorld(Root / TEXT("rien.evo"), WorldAgain) == EEvoReadResult::Missing);
		});

		It(TEXT("changé d'un octet, coupé ou disparu est signalé, jamais effacé, et son voisin reste lisible"), [this]()
		{
			const uint32 Good = Sim().ComputeStateChecksum();
			const int32 First = GetNewest().Number;
			Sim().RunFor(5.f);
			Keep(EEvoMomentKind::Kept);
			const int32 Number = GetNewest().Number;
			const FString Path = Planets().GetPath(Id, Number);
			TArray<uint8> Whole;
			if (!TestTrue(TEXT("Le fichier du moment se lit"), FFileHelper::LoadFileToArray(Whole, *Path))) { return; }
			for (const float At : { 0.3f, 0.6f, 0.999f })
			{
				TArray<uint8> Changed = Whole;
				Changed[int32(At * (Whole.Num() - 1))] ^= 0x10;
				FFileHelper::SaveArrayToFile(Changed, *Path);
				TestTrue(FString::Printf(TEXT("Un octet changé à %.0f %% se voit"), 100.f * At), Read(Id, Number) == EEvoReadResult::Damaged);
			}
			FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Whole.GetData(), Whole.Num() / 2), *Path);
			TestTrue(TEXT("Coupé en deux, il est signalé et laissé là"), Read(Id, Number) == EEvoReadResult::Damaged && IFileManager::Get().FileExists(*Path));
			FFileHelper::SaveArrayToFile(Whole, *Path);
			TestTrue(TEXT("Remis comme il était, il se lit"), Read(Id, Number) == EEvoReadResult::Read);
			TestEqual(TEXT("Monde de son voisin"), Load(Id, First), Good);
			IFileManager::Get().Delete(*Path);
			TestTrue(TEXT("Disparu, il est signalé"), Read(Id, Number) == EEvoReadResult::Missing);
			Planets().Reopen();
			TestEqual(TEXT("Moments au lancement suivant"), Planets().Find(Id) ? Planets().Find(Id)->Moments.Num() : 0, 1);
		});

		It(TEXT("de liste perdu, puis les deux : les planètes sont retrouvées dans leur dossier"), [this]()
		{
			Sim().RunFor(5.f);
			Keep(EEvoMomentKind::Kept);
			Game->Start(EvoTest::Sandbox, 2026);
			Sim().RunFor(5.f);
			Keep(EEvoMomentKind::Kept);
			Planets().Settle();
			for (const bool bBoth : { false, true })
			{
				const FString When = bBoth ? TEXT("Sans aucune liste") : TEXT("Avec une seule des deux copies");
				IFileManager::Get().Delete(*(Planets().GetRoot() / TEXT("index_a.evo")));
				if (bBoth) { IFileManager::Get().Delete(*(Planets().GetRoot() / TEXT("index_b.evo"))); }
				Planets().Reopen();
				TestTrue(When + TEXT(" : deux planètes, la première avec ses deux moments"), Planets().GetPlanets().Num() == 2 && Planets().Find(Id) && Planets().Find(Id)->Moments.Num() == 2);
				ExpectTidy(When);
				Planets().NamePlanet(Id, TEXT("Monde d'essai"));
				Planets().Settle();
			}
		});

		It(TEXT("écrit par une version plus récente du jeu est refusé comme tel"), [this]()
		{
			UEvoSaveGame* Later = Game->Saves().Capture(Game->GetWorld());
			Later->Simulation.Version = FEvoSimulationSnapshot::CurrentVersion + 1;
			EEvoReadResult Result = EEvoReadResult::Read;
			TestFalse(TEXT("Accepté"), Game->Saves().Check(Later, Result));
			TestTrue(TEXT("La raison est dite"), Result == EEvoReadResult::TooNew);
		});

		It(TEXT("s'écrit sans arrêter la partie, même le premier d'une session, qui lit aussi les records"), [this]()
		{
			// Another session: nothing of the player has been read yet.
			Launch();
			Game->Start();
			TestTrue(TEXT("Le moment part"), Planets().Keep(Game->GetWorld(), EEvoMomentKind::Auto));
			TestTrue(TEXT("Le jeu reprend pendant qu'il s'écrit"), Planets().GetKeeping() == EEvoKeeping::Writing);
			Planets().Settle();
			TestTrue(TEXT("Il finit par être gardé"), Planets().GetKeeping() == EEvoKeeping::Kept);
			const FEvoGameRecord Mine = UEvoSaveSubsystem::Describe(Sim());
			TestEqual(TEXT("Résultats de cette partie"), Game->Saves().GetRecords(Mine).Num(), 1);
			Launch();
			TestEqual(TEXT("Résultats de cette partie au lancement suivant"), Game->Saves().GetRecords(Mine).Num(), 1);
		});

		It(TEXT("écrit pendant que la partie continue et que le ramasse-miettes passe est le monde de l'instant demandé"), [this]()
		{
			Game->Start(EvoTest::Sandbox, 8919);
			Sim().RunFor(120.f);
			for (int32 I = 0; I < 6; ++I)
			{
				TArray<uint8> Here, There;
				FDateTime At;
				{
					// Nobody holds this one: it is gone once the collector has passed.
					UEvoSaveGame* Mine = Game->Saves().Capture(Game->GetWorld());
					At = Mine->SavedAt;
					if (!TestTrue(TEXT("Le monde s'écrit sur le fil du jeu"), UGameplayStatics::SaveGameToMemory(Mine, Here)))
					{
						return;
					}
				}
				Planets().Keep(Game->GetWorld(), EEvoMomentKind::Auto);
				CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
				Sim().RunFor(5.f);
				Planets().Settle();
				EEvoReadResult Result = EEvoReadResult::Missing;
				UEvoSaveGame* Written = Planets().Open(Planets().GetCurrent()->Id, Planets().GetCurrentMoment(), Result);
				if (!TestNotNull(TEXT("Le moment écrit ailleurs se relit"), Written))
				{
					return;
				}
				Written->SavedAt = At;
				TestTrue(TEXT("Il se réécrit"), UGameplayStatics::SaveGameToMemory(Written, There));
				TestTrue(FString::Printf(TEXT("Moment %d : %d octets écrits ailleurs, %d ici"), I + 1, There.Num(), Here.Num()), There == Here);
			}
		});
	});

	AfterEach([this]()
	{
		Mend();
		Game.Reset();
		Profile.Reset();
	});
}

/**
 * The planet of a player, kept by a Development package on 30 December 2026. The engine does not write a text the same way in the editor and in a delivered game (EvoPack): without
 * the signature of the game, the editor stopped on this file.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvoDeliveredTest, "Evolution.Sauvegardes.JeuLivre", EvoTest::Quick)

bool FEvoDeliveredTest::RunTest(const FString&)
{
	const FEvoTestProfile Profile;
	{
		const FEvoTestGame Before;
		const FString Place = Before.Planets().GetRoot() / TEXT("10292c42/000001.evo"), File = FPaths::ProjectDir() / TEXT("Tools/Fixtures/Saves/EvoV20_Jeu.evo");
		if (!TestTrue(TEXT("Le témoin est posé dans un espace vide"), IFileManager::Get().Copy(*Place, *File) == COPY_OK)) { return false; }
	}
	FEvoTestGame Game;
	const FEvoPlanetEntry* Planet = Game.Planets().Find(0x10292c42);
	if (!TestNotNull(TEXT("La planète est trouvée dans son dossier"), Planet) || !TestNotNull(TEXT("avec son moment"), Planet->GetNewest())) { return false; }
	TestTrue(FString::Printf(TEXT("Mot de sa carte : %s"), *Planet->GetNewest()->Word.ToString()), Planet->GetNewest()->Word.ToString().Contains(TEXT("ice")));
	EEvoReadResult Result = EEvoReadResult::Missing;
	const UEvoSaveGame* Save = Game.Planets().Open(Planet->Id, Planet->GetNewest()->Number, Result);
	if (!TestNotNull(TEXT("Son monde s'ouvre"), Save) || !TestTrue(TEXT("et se remet en place"), Game.Saves().Restore(Game.GetWorld(), *Save))) { return false; }
	TestEqual(TEXT("Pas du monde"), Game.Simulation().GetStepCount(), int64(6000));
	TestEqual(TEXT("Animaux"), Game.Simulation().GetTotalPopulation(), Planet->GetNewest()->Individuals);
	int32 Told = 0, Silent = 0;
	for (const FEvoJournalEntry& Entry : Save->Journal)
	{
		++(Entry.Message.IsEmpty() ? Silent : Told);
	}
	TestTrue(FString::Printf(TEXT("Lignes du journal avec leur texte : %d, sans : %d"), Told, Silent), Told > 20 && Silent == 0);

	// The card of a planet, as each of the two writes it.
	for (const bool bNotes : { true, false })
	{
		FEvoMomentCard Again;
		TestTrue(TEXT("La carte se relit"), EvoPack::Unpack(EvoPack::Pack(*Planet->GetNewest(), bNotes), Again));
		TestEqual(bNotes ? TEXT("Mot écrit par l'éditeur") : TEXT("Mot écrit par le jeu"), Again.Word.ToString(), Planet->GetNewest()->Word.ToString());
	}
	return true;
}

/** Saves of the former versions, in the folder of a player who comes back: copied once as planets, their own file never touched. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FEvoImportTest, "Evolution.Sauvegardes.Importation", EvoTest::Quick)

void FEvoImportTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const int32 Version : { 2, 12, 17, 18 }) { OutNames.Add(FString::Printf(TEXT("Version %02d"), Version)); OutCommands.Add(FString::FromInt(Version)); }
}

bool FEvoImportTest::RunTest(const FString& Version)
{
	const FString Name = TEXT("EvoV") + Version, File = FPaths::ProjectDir() / TEXT("Tools/Fixtures/Saves") / Name + TEXT(".sav");
	TArray<uint8> Before, After;
	if (!TestTrue(FString::Printf(TEXT("Le témoin %s se lit"), *File), FFileHelper::LoadFileToArray(Before, *File))) { return false; }
	const FDateTime Stamp = IFileManager::Get().GetTimeStamp(*File);
	AddExpectedMessage(TEXT("the list could not be written"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
	const FEvoTestProfile Profile;
	FEvoTestGame Game;
	UEvoPlanetSubsystem& Planets = Game.Planets();
	// The game dies in the middle of the copy, at each step: started again, it copies it, once.
	for (int32 Step = 0; Step <= static_cast<int32>(EEvoDiskStep::Index); ++Step)
	{
		EvoStore::Fault = [Step](EEvoDiskStep At, const FString&, int64) { return static_cast<int32>(At) == Step ? EEvoDiskFault::Stop : EEvoDiskFault::None; };
		Planets.Import(File, Name);
		Planets.Settle();
		EvoStore::Fault = nullptr;
		Planets.Reopen();
	}
	FString Why;
	Planets.Import(File, Name, &Why);
	Planets.Reopen();
	TestFalse(TEXT("Copiée une seconde fois"), Planets.Import(File, Name, &Why));
	const FEvoPlanetEntry* Planet = nullptr;
	const FEvoMomentCard* Card = nullptr;
	int32 Copies = 0;
	for (const FEvoPlanetEntry* P : Planets.GetPlanets()) { for (const FEvoMomentCard& M : P->Moments) { if (M.From == Name) { Planet = P; Card = &M; ++Copies; } } }
	if (!TestEqual(TEXT("Copies de la partie"), Copies, 1)) { return false; }

	EEvoReadResult Result = EEvoReadResult::Missing;
	const UEvoSaveGame* Mine = Planets.Open(Planet->Id, Card->Number, Result);
	const uint32 Copied = Mine && Game.Saves().Restore(Game.GetWorld(), *Mine) ? Game.Simulation().ComputeStateChecksum() : 0;
	const UEvoSaveGame* Theirs = Cast<UEvoSaveGame>(UGameplayStatics::LoadGameFromMemory(Before));
	if (!TestTrue(TEXT("La sauvegarde d'origine s'ouvre"), Theirs && Game.Saves().Restore(Game.GetWorld(), *Theirs))) { return false; }
	TestEqual(TEXT("Monde de la copie"), Copied, Game.Simulation().ComputeStateChecksum());
	TestTrue(TEXT("Sa fiche dit ses animaux et son heure"), Card->Individuals == Game.Simulation().GetTotalPopulation() && FMath::IsNearlyEqual(Card->Seconds, Game.Simulation().GetSimTime(), 0.5f));
	TestTrue(TEXT("Le fichier d'origine n'a pas été touché"), FFileHelper::LoadFileToArray(After, *File) && After == Before && IFileManager::Get().GetTimeStamp(*File) == Stamp);

	// Cut in the middle, it is refused, and nothing is made of it.
	const int32 Known = Planets.GetPlanets().Num();
	const FString Cut = Planets.GetRoot() / TEXT("cut.sav");
	for (const int32 Size : { 0, 100, Before.Num() / 2, Before.Num() - 1 })
	{
		FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Before.GetData(), Size), *Cut);
		TestFalse(FString::Printf(TEXT("%d octets sur %d sont acceptés"), Size, Before.Num()), Planets.Import(Cut, TEXT("Cut")));
	}
	TestEqual(TEXT("Planètes après ces refus"), Planets.GetPlanets().Num(), Known);
	return true;
}

#endif
