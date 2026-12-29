// Evolution — names of the animals and of the planets.

#include "Narrative/EvoNames.h"
#include "Simulation/EvoSpeciesArchetype.h"
#include "Simulation/EvoSimulation.h"

namespace
{
	uint32 Scramble(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU; X ^= X >> 15; X *= 0x846ca68bU; X ^= X >> 16;
		return X;
	}

	/** Pieces that mean something else, in French or in English: another draw is made. */
	bool IsUnfit(const FString& Name)
	{
		static const TCHAR* Unfit[] = { TEXT("caca"), TEXT("pipi"), TEXT("kaka"), TEXT("zizi"), TEXT("popo"), TEXT("nono"), TEXT("bobo"), TEXT("dodo"), TEXT("pute"), TEXT("puta"), TEXT("cona"), TEXT("cone"), TEXT("coni"), TEXT("cul"), TEXT("sex"),
			TEXT("anus"), TEXT("ano"), TEXT("nazi"), TEXT("negr"), TEXT("nega"), TEXT("niga"), TEXT("nigo"), TEXT("kike"), TEXT("piko"), TEXT("tit"), TEXT("dil"), TEXT("fag"), TEXT("rapo"), TEXT("viol"), TEXT("mori"), TEXT("mora"), TEXT("tue"),
			TEXT("pede"), TEXT("pedo"), TEXT("sida"), TEXT("mito"), TEXT("lolo"), TEXT("nene"), TEXT("bite"), TEXT("bita"), TEXT("kuta"), TEXT("sala"), TEXT("sale"), TEXT("kona"), TEXT("koni"), TEXT("homo"), TEXT("hiti"), TEXT("sima"), TEXT("osama") };
		const FString Low = Name.ToLower();
		for (const TCHAR* Piece : Unfit) { if (Low.Contains(Piece)) { return true; } }
		return false;
	}

	/** For a planet: also real words, first names, and what stammers ("Aurore", "Elelle"). A place has a name of its own. */
	bool IsUnfitPlace(const FString& Name)
	{
		static const TCHAR* Pieces[] = { TEXT("con"), TEXT("cul"), TEXT("sex"), TEXT("mort"), TEXT("tomb"), TEXT("viol"), TEXT("nazi"), TEXT("evil"), TEXT("omg"), TEXT("nude"), TEXT("kill"), TEXT("dead"), TEXT("penis"), TEXT("bite"), TEXT("pute"), TEXT("vag") };
		static const TCHAR* Words[] = { TEXT("argile"), TEXT("urine"), TEXT("isère"), TEXT("algère"), TEXT("ordume"), TEXT("verule"), TEXT("sardine"), TEXT("marine"), TEXT("marelle"), TEXT("margelle"), TEXT("valise"), TEXT("galère"), TEXT("galante"),
			TEXT("galore"), TEXT("caline"), TEXT("calise"), TEXT("arise"), TEXT("elance"), TEXT("elise"), TEXT("eline"), TEXT("eliane"), TEXT("aline"), TEXT("alise"), TEXT("ariane"), TEXT("oriane"), TEXT("mariane"), TEXT("marielle"), TEXT("marise"),
			TEXT("corine"), TEXT("coriane"), TEXT("cyrielle"), TEXT("cyrile"), TEXT("doriane"), TEXT("dorine"), TEXT("dorante"), TEXT("valère"), TEXT("valoire"), TEXT("seline"), TEXT("nordine"), TEXT("auline"), TEXT("sariane"), TEXT("norine"),
			TEXT("serine"), TEXT("verine"), TEXT("tarine"), TEXT("orante"), TEXT("aubère"), TEXT("audile") };
		const FString Low = Name.ToLower();
		for (const TCHAR* Piece : Pieces) { if (Low.Contains(Piece)) { return true; } }
		for (const TCHAR* Word : Words) { if (Low == Word) { return true; } }
		auto IsVowel = [](TCHAR C) { return C == TEXT('a') || C == TEXT('e') || C == TEXT('i') || C == TEXT('o') || C == TEXT('u') || C == TEXT('y') || C == TEXT('è') || C == TEXT('é'); };
		for (int32 I = 0; I + 2 < Low.Len(); ++I)
		{
			if (IsVowel(Low[I])) { continue; }
			int32 Next = I + 1;
			while (Next < Low.Len() && IsVowel(Low[Next])) { ++Next; }
			if (Next > I + 1 && Next < Low.Len() && Low[Next] == Low[I]) { return true; }
		}
		return false;
	}
}

FText EvoNames::OfSpecies(const UEvoSpeciesArchetype* Archetype, uint32 Seed)
{
	uint32 Now = Scramble(Seed * 2654435761U + 0x9E3779B9U);
	return FText::AsCultureInvariant(UEvoSimulation::ComposeSpeciesName(Archetype, [&Now](int32 Count) { Now = Scramble(Now + 0x51ED27U); return int32(Now % uint32(FMath::Max(Count, 1))); }));
}

