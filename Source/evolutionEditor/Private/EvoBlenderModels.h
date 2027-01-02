// Evolution — the models made in Blender: one command checks them, makes them ready and brings them into the project. Editor only.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "Engine/DataAsset.h"
#include "EvoBlenderModels.generated.h"

class UInterchangePipelineBase;
class UMaterialInterface;
class UWorld;

/** What a folder of files holds, and so how its models are checked and made ready (Tools/Art/Blender/passage). */
UENUM()
enum class EEvoModelKind : uint8
{
	/** Pieces of animals: skeletal meshes, all made around gabarit.blend, that Nanite thins out from afar. */
	Pieces,
	/** Everything else, a tree, a flower or a stone: static meshes as they are in Blender, with their own materials and pictures. A new family needs nothing here. */
	Models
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

	/** Import settings of Unreal for its models: an Interchange pipeline. */
	UPROPERTY(EditAnywhere, Category = "Source")
	TSoftObjectPtr<UInterchangePipelineBase> Pipeline;

	/** Given to a new model; a material made in Blender becomes an instance of it, with what it says there. A model on which another one was put keeps it. */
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

	/** Models written, with their triangles. */
	TArray<FString> Changed;
	/** Pictures and materials written for them. */
	TArray<FString> Dressed;
	/** What went through, but not as it looks in Blender. */
	TArray<FString> Remarks;
	/** Models that were up to date: neither they nor their files were touched. */
	int32 Same = 0;
	/** Package of the first model that no longer looks as it did, by its shape or by what it wears. */
	FString Latest;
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
	/** The folders of the project. */
	UEvoBlenderModels();

	UPROPERTY(EditAnywhere, Category = "Models", meta = (TitleProperty = "Files"))
	TArray<FEvoModelSource> Sources;

	/** Trunks also made with their empty places for a limb closed beforehand: an animal that wears one has no cap to draw. Each entry gives the places in use, from 0 at the
	 *  rear to 7: "16" is an ordinary quadruped. An animal that stands in a way that is not here wears the open trunk and its caps. */
	UPROPERTY(EditAnywhere, Category = "Pieces of animals")
	TArray<FString> ClosedTrunks = { TEXT("16") };

	/** Heads also made with their skin open where a sense stands, on both sides: the skin of an ear goes on from there. Each entry gives the places in use, from 0 to 7: "0" is a
	 *  pair of ears. What stands on a place that is not open is planted in the skin. */
	UPROPERTY(EditAnywhere, Category = "Pieces of animals")
	TArray<FString> OpenHeads = { TEXT("0") };

	/** Pixels a metre of the pictures that Blender paints for a model. Those that somebody put in a material keep their own size. */
	UPROPERTY(EditAnywhere, Category = "Pictures", meta = (ClampMin = "16", ClampMax = "4096"))
	int32 PictureDetail = 256;

	/** Side of the largest picture given to the game, in pixels. */
	UPROPERTY(EditAnywhere, Category = "Pictures", meta = (ClampMin = "64", ClampMax = "8192"))
	int32 LargestPicture = 2048;

	/** Map where a model that has just changed is looked at, on the planet and under the sky of the game. None: nothing opens. */
	UPROPERTY(EditAnywhere, Category = "Models")
	TSoftObjectPtr<UWorld> Stage = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Tests/L_ModelStage.L_ModelStage")));

	/** What the last update of this session said. */
	UPROPERTY(VisibleAnywhere, Transient, Category = "Models")
	TArray<FString> LastUpdate;

	/** The same as Tools/Models.ps1: checks and imports what changed, saves the assets, and says what it did in a notification. Then opens the stage on what changed. */
	UFUNCTION(CallInEditor, Category = "Models")
	void UpdateFromBlender();

	/** Opens the stage on that model. BP_ModelStage does the rest: the light, the wind, and the size and the colours that the flora gives to its plants. */
	void Show(UObject& Model) const;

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
