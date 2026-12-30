// Evolution — what the code counts on in a layout made in the designer.

#include "UI/Kit/EvoLayout.h"
#include "Core/EvoTypes.h"
#include "Blueprint/UserWidget.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/Spacer.h"
#include "Editor/WidgetCompilerLog.h"

// ------------------------------------------------------------------------------------------------ Reading

void FEvoLayoutReader::Say(const FString& Problem) const
{
#if WITH_EDITOR
	if (CompileLog)
	{
		CompileLog->Error(FText::AsCultureInvariant(Problem));
		return;
	}
#endif
	const UUserWidget* Page = Tree.GetTypedOuter<UUserWidget>();
	UE_LOG(LogEvolution, Error, TEXT("%s: %s"), Page ? *Page->GetClass()->GetName() : *Tree.GetPathName(), *Problem);
}

void FEvoLayoutReader::SayShort(const UWidget& Panel, const UClass& Family, int32 Found, int32 Expected) const
{
	Say(FString::Printf(TEXT("%s holds %d of the %d %s this page writes in. Put the others back under it."), *Panel.GetName(), Found, Expected, *Family.GetName()));
}

void FEvoLayoutReader::OnCanvas(std::initializer_list<FName> Pieces)
{
	for (const FName Name : Pieces)
	{
		const UWidget* Piece = Tree.FindWidget(Name);
		if (Piece && !Cast<UCanvasPanelSlot>(Piece->Slot))
		{
			Say(FString::Printf(TEXT("%s is moved by the code: it must lie directly on a Canvas Panel."), *Name.ToString()));
		}
	}
}

UWidget* EvoRows::MakeUnseen(UWidgetTree& Tree, const UClass& Class)
{
	// The families are abstract, so that only their layouts are placed on a page. This one is never shown.
	const FScopedAllowAbstractClassAllocation AllowAbstract;
	const UClass* Made = &Class == UWidget::StaticClass() ? USpacer::StaticClass() : &Class == UPanelWidget::StaticClass() ? UOverlay::StaticClass() : &Class;
	UWidget* Widget = NewObject<UWidget>(&Tree, Made, NAME_None, RF_Transient);
	UUserWidget* Row = Cast<UUserWidget>(Widget);
	if (!Row)
	{
		return Widget;
	}
	Row->Initialize();
	// A layout has bound its pieces. Without one they are made here: whoever writes in a row never asks whether they are there.
	for (TFieldIterator<FObjectProperty> It(Made); It && !Made->HasAnyClassFlags(CLASS_CompiledFromBlueprint); ++It)
	{
		const UClass* Owner = It->GetOwnerClass();
		const bool bPiece = It->PropertyClass->IsChildOf<UWidget>() && Owner->IsChildOf<UUserWidget>() && Owner != UUserWidget::StaticClass();
		if (bPiece && !It->GetObjectPropertyValue_InContainer(Row))
		{
			It->SetObjectPropertyValue_InContainer(Row, MakeUnseen(Tree, *It->PropertyClass));
		}
	}
	return Widget;
}

// ------------------------------------------------------------------------------------------------ Places

FVector2D EvoCanvas::GetPlace(const UWidget* Piece)
{
	const UCanvasPanelSlot* Frame = Piece ? Cast<UCanvasPanelSlot>(Piece->Slot) : nullptr;
	return Frame ? Frame->GetPosition() : FVector2D::ZeroVector;
}

FVector2D EvoCanvas::GetSize(const UWidget* Piece)
{
	const UCanvasPanelSlot* Frame = Piece ? Cast<UCanvasPanelSlot>(Piece->Slot) : nullptr;
	if (Frame && !Frame->GetAutoSize())
	{
		return Frame->GetSize();
	}
	return Piece ? FVector2D(Piece->GetDesiredSize()) : FVector2D::ZeroVector;
}

void EvoCanvas::Move(UWidget* Piece, const FVector2D& Place)
{
	if (UCanvasPanelSlot* Frame = Piece ? Cast<UCanvasPanelSlot>(Piece->Slot) : nullptr)
	{
		Frame->SetPosition(Place);
	}
}

void EvoCanvas::Resize(UWidget* Piece, const FVector2D& Size)
{
	if (UCanvasPanelSlot* Frame = Piece ? Cast<UCanvasPanelSlot>(Piece->Slot) : nullptr)
	{
		Frame->SetSize(Size);
	}
}

void FEvoRestingPlaces::Read(std::initializer_list<const UWidget*> Pieces)
{
	for (const UWidget* Piece : Pieces)
	{
		Places.Add(Piece, EvoCanvas::GetPlace(Piece));
	}
}

FVector2D FEvoRestingPlaces::Of(const UWidget* Piece) const { return Places.FindRef(Piece, FVector2D::ZeroVector); }
