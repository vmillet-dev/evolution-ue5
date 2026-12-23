// Evolution — the planets of the player: each with its moments, kept without ever touching those that are already good.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoPlanets.h"
#include "Save/EvoStore.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Pipe.h"
#include "Tickable.h"
#include "EvoPlanetSubsystem.generated.h"

class UEvoSaveGame;
class UEvoSaveSubsystem;
class UEvoSimulationSubsystem;
struct FEvoEvent;

enum class EEvoKeeping : uint8 { Idle, Writing, Kept, Refused };

/**
 * Saved/SaveGames/Planets holds one folder per planet and one file per moment, plus a list written in two copies. A file is a head, a card (what a list needs), and the
 * world, exactly as the engine would have written it, compressed. A moment is never written over: each keeping is a new file, and only then do the lightest ones leave.
 * The world is copied on the game thread; everything else (serialising, compressing, writing, reading again) is done by another one.
 * The slots of the former versions are copied once, and never written nor removed.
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
	TArray<const FEvoPlanetEntry*> GetPlanets(bool bTrashed = false) const;
	const FEvoPlanetEntry* Find(uint32 Id) const;
	/** Of the planet played last: what "Resume" gives back. */
	const FEvoPlanetEntry* GetLast() const;
	/** The planet being played (null until its first moment is kept). */
	const FEvoPlanetEntry* GetCurrent() const { return Find(Current); }
	/** The moment the world of now comes from: loaded, or kept last. */
	int32 GetCurrentMoment() const { return CurrentMoment; }
	/** Chosen, or read out of its seed; two planets of the same name are told apart. */
	FText GetName(const FEvoPlanetEntry& Planet) const;
	/** Files that could not be read (they are left where they are). */
	const TArray<FString>& GetDamaged() const { return Damaged; }

	// ---- Keeping
	/** A game starts. bSamePlanet: again from its first day, the moments go on in the same place. */
	void Begin(const UObject* WorldContextObject, bool bSamePlanet);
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
	bool TakeWarning() { const bool bOut = bWarning; bWarning = false; return bOut; }
	/** Is there a game worth keeping in this world? */
	bool CanKeep(const UObject* WorldContextObject) const;
	/** Seconds of real time since this game was last kept (or started). */
	double GetSinceKept() const;

	// ---- Coming back
	/** Reads and checks a moment without touching the present world. Null: Out says why. */
	UEvoSaveGame* Open(uint32 Planet, int32 Number, EEvoReadResult& Out);
	static FText Describe(EEvoReadResult Result);

	// ---- Tidying
	void NamePlanet(uint32 Id, const FString& Name);
	/** Takes a planet away without touching its files: they leave after some weeks (TrashDays). */
	bool Trash(uint32 Id);
	bool Restore(uint32 Id);
	/** The same moment as the first one of another planet. */
	uint32 Copy(uint32 Id, int32 Number);

	/** Copies a save of the former versions as a planet, or as a moment of the one it belongs to. File: any .sav; it is only read. */
	bool Import(const FString& File, const FString& Slot, FString* OutWhy = nullptr);
	/** A list of its own in the same folder, written in two copies after everything else (the records). */
	void WriteAside(const FString& Name, TArray<uint8>&& Bytes);
	/** Everything read again, as at the start of the game (checks). */
	void Reopen();
	/** Those of the former versions, in the order they are copied. */
	int32 ImportFormerSlots();

	/** Moments kept by themselves in turn, and in all, per planet. */
	static constexpr int32 MaxTurning = 3;
	static constexpr int32 MaxMoments = 8;
	static constexpr int32 TrashDays = 30;
	/** Landmarks also in a scripted run (checks). */
	bool bLandmarksInScripts = false;
	/** Seconds of real time between two landmarks. */
	double LandmarkEvery = 60.;

	FString GetRoot() const { return Root; }
	FString GetPath(uint32 Planet, int32 Number) const;

	/** How long the last keeping took, step by step (evo.KeepCost). */
	struct FCost { double CopyMs = 0., SerialMs = 0., PackMs = 0., WriteMs = 0., EndMs = 0.; int64 Raw = 0, Written = 0; };
	const FCost& GetLastCost() const { return LastCost; }

private:
	struct FJob;
	TSharedPtr<FJob> MakeJob(const UObject* WorldContextObject, EEvoMomentKind Kind, const FText& Word, FName Sign);
	void Launch(const TSharedPtr<FJob>& Job);
	void Finish(FJob& Job);
	void WriteIndex();
	void Repair();
	void Thin(FEvoPlanetEntry& Planet);
	bool MakeRoom();
	FEvoPlanetEntry& EntryOf(const FEvoMomentCard& Card);
	FEvoPlanetEntry* FindMutable(uint32 Id) { return Index.Planets.FindByPredicate([Id](const FEvoPlanetEntry& P) { return P.Id == Id; }); }
	int32 NextNumber(uint32 Planet);
	uint32 NewId() const;
	void ClearScriptFolder() const;
	bool ReadCard(const FString& Path, FEvoMomentCard& Out) const;
	void Watch(const UObject* WorldContextObject);
	UFUNCTION() void HandleEvent(const FEvoEvent& Event);

	/** Everything that touches the disk, one thing after the other. */
	TUniquePtr<UE::Tasks::FPipe> Disk;
	/** Number of the last copy of the list written or read; only read and written inside the pipe. */
	TSharedPtr<uint32> Serial;

	FString Root;
	FEvoPlanetIndex Index;
	TMap<uint32, int32> Greatest;
	TArray<FString> Damaged;
	TSharedPtr<FJob> Writing;
	/** Asked for while another was being written. */
	TSharedPtr<FJob> Waiting;
	/** Worlds being written: nothing else holds them. */
	UPROPERTY(Transient) TArray<TObjectPtr<UEvoSaveGame>> Held;
	UPROPERTY(Transient) TObjectPtr<UEvoSaveSubsystem> Saves;

	uint32 Current = 0;
	int32 CurrentMoment = 0;
	double KeptAt = 0.;
	EEvoKeeping Keeping = EEvoKeeping::Idle;
	FText Refusal;
	bool bWarning = false, bWarned = false;
	FCost LastCost;
	bool bReady = false;

	/** The landmark that waits for the end of the step, and when the last one was kept. */
	struct FMark { EEvoMomentKind Kind = EEvoMomentKind::Auto; FText Word; FName Sign; };
	TOptional<FMark> Mark;
	double MarkedAt = -1000.;
	TWeakObjectPtr<UEvoSimulationSubsystem> Watched;
	bool bColdAhead = false;
};
