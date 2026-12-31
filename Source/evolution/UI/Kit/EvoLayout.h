// Evolution — what the code counts on in a layout made in the designer: the rows a page writes in, and the pieces it moves on their canvas.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "UObject/ObjectKey.h"

class IWidgetCompilerLog;

namespace EvoRows
{
	/** Pieces of a class under a panel, in the order of the designer; what stands inside one of them is its own business. */
	template <typename T>
	void Find(UWidget* From, TArray<TObjectPtr<T>>& Out)
	{
		const UPanelWidget* Panel = Cast<UPanelWidget>(From);
		for (int32 I = 0; Panel && I < Panel->GetChildrenCount(); ++I)
		{
			if (T* Found = Cast<T>(Panel->GetChildAt(I)))
			{
				Out.Add(Found);
			}
			else
			{
				Find(Panel->GetChildAt(I), Out);
			}
		}
	}

	/** A concrete widget outside the visible tree. */
	EVOLUTION_API UWidget* MakeUnseen(UObject& Owner, const UClass& Class);

	/** Explicit bindings for a native row. Adding a widget property never creates it implicitly. */
	template <typename... T>
	void MakePieces(UObject& Owner, TObjectPtr<T>&... Pieces)
	{
		((Pieces = CastChecked<T>(MakeUnseen(Owner, *T::StaticClass()))), ...);
	}
}

/**
 * Reads what a widget declares (UEvoUserWidget::DeclareLayout), twice. When its Widget Blueprint is compiled: what the layout lacks is an error in the designer,
 * and stops the cooking. When the widget starts: its rows are found, and the log says what is missing.
 */
class EVOLUTION_API FEvoLayoutReader
{
public:
	/** For a widget that starts. */
	explicit FEvoLayoutReader(UWidgetTree& InTree) : Tree(InTree), Host(&InTree) {}
#if WITH_EDITOR
	/** For a Widget Blueprint that is compiled: no row is handed over. */
	FEvoLayoutReader(const UWidgetTree& InTree, IWidgetCompilerLog& InLog) : Tree(InTree), CompileLog(&InLog) {}
#endif

	/**
	 * The page writes in this number of rows under this panel (None: the root), in the order of the designer. It may always count on them: those the layout
	 * lacks are replaced by others that nobody sees. Nothing is said of a panel that is not there: its own binding does it, or allows it.
	 */
	template <typename T>
	void Rows(FName PanelName, int32 Expected, TArray<TObjectPtr<T>>& Out)
	{
		TArray<TObjectPtr<T>> Found;
		UWidget* Panel = PanelName.IsNone() ? Tree.RootWidget.Get() : Tree.FindWidget(PanelName);
		EvoRows::Find(Panel, Found);
		if (Panel && Found.Num() < Expected)
		{
			SayShort(*Panel, *T::StaticClass(), Found.Num(), Expected);
		}
		if (!Host)
		{
			return;
		}
		while (Found.Num() < Expected)
		{
			Found.Add(CastChecked<T>(EvoRows::MakeUnseen(*Host, Found.IsEmpty() ? *T::StaticClass() : *Found[0]->GetClass())));
		}
		Out = MoveTemp(Found);
	}

	/** The code moves these pieces: each one must lie directly on a canvas, or it stays where its panel puts it. */
	void OnCanvas(std::initializer_list<FName> Pieces);

private:
	void SayShort(const UWidget& Panel, const UClass& Family, int32 Found, int32 Expected) const;
	void Say(const FString& Problem) const;

	const UWidgetTree& Tree;
	/** Where the missing rows are made. None: a Blueprint is being compiled. */
	UWidgetTree* Host = nullptr;
#if WITH_EDITOR
	IWidgetCompilerLog* CompileLog = nullptr;
#endif
};

/** Where pieces stand on their canvas. A piece that does not lie on one is left alone. */
namespace EvoCanvas
{
	EVOLUTION_API FVector2D GetPlace(const UWidget* Piece);
	/** The size the designer gave it, or the one its content asks for. */
	EVOLUTION_API FVector2D GetSize(const UWidget* Piece);
	EVOLUTION_API void Move(UWidget* Piece, const FVector2D& Place);
	EVOLUTION_API void Resize(UWidget* Piece, const FVector2D& Size);
}

/**
 * Where the designer put the pieces the code moves out of each other's way. Read once, before anything has moved them: the code only adds to these places, so
 * that a piece moved in the designer is moved in the game.
 */
class EVOLUTION_API FEvoRestingPlaces
{
public:
	void Read(std::initializer_list<const UWidget*> Pieces);
	FVector2D Of(const UWidget* Piece) const;

private:
	TMap<TObjectKey<UWidget>, FVector2D> Places;
};
