// Evolution — commandlet entry point for the content builder.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "EvoBuildContentCommandlet.generated.h"

/**
 * UnrealEditor-Cmd.exe evolution.uproject -run=EvoBuildContent [-Force] [-Only=Meshes,Materials]
 */
UCLASS()
class UEvoBuildContentCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UEvoBuildContentCommandlet();

	virtual int32 Main(const FString& Params) override;
};
