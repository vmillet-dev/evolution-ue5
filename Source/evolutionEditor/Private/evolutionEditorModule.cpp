// Evolution — editor module.

#include "Containers/Ticker.h"
#include "Editor.h"
#include "EvoBlenderModels.h"
#include "Misc/App.h"
#include "Modules/ModuleManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"

#define LOCTEXT_NAMESPACE "EvoEditorModule"

class FEvoEditorModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		if (!GIsEditor || IsRunningCommandlet()) { return; }
		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FEvoEditorModule::AddMenu));
		// For somebody who works in it, not for a test.
		if (!FApp::IsUnattended()) { Models = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&UEvoBlenderModels::Answer), 1.f); }
	}

	virtual void ShutdownModule() override
	{
		FTSTicker::RemoveTicker(Models);
		UToolMenus::UnRegisterStartupCallback(this);
		UToolMenus::UnregisterOwner(this);
	}

private:
	/** Tools > Update From Blender, in every window of the editor: that of a model too, where the result is looked at. */
	void AddMenu()
	{
		FToolMenuOwnerScoped Owner(this);
		FToolMenuSection& Section = UToolMenus::Get()->ExtendMenu("MainFrame.MainMenu.Tools")->FindOrAddSection("Evolution", LOCTEXT("Evolution", "Evolution"));
		Section.AddMenuEntry("UpdateFromBlender", LOCTEXT("UpdateFromBlender", "Update From Blender"),
			LOCTEXT("UpdateFromBlenderTip", "Checks the models that changed in Blender and brings them into the project, as Tools/Models.ps1 does. Settings: Content/Art/DA_BlenderModels."),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Import"),
			FUIAction(FExecuteAction::CreateLambda([]() { if (UEvoBlenderModels* Project = UEvoBlenderModels::OfProject()) { Project->UpdateFromBlender(); } }),
				// Not in the middle of a game played in the editor.
				FCanExecuteAction::CreateLambda([]() { return GEditor && !GEditor->IsPlaySessionInProgress(); })));
	}

	FTSTicker::FDelegateHandle Models;
};

IMPLEMENT_MODULE(FEvoEditorModule, evolutionEditor);

#undef LOCTEXT_NAMESPACE
