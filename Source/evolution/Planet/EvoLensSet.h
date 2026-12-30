// Evolution — the lenses: what each map of the world is called, what it is for, and its colours, in one asset.

#pragma once

#include "CoreMinimal.h"
#include "Core/EvoTypes.h"
#include "Engine/DataAsset.h"
#include "EvoLensSet.generated.h"

class UTexture2D;

/** Four families on the tray, UEvoLensSet::MaxPerFamily maps each at most. */
UENUM(BlueprintType)
enum class EEvoLensFamily : uint8
{
	Land,
	Food,
	Life,
	Air
};

/** How a map of UEvoSimulation::GetHeatmapLayers is told and painted. */
USTRUCT(BlueprintType)
struct EVOLUTION_API FEvoLensDefinition
{
	GENERATED_BODY()

	/** FEvoHeatmapLayer::Id: "Temperature", "Leaves", "Scent.Prey"... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens")
	EEvoLensFamily Family = EEvoLensFamily::Life;

	/** Word of its tile (empty: the name of the map). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens")
	FText Word;

	/** What it shows and what it is for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens", meta = (MultiLine = true))
	FText Note;

	/** Words at both ends of its scale (empty: the bounds in figures). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens")
	FText Low;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens")
	FText High;

	/** From the least to the most, evenly spaced (empty: those of the factor, of the food or of the terrain component). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens")
	TArray<FLinearColor> Colours;

	/** Where there is nothing the relief stays, in light grey: the first colour is not used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lens")
	bool bOverRelief = true;
};

/** A map at its place on the tray. */
struct FEvoLens
{
	/** Index in the list of the maps. */
	int32 Map = 0;
	EEvoLensFamily Family = EEvoLensFamily::Life;
	FText Word;
	FText Note;
	UTexture2D* Picture = nullptr;
};

UCLASS(BlueprintType)
class EVOLUTION_API UEvoLensSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UEvoLensSet();

	/** Lenses of the project (Project Settings > Evolution > Interface), or the defaults of the code. */
	static const UEvoLensSet& Get();

	static constexpr int32 MaxPerFamily = 10;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Null for a map nobody described: it is shown with its own name, legend and colours. */
	const FEvoLensDefinition* Find(FName Id) const;

	/** Every map in the order of the tray, family after family. A map without a definition (a new food, a new factor) ends the family of its kind. */
	TArray<FEvoLens> Arrange(const TArray<FEvoHeatmapLayer>& Maps) const;

	/** The one after a map in that order (key H). */
	int32 GetNext(const TArray<FEvoHeatmapLayer>& Maps, int32 Shown) const;

	static FText GetFamilyName(EEvoLensFamily Family);

	/** In the order of the tray. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lenses", meta = (TitleProperty = "Id"))
	TArray<FEvoLensDefinition> Lenses;

	/** Pictogram of each map, by its Id; and of a map without one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lenses")
	TMap<FName, TObjectPtr<UTexture2D>> Pictures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lenses")
	TObjectPtr<UTexture2D> OtherPicture;

	/** Relief kept under a map: low and high land, shallow and deep sea. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief")
	FLinearColor LowLand = FLinearColor(0.34f, 0.355f, 0.35f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief")
	FLinearColor HighLand = FLinearColor(0.62f, 0.64f, 0.635f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief")
	FLinearColor ShallowSea = FLinearColor(0.10f, 0.135f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Relief")
	FLinearColor DeepSea = FLinearColor(0.035f, 0.055f, 0.065f);

	/** Colour of the relief at an altitude (below 0: under the sea). */
	FLinearColor GetRelief(float Altitude) const;
};
