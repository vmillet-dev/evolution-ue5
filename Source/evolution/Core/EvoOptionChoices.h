// Evolution — what the player may choose in the options: every option, its answers, and what an answer changes.

#pragma once

#include "CoreMinimal.h"

class UEvoOptions;

/**
 * One option and its answers, numbered from 0. This table is the only place that knows which answers are allowed: the page of the options, the tests and the checks of the
 * editor go through it. A page only knows the name of an option and the words of its answers.
 */
struct EVOLUTION_API FEvoOptionChoice
{
	const TCHAR* Name;
	/** Answers written on the page: two for a switch, off (0) then on (1). None when the game lists them itself. */
	int32 NumAnswers;
	/** The answer in force. INDEX_NONE: a value written by hand in the file, which no answer stands for. */
	int32 (*Read)(const UEvoOptions&);
	/** Only called with an answer that exists. */
	void (*Write)(UEvoOptions&, int32);
	/** The words of its answers, for those no page can know beforehand: the languages the game is translated into. Null: they are written on the page. */
	TArray<FText> (*ListWords)() = nullptr;

	/** Answers it has now. */
	int32 CountAnswers() const { return ListWords ? ListWords().Num() : NumAnswers; }
};

namespace EvoOptionChoices
{
	EVOLUTION_API TConstArrayView<FEvoOptionChoice> GetAll();
	/** Null: no such option. */
	EVOLUTION_API const FEvoOptionChoice* Find(FName Option);
	/** The answer in force (INDEX_NONE: no such option, or no answer stands for its value). */
	EVOLUTION_API int32 GetAnswer(FName Option);
	/** Gives an answer: applied and written down at once. False: no such option or no such answer, and nothing has changed. */
	EVOLUTION_API bool Answer(FName Option, int32 Index);
	/** Gives these options what they are on the first day. One that does not exist is passed over. */
	EVOLUTION_API void Reset(TConstArrayView<FName> Options);
}
