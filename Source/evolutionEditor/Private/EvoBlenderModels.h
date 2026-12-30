// Evolution — the models made in Blender: one command checks them, makes them ready and brings them into the project. Editor only.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "Engine/DataAsset.h"
#include "EvoBlenderModels.generated.h"

class UInterchangePipelineBase;
class UMaterialInterface;

/** What a folder of files holds, and so how its models are checked and made ready (Tools/Art/Blender/passage). */
UENUM()
enum class EEvoModelKind : uint8
{
	/** Pieces of animals: skeletal meshes, all made around gabarit.blend. */
	Pieces,
	/** Whole trees: static meshes, with levels of detail and the material of the game. */
	Trees,
	/** Everything else, whatever its family: static meshes as they are in Blender, with their own materials and pictures. A new family needs nothing here. */
	Decor
};

/** One level of detail of a piece of animal, made from the one that is modelled. The first one is the piece itself. */
USTRUCT()
struct FEvoPieceLevel
{
	GENERATED_BODY()

	/** Share of the triangles of the skin. More are kept where the skin would leave the body. */
	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0.02", ClampMax = "1"))
	float Skin = 1.f;

	/** Share of the locks: the first ones of an order that covers the skin evenly. */
	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0", ClampMax = "1"))
	float Locks = 1.f;

	/** How much wider and longer they get, in place of those that are gone. */
	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "1", ClampMax = "4"))
	float LockWidth = 1.f;

	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "1", ClampMax = "4"))
	float LockLength = 1.f;

	/** Only the locks that draw an animal from afar: neck, back and tail. The material is told to paint the others. */
	UPROPERTY(EditAnywhere, Category = "Level")
	bool bOutlineOnly = false;

	/** Two triangles a lock. */
	UPROPERTY(EditAnywhere, Category = "Level")
	bool bSimpleLocks = false;
};

/** One level of detail of a tree, made from the one that is modelled. */
USTRUCT()
struct FEvoTreeLevel
{
	GENERATED_BODY()

	/** Share of the leaves: the first ones of an order that covers the crown evenly. */
	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0", ClampMax = "1"))
	float Leaves = 1.f;

	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "1", ClampMax = "4"))
	float LeafSize = 1.f;

	/** Two triangles a leaf. */
	UPROPERTY(EditAnywhere, Category = "Level")
	bool bSimpleLeaves = false;

	/** Share of the triangles of the wood. */
	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0.02", ClampMax = "1"))
	float Wood = 1.f;

	/** Triangles of the volume that closes the crown under its leaves. */
	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0", ClampMax = "2000"))
	int32 Volume = 130;

	/** The volume is what shows: the material paints leaves on it. */
	UPROPERTY(EditAnywhere, Category = "Level")
	bool bPainted = false;

	/** Size of the tree on screen under which this level takes over from the one before, 1 when it fills the screen. */
	UPROPERTY(EditAnywhere, Category = "Level", meta = (ClampMin = "0", ClampMax = "1"))
	float Screen = 1.f;
};

/** A folder of Blender files, and where its models go. */
USTRUCT()
struct FEvoModelSource
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Source")
	EEvoModelKind Kind = EEvoModelKind::Pieces;

	/** Folder of the .blend files, relative to the project. */
	UPROPERTY(EditAnywhere, Category = "Source")
	FString Files;

	/** Folder of the assets, such as /Game/Meshes/Animals. */
	UPROPERTY(EditAnywhere, Category = "Source")
	FString Content;

	/** Import settings of Unreal: an Interchange pipeline. */
	UPROPERTY(EditAnywhere, Category = "Source")
	TSoftObjectPtr<UInterchangePipelineBase> Pipeline;

	/** Given to a new model; the decor gets instances of it, with what its materials say in Blender. A model on which another one was put keeps it. */
	UPROPERTY(EditAnywhere, Category = "Source")
	TSoftObjectPtr<UMaterialInterface> Material;
};

