// Evolution — the game played by a test: its window, its mouse and its keys.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Async/Future.h"
#include "AutomationDriverTypeDefs.h"
#include "Containers/Ticker.h"
#include "Core/EvoProfile.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Scalability.h"

class AEvoPlayerController;
class UEvoGameInstance;
class UEvoHUDWidget;
class UEvoSimulation;
class UUserWidget;
class UWidget;
struct FEvoGameSetup;

namespace EvoScreen
{
	/** The game is played in the editor, with a graphics card. */
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter | EAutomationTestFlags::NonNullRHI;
	/** Longest time of a test: past it, it has failed. */
	inline const FTimespan Limit = FTimespan::FromMinutes(3);
}

/**
 * Play In Editor, in a window of its own, on a profile that is never the player's. The test runs on another thread than the game: animals walk, screens open and
 * planets load as they do for a player, while the test waits for what it expects. Epic's Automation Driver moves the mouse and types the keys.
 *
 * A widget is named by its Widget Blueprint, then the names seen in the designer: "WBP_PauseMenu/OptionsButton", "WBP_OptionsPage/TabPart[1]/Button" (second row of
 * a panel). Every gesture is a check of its own: a button that is hidden, covered or disabled fails the test and says which one.
 */
class FEvoScreen
{
public:
	/** Everything here is called from the thread of the test, the constructor and the destructor included. */
	explicit FEvoScreen(FAutomationTestBase& InTest) : Test(InTest) {}
	~FEvoScreen() { Close(); }
	UE_NONCOPYABLE(FEvoScreen);

	// ---- One launch of the game
	/** The main menu, ready to be used. */
	bool OpenMenu(FIntPoint Size = FIntPoint(1600, 900));
	/** A new planet of the sandbox, ready to be played, its time stopped. Minutes: already lived. */
	bool OpenPlanet(int32 Seed = 64352, float Minutes = 0.f, bool bFreeEvolution = false, FIntPoint Size = FIntPoint(1600, 900));
	/** Closes the window. The next Open is another launch by the same player, who finds what was kept. */
	void Quit();
	/** Quits, and forgets the player with all their files. */
	void Close();

	// ---- The game, from its own thread
	template <typename FWork>
	static auto InGame(FWork&& Work) -> decltype(Work())
	{
		check(!IsInGameThread());
		using FAnswer = decltype(Work());
		TPromise<FAnswer> Answer;
		TFuture<FAnswer> Coming = Answer.GetFuture();
		// Between two frames, never in the middle of what the engine is doing.
		ExecuteOnGameThread(UE_SOURCE_LOCATION, [&Work, &Answer]() { if constexpr (std::is_void_v<FAnswer>) { Work(); Answer.SetValue(); } else { Answer.SetValue(Work()); } });
		return Coming.Get();
	}
	/** Game thread only, once a map is open. */
	static UWorld* GetWorld();
	static AEvoPlayerController* GetPlayer();
	static UEvoHUDWidget* GetHUD();
	static UEvoSimulation* GetSimulation();
	static UEvoGameInstance* GetGame();
	/** A widget that can be seen. Null: it is not there, or hidden. */
	static UWidget* Find(const FString& Path);
	/** Why it is not found, for the message of a check. */
	static FString Explain(const FString& Path);
	/** The piece of the interface that takes a click at this point of the desktop. */
	static FString DescribeUnder(const FVector2D& Point);
	static bool IsShown(const TCHAR* Path) { return Find(Path) != nullptr; }
	/** What a text says. Empty: it is not there. */
	static FString GetText(const TCHAR* Path);
	/** Does one of the texts of this part of the screen hold these words? */
	static bool Says(const TCHAR* Path, const FString& Words);
	/** Are the keys on it? */
	static bool HasKeys(const FString& Path);
	/** Puts the camera over a cell, at that altitude (1: a radius away). */
	static void LookAt(int32 Cell, float Altitude = 0.5f);
	/** Where a cell, or the body of an animal, is in the window, from 0 to 1. Not set: it cannot be seen, or the interface covers it. */
	static TOptional<FVector2D> LocateCell(int32 Cell);
	static TOptional<FVector2D> LocateAnimal(int32 CreatureId);
	/** Species with bodies of their own, each less numerous than the one before, on dry land: what the lists, the portraits and the marks must cope with. */
	static void AddSpecies(int32 Count, int32 Animals = 60);

	// ---- What the player does
	bool Click(const TCHAR* Path);
	/** Rests the mouse on it. */
	bool Hover(const TCHAR* Path);
	/** Clicks one place of it, from 0 to 1: the end of a slider, a point of a globe. */
	bool ClickIn(const TCHAR* Path, const FVector2D& Share);
	/** Somewhere in the window, from 0 to 1: on the planet, or beside a menu. */
	void MoveTo(const FVector2D& Share);
	void ClickAt(const FVector2D& Share, EMouseButtons::Type Button = EMouseButtons::Left);
	/** Presses a button of the mouse where it is, or lets it go: what comes in between is a drag. */
	void Hold(EMouseButtons::Type Button, bool bDown);
	/** Turns the wheel where the mouse is. */
	void Wheel(float Notches);
	void Press(const FKey& Key);
	void Press(const FKey& Key, int32 Times) { while (Times-- > 0) { Press(Key); } }
	/** In the box that has the keys, in place of what it holds. */
	void Type(const TCHAR* Text);
	/** Presses that key until the keys are on this piece. */
	bool WalkTo(const TCHAR* Path, const FKey& Key, int32 Most = 12);
	/** A button of a gamepad. */
	void PressPad(const FKey& Key);

	// ---- What they wait for
	/** Asks the game again and again. False: not within these seconds, and it is not a fault. */
	bool WaitUntil(TFunctionRef<bool()> IsTrue, double Seconds);
	/** Checks that it becomes true within these seconds. */
	bool Expect(const TCHAR* What, TFunctionRef<bool()> IsTrue, double Seconds = 10.);
	bool ExpectShown(const TCHAR* Path, double Seconds = 10.);
	bool ExpectHidden(const TCHAR* Path, double Seconds = 10.);
	/** The journey is over: the planet answers the player. */
	bool ExpectPlanet();
	/** Lets the game go on: these seconds, and three frames at least. */
	void Wait(double Seconds);

private:
	bool Start(const TCHAR* Map, FIntPoint Size);
	bool Play(TFunctionRef<void(class IActionSequence&)> Steps);
	/** Waits until a place of a piece stands still and answers the mouse: where it is in the window. Not set: said by the test. */
	TOptional<FVector2D> Reach(const TCHAR* Path, const FVector2D& Share);
	/** Puts the mouse on that place of a piece. False: said by the test. */
	bool Aim(const TCHAR* Path, const FVector2D& Share);

	FAutomationTestBase& Test;
	FAutomationDriverPtr Driver;
	TUniquePtr<FEvoProfile::FScope> Profile;
	/** What the options of the game change in the editor around it. */
	Scalability::FQualityLevels Quality;
	float InterfaceScale = 1.f;
};

#endif
