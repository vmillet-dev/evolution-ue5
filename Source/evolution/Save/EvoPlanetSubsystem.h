// Evolution — the planets of the player: each with its moments, kept without ever touching those that are already good.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoLandmarks.h"
#include "Save/EvoPlanetCatalogue.h"
#include "Save/EvoPlanetFace.h"
#include "Save/EvoPlanets.h"
#include "Save/EvoRetention.h"
#include "Save/EvoStore.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Pipe.h"
#include "Tickable.h"
#include "EvoPlanetSubsystem.generated.h"

class UEvoSaveGame;
class UEvoSaveSubsystem;
class UEvoSimulation;
struct FEvoEvent;

enum class EEvoKeeping : uint8 { Idle, Writing, Kept, Refused };
enum class EEvoReading : uint8 { Idle, Reading, Ready, Failed };
/** Who reads a world: the player who goes there, the pages that need its face, the menu that shows it. None waits for another. */
enum class EEvoReader : uint8 { Loading, Face, Backdrop, Count };

/**
 * Keeps the planet being played and gives the others back. Saved/SaveGames/Planets holds one folder per planet and one file per moment (EvoMomentFile), and a list of
 * them (FEvoPlanetCatalogue) written in two copies. A moment is never written over: each keeping is a new file, and only then do the lightest ones leave (EvoRetention).
 *
 * This service holds what needs Unreal: the worlds under way, the thread that touches the disk, the answers to the player. The world is copied on the game thread;
 * everything else (serialising, compressing, writing, reading again) is done by another one.
 */
UCLASS()
class EVOLUTION_API UEvoPlanetSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UEvoPlanetSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return !IsTemplate() && bReady; }
	/** The answer of a keeping must come during the pause too. */
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoPlanetSubsystem, STATGROUP_Tickables); }

	// ---- What is there
	/** Last played first. */
	TArray<const FEvoPlanetEntry*> GetPlanets(bool bTrashed = false) const { return Catalogue.List(bTrashed); }
	const FEvoPlanetEntry* Find(uint32 Id) const { return Catalogue.Find(Id); }
	/** Of the planet played last: what "Resume" gives back. */
	const FEvoPlanetEntry* GetLast() const;
	/** The planet being played (null until its first moment is kept). */
	const FEvoPlanetEntry* GetCurrent() const { return Find(Current); }
	/** The moment the world of now comes from: loaded, or kept last. */
	int32 GetCurrentMoment() const { return CurrentMoment; }
	/** Chosen, or read out of its seed; two planets of the same name are told apart. */
	FText GetName(const FEvoPlanetEntry& Planet) const { return Catalogue.GetName(Planet); }
	/** Of the planet being played, kept already or not. */
	FText GetNameOfNow(const UEvoSimulation& Simulation) const;
	/** Files that could not be read (they are left where they are). */
	const TArray<FString>& GetDamaged() const { return Catalogue.GetDamaged(); }

	// ---- Keeping
	/** A game starts. bSamePlanet: again from its first day, the moments go on in the same place. Home: the same for a planet that was not on the screen. */
	void Begin(const UObject* WorldContextObject, bool bSamePlanet, uint32 Home = 0);
	/** The world of now comes from that moment. */
	void Resume(const UObject* WorldContextObject, uint32 Planet, int32 Number);
	/** Copies the world now, writes it elsewhere. False: there is nothing to keep. */
	bool Keep(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word = FText::GetEmpty(), FName Sign = NAME_None);
	/** And waits: true once it is on the disk. */
	bool KeepNow(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word = FText::GetEmpty(), FName Sign = NAME_None);
	/** Waits for whatever is being written. */
	void Settle();
	EEvoKeeping GetKeeping() const { return Keeping; }
	/** Why the last keeping was refused, for the player. */
	const FText& GetRefusal() const { return Refusal; }
	/** A moment that keeps itself has just been refused, for the first time since one was written: true once, for whoever tells the player. */
	bool TakeWarning();
	/**
	 * The last game on the planet that has just been resumed stopped before it could be kept as it was left (a disk that refused, a crash): true once, for whoever tells
	 * the player. The planet is as it was at its last whole moment.
	 */
	bool TakeInterruption();
	/** Is there a game worth keeping in this world? */
	bool CanKeep(const UObject* WorldContextObject) const;
	/** Seconds of real time since this game was last kept (or started). */
	double GetSinceKept() const;

	// ---- Coming back
	/** Reads and checks a moment without touching the present world. Null: Out says why. */
	UEvoSaveGame* Open(uint32 Planet, int32 Number, EEvoReadResult& Out);
	static FText Describe(EEvoReadResult Result);

	/** The same on another thread, while the game goes on. One at a time for each reader: the last one asked for wins. */
	void Read(uint32 Planet, int32 Number, EEvoReader Who = EEvoReader::Loading);
	EEvoReading GetReading(EEvoReader Who = EEvoReader::Loading) const { return Readers[int32(Who)].Job ? Readers[int32(Who)].State : EEvoReading::Idle; }
	/** Share of the world already read, from 0 to 1. */
	float GetReadingShare(EEvoReader Who = EEvoReader::Loading) const;
	/** The world that was read, once; null: Out says why. */
	UEvoSaveGame* TakeRead(EEvoReadResult& Out, EEvoReader Who = EEvoReader::Loading);
	void DropRead(EEvoReader Who = EEvoReader::Loading);

	// ---- What a planet looks like (made by EvoFaceMaker, only kept here)
	/** The face of a moment, read by another thread: null as long as it is not there. Ask again at each frame. */
	TSharedPtr<const FEvoPlanetFace> GetFace(uint32 Planet, int32 Number);
	/** It was read, and there is none (a save of the former versions): it can be made from its world and given here. */
	bool LacksFace(uint32 Planet, int32 Number) const;
	void GiveFace(uint32 Planet, int32 Number, FEvoPlanetFace&& Face);
	/** What the player sees now, without the interface: it goes with the moments kept at this very step. */
	void SetPicture(const UObject* WorldContextObject, int32 Width, int32 Height, const TArray<FColor>& Pixels);

	// ---- Tidying: true once the list that says so is on the disk; false: the planet is as it was, and GetRefusal says why
	bool NamePlanet(uint32 Id, const FString& Name);
	/** Takes a planet away without touching its files: they leave after some weeks (EvoRetention::TrashDays). */
	bool Trash(uint32 Id);
	bool Restore(uint32 Id);
	/** The same moment as the first one of another planet. */
	uint32 Copy(uint32 Id, int32 Number);

	/** Copies a save of the former versions as a planet, or as a moment of the one it belongs to. File: any .sav; it is only read. */
	bool Import(const FString& File, const FString& Slot, FString* OutWhy = nullptr);
	/** A list of its own in the same folder, written in two copies after everything else (the records). */
	void WriteAside(const FString& Name, TArray<uint8>&& Bytes);
	/** Everything read again, as at the start of the game (tests). */
	void Reopen();
	/** Those of the former versions, in the order they are copied. */
	int32 ImportFormerSlots();

	/** Keeps a moment by itself before what changes a planet for good. Off when each moment has to be counted. */
	bool bLandmarks = true;
	/** Seconds of real time between two landmarks. */
	double LandmarkEvery = 60.;

	const FString& GetRoot() const { return Root; }
	FString GetPath(uint32 Planet, int32 Number) const { return Catalogue.GetPath(Planet, Number); }

