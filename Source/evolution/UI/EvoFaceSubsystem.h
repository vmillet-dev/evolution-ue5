// Evolution — the planets kept, as the pages show them: their globe, their animals, the world as it was left.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/EvoPortraitSubsystem.h"
#include "Planet/EvoGlobePainter.h"
#include "Save/EvoPlanetFace.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Task.h"
#include "Tickable.h"
#include "EvoFaceSubsystem.generated.h"

class AEvoPlanet;
class UEvoPlanetSubsystem;
class UTexture2D;

/** One of the animals of a planet that is not on the screen. */
struct FEvoFaceForm
{
	FEvoForm Form;
	FText Species;
	int32 Living = 0;
};

/**
 * Asked for at each refresh, null until it is there. Everything is read, painted and unpacked by other threads, one planet after the other. A save of the former
 * versions has no face: it is made once from its world, read apart and never shown, then kept beside its file.
 */
UCLASS()
class EVOLUTION_API UEvoFaceSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UEvoFaceSubsystem* Get(const UObject* WorldContextObject);

	/** Its map, for a UEvoGlobeDisc. */
	UTexture2D* GetGlobe(uint32 Planet, int32 Number);
	/** Up to five, the most numerous first; empty until they are read. */
	const TArray<FEvoFaceForm>& GetAnimals(uint32 Planet, int32 Number);
	/** The world as the player left it; null: it is on its way, or there is none (HasPicture). */
	UTexture2D* GetPicture(uint32 Planet, int32 Number);
	/** False as long as its face is not read. */
	bool HasPicture(uint32 Planet, int32 Number);
	/** Everything it has is there. */
	bool IsReady(uint32 Planet, int32 Number);
	TSharedPtr<const FEvoPlanetFace> GetFace(uint32 Planet, int32 Number) { return Ask(Planet, Number).Face; }

	/** Faces made from a whole world since the start (checks). */
	int32 GetNumMade() const { return Made; }
	float GetMadeMs() const { return MadeMs; }

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return !IsTemplate() && !Entries.IsEmpty(); }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoFaceSubsystem, STATGROUP_Tickables); }

private:
	struct FEntry
	{
		uint32 Planet = 0;
		int32 Number = 0;
		TSharedPtr<const FEvoPlanetFace> Face;
		TArray<FEvoFaceForm> Animals;
		UTexture2D* Globe = nullptr;
		UTexture2D* Picture = nullptr;
		bool bWantsPicture = false, bNoPicture = false, bNoGlobe = false;
		/** Nothing can be made of it: it is not asked for again. */
		bool bHopeless = false;
		double AskedAt = 0.;
	};
	FEntry& Ask(uint32 Planet, int32 Number);
	void ReadForms(FEntry& Entry) const;
	/** The world of a former save, put back where nobody sees it, for its face. */
	void MakeFace(UEvoPlanetSubsystem& Planets, FEntry& Entry, const AEvoPlanet& Like);

	TArray<TUniquePtr<FEntry>> Entries;
	/** Holds the textures of the entries. */
	UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Textures;
	FEvoGlobePainter Painter = FEvoGlobePainter(1024);
	uint64 Painting = 0;
	struct FUnpacked { int32 Width = 0, Height = 0; TArray<FColor> Pixels; };
	UE::Tasks::TTask<FUnpacked> Unpacking;
	uint64 UnpackingFor = 0;
	uint64 MakingFor = 0;
	int32 Made = 0;
	float MadeMs = 0.f;
};
