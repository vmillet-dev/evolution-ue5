// Evolution — the pieces of the pages by the names they had before the rows (UI/Kit/EvoRows.h), for the checks written then.

#include "Debug/EvoFormerNames.h"
#include "Blueprint/UserWidget.h"
#include "Components/PanelWidget.h"
#include "UI/EvoHUDWidget.h"
#include "UI/EvoOptionsPageWidget.h"
#include "UI/EvoPagesWidget.h"
#include "UI/EvoWorldLayerWidget.h"
#include "UI/Kit/EvoRows.h"

#if !UE_BUILD_SHIPPING
namespace EvoFormer
{
	struct FName4 { const TCHAR* Page; const TCHAR* Prefix; const TCHAR* Rows; const TCHAR* Piece; };
	static const FName4 Names[] =
	{
		{ TEXT("EvoPlanetViewWidget"), TEXT("PathBox"), TEXT("PathRows"), TEXT("") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("PathSign"), TEXT("PathRows"), TEXT("Sign") },
		{ TEXT("EvoAlbumViewWidget"), TEXT("Photo"), TEXT("PhotoRows"), TEXT("Button") },
		{ TEXT("EvoAlbumViewWidget"), TEXT("PhotoBox"), TEXT("PhotoRows"), TEXT("") },
		{ TEXT("EvoAlbumViewWidget"), TEXT("PhotoLine"), TEXT("PhotoRows"), TEXT("LineText") },
		{ TEXT("EvoAlbumViewWidget"), TEXT("PhotoPicture"), TEXT("PhotoRows"), TEXT("Picture") },
		{ TEXT("EvoAlbumViewWidget"), TEXT("PhotoPlate"), TEXT("PhotoRows"), TEXT("Plate") },
		{ TEXT("EvoAlbumViewWidget"), TEXT("PhotoTitle"), TEXT("PhotoRows"), TEXT("TitleText") },
		{ TEXT("EvoAnimalCardWidget"), TEXT("Kin"), TEXT("KinRows"), TEXT("Button") },
		{ TEXT("EvoAnimalCardWidget"), TEXT("KinPortrait"), TEXT("KinRows"), TEXT("Portrait") },
		{ TEXT("EvoAnimalCardWidget"), TEXT("Need"), TEXT("NeedRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalCardWidget"), TEXT("NeedGauge"), TEXT("NeedRows"), TEXT("Track") },
		{ TEXT("EvoAnimalCardWidget"), TEXT("NeedWord"), TEXT("NeedRows"), TEXT("WordText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Asset"), TEXT("AssetRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("AssetGain"), TEXT("AssetRows"), TEXT("GainText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("AssetName"), TEXT("AssetRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("AssetPrice"), TEXT("AssetRows"), TEXT("PriceText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Factor"), TEXT("FactorRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FactorDisc"), TEXT("FactorRows"), TEXT("Portrait") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FactorRow"), TEXT("FactorRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FactorTrack"), TEXT("FactorRows"), TEXT("Track") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FactorValue"), TEXT("FactorRows"), TEXT("ValueText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FactorWord"), TEXT("FactorRows"), TEXT("WordText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Food"), TEXT("FoodRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FoodName"), TEXT("FoodRows"), TEXT("Text") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FoodSign"), TEXT("FoodRows"), TEXT("Sign") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("FoodWord"), TEXT("FoodRows"), TEXT("NoteText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Kin"), TEXT("KinRows"), TEXT("Button") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("KinBox"), TEXT("KinRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("KinName"), TEXT("KinRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("KinPortrait"), TEXT("KinRows"), TEXT("Portrait") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("KinRole"), TEXT("KinRows"), TEXT("LineText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Land"), TEXT("LandRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("LandGauge"), TEXT("LandRows"), TEXT("Track") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("LandName"), TEXT("LandRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("LandWord"), TEXT("LandRows"), TEXT("WordText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Near"), TEXT("NearRows"), TEXT("Button") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("NearBox"), TEXT("NearRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("NearName"), TEXT("NearRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("NearPortrait"), TEXT("NearRows"), TEXT("Portrait") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("NearRole"), TEXT("NearRows"), TEXT("LineText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Need"), TEXT("NeedRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("NeedGauge"), TEXT("NeedRows"), TEXT("Track") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("NeedWord"), TEXT("NeedRows"), TEXT("WordText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("OriginBar"), TEXT("OriginSlices"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("OriginSaid"), TEXT("OriginRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("OriginText"), TEXT("OriginRows"), TEXT("Text") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Shot"), TEXT("ShotRows"), TEXT("Button") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("ShotBox"), TEXT("ShotRows"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("ShotPicture"), TEXT("ShotRows"), TEXT("Picture") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("ShotText"), TEXT("ShotRows"), TEXT("TitleText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Skill"), TEXT("SkillRows"), TEXT("NameText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("SkillTrack"), TEXT("SkillRows"), TEXT("Track") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("SkillWord"), TEXT("SkillRows"), TEXT("WordText") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("Tab"), TEXT("Tabs"), TEXT("") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("TabButton"), TEXT("TabRows"), TEXT("Button") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("TabMark"), TEXT("TabRows"), TEXT("Mark") },
		{ TEXT("EvoAnimalPageWidget"), TEXT("TabText"), TEXT("TabRows"), TEXT("Text") },
		{ TEXT("EvoBirthPageWidget"), TEXT("GapBox"), TEXT("GapRows"), TEXT("") },
		{ TEXT("EvoBirthPageWidget"), TEXT("GapLine"), TEXT("GapRows"), TEXT("NoteText") },
		{ TEXT("EvoBirthPageWidget"), TEXT("GapName"), TEXT("GapRows"), TEXT("Text") },
		{ TEXT("EvoBookWidget"), TEXT("TabButton"), TEXT("TabRows"), TEXT("Button") },
		{ TEXT("EvoBookWidget"), TEXT("TabMark"), TEXT("TabRows"), TEXT("Mark") },
		{ TEXT("EvoBookWidget"), TEXT("TabText"), TEXT("TabRows"), TEXT("Text") },
		{ TEXT("EvoChallengeCardWidget"), TEXT("FactBox"), TEXT("FactRows"), TEXT("") },
		{ TEXT("EvoChallengeCardWidget"), TEXT("FactSign"), TEXT("FactRows"), TEXT("Sign") },
		{ TEXT("EvoChallengeCardWidget"), TEXT("FactText"), TEXT("FactRows"), TEXT("Text") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("Card"), TEXT("CardRows"), TEXT("Button") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("CardBox"), TEXT("CardRows"), TEXT("") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("CardFace"), TEXT("CardRows"), TEXT("Portrait") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("CardLine"), TEXT("CardRows"), TEXT("LineText") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("CardSign"), TEXT("CardRows"), TEXT("Sign") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("CardTitle"), TEXT("CardRows"), TEXT("TitleText") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("Face"), TEXT("Faces"), TEXT("") },
		{ TEXT("EvoChronicleViewWidget"), TEXT("FilterPick"), TEXT("FilterPicks"), TEXT("") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("Case"), TEXT("CaseRows"), TEXT("Button") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("CaseBox"), TEXT("CaseRows"), TEXT("") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("CaseFigure"), TEXT("CaseRows"), TEXT("Figure") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("CaseHint"), TEXT("CaseRows"), TEXT("HintText") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("CaseLight"), TEXT("CaseRows"), TEXT("Light") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("CaseLine"), TEXT("CaseRows"), TEXT("LineText") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("CaseName"), TEXT("CaseRows"), TEXT("NameText") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("CaseSign"), TEXT("CaseRows"), TEXT("Sign") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("First"), TEXT("FirstRows"), TEXT("Button") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("FirstBox"), TEXT("FirstRows"), TEXT("") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("FirstRing"), TEXT("FirstRows"), TEXT("Ring") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("FirstSign"), TEXT("FirstRows"), TEXT("Sign") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("Hero"), TEXT("HeroRows"), TEXT("Button") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("HeroBox"), TEXT("HeroRows"), TEXT("") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("HeroLine"), TEXT("HeroRows"), TEXT("LineText") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("HeroName"), TEXT("HeroRows"), TEXT("NameText") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("HeroPortrait"), TEXT("HeroRows"), TEXT("Portrait") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("PlanetGlobe"), TEXT("HeroRows"), TEXT("Globe") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("WhereButton"), TEXT("WhereRows"), TEXT("Button") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("WhereMark"), TEXT("WhereRows"), TEXT("Mark") },
		{ TEXT("EvoCollectionViewWidget"), TEXT("WhereText"), TEXT("WhereRows"), TEXT("Text") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("BarA"), TEXT("LineRows"), TEXT("BarA") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("BarB"), TEXT("LineRows"), TEXT("BarB") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("LineA"), TEXT("LineRows"), TEXT("TextA") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("LineB"), TEXT("LineRows"), TEXT("TextB") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("LineBox"), TEXT("LineRows"), TEXT("") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("LineName"), TEXT("LineRows"), TEXT("NameText") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("OfferDisc"), TEXT("OfferRows"), TEXT("Portrait") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("OfferUnder"), TEXT("OfferRows"), TEXT("LineText") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("PlaceBox"), TEXT("PlaceRows"), TEXT("") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("PlaceName"), TEXT("PlaceRows"), TEXT("NameText") },
		{ TEXT("EvoComparisonPageWidget"), TEXT("PlaceUnder"), TEXT("PlaceRows"), TEXT("LineText") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("Card"), TEXT("CardRows"), TEXT("") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("CardBrief"), TEXT("CardRows"), TEXT("BriefText") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("CardLight"), TEXT("CardRows"), TEXT("Light") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("CardName"), TEXT("CardRows"), TEXT("NameText") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("CardPicture"), TEXT("CardRows"), TEXT("Picture") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("CardSign"), TEXT("CardRows"), TEXT("Sign") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("CardWords"), TEXT("CardRows"), TEXT("Words") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("OpenButton"), TEXT("CardRows"), TEXT("OpenButton") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("PictureFrame"), TEXT("CardRows"), TEXT("PictureFrame") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("PriceRow"), TEXT("CardRows"), TEXT("PriceRow") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("PriceText"), TEXT("CardRows"), TEXT("PriceText") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("WhyFrame"), TEXT("CardRows"), TEXT("WhyFrame") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("WhySign"), TEXT("CardRows"), TEXT("WhySign") },
		{ TEXT("EvoIdeasPageWidget"), TEXT("WhyText"), TEXT("CardRows"), TEXT("WhyText") },
		{ TEXT("EvoLensLegendWidget"), TEXT("Kind"), TEXT("KindRows"), TEXT("") },
		{ TEXT("EvoLensLegendWidget"), TEXT("KindSwatch"), TEXT("KindRows"), TEXT("Sign") },
		{ TEXT("EvoLensLegendWidget"), TEXT("KindText"), TEXT("KindRows"), TEXT("Text") },
		{ TEXT("EvoLensLegendWidget"), TEXT("Row"), TEXT("RangeRows"), TEXT("") },
		{ TEXT("EvoLensLegendWidget"), TEXT("RowPortrait"), TEXT("RangeRows"), TEXT("Portrait") },
		{ TEXT("EvoLensLegendWidget"), TEXT("RowRange"), TEXT("RangeRows"), TEXT("Track") },
		{ TEXT("EvoLineagePageWidget"), TEXT("ChangeBox"), TEXT("ChangeRows"), TEXT("") },
		{ TEXT("EvoLineagePageWidget"), TEXT("ChangeText"), TEXT("ChangeRows"), TEXT("Text") },
		{ TEXT("EvoLineagePageWidget"), TEXT("DateBox"), TEXT("DateRows"), TEXT("") },
		{ TEXT("EvoLineagePageWidget"), TEXT("FilterButton"), TEXT("FilterRows"), TEXT("Button") },
		{ TEXT("EvoLineagePageWidget"), TEXT("FilterMark"), TEXT("FilterRows"), TEXT("Mark") },
		{ TEXT("EvoLineagePageWidget"), TEXT("FilterText"), TEXT("FilterRows"), TEXT("Text") },
		{ TEXT("EvoLineagePageWidget"), TEXT("Form"), TEXT("Forms"), TEXT("") },
		{ TEXT("EvoLineagePageWidget"), TEXT("FormDate"), TEXT("DateRows"), TEXT("Text") },
		{ TEXT("EvoLineagePageWidget"), TEXT("Root"), TEXT("RootRows"), TEXT("Button") },
		{ TEXT("EvoLineagePageWidget"), TEXT("RootBox"), TEXT("RootRows"), TEXT("") },
		{ TEXT("EvoLineagePageWidget"), TEXT("RootDisc"), TEXT("RootRows"), TEXT("Portrait") },
		{ TEXT("EvoLineagePageWidget"), TEXT("Row"), TEXT("BranchRows"), TEXT("Button") },
		{ TEXT("EvoLineagePageWidget"), TEXT("RowBox"), TEXT("BranchRows"), TEXT("") },
		{ TEXT("EvoLineagePageWidget"), TEXT("RowCount"), TEXT("BranchRows"), TEXT("LineText") },
		{ TEXT("EvoLineagePageWidget"), TEXT("RowDisc"), TEXT("BranchRows"), TEXT("Portrait") },
		{ TEXT("EvoLineagePageWidget"), TEXT("RowName"), TEXT("BranchRows"), TEXT("NameText") },
		{ TEXT("EvoLineagePageWidget"), TEXT("RowSize"), TEXT("BranchRows"), TEXT("Room") },
		{ TEXT("EvoLineagePageWidget"), TEXT("TraitNames"), TEXT("TraitRows"), TEXT("NameText") },
		{ TEXT("EvoNewWorldPageWidget"), TEXT("Tile"), TEXT("TileRows"), TEXT("Button") },
		{ TEXT("EvoNewWorldPageWidget"), TEXT("TileBox"), TEXT("TileRows"), TEXT("") },
		{ TEXT("EvoNewWorldPageWidget"), TEXT("TileBrief"), TEXT("TileRows"), TEXT("LineText") },
		{ TEXT("EvoNewWorldPageWidget"), TEXT("TileGlobe"), TEXT("TileRows"), TEXT("Globe") },
		{ TEXT("EvoNewWorldPageWidget"), TEXT("TileLit"), TEXT("TileRows"), TEXT("Lit") },
		{ TEXT("EvoNewWorldPageWidget"), TEXT("TileName"), TEXT("TileRows"), TEXT("NameText") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("KeyButton"), TEXT("KeyRows"), TEXT("Button") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("KeyDoes"), TEXT("KeyRows"), TEXT("DoesText") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("KeyText"), TEXT("KeyRows"), TEXT("KeyText") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("OptionPage"), TEXT("Pages"), TEXT("") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("OptionTab"), TEXT("TabRows"), TEXT("Button") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("OptionTabMark"), TEXT("TabRows"), TEXT("Mark") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("OptionTabSign"), TEXT("TabRows"), TEXT("Sign") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("OptionTabText"), TEXT("TabRows"), TEXT("Text") },
		{ TEXT("EvoOptionsPageWidget"), TEXT("Swatch"), TEXT("Swatches"), TEXT("") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("Food"), TEXT("FoodRows"), TEXT("") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("FoodName"), TEXT("FoodRows"), TEXT("Text") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("FoodSign"), TEXT("FoodRows"), TEXT("Sign") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("Gauge"), TEXT("GaugeRows"), TEXT("Track") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("GaugeSign"), TEXT("GaugeRows"), TEXT("Sign") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("GaugeValue"), TEXT("GaugeRows"), TEXT("ValueText") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("GaugeWord"), TEXT("GaugeRows"), TEXT("WordText") },
		{ TEXT("EvoPlaceCardWidget"), TEXT("Portrait"), TEXT("Portraits"), TEXT("") },
		{ TEXT("EvoPlanetTileWidget"), TEXT("Portrait"), TEXT("Portraits"), TEXT("") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("Count"), TEXT("CountRows"), TEXT("Text") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("Game"), TEXT("GameRows"), TEXT("Button") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GameBar"), TEXT("GameRows"), TEXT("Track") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GameBox"), TEXT("GameRows"), TEXT("") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GameLine"), TEXT("GameRows"), TEXT("WordText") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GameName"), TEXT("GameRows"), TEXT("NameText") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("Goal"), TEXT("GoalRows"), TEXT("") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GoalBar"), TEXT("GoalRows"), TEXT("Track") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GoalDisc"), TEXT("GoalRows"), TEXT("Disc") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GoalLine"), TEXT("GoalRows"), TEXT("LineText") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GoalSign"), TEXT("GoalRows"), TEXT("Sign") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("GoalTitle"), TEXT("GoalRows"), TEXT("TitleText") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("Number"), TEXT("NumberRows"), TEXT("Text") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("PathSign"), TEXT("PathSigns"), TEXT("") },
		{ TEXT("EvoPlanetViewWidget"), TEXT("Word"), TEXT("CountRows"), TEXT("NoteText") },
		{ TEXT("EvoPlanetsPageWidget"), TEXT("Mark"), TEXT("MarkRows"), TEXT("Button") },
		{ TEXT("EvoPlanetsPageWidget"), TEXT("MarkDisc"), TEXT("MarkRows"), TEXT("Disc") },
		{ TEXT("EvoPlanetsPageWidget"), TEXT("MarkSign"), TEXT("MarkRows"), TEXT("Sign") },
		{ TEXT("EvoPlanetsPageWidget"), TEXT("MarkText"), TEXT("MarkRows"), TEXT("TitleText") },
		{ TEXT("EvoResearchViewWidget"), TEXT("LimbTitle"), TEXT("LimbTitles"), TEXT("") },
		{ TEXT("EvoResearchViewWidget"), TEXT("NextBar"), TEXT("NextRows"), TEXT("Track") },
		{ TEXT("EvoResearchViewWidget"), TEXT("NextNumber"), TEXT("NextRows"), TEXT("ValueText") },
		{ TEXT("EvoResearchViewWidget"), TEXT("NextRow"), TEXT("NextRows"), TEXT("") },
		{ TEXT("EvoResearchViewWidget"), TEXT("NextText"), TEXT("NextRows"), TEXT("NameText") },
		{ TEXT("EvoResearchViewWidget"), TEXT("WhyFrame"), TEXT("WhyRows"), TEXT("SignFrame") },
		{ TEXT("EvoResearchViewWidget"), TEXT("WhyRow"), TEXT("WhyRows"), TEXT("") },
		{ TEXT("EvoResearchViewWidget"), TEXT("WhySign"), TEXT("WhyRows"), TEXT("Sign") },
		{ TEXT("EvoResearchViewWidget"), TEXT("WhyText"), TEXT("WhyRows"), TEXT("Text") },
		{ TEXT("EvoSilencePageWidget"), TEXT("Door"), TEXT("DoorRows"), TEXT("Button") },
		{ TEXT("EvoSilencePageWidget"), TEXT("DoorLine"), TEXT("DoorRows"), TEXT("LineText") },
		{ TEXT("EvoSilencePageWidget"), TEXT("DoorSign"), TEXT("DoorRows"), TEXT("Sign") },
		{ TEXT("EvoSilencePageWidget"), TEXT("DoorSize"), TEXT("DoorRows"), TEXT("") },
		{ TEXT("EvoSilencePageWidget"), TEXT("DoorTitle"), TEXT("DoorRows"), TEXT("TitleText") },
		{ TEXT("EvoSilencePageWidget"), TEXT("Step"), TEXT("StepRows"), TEXT("") },
		{ TEXT("EvoSilencePageWidget"), TEXT("StepDisc"), TEXT("StepRows"), TEXT("Disc") },
		{ TEXT("EvoSilencePageWidget"), TEXT("StepLine"), TEXT("StepRows"), TEXT("LineText") },
		{ TEXT("EvoSilencePageWidget"), TEXT("StepPortrait"), TEXT("StepRows"), TEXT("Portrait") },
		{ TEXT("EvoSilencePageWidget"), TEXT("StepSign"), TEXT("StepRows"), TEXT("Sign") },
		{ TEXT("EvoSilencePageWidget"), TEXT("StepTitle"), TEXT("StepRows"), TEXT("TitleText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("Change"), TEXT("ChangeRows"), TEXT("") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("ChangeName"), TEXT("ChangeRows"), TEXT("NameText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("ChangeTrack"), TEXT("ChangeRows"), TEXT("Track") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("ChangeWord"), TEXT("ChangeRows"), TEXT("WordText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("Fact"), TEXT("FactRows"), TEXT("") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("FactText"), TEXT("FactRows"), TEXT("NoteText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("Hero"), TEXT("HeroRows"), TEXT("Button") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("HeroBox"), TEXT("HeroRows"), TEXT("") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("HeroName"), TEXT("HeroRows"), TEXT("NameText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("HeroPortrait"), TEXT("HeroRows"), TEXT("Portrait") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("HeroRecord"), TEXT("HeroRows"), TEXT("RecordText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("HeroRole"), TEXT("HeroRows"), TEXT("LineText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("Meal"), TEXT("MealRows"), TEXT("") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("MealGauge"), TEXT("MealRows"), TEXT("Track") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("MealName"), TEXT("MealRows"), TEXT("NameText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("MealShare"), TEXT("MealRows"), TEXT("ValueText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("MealSign"), TEXT("MealRows"), TEXT("Sign") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("Weight"), TEXT("WeightRows"), TEXT("") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("WeightLine"), TEXT("WeightRows"), TEXT("LineText") },
		{ TEXT("EvoSpeciesPageWidget"), TEXT("WeightName"), TEXT("WeightRows"), TEXT("NameText") },
		{ TEXT("EvoStakesCardWidget"), TEXT("Group"), TEXT("GroupRows"), TEXT("") },
		{ TEXT("EvoStakesCardWidget"), TEXT("GroupText"), TEXT("GroupRows"), TEXT("LineText") },
		{ TEXT("EvoStakesCardWidget"), TEXT("Portrait"), TEXT("GroupRows"), TEXT("Portrait") },
		{ TEXT("EvoTipWidget"), TEXT("KeyCap"), TEXT("KeyRows"), TEXT("") },
		{ TEXT("EvoTipWidget"), TEXT("KeyText"), TEXT("KeyRows"), TEXT("Text") },
		{ TEXT("EvoVerdictPageWidget"), TEXT("Point"), TEXT("PointRows"), TEXT("Button") },
		{ TEXT("EvoVerdictPageWidget"), TEXT("PointDisc"), TEXT("PointRows"), TEXT("Disc") },
		{ TEXT("EvoVerdictPageWidget"), TEXT("PointLine"), TEXT("PointRows"), TEXT("LineText") },
		{ TEXT("EvoVerdictPageWidget"), TEXT("PointPart"), TEXT("PointRows"), TEXT("") },
		{ TEXT("EvoVerdictPageWidget"), TEXT("PointSign"), TEXT("PointRows"), TEXT("Sign") },
		{ TEXT("EvoVerdictPageWidget"), TEXT("PointTitle"), TEXT("PointRows"), TEXT("TitleText") },
		{ TEXT("EvoYearCardWidget"), TEXT("Band"), TEXT("BandRows"), TEXT("Band") },
		{ TEXT("EvoYearCardWidget"), TEXT("BandLife"), TEXT("BandRows"), TEXT("LifeText") },
		{ TEXT("EvoYearCardWidget"), TEXT("BandRange"), TEXT("BandRows"), TEXT("RangeText") },
	};

	static UObject* Read(const UObject* From, const TCHAR* Name) { const auto* P = From ? CastField<FObjectProperty>(From->GetClass()->FindPropertyByName(Name)) : nullptr; return P ? P->GetObjectPropertyValue_InContainer(From) : nullptr; }
	static UObject* At(const UObject* From, const TCHAR* Name, int32 Index)
	{
		const auto* P = From ? CastField<FArrayProperty>(From->GetClass()->FindPropertyByName(Name)) : nullptr;
		if (!P) { return nullptr; }
		FScriptArrayHelper Array(P, P->ContainerPtrToValuePtr<void>(From));
		return Array.IsValidIndex(Index) ? CastFieldChecked<FObjectProperty>(P->Inner)->GetObjectPropertyValue(Array.GetRawPtr(Index)) : nullptr;
	}

	UWidget* Find(const UUserWidget& In, const FString& Name)
	{
		if (UWidget* Found = In.GetWidgetFromName(*Name)) { return Found; }
		if (const auto* Hud = Cast<UEvoHUDWidget>(&In))
		{
			if (UWidget* Found = Hud->GetLayer()->GetWidgetFromName(*Name)) { return Found; }
			for (UEvoPageWidget* Page : Hud->GetPages()->GetMade()) { if (Page->GetClass()->GetName() == FString::Printf(TEXT("WBP_%s_C"), *Name)) { return Page; } }
			return nullptr;
		}
		int32 End = Name.Len();
		while (End > 0 && FChar::IsDigit(Name[End - 1])) { --End; }
		if (End == Name.Len()) { return nullptr; }
		const FString Prefix = Name.Left(End);
		const int32 Index = FCString::Atoi(*Name.Mid(End));
		if (const auto* Options = Cast<UEvoOptionsPageWidget>(&In))
		{
			for (const UEvoOptionRow* Row : Options->GetOptions())
			{
				const FString Option = Row->Option.ToString();
				if (Prefix != Option && Prefix != Option + TEXT("Text")) { continue; }
				return Cast<UWidget>(Row->Answers.IsEmpty() ? (Prefix == Option ? Read(Row, TEXT("SwitchButton")) : nullptr) : Read(At(Row, TEXT("AnswerRows"), Index), Prefix == Option ? TEXT("Button") : TEXT("Text")));
			}
		}
		for (const FName4& One : Names)
		{
			if (Prefix != One.Prefix || !In.GetClass()->GetSuperClass()->GetName().Equals(One.Page)) { continue; }
			int32 Place = Index;
			static const FName Actions[] = { TEXT("TogglePause"), TEXT("NextHerd"), TEXT("Follow"), TEXT("CycleHeatmap"), TEXT("Book"), TEXT("Undo"), TEXT("Observe"), TEXT("SpeedUp"), TEXT("SpeedDown") };
			if (FCString::Strcmp(One.Rows, TEXT("KeyRows")) == 0 && Index < UE_ARRAY_COUNT(Actions))
			{
				for (Place = 0; const auto* Row = Cast<UEvoKeyRow>(At(&In, One.Rows, Place)); ++Place) { if (Row->Action == Actions[Index]) { break; } }
			}
			UObject* Row = At(&In, One.Rows, Place);
			return Cast<UWidget>(*One.Piece ? Read(Row, One.Piece) : Row);
		}
		return nullptr;
	}
}
#endif