private:
	struct FJob;
	TSharedPtr<FJob> MakeJob(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign);
	void Launch(const TSharedPtr<FJob>& Job);
	/** Hears what became of the job that has just ended, then starts the next one: itself again, or the one that waits. */
	void FinishWriting();
	void HandleRefused(FJob& Job);
	void HandleWritten(const FJob& Job);
	/** Writes the list on the pipe. The task ends with what the disk answered. */
	UE::Tasks::TTask<EvoStore::FResult> WriteList();
	/** Changes one planet of the list and waits for the disk. Refused: the change is taken back. */
	bool ChangeNow(uint32 Id, TFunctionRef<void(FEvoPlanetEntry&)> Change);
	/** Why the disk did not write, for the player. */
	static FText DescribeRefusal(const EvoStore::FResult& Result);
	/** Moments kept by themselves leave for that one. False: they would not be enough, and all of them stay. */
	bool MakeRoom(const FJob& Job);
	void Retire(uint32 Planet, int32 Number);
	void FinishReading(EEvoReader Who);
	void Watch(const UObject* WorldContextObject);
	UFUNCTION() void HandleEvent(const FEvoEvent& Event);

	/** Everything that touches the disk, one thing after the other. */
	TUniquePtr<UE::Tasks::FPipe> Disk;
	/** State of the list on the disk; only read and written inside the pipe, or once it is empty. */
	struct FListOnDisk
	{
		/** Number of the last copy written or read. */
		uint32 Serial = 0;
		/** The last writing was refused: the disk still holds an older list. */
		bool bLate = false;
	};
	TSharedPtr<FListOnDisk> ListOnDisk;

	FString Root;
	FEvoPlanetCatalogue Catalogue;
	TSharedPtr<FJob> Writing;
	/** Asked for while another was being written. */
	TSharedPtr<FJob> Waiting;
	/** A world on its way back. */
	struct FReading;
	struct FReaderSlot { TSharedPtr<FReading> Job; EEvoReading State = EEvoReading::Idle; };
	FReaderSlot Readers[int32(EEvoReader::Count)];

	/** Faces already read, by planet and number; null: there is none. */
	TMap<uint64, TSharedPtr<const FEvoPlanetFace>> Faces;
	TMap<uint64, UE::Tasks::TTask<TSharedPtr<FEvoPlanetFace>>> FacesComing;
	static uint64 FaceKey(uint32 Planet, int32 Number) { return uint64(Planet) << 32 | uint32(Number); }
	/** What the player saw, at which step of which game. */
	struct FView { int64 Step = -1, Game = 0; int32 Width = 0, Height = 0; TSharedPtr<const TArray<FColor>> Pixels; };
	FView Seen;

	/** Worlds being written or read: nothing else holds them. */
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoSaveGame>> Held;
	UPROPERTY(Transient) TObjectPtr<UEvoSaveSubsystem> Saves;

	uint32 Current = 0;
	int32 CurrentMoment = 0;
	double KeptAt = 0.;
	EEvoKeeping Keeping = EEvoKeeping::Idle;
	FText Refusal;
	bool bWarning = false;
	bool bWarned = false;
	bool bInterrupted = false;
	bool bReady = false;

	FEvoLandmarks Landmarks;
	TWeakObjectPtr<UEvoSimulation> Watched;
};
