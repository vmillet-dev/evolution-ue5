// Evolution — what the player may choose in the options.

#include "Core/EvoOptionChoices.h"
#include "Core/EvoOptions.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	/** The values behind the answers that are not a switch nor a list of their own. */
	const int32 FrameAnswers[] = { 60, 120, 144, 0 };
	const int32 KeepAnswers[] = { 2, 5, 10 };
	const int32 ScaleAnswers[] = { 90, 100 };
	const TCHAR* const LanguageAnswers[] = { TEXT("fr"), TEXT("en") };

	template <int32 N>
	int32 FindAnswer(const int32 (&Answers)[N], int32 Value)
	{
		return MakeArrayView(Answers).Find(Value);
	}

	/** An option kept by Evolution: how its answer is read from a value, and a value written from an answer (Index). */
#define EVO_CHOICE(OptionName, Count, Field, ReadValue, WriteValue) \
	{ \
		TEXT(OptionName), Count, \
		[](const UEvoOptions& Options) { const auto Value = Options.GetKept().Field; return static_cast<int32>(ReadValue); }, \
		[](UEvoOptions& Options, int32 Index) { Options.Change([Index](FEvoOptionValues& Values) { Values.Field = WriteValue; }); } \
	}
#define EVO_SWITCH(OptionName, Field) EVO_CHOICE(OptionName, 2, Field, Value, Index > 0)

	const FEvoOptionChoice Choices[] =
	{
		// Kept by the engine.
		{ TEXT("Quality"), 3, [](const UEvoOptions& Options) { return static_cast<int32>(Options.GetQuality()); }, [](UEvoOptions& Options, int32 Index) { Options.SetQuality(static_cast<EEvoQuality>(Index)); } },
		{ TEXT("Window"), 3, [](const UEvoOptions& Options) { return static_cast<int32>(Options.GetWindow()); }, [](UEvoOptions& Options, int32 Index) { Options.SetWindow(static_cast<EEvoWindow>(Index)); } },
		{ TEXT("Rate"), UE_ARRAY_COUNT(FrameAnswers), [](const UEvoOptions& Options) { return FindAnswer(FrameAnswers, Options.GetFrames()); }, [](UEvoOptions& Options, int32 Index) { Options.SetFrames(FrameAnswers[Index]); } },
		{ TEXT("Language"), UE_ARRAY_COUNT(LanguageAnswers), [](const UEvoOptions&) { return UEvoOptions::GetLanguage() == LanguageAnswers[0] ? 0 : 1; }, [](UEvoOptions&, int32 Index) { UEvoOptions::SetLanguage(LanguageAnswers[Index]); } },
		// Kept by Evolution.
		EVO_CHOICE("Grass", 3, Grass, Value, static_cast<EEvoGrass>(Index)),
		EVO_SWITCH("Edges", bEdges),
		EVO_SWITCH("StopTime", bStopTime),
		EVO_CHOICE("Keep", UE_ARRAY_COUNT(KeepAnswers), KeepMinutes, FindAnswer(KeepAnswers, Value), KeepAnswers[Index]),
		EVO_SWITCH("Hints", bHints),
		EVO_SWITCH("Confirm", bConfirm),
		EVO_CHOICE("Told", 3, Told, Value, static_cast<EEvoTold>(Index)),
		EVO_SWITCH("TextSize", bLargeText),
		EVO_CHOICE("Scale", UE_ARRAY_COUNT(ScaleAnswers), InterfaceScale, FindAnswer(ScaleAnswers, Value), ScaleAnswers[Index]),
		EVO_CHOICE("Palette", 4, Palette, Value, static_cast<EEvoPalette>(Index)),
		EVO_SWITCH("Calm", bCalm),
		EVO_SWITCH("Contrast", bContrast),
	};
#undef EVO_SWITCH
#undef EVO_CHOICE
}

TConstArrayView<FEvoOptionChoice> EvoOptionChoices::GetAll() { return Choices; }

const FEvoOptionChoice* EvoOptionChoices::Find(FName Option)
{
	return GetAll().FindByPredicate([Option](const FEvoOptionChoice& One) { return Option == One.Name; });
}

int32 EvoOptionChoices::GetAnswer(FName Option)
{
	const FEvoOptionChoice* Choice = Find(Option);
	return Choice ? Choice->Read(UEvoOptions::Get()) : INDEX_NONE;
}

bool EvoOptionChoices::Answer(FName Option, int32 Index)
{
	const FEvoOptionChoice* Choice = Find(Option);
	if (!Choice || Index < 0 || Index >= Choice->NumAnswers)
	{
		return false;
	}
	Choice->Write(UEvoOptions::Get(), Index);
	return true;
}

void EvoOptionChoices::Reset(TConstArrayView<FName> Options)
{
	const TStrongObjectPtr<UEvoOptions> FirstDay(NewObject<UEvoOptions>());
	FirstDay->SetToDefaults();
	for (const FName Option : Options)
	{
		// The language is that of the machine or of the player, never of a first day.
		const FEvoOptionChoice* Choice = Find(Option);
		if (Choice && Option != TEXT("Language"))
		{
			Answer(Option, Choice->Read(*FirstDay));
		}
	}
}
