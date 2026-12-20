// Evolution — import of the creature pieces and gaits made in Blender (Tools/Art/Creatures). Editor only.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvoCreatureArt.generated.h"

class UEvoCreatureVisualSet;

/**
 * Creature art made in Blender (DA_CreatureArt, in /Game/Art, never deleted by the content builder). Tools/Art/Blender/
 * creature_export.py writes OBJ meshes, gait curves and a manifest to Folder; Import From Blender turns every OBJ into
 * /Game/Meshes/Creatures/SM_<name> (existing meshes are rewritten in place) and, when bAssignToVisualSets is set, puts each
 * piece where the manifest says: a skeleton piece (Segment, Limb, Head, Foot) or an organ (Part:<name>) of the visual sets
 * DA_Visuals_<name>, and the gait curves into their skeleton. The content builder runs the same import (category Creatures,
 * and after regenerating the data). Process for the owner: Docs/Art/CREATURES.md.
 */
UCLASS()
class UEvoCreatureArt : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Export folder, relative to the project directory. */
	UPROPERTY(EditAnywhere, Category = "Creature art")
	FString Folder = TEXT("Tools/Art/Creatures");

	/** Assign the imported pieces and gaits to the visual sets named in the manifest (off: only build the meshes). */
	UPROPERTY(EditAnywhere, Category = "Creature art")
	bool bAssignToVisualSets = true;

	/** What the last import did. */
	UPROPERTY(VisibleAnywhere, Category = "Creature art")
	TArray<FString> LastImport;

	/** Rebuilds every mesh of the manifest (rewriting existing ones) and assigns pieces and gaits. */
	UFUNCTION(CallInEditor, Category = "Creature art")
	void ImportFromBlender();

	virtual bool IsEditorOnly() const override { return true; }

	static constexpr const TCHAR* AssetPath = TEXT("/Game/Art/DA_CreatureArt");

	/** The asset, created with its defaults when missing (bCreate). */
	static UEvoCreatureArt* Get(bool bCreate);

	/**
	 * Reads the manifest of Folder, builds the meshes (bRewriteMeshes: also those that exist) and, if bAssign, sets them and the
	 * gaits on the visual sets. Returns false when there is no manifest. Log lines go to OutLog.
	 */
	static bool Import(const FString& Folder, bool bRewriteMeshes, bool bAssign, TArray<FString>& OutLog);
};
