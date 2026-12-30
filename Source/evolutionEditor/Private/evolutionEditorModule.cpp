// Evolution — editor module.

#include "Containers/Ticker.h"
#include "EvoBlenderModels.h"
#include "Misc/App.h"
#include "Modules/ModuleManager.h"

class FEvoEditorModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// For somebody who works in it, not for a test nor a command.
		if (GIsEditor && !IsRunningCommandlet() && !FApp::IsUnattended()) { Models = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&UEvoBlenderModels::Answer), 1.f); }
	}
	virtual void ShutdownModule() override { FTSTicker::RemoveTicker(Models); }

private:
	FTSTicker::FDelegateHandle Models;
};

IMPLEMENT_MODULE(FEvoEditorModule, evolutionEditor);
