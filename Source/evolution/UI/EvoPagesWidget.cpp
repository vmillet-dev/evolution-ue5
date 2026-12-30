// Evolution — the pages over the world.

#include "UI/EvoPagesWidget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Editor/WidgetCompilerLog.h"

#define LOCTEXT_NAMESPACE "EvoUI"

UEvoPageWidget* UEvoPagesWidget::FindPage(const UClass* Class) const
{
	const TObjectPtr<UEvoPageWidget>* Found = Made.FindByPredicate([Class](const UEvoPageWidget* Page) { return Page->IsA(Class); });
	return Found ? *Found : nullptr;
}

UEvoPageWidget* UEvoPagesWidget::MakePage(const UClass* Class)
{
	if (UEvoPageWidget* Page = FindPage(Class)) { return Page; }
	const int32 Place = Classes.IndexOfByPredicate([Class](const TSubclassOf<UEvoPageWidget>& One) { return One && One->IsChildOf(Class); });
	if (!ensureMsgf(Place != INDEX_NONE, TEXT("%s: no page of the class %s in Classes"), *GetClass()->GetName(), *Class->GetName())) { return nullptr; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Evo_MakePage);
	UEvoPageWidget* Page = CreateWidget<UEvoPageWidget>(this, Classes[Place]);
	UCanvasPanelSlot* Frame = Screen->AddChildToCanvas(Page);
	Frame->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	Frame->SetOffsets(FMargin(0.f));
	// While one fades out and another in: always the same one in front.
	Frame->SetZOrder(Place);
	Page->OnChanged.AddUniqueDynamic(this, &ThisClass::HandleChanged);
	Made.Add(Page);
	return Page;
}

UEvoPageWidget* UEvoPagesWidget::GetOpen() const
{
	const TObjectPtr<UEvoPageWidget>* Found = Made.FindByPredicate([](const UEvoPageWidget* Page) { return Page->IsOpen(); });
	return Found ? *Found : nullptr;
}

#if WITH_EDITOR
void UEvoPagesWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);
	if (Classes.Contains(nullptr))
	{
		CompileLog.Error(INVTEXT("Classes has an empty place: name the page that goes there, or take the place away."));
	}
}
#endif

bool UEvoPagesWidget::Open(UEvoPageWidget* Page, int32 Subject)
{
	if (!Page)
	{
		return false;
	}
	UEvoPageWidget* Behind = GetOpen();
	const bool bKeys = Behind && Behind != Page && Behind->HasFocusInside(), bWalking = EvoKit::IsWalking();
	OnOpening.ExecuteIfBound();
	if (!Behind) { Trail.Reset(); }
	else if (Behind != Page)
	{
		// A page already on the way back: the way made since then is forgotten, never a loop.
		const int32 Known = Trail.IndexOfByPredicate([Page](const FStep& Step) { return Step.Page == Page; });
		if (Known != INDEX_NONE) { Trail.SetNum(Known); }
		else { Trail.Add({ Behind, Behind->GetSubject(), Behind->GetLastFocus() }); }
		Behind->Close();
	}
	Page->ShowSubject(Subject);
	if (bKeys)
	{
		Page->TakeFocus(bWalking);
	}
	return true;
}

void UEvoPagesWidget::CloseAll()
{
	Trail.Reset();
	for (UEvoPageWidget* Page : Made) { Page->Close(); }
}

bool UEvoPagesWidget::StepBack(bool bWholePage)
{
	UEvoPageWidget* Page = GetOpen();
	if (!Page) { return false; }
	if (!bWholePage && Page->GoBack()) { return true; }
	const FStep Step = Trail.IsEmpty() ? FStep() : Trail.Pop();
	const bool bKeys = Page->HasFocusInside(), bWalking = EvoKit::IsWalking();
	Page->Close();
	if (!Step.Page.IsValid()) { return true; }
	Step.Page->ShowSubject(Step.Subject);
	if (bKeys) { Step.Page->TakeFocus(bWalking, Step.Focus); }
	return true;
}

FText UEvoPagesWidget::GetBackName() const { return Trail.IsEmpty() || !Trail.Last().Page.IsValid() ? LOCTEXT("BackPlanet", "The planet") : Trail.Last().Page->GetPageName(); }

bool UEvoPagesWidget::CoversPoint(const FVector2D& ScreenPoint) const { return Made.ContainsByPredicate([&ScreenPoint](const UEvoPageWidget* Page) { return Answers(Page, ScreenPoint); }); }

bool UEvoPagesWidget::ReadTip(const FVector2D& ScreenPoint, FEvoTip& OutTip, FGeometry& OutAnchor) const
{
	const UEvoPageWidget* Page = GetOpen();
	return Page && Page->IsVisible() && Page->ReadTip(ScreenPoint, OutTip, OutAnchor);
}

#undef LOCTEXT_NAMESPACE
