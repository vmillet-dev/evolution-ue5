// Evolution — the news: what has just happened on the planet in a few words, told louder when it matters more.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoNewsSubsystem.generated.h"

class UEvoSimulation;
struct FEvoEvent;
struct FEvoJournalEntry;

/** Three voices, three sizes (Docs/INTERFACE.md). */
enum class EEvoNewsSize : uint8
{
	/** A line that goes away by itself. */
	Small,
	/** A card in the thread. */
	Medium,
	/** Takes the top of the screen for a moment, then joins the thread. */
	Large
};

struct FEvoNews
{
	int32 Id = INDEX_NONE;
	EEvoNewsSize Size = EEvoNewsSize::Medium;
	/** What kind of moment it is (told by the large size only), what happened, one more line. */
	FText Kicker, Title, Line;
	/** Pictogram (UEvoUIStyle::Signs), shown when there is no species to show. */
	FName Sign;
	int32 SpeciesId = INDEX_NONE;
	/** The very animal it speaks of, when it still lives. A news about the shape of a body shows this one or none: the typical animal of the species would deny it. */
	int32 CreatureId = INDEX_NONE;
	bool bShape = false;
	/** Where it happened, and where those concerned came from (migrations). */
	int32 Cell = INDEX_NONE, From = INDEX_NONE;
	/** Animals concerned: written beside their portrait in the world (0: nothing to write). */
	int32 Count = 0;
	/** The event told, INDEX_NONE for a message without one; and the one it speaks of, whose own news it replaces. */
	int32 EventId = INDEX_NONE, Source = INDEX_NONE;
	/** A choice waits in the research. */
	bool bResearch = false;
	bool bDanger = false;
	/** Two news of the same topic never stand together: the new one takes the place of the other (0: no topic). */
	int64 Topic = 0;
	/** Seconds spent on the screen. */
	float Age = 0.f;

	/** Somewhere to go, or a page that says more. */
	bool HasTarget() const { return bResearch || Cell != INDEX_NONE || SpeciesId != INDEX_NONE || EventId != INDEX_NONE; }
};

/**
 * Listens to the journal and gives each entry the few words and the size it deserves: the simulation already knows what is minor, notable or major.
 * Keeps what is on the screen: one large announcement at a time (the next ones wait), a thread of a few cards, a line. Whatever leaves the screen stays
 * in the chronicle. How long each stays: UEvoUIStyle > News. Observation only: reads the simulation, never changes it.
 */
UCLASS()
class EVOLUTION_API UEvoNewsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvoNewsSubsystem* Get(const UObject* WorldContextObject);
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Words of an event, never a number of cell. False: it is told elsewhere, or not worth a word. */
	static bool Write(const UEvoSimulation& Simulation, const FEvoEvent& Event, FEvoNews& Out);
	/** Words of a message without an event (goals, the director). */
	static FEvoNews WriteEntry(const FEvoJournalEntry& Entry);
	/** The planet can no longer be kept: a card, never a page of its history. */
	static FEvoNews WriteRefusal(const FText& Why);
	/** The last game closed before it could be kept as it was left. KeptAt: when the moment that takes its place was written (universal time). */
	static FEvoNews WriteInterruption(const FDateTime& KeptAt);
	/** Every pictogram the news can ask for: the content builder puts them in the style. */
	static TArray<FName> GetSigns();

	void TellEvent(const FEvoEvent& Event);
	/** The first animal to carry this trait (or this form of body) takes the top of the screen: the player asked. Forgotten with the planet. */
	void Watch(FName Trait) { Watched.Add(Trait); }
	bool IsWatched(FName Trait) const { return Watched.Contains(Trait); }
	void Tell(FEvoNews&& News);

	/**
	 * Time passes on the screen. bHeld: the mouse is on the news, nothing leaves nor arrives. bThread: the thread is on the screen; hidden, its cards wait
	 * for the player. The cards do not grow old either while the planet is stopped.
	 */
	void Advance(float Seconds, bool bHeld, bool bThread);

	/** The announcement of the moment (null: none). */
	const FEvoNews* GetLarge() const { return Large.Id != INDEX_NONE ? &Large : nullptr; }
	/** Seen: it goes to the thread. */
	void DismissLarge();
	/** The newest first. */
	const TArray<FEvoNews>& GetThread() const { return Thread; }
	const FEvoNews* GetSmall() const { return Lines.IsEmpty() ? nullptr : &Lines[0]; }
	const FEvoNews* Find(int32 Id) const;
	/** Changes with anything shown. */
	int32 GetSerial() const { return Serial; }
	/** Told since the start of the planet, by size (tests). */
	int32 GetTold(EEvoNewsSize Size) const { return Told[static_cast<int32>(Size)]; }
	int32 GetNumWaiting() const { return Waiting.Num() + Arriving.Num(); }

	UFUNCTION() void Clear();

private:
	UFUNCTION() void HandleEntry(const FEvoJournalEntry& Entry);
	/** The cards waiting take their place in the thread when there is one. */
	void Settle();
	void NextLarge();

	FEvoNews Large;
	TArray<FEvoNews> Waiting, Thread, Arriving, Lines;
	TSet<FName> Watched;
	int32 LastId = 0;
	int32 Serial = 0;
	int32 Told[3] = { 0, 0, 0 };
};