FText EvoNames::Of(int32 CreatureId)
{
	if (CreatureId < 0) { return FText::GetEmpty(); }
	static const TCHAR* Starts[] = { TEXT("B"), TEXT("D"), TEXT("F"), TEXT("G"), TEXT("H"), TEXT("J"), TEXT("K"), TEXT("L"), TEXT("M"), TEXT("N"), TEXT("P"), TEXT("R"), TEXT("S"), TEXT("T"), TEXT("V"), TEXT("Z"), TEXT("Br"), TEXT("Fl"), TEXT("Tr"), TEXT("Sh") };
	static const TCHAR* Vowels[] = { TEXT("a"), TEXT("e"), TEXT("i"), TEXT("o"), TEXT("u") };
	static const TCHAR* Middles[] = { TEXT("l"), TEXT("m"), TEXT("n"), TEXT("r"), TEXT("v"), TEXT("b"), TEXT("d"), TEXT("k"), TEXT("s"), TEXT("t"), TEXT("lm"), TEXT("rn"), TEXT("rv"), TEXT("ld"), TEXT("nd"), TEXT("sk") };
	static const TCHAR* Ends[] = { TEXT("a"), TEXT("o"), TEXT("i"), TEXT("e"), TEXT("u"), TEXT("a"), TEXT("o"), TEXT("ia"), TEXT("io"), TEXT("an"), TEXT("el"), TEXT("is") };
	FString Name;
	for (uint32 Try = 0; Try < 16; ++Try)
	{
		uint32 Seed = Scramble(uint32(CreatureId) * 2654435761U + 0x9E3779B9U * (Try + 1));
		auto Pick = [&Seed](auto& From) { const uint32 Count = UE_ARRAY_COUNT(From), At = Seed % Count; Seed = Scramble(Seed + 0x51ED27U); return FString(From[At]); };
		// Some begin with a vowel, most have two syllables, a few three.
		const uint32 Shape = Seed % 10;
		Seed = Scramble(Seed);
		Name = Shape < 2 ? Pick(Vowels).ToUpper() : Pick(Starts) + Pick(Vowels);
		Name += Pick(Middles);
		if (Shape == 9 || Shape == 1) { Name += Pick(Vowels) + Pick(Middles).Left(1); }
		Name += Pick(Ends);
		if (!IsUnfit(Name)) { break; }
	}
	return FText::AsCultureInvariant(Name);
}

FText EvoNames::OfPlanet(int32 Seed, FName World, uint32 Print)
{
	// "Au" and "Hau" twice: as many planets begin with them as with any two others.
	static const TCHAR* Starts[] = { TEXT("Or"), TEXT("El"), TEXT("Is"), TEXT("Al"), TEXT("Ar"), TEXT("Il"), TEXT("Om"), TEXT("Ur"), TEXT("Cor"), TEXT("Mar"), TEXT("Val"), TEXT("Sel"), TEXT("Cal"), TEXT("Gal"), TEXT("Nor"), TEXT("Lan"), TEXT("Sar"),
		TEXT("Ver"), TEXT("Bel"), TEXT("Cyr"), TEXT("Thal"), TEXT("Ser"), TEXT("Tar"), TEXT("Dor"), TEXT("Au"), TEXT("Hau"), TEXT("Au"), TEXT("Hau") };
	static const TCHAR* AfterConsonant[] = { TEXT("b"), TEXT("v"), TEXT("d"), TEXT("th"), TEXT("g"), TEXT("") };
	static const TCHAR* AfterVowel[] = { TEXT("b"), TEXT("v"), TEXT("d"), TEXT("l"), TEXT("r"), TEXT("n"), TEXT("m"), TEXT("br"), TEXT("dr"), TEXT("vr"), TEXT("gr") };
	static const TCHAR* Ends[] = { TEXT("aine"), TEXT("ance"), TEXT("ande"), TEXT("onde"), TEXT("une"), TEXT("ile"), TEXT("ore"), TEXT("ère"), TEXT("ise"), TEXT("oire"), TEXT("elle"), TEXT("ine"), TEXT("ante"), TEXT("ombre"), TEXT("iane"), TEXT("ule"),
		TEXT("ède"), TEXT("orne"), TEXT("ielle"), TEXT("ume") };
	// Never the number of an FName: it changes from one session to the next.
	const uint32 Extra = (World.IsNone() ? 0U : FCrc::StrCrc32(*World.ToString().ToLower())) + Print;
	FString Name;
	for (uint32 Try = 0; Try < 16; ++Try)
	{
		uint32 Draw = Scramble(uint32(Seed) * 2654435761U + Extra + 0x9E3779B9U * (Try + 1));
		auto Pick = [&Draw](auto& From) { const uint32 Count = UE_ARRAY_COUNT(From), At = Draw % Count; Draw = Scramble(Draw + 0x51ED27U); return FString(From[At]); };
		const FString Start = Pick(Starts);
		Name = Start + (Start.EndsWith(TEXT("u")) ? Pick(AfterVowel) : Pick(AfterConsonant));
		Name += Pick(Ends);
		if (Name.Len() >= 5 && Name.Len() <= 10 && !IsUnfitPlace(Name)) { break; }
	}
	return FText::AsCultureInvariant(Name);
}
