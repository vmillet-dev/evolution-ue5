// Evolution — pictures of the animals for the interface, taken in 3D on a small stage apart from the planet.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoOptions.h"
#include "Creatures/EvoCreatureRendererComponent.h"
#include "Genetics/EvoGenome.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tasks/Task.h"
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

/** How an animal is framed. */
UENUM(BlueprintType)
enum class EEvoPicture : uint8
{
	/** The head, for a disc. */
	Head,
	/** The whole body in the middle of a wide picture (a large announcement). */
	Figure,
	/** The whole body, large, standing on a floor (its page, its birth). */
	Large,
	/** The whole body on the same floor and at the same scale as others (the forms of a lineage). */
	Form,
	/** The whole body on its floor, small: one among many (the collection). */
	Case
};

/** A body kept by the records: the first of a species, an ancestral form, a remarkable animal. It can be photographed like the living. */
struct EVOLUTION_API FEvoForm
{
	int32 Archetype = 0;
	FEvoGenome Genome;

	FEvoForm() = default;
	FEvoForm(int32 InArchetype, const FEvoGenome& InGenome) : Archetype(InArchetype), Genome(InGenome) {}
	/** The same number for the same body. */
	uint32 GetKey() const;
};

/** Where the animal stands in its picture, in shares of the picture (X to the right, Y down): its shadow is laid there. */
struct FEvoPictureStand
{
	FVector2f Sole = FVector2f(0.5f, 0.9f);
	/** Half of the width of the body, tail and neck included. */
	float HalfWidth = 0.4f;
};

/**
 * An animal is always shown in 3D (Docs/INTERFACE.md). A living view per portrait would cost as much as a second planet: each animal is
 * photographed once instead, in a scene of its own with a constant light, and the picture is kept.
 *
 * Asking for a portrait is what makes it be taken: one picture per frame at most, first the ones never taken. The model of a species is a
 * real animal, the adult closest to the average of its living members; the picture is taken again only when that average has visibly moved
 * (UEvoUIStyle > Portraits). The genomes kept by the records are photographed the same way: a body is never made up for the picture.
 * Observation only: reads the simulation, never changes it.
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

	/** The animal of a page: large, on its feet. */
	UTexture* GetPicture(EEvoPicture Picture, int32 SpeciesId, int32 CreatureId = INDEX_NONE);

	/** A body kept by the records. Scale (EEvoPicture::Form): half of the width of the picture in world units, the largest MeasureForm of those shown together. */
	UTexture* GetFormPicture(EEvoPicture Picture, const FEvoForm& Form, float Scale = 0.f);

	/** Half width of the picture this body would fill, in world units. */
	float MeasureForm(const FEvoForm& Form) const;

	/** Of a picture given by this subsystem; false for a head. */
	bool FindStand(const UTexture* Picture, FEvoPictureStand& Out) const;

	/** What a species looks like now, as a form: its model if it lives, the first of its kind otherwise. */
	bool MakeForm(int32 SpeciesId, FEvoForm& Out) const;

	/** The adult closest to the average of its species: the one photographed. */
	const FEvoCreature* ChooseModel(const FEvoSpecies& Species) const;

	/** Pictures taken since the start of the level, and milliseconds the last one and the longest one kept the game thread. */
	int32 GetPicturesTaken() const { return PicturesTaken; }
	float GetLastPictureMs() const { return LastPictureMs; }
	float GetLongestPictureMs(EEvoPicture Picture) const { return LongestMs[int32(Picture)]; }
	int32 GetNumPortraits() const { return Portraits.Num(); }
	/** Mean time to make the skin of a body, away from the game thread. */
	float GetMeanSkinMs(EEvoPicture Picture) const { return SkinMs[int32(Picture)] / FMath::Max(Skins[int32(Picture)], 1); }
	/** Memory of the textures on the graphics card, in megabytes. */
	float GetMemoryMb() const;

	/** Forgets every picture (tests, a style changed in play). */
	UFUNCTION()
	void Clear();
	UFUNCTION() void HandleNewWorld();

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
		/** A body of the records, and the scale asked for. */
		TSharedPtr<FEvoForm> Form;
		float Scale = 0.f;
		FEvoPictureStand Stand;
	};

	/** A picture by its number: who (a species, an animal or a form of the records), and how. */
	static constexpr int32 Kinds = 5;
	static constexpr int64 CreatureKeys = int64(1) << 40;
	static constexpr int64 FormKeys = int64(1) << 41;
	static constexpr int64 KindKeys = int64(1) << 44;
	/** Each framing has textures of its own shape. */
	static int32 KindOf(int64 Key) { return int32(Key / KindKeys); }
	static int64 SubjectOf(int64 Key) { return Key % KindKeys; }

	FPortrait& Ask(int64 Key);
	static UTexture* Give(const FPortrait& Portrait);
	FIntPoint GetSize(int32 Kind) const;
	int32 GetMost(int32 Kind) const;
	const AEvoPlanet* GetPlanet() const;
	/** Averages of what can be seen: genes read by the visual set, hue, modules. */
	void ReadLooks(const FEvoSpecies& Species, TArray<float>& Out) const;
	bool MakeFormStill(const FEvoForm& Form, float Step, UEvoCreatureRendererComponent::FStill& Out) const;
	/** A picture on its way: posed on the game thread, its skin made by the other threads, then taken on a later frame. */
	struct FShoot
	{
		int64 Key = INDEX_NONE;
		UEvoCreatureRendererComponent::FStill Still;
		TSharedRef<FEvoStillSkin> Skin = MakeShared<FEvoStillSkin>();
		UE::Tasks::FTask Work;
		TArray<float> Looks;
		float GameMs = 0.f;
	};
	/** False: nobody to photograph. */
	bool Begin(int64 Key, FPortrait& Portrait);
	void Finish(const FShoot& Done, FPortrait& Portrait);
	void BuildStage();
	void FreeOldest(int32 Kind);
	/** Large pictures nobody has looked at for a while give their memory back. */
	void LetGo();

	TMap<int64, FPortrait> Portraits;
	void Drop(bool bKeepForms);
	/** Skins are made a few at a time; one picture at most is taken per frame. */
	static constexpr int32 MaxShoots = 3;
	TArray<TUniquePtr<FShoot>> Shoots;
	TUniquePtr<FPreviewScene> Stage;
	/** Owned by the stage. */
	TArray<UInstancedStaticMeshComponent*> StageMeshes;
	USceneCaptureComponent2D* Camera = nullptr;

	/** Every texture made, used or free. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextureRenderTarget2D>> Textures;
	TArray<TWeakObjectPtr<UTextureRenderTarget2D>> FreeTextures[Kinds];
	int32 Made[Kinds] = {};
	double LastLetGo = 0.;

	/** When the stage was built: its first pictures are taken again a little later. */
	double StageTime = 0.;

	/** Colours of the species in the pictures. */
	EEvoPalette Seen = EEvoPalette::Natural;
	mutable TWeakObjectPtr<const AEvoPlanet> CachedPlanet;
	int32 PicturesTaken = 0;
	float LastPictureMs = 0.f;
	float LongestMs[Kinds] = {};
	float SkinMs[Kinds] = {};
	int32 Skins[Kinds] = {};
};
