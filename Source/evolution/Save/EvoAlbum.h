// Evolution — the photographs of the player: each with a small card, in a folder of their own.

#pragma once

#include "CoreMinimal.h"
#include "Save/EvoStore.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Pipe.h"
#include "Tickable.h"
#include "EvoAlbum.generated.h"

class UTexture2D;

/** What a photograph says of itself. */
USTRUCT()
struct EVOLUTION_API FEvoPhotoCard
{
	GENERATED_BODY()

	/** Never used twice. */
	UPROPERTY() int32 Number = 0;
	/** Universal time. */
	UPROPERTY() FDateTime TakenAt;
	/** The two lines of the postcard: "Nima, in the early morning", "Plain in the north, midsummer, year 2". Kept as texts: another language says them again. */
	UPROPERTY() FText Title;
	UPROPERTY() FText Line;

	/** Who is on it (INDEX_NONE: a landscape). Numbers of animals only mean something in their own game. */
	UPROPERTY() int32 Creature = INDEX_NONE;
	UPROPERTY() int32 SpeciesId = INDEX_NONE;
	UPROPERTY() FText Species;
	UPROPERTY() int64 GameId = 0;
	UPROPERTY() uint32 Planet = 0;
	UPROPERTY() FText PlanetName;
	/** When and where, on the planet; the hour is that of the light. */
	UPROPERTY() int32 Cell = INDEX_NONE;
	UPROPERTY() float Seconds = 0.f;
	UPROPERTY() float Hour = 12.f;

	UPROPERTY() int32 Width = 0;
	UPROPERTY() int32 Height = 0;
	/** The postcard beside it, to be shared: "0007 Nima, in the early morning.jpg". */
	UPROPERTY() FString Postcard;
};

/**
 * Saved/Photos holds two files per photograph: <number>.evo (its card, a small picture, the whole one) and the postcard, an ordinary picture with its two lines. Files are written whole or
 * not at all, by another thread; none is ever written over. There is room for so many of them: a full album says so, it never throws one away by itself.
 */
UCLASS()
class EVOLUTION_API UEvoAlbumSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UEvoAlbumSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return !IsTemplate() && Disk.IsValid(); }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UEvoAlbumSubsystem, STATGROUP_Tickables); }

	static constexpr int32 MaxPhotos = 200;

	/** Last taken first. */
	const TArray<FEvoPhotoCard>& GetPhotos() const { return Photos; }
	const FEvoPhotoCard* Find(int32 Number) const { return Photos.FindByPredicate([Number](const FEvoPhotoCard& P) { return P.Number == Number; }); }
	bool IsFull() const { return Photos.Num() + Writing >= MaxPhotos; }
	bool IsWriting() const { return Writing > 0; }
	/** Of one animal of this game, the last taken first. */
	TArray<int32> FindOf(int64 GameId, int32 Creature) const;

	/** Keeps a photograph and its postcard (the same size). Done, on the game thread: the card, or null and why. */
	void Add(FEvoPhotoCard Card, TArray<FColor>&& Picture, TArray<FColor>&& Postcard, TFunction<void(const FEvoPhotoCard*, const FText&)> Done);
	/** Takes both files away, for good: whoever calls it has asked the player. */
	bool Delete(int32 Number);

	/** Its picture, small or whole; null as long as it is not there: ask again at each refresh. */
	UTexture2D* GetPicture(int32 Number, bool bWhole);
	/** Counts what was asked and drawn (checks). */
	int32 GetNumLoaded() const { return Loaded.Num(); }

	const FString& GetFolder() const { return Folder; }
	void OpenFolder() const;
	/** Waits for everything under way (checks, the end of the game). */
	void Settle();
	/** The folder read again, as at the start of the game (checks). */
	void Reopen();

private:
	FString PathOf(int32 Number) const { return Folder / FString::Printf(TEXT("%04d.evo"), Number); }
	void ClearScriptFolder() const;
	static uint32 KeyOf(int32 Number, bool bWhole) { return uint32(Number) * 2u + (bWhole ? 1u : 0u); }

	struct FPicture { int32 Width = 0, Height = 0; TArray<FColor> Pixels; };
	struct FLoaded { TWeakObjectPtr<UTexture2D> Texture; double Asked = 0.; };

	FString Folder;
	TUniquePtr<UE::Tasks::FPipe> Disk;
	TArray<FEvoPhotoCard> Photos;
	int32 Greatest = 0;
	int32 Writing = 0;
	TMap<uint32, FLoaded> Loaded;
	TMap<uint32, UE::Tasks::TTask<TSharedPtr<FPicture>>> Coming;
	/** What the other thread has finished, in order. */
	TSharedPtr<TQueue<TFunction<void()>, EQueueMode::Mpsc>> Finished;
	UPROPERTY(Transient) TMap<uint32, TObjectPtr<UTexture2D>> Textures;
};
