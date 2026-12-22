// Evolution — pictures of the animals for the interface, taken in 3D on a small stage apart from the planet.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvoPortraitSubsystem.generated.h"

class AEvoPlanet;
class FPreviewScene;
class UEvoSimulationSubsystem;
class UInstancedStaticMeshComponent;
class USceneCaptureComponent2D;
class UTexture;
class UTextureRenderTarget2D;
struct FEvoCreature;
struct FEvoSpecies;

/**
 * An animal is always shown in 3D (Docs/INTERFACE.md). A living view per portrait would cost as much as a second planet: each animal is
 * photographed once instead, in a scene of its own with a constant light, and the picture is kept.
 *
 * Asking for a portrait is what makes it be taken: one picture per frame at most, first the ones never taken. The model of a species is a
 * real animal, the adult closest to the average of its living members; the picture is taken again only when that average has visibly moved
 * (UEvoUIStyle > Portraits). Observation only: reads the simulation, never changes it.
 */
UCLASS()
class EVOLUTION_API UEvoPortraitSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UEvoPortraitSubsystem();
	virtual ~UEvoPortraitSubsystem() override;

	static UEvoPortraitSubsystem* Get(const UObject* WorldContextObject);

	/** Picture of a species, living or extinct; null until it is taken (a few frames). Ask again at each refresh. */
	UTexture* GetSpeciesPortrait(int32 SpeciesId);

	/** Picture of one animal, for its card. */
	UTexture* GetCreaturePortrait(int32 CreatureId);

	/** A whole body, as wide as UEvoUIStyle > Portraits > Whole body, for a large announcement: that of a species, or of one animal. */
	UTexture* GetSpeciesFigure(int32 SpeciesId);
	UTexture* GetCreatureFigure(int32 CreatureId);

	/** The adult closest to the average of its species: the one photographed. */
	const FEvoCreature* ChooseModel(const FEvoSpecies& Species) const;

	/** Pictures taken since the start of the level, and milliseconds the last one kept the game thread. */
	int32 GetPicturesTaken() const { return PicturesTaken; }
	float GetLastPictureMs() const { return LastPictureMs; }
	int32 GetNumPortraits() const { return Portraits.Num(); }

	/** Forgets every picture (tests, a style changed in play). */
	UFUNCTION()
	void Clear();

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoPortraitSubsystem, STATGROUP_Tickables); }
	/** The menu and the book show portraits while the game is paused. */
	virtual bool IsTickableWhenPaused() const override { return true; }

private:
	struct FPortrait
	{
		TWeakObjectPtr<UTextureRenderTarget2D> Texture;
		bool bTaken = false;
		/** Real seconds of the first demand, of the last one and of the last check. */
		double FirstAsked = 0., LastAsked = 0., LastChecked = 0.;
		/** When to take it once more (0: never). A material drawn for the first time may not be ready: the first picture can be dark. */
		double Again = 0.;
		/** What the species looked like on average when the picture was taken. */
		TArray<float> Looks;
	};

	static constexpr int64 CreatureKeys = int64(1) << 40;
	static constexpr int64 FigureKeys = int64(1) << 41;
	/** Portraits and whole bodies have textures of their own shape. */
	static int32 KindOf(int64 Key) { return Key >= FigureKeys ? 1 : 0; }

	UTexture* Ask(int64 Key);
	const AEvoPlanet* GetPlanet() const;
	/** Averages of what can be seen: genes read by the visual set, hue, modules. */
	void ReadLooks(const FEvoSpecies& Species, TArray<float>& Out) const;
	bool Take(int64 Key, FPortrait& Portrait);
	void BuildStage();
	void FreeOldest(int32 Kind);

	TMap<int64, FPortrait> Portraits;
	TUniquePtr<FPreviewScene> Stage;
	/** Owned by the stage. */
	TArray<UInstancedStaticMeshComponent*> StageMeshes;
	USceneCaptureComponent2D* Camera = nullptr;

	/** Every texture made, used or free. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextureRenderTarget2D>> Textures;
	TArray<TWeakObjectPtr<UTextureRenderTarget2D>> FreeTextures[2];
	int32 Made[2] = { 0, 0 };

	/** When the stage was built: its first pictures are taken again a little later. */
	double StageTime = 0.;

	mutable TWeakObjectPtr<const AEvoPlanet> CachedPlanet;
	int32 PicturesTaken = 0;
	float LastPictureMs = 0.f;
};