/** What an update did. */
struct FEvoModelReport
{
	struct FRefused
	{
		/** Name of the object in its file. */
		FString Name;
		FString File;
		/** What is wrong with it, in words for whoever models it. */
		TArray<FString> Reasons;
	};

	/** Models written, with their triangles from near to far. */
	TArray<FString> Changed;
	/** Pictures and materials written for them. */
	TArray<FString> Dressed;
	/** What went through, but not as it looks in Blender. */
	TArray<FString> Remarks;
	/** Models that were up to date: neither they nor their files were touched. */
	int32 Same = 0;
	/** Models that would break an animal. Unreal keeps the ones it had. */
	TArray<FRefused> Refused;
	TArray<FString> Errors;

	bool Succeeded() const { return Refused.IsEmpty() && Errors.IsEmpty(); }
	TArray<FString> Lines() const;
};

/**
 * The models made in Blender (DA_BlenderModels, in /Game/Art). The .blend files are the source: this reads them and never writes them. For each file changed since the
 * last time, a Blender without window checks its models and makes them ready (Tools/Art/Blender/passage), then the importer of Unreal brings them in. An asset knows
 * the MD5 of what it was made from: a model that did not change is left alone. Launched by Tools/Models.ps1, by the Tools menu of the editor, or by the button here.
 * Process: Docs/Art/PASSAGE.md.
 */
UCLASS()
class UEvoBlenderModels : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The folders of the project, and levels of detail to begin with: the measures of the overhaul will settle them (Docs/Art/UNIVERS.md, lots V1 and A1). */
	UEvoBlenderModels();

	UPROPERTY(EditAnywhere, Category = "Models", meta = (TitleProperty = "Files"))
	TArray<FEvoModelSource> Sources;

	/** Levels of detail of every piece of animal, nearest first. An animal changes level as a whole: the collars of a level only fit each other. */
	UPROPERTY(EditAnywhere, Category = "Levels of detail")
	TArray<FEvoPieceLevel> PieceLevels;

	/** Levels of detail of every tree, nearest first. */
	UPROPERTY(EditAnywhere, Category = "Levels of detail")
	TArray<FEvoTreeLevel> TreeLevels;

	/** Pixels a metre of the pictures that Blender paints for the decor. Those that somebody put in a material keep their own size. */
	UPROPERTY(EditAnywhere, Category = "Pictures of the decor", meta = (ClampMin = "16", ClampMax = "4096"))
	int32 PictureDetail = 512;

	/** Side of the largest picture given to the game, in pixels. */
	UPROPERTY(EditAnywhere, Category = "Pictures of the decor", meta = (ClampMin = "64", ClampMax = "8192"))
	int32 LargestPicture = 2048;

	/** What the last update of this session said. */
	UPROPERTY(VisibleAnywhere, Transient, Category = "Models")
	TArray<FString> LastUpdate;

	/** The same as Tools/Models.ps1: checks and imports what changed, saves the assets, and says what it did in a notification. */
	UFUNCTION(CallInEditor, Category = "Models")
	void UpdateFromBlender();

	/** /Game/Art/DA_BlenderModels, or nothing. */
	static UEvoBlenderModels* OfProject();

	/** The same for whoever wants the details. */
	FEvoModelReport Update() const;

	/** Program that reads the files: the BLENDER environment variable, or the latest one installed. Empty: none. */
	static FString FindBlender();

	/** Where Blender leaves the models it made ready. Nothing there is kept: it can be deleted at any time. */
	static FString WorkFolder();

	/** Updates /Game/Art/DA_BlenderModels, and leaves what it says in WorkFolder()/report.txt. False: something was refused or went wrong. */
	static bool Run();

	/** Tools/Models.ps1 found this editor open and asked it to do the work: two programs cannot write the same assets. Called every second. */
	static bool Answer(float Seconds);

	virtual bool IsEditorOnly() const override { return true; }
};

/** Tools/Models.ps1 when the editor is closed. */
UCLASS()
class UEvoModelsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
