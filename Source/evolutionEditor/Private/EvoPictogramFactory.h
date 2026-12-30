// Evolution — a pictogram dropped in the Content Browser as an SVG file becomes the texture of a sign.

#pragma once

#include "CoreMinimal.h"
#include "EditorReimportHandler.h"
#include "Factories/Factory.h"
#include "EvoPictogramFactory.generated.h"

/**
 * One SVG file per sign, kept in Tools/Art/Icons. The texture is white and its alpha is the drawing: the interface gives it its colour (UEvoPicture). Then name the
 * sign in DA_UIStyle > Signs. The file changed, Reimport draws the texture again.
 */
UCLASS()
class UEvoPictogramFactory : public UFactory, public FReimportHandler
{
	GENERATED_BODY()

public:
	UEvoPictogramFactory();

	virtual UObject* FactoryCreateFile(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, const FString& Filename, const TCHAR* Parms, FFeedbackContext* Warn, bool& bOutOperationCanceled) override;

	virtual bool CanReimport(UObject* Obj, TArray<FString>& OutFilenames) override;
	virtual void SetReimportPaths(UObject* Obj, const TArray<FString>& NewReimportPaths) override;
	virtual EReimportResult::Type Reimport(UObject* Obj) override;

private:
	/** False: nothing to draw in this file. */
	static bool Draw(const FString& Filename, class UTexture2D& Into);
};
