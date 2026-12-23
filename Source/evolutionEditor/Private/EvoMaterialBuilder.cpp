// Evolution — procedural materials (parameters are exposed so material instances can tune them).

#include "EvoContentBuilder.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionSceneDepth.h"
#include "Materials/MaterialExpressionSceneColor.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionPerInstanceRandom.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Engine/Texture2D.h"
#include "UObject/Package.h"

/** Small helper wrapping UMaterialEditingLibrary for readable material graphs. */
class FEvoMaterialFactory
{
public:
	FEvoMaterialFactory(const FString& InPath)
		: Path(InPath)
	{
		bExists = FEvoContentBuilder::AssetExists(Path);
		if (!bExists)
		{
			UPackage* Package = CreatePackage(*Path);
			Material = NewObject<UMaterial>(Package, *FEvoContentBuilder::AssetName(Path), RF_Public | RF_Standalone);
		}
	}

	bool IsNew() const { return Material != nullptr; }

	UMaterialExpression* Add(TSubclassOf<UMaterialExpression> Class)
	{
		NodeY += 140;
		return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, -700, NodeY);
	}

	UMaterialExpression* Scalar(const TCHAR* Name, float Value)
	{
		UMaterialExpressionScalarParameter* Node = Cast<UMaterialExpressionScalarParameter>(Add(UMaterialExpressionScalarParameter::StaticClass()));
		Node->ParameterName = Name;
		Node->DefaultValue = Value;
		return Node;
	}

	UMaterialExpression* Vector(const TCHAR* Name, const FLinearColor& Value)
	{
		UMaterialExpressionVectorParameter* Node = Cast<UMaterialExpressionVectorParameter>(Add(UMaterialExpressionVectorParameter::StaticClass()));
		Node->ParameterName = Name;
		Node->DefaultValue = Value;
		return Node;
	}

	UMaterialExpression* Constant(float Value)
	{
		UMaterialExpressionConstant* Node = Cast<UMaterialExpressionConstant>(Add(UMaterialExpressionConstant::StaticClass()));
		Node->R = Value;
		return Node;
	}

	UMaterialExpression* Color(const FLinearColor& Value)
	{
		UMaterialExpressionConstant3Vector* Node = Cast<UMaterialExpressionConstant3Vector>(Add(UMaterialExpressionConstant3Vector::StaticClass()));
		Node->Constant = Value;
		return Node;
	}

	UMaterialExpression* InstanceColor()
	{
		UMaterialExpressionPerInstanceCustomData3Vector* Node = Cast<UMaterialExpressionPerInstanceCustomData3Vector>(Add(UMaterialExpressionPerInstanceCustomData3Vector::StaticClass()));
		Node->DataIndex = 0;
		return Node;
	}

	UMaterialExpression* SunDirection(UMaterialParameterCollection* Collection)
	{
		UMaterialExpressionCollectionParameter* Node = Cast<UMaterialExpressionCollectionParameter>(Add(UMaterialExpressionCollectionParameter::StaticClass()));
		Node->Collection = Collection;
		Node->ParameterName = TEXT("SunDirection");
		if (Collection)
		{
			Node->ParameterId = Collection->GetParameterId(TEXT("SunDirection"));
		}
		return Node;
	}

	UMaterialExpression* Ambient(UMaterialParameterCollection* Collection)
	{
		UMaterialExpressionCollectionParameter* Node = Cast<UMaterialExpressionCollectionParameter>(Add(UMaterialExpressionCollectionParameter::StaticClass()));
		Node->Collection = Collection;
		Node->ParameterName = TEXT("AmbientColor");
		if (Collection)
		{
			Node->ParameterId = Collection->GetParameterId(TEXT("AmbientColor"));
		}
		return Node;
	}

	UMaterialExpression* Custom(const TCHAR* Description, const FString& Code, ECustomMaterialOutputType OutputType, std::initializer_list<TPair<const TCHAR*, UMaterialExpression*>> Inputs)
	{
		UMaterialExpressionCustom* Node = Cast<UMaterialExpressionCustom>(Add(UMaterialExpressionCustom::StaticClass()));
		Node->Description = Description;
		Node->Code = Code;
		Node->OutputType = OutputType;
		Node->Inputs.Reset();
		for (const TPair<const TCHAR*, UMaterialExpression*>& Input : Inputs)
		{
			FCustomInput& CustomInput = Node->Inputs.AddDefaulted_GetRef();
			CustomInput.InputName = Input.Key;
			if (Input.Value)
			{
				CustomInput.Input.Connect(0, Input.Value);
			}
		}
		return Node;
	}

	/** Rewires a custom node input to another output of its source expression (e.g. vertex colour alpha). */
	static void UseOutput(UMaterialExpression* CustomNode, int32 InputIndex, int32 OutputIndex)
	{
		if (UMaterialExpressionCustom* Node = Cast<UMaterialExpressionCustom>(CustomNode); Node && Node->Inputs.IsValidIndex(InputIndex))
		{
			// Reconnect rather than only changing the index: the input also copies the component mask of that output
			// (keeping the mask of output 0 would read the RGB of a vertex colour instead of its alpha).
			if (UMaterialExpression* Source = Node->Inputs[InputIndex].Input.Expression)
			{
				Node->Inputs[InputIndex].Input.Connect(OutputIndex, Source);
			}
		}
	}

	void Connect(UMaterialExpression* From, EMaterialProperty Property, int32 OutputIndex = 0)
	{
		if (FExpressionInput* Input = Material->GetExpressionInputForProperty(Property))
		{
			Input->Connect(OutputIndex, From);
		}
	}

	void Finish()
	{
		UMaterialEditingLibrary::LayoutMaterialExpressions(Material);
		Material->PreEditChange(nullptr);
		Material->PostEditChange();
		FEvoContentBuilder::SaveAsset(Material);
	}

	UMaterial* Material = nullptr;

private:
	FString Path;
	bool bExists = false;
	int32 NodeY = -600;
};

void FEvoContentBuilder::BuildMaterials()
{
	// Material parameter collection shared by planet materials.
	const FString CollectionPath = TEXT("/Game/Materials/MPC_Planet");
	UMaterialParameterCollection* Collection = nullptr;
	if (AssetExists(CollectionPath))
	{
		Collection = LoadAsset<UMaterialParameterCollection>(CollectionPath);
	}
	else
	{
		UPackage* Package = CreatePackage(*CollectionPath);
		Collection = NewObject<UMaterialParameterCollection>(Package, TEXT("MPC_Planet"), RF_Public | RF_Standalone);
		FCollectionVectorParameter& Sun = Collection->VectorParameters.AddDefaulted_GetRef();
		Sun.ParameterName = TEXT("SunDirection");
		Sun.DefaultValue = FLinearColor(0.8f, 0.2f, 0.4f, 0.f);
		FCollectionVectorParameter& Ambient = Collection->VectorParameters.AddDefaulted_GetRef();
		Ambient.ParameterName = TEXT("AmbientColor");
		Ambient.DefaultValue = FLinearColor(0.07f, 0.10f, 0.11f, 0.f);
		Collection->PostEditChange();
		SaveAsset(Collection);
	}

	// Shared HLSL helpers for custom nodes: value noise and fractal noise in a struct (custom nodes cannot declare free functions).
	const FString NoiseLib = TEXT(
		"struct FEvoNoise\n{\n"
		"  float Hash(float3 P) { P = frac(P * 0.1031); P += dot(P, P.yzx + 33.33); return frac((P.x + P.y) * P.z); }\n"
		"  float Value(float3 P) { float3 I = floor(P); float3 F = frac(P); F = F * F * (3 - 2 * F);\n"
		"    return lerp(lerp(lerp(Hash(I), Hash(I + float3(1,0,0)), F.x), lerp(Hash(I + float3(0,1,0)), Hash(I + float3(1,1,0)), F.x), F.y),\n"
		"                lerp(lerp(Hash(I + float3(0,0,1)), Hash(I + float3(1,0,1)), F.x), lerp(Hash(I + float3(0,1,1)), Hash(I + float3(1,1,1)), F.x), F.y), F.z); }\n"
		"  float Fbm(float3 P, int Octaves) { float S = 0; float A = 0.5; float Nm = 0; for (int O = 0; O < Octaves; ++O) { S += Value(P) * A; Nm += A; A *= 0.5; P = P * 2.03 + 17.3; } return S / Nm; }\n"
		"};\nFEvoNoise Nz;\n");

	// ---- Terrain: biome colours from the vertices, beaches at the water line, rock on steep slopes, snow where it is cold
	// (vertex alpha), soft colour patches in the grass; heatmaps keep flat cell colours and outlines.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Terrain"));
		if (F.IsNew())
		{
			UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
			UMaterialExpression* UV = F.Add(UMaterialExpressionTextureCoordinate::StaticClass());
			UMaterialExpression* Heat = F.Scalar(TEXT("HeatmapAmount"), 0.f);
			UMaterialExpression* Outline = F.Scalar(TEXT("OutlineStrength"), 0.65f);
			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			// The planet centre comes from the terrain component (object position nodes give the bounds centre).
			UMaterialExpression* ObjectPos = F.Vector(TEXT("PlanetCenter"), FLinearColor(0.f, 0.f, 0.f, 0.f));
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* WaterRadius = F.Scalar(TEXT("WaterRadius"), 6021.f);
			UMaterialExpression* Relief = F.Scalar(TEXT("ReliefWorld"), 390.f);
			UMaterialExpression* Sand = F.Vector(TEXT("SandColor"), FLinearColor(0.56f, 0.44f, 0.24f));
			UMaterialExpression* Rock = F.Vector(TEXT("RockColor"), FLinearColor(0.30f, 0.29f, 0.27f));
			UMaterialExpression* Snow = F.Vector(TEXT("SnowColor"), FLinearColor(0.86f, 0.93f, 0.97f));
			UMaterialExpression* BeachHeight = F.Scalar(TEXT("BeachHeight"), 0.026f);
			UMaterialExpression* RockSlope = F.Scalar(TEXT("RockSlope"), 0.1f);
			UMaterialExpression* Variation = F.Scalar(TEXT("GrassVariation"), 0.2f);
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraPositionWS::StaticClass());
			UMaterialExpression* DetailNear = F.Scalar(TEXT("DetailNear"), 500.f);
			UMaterialExpression* DetailFar = F.Scalar(TEXT("DetailFar"), 2600.f);
			UMaterialExpression* DetailStrength = F.Scalar(TEXT("DetailStrength"), 1.f);
			// Swash: the swell and the breakers of M_Water (the terrain component copies its WaveAmplitude and ShoreWaveSpeed).
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* SwellAmplitude = F.Scalar(TEXT("SwellAmplitude"), 3.f);
			UMaterialExpression* ShoreWaveSpeed = F.Scalar(TEXT("ShoreWaveSpeed"), 0.2f);
			UMaterialExpression* SwashHeight = F.Scalar(TEXT("SwashHeight"), 3.5f);
			UMaterialExpression* SwashNear = F.Scalar(TEXT("ShoreWaveNear"), 1500.f);
			UMaterialExpression* SwashFar = F.Scalar(TEXT("ShoreWaveFar"), 4200.f);
			UMaterialExpression* Base = F.Custom(TEXT("Terrain colour"), NoiseLib + TEXT(
				"float3 C = VC.rgb;\n"
				"float3 P = WP - Obj.xyz; float R = length(P); float3 Up = P / max(R, 1.0);\n"
				"float3 Nn = normalize(N);\n"
				"float Bump = 0;\n"
				"Wet = 0;\n"
				"if (Heat < 0.5)\n{\n"
				"  float H = (R - WaterR) / max(Relief, 1.0);\n"
				"  float Slope = 1 - saturate(dot(Nn, Up));\n"
				"  float NL = Nz.Fbm(P / 1700.0, 3), NM = Nz.Fbm(P / 420.0, 3), NF = Nz.Value(P / 75.0), NG = Nz.Value(P / 16.0);\n"
				"  // Patches of warmer and cooler greens, gentle brightness changes.\n"
				"  C *= 1 + (NM - 0.5) * Var * 1.4 + (NF - 0.5) * Var * 0.7 + (NG - 0.5) * Var * 0.45;\n"
				"  float Warmth = (NL - 0.5) * 2;\n"
				"  C *= lerp(float3(1, 1, 1), Warmth > 0 ? float3(1.15, 1.03, 0.72) : float3(0.84, 1.0, 1.14), saturate(abs(Warmth) * Var * 3.5));\n"
				"  // Sand along the shore, above and under the water line; the sea floor darkens with depth.\n"
				"  float Edge = (NM - 0.5) * Beach * 0.5;\n"
				"  float BeachMask = 1 - smoothstep(Beach * 0.35, Beach, H + Edge);\n"
				"  float3 SandC = SandCol * (0.92 + 0.16 * NF);\n"
				"  float Under = smoothstep(-Beach * 0.4, -Beach * 3.5, H);\n"
				"  C = lerp(C, SandC, BeachMask * (1 - Under));\n"
				"  // Rock on steep slopes and on the highest ground.\n"
				"  float RockMask = smoothstep(RockS, RockS * 2.2, Slope + (NM - 0.5) * RockS * 0.8);\n"
				"  RockMask = max(RockMask, smoothstep(0.82, 1.05, H + (NM - 0.5) * 0.25) * 0.8) * step(0, H);\n"
				"  float3 RockC = RockCol * (0.78 + 0.3 * NF + 0.25 * (NM - 0.5));\n"
				"  C = lerp(C, RockC, RockMask);\n"
				"  // Snow: the cold cover (vertex alpha) settles on gentle slopes, rock shows on the steep ones.\n"
				"  float SnowMask = smoothstep(0.44, 0.5, SnowA + (NM - 0.5) * 0.4 + (NF - 0.5) * 0.18 - Slope * 1.8) * step(0, H);\n"
				"  C = lerp(C, SnowCol * (0.94 + 0.06 * NF), SnowMask);\n"
				"  // Close up: each ground gets its small scale detail and relief, faded out with the distance to the camera.\n"
				"  float Near = (1 - smoothstep(DNear, DFar, length(WP - Cam))) * DStr;\n"
				"  [branch] if (Near > 0.001)\n  {\n"
				"    float SandW = BeachMask * (1 - Under);\n"
				"    float RockW = RockMask * (1 - SnowMask);\n"
				"    float GrassW = saturate(1 - SandW - RockW - SnowMask) * step(0, H);\n"
				"    float B1 = Nz.Value(P / 2.3), B2 = Nz.Value(P / 0.9 + 7.1), Clump = Nz.Value(P / 6.5 + 3.3);\n"
				"    float Dry = saturate(1.2 - C.g / max(C.r, 0.001));\n"
				"    // Grass ground: blade clumps, darker soil showing through where it is dry, scattered pebbles.\n"
				"    float Grain = B1 * 0.6 + B2 * 0.4;\n"
				"    float SoilMask = smoothstep(0.55, 0.8, Nz.Value(P / 11.0 + 1.7)) * (0.3 + 0.7 * Dry);\n"
				"    float3 GC = lerp(C * (0.74 + 0.5 * Grain) * (0.92 + 0.16 * Clump), C * float3(0.62, 0.52, 0.42) * (0.85 + 0.3 * B2), SoilMask * 0.8);\n"
				"    // A few small stones, only on dry or bare ground, tinted by the ground they lie on.\n"
				"    float3 Cell = floor(P / 4.0); float3 Fp = frac(P / 4.0) - 0.5;\n"
				"    float Pebble = step(0.975 - 0.05 * Dry, Nz.Hash(Cell)) * (1 - smoothstep(0.08, 0.2, length(Fp))) * saturate(Dry * 2 + SoilMask);\n"
				"    GC = lerp(GC, lerp(C * 0.6, RockCol, 0.5) * (0.85 + 0.3 * Nz.Hash(Cell + 3.1)), Pebble * 0.8);\n"
				"    float HG = (Grain - 0.5) * 0.5 - SoilMask * 0.25 + Pebble * 0.7;\n"
				"    // Sand: wind ripples and grains.\n"
				"    float3 Dir = normalize(cross(Up, float3(0.3, 0.9, 0.2)));\n"
				"    float Rip = sin(dot(P, Dir) / 2.4 + Nz.Fbm(P / 35.0, 2) * 9.0);\n"
				"    float3 SC = C * (0.94 + 0.07 * Rip + 0.1 * (B2 - 0.5));\n"
				"    float HS = Rip * 0.22 + (B2 - 0.5) * 0.08;\n"
				"    // Rock: strata, cracks, lichen on the faces turned to the sky.\n"
				"    float Strata = frac(R / 9.0 + Nz.Value(P / 23.0) * 0.8);\n"
				"    float Crack = 1 - smoothstep(0.0, 0.05, abs(Nz.Value(P / 7.0) - 0.5));\n"
				"    float Lichen = smoothstep(0.62, 0.72, Nz.Value(P / 5.0 + 9.7)) * saturate(dot(Nn, Up) * 1.5 - 0.3);\n"
				"    float3 RC = C * (0.86 + 0.22 * smoothstep(0.3, 0.7, Strata)) * (1 - 0.45 * Crack);\n"
				"    RC = lerp(RC, float3(0.30, 0.31, 0.12), Lichen * 0.55);\n"
				"    float HR = smoothstep(0.35, 0.65, Strata) * 1.2 - Crack * 0.8;\n"
				"    // Snow: soft drifts and sparkles.\n"
				"    float Drift = Nz.Fbm(P / 22.0, 2);\n"
				"    float3 WC = C * (0.95 + 0.07 * Drift) + step(0.996, Nz.Hash(floor(P / 0.7))) * 0.45;\n"
				"    float Other = saturate(1 - GrassW - SandW - RockW - SnowMask);\n"
				"    C = lerp(C, GC * GrassW + SC * SandW + RC * RockW + WC * SnowMask + C * Other, saturate(Near));\n"
				"    Bump = (HG * GrassW + HS * SandW + HR * RockW + Drift * 0.9 * SnowMask) * Near;\n"
				"  }\n"
				"  // The sea's edge: the swell lifts the water line (same waves as M_Water), each breaker runs up the shore and slides\n"
				"  // back with a lace of foam, and the ground stays wet below the highest reach.\n"
				"  float Hm = R - WaterR;\n"
				"  [branch] if (Hm < SwellA * 2.0 + SwashH * 2.0 + 2.0 && Hm > -SwellA * 2.0 - 4.0)\n  {\n"
				"    float3 SP = WP * 0.0016;\n"
				"    float NearW = 1 - smoothstep(WNear, WFar, length(WP - Cam));\n"
				"    float Swell = (sin(SP.x * 1.7 + SP.y * 1.3 + T * 1.1) + 0.6 * sin(SP.y * 2.1 - SP.z * 1.6 + T * 1.4) + 0.4 * sin(SP.z * 2.6 + SP.x * 0.9 - T * 0.9)) * SwellA * (1 - NearW);\n"
				"    float Hw = Hm - Swell;\n"
				"    float Above = smoothstep(-1.5, 0.0, Hw);\n"
				"    float F0 = frac(T * WSpeed + Nz.Fbm(P / 160.0, 2) * 2.0);\n"
				"    float Run = SwashH * (F0 < 0.18 ? smoothstep(0.0, 0.18, F0) : 1 - smoothstep(0.18, 0.85, F0));\n"
				"    float Film = (1 - smoothstep(Run - 0.5, Run + 0.1, Hw)) * Above * NearW;\n"
				"    float Lace = (1 - smoothstep(0.0, 0.7, abs(Hw - Run + 0.25))) * smoothstep(0.3, 1.0, Run) * saturate(Nz.Value(P / 2.5 + float3(0, T * 0.6, 0)) * 1.6 - 0.3) * Above * NearW;\n"
				"    float WetH = SwellA * 1.3 * (1 - NearW) + SwashH * 1.2 + (Nz.Value(P / 30.0) - 0.5) * 1.5;\n"
				"    float WetS = (1 - smoothstep(WetH * 0.75, WetH, Hm)) * Above * lerp(0.6, 1.0, NearW);\n"
				"    C *= lerp(1.0, 0.62, WetS);\n"
				"    C = lerp(C, C * 0.7 + float3(0.03, 0.1, 0.09), Film * 0.7);\n"
				"    C = lerp(C, float3(0.86, 0.92, 0.9), Lace * 0.85);\n"
				"    Wet = max(WetS * 0.75, Film);\n"
				"  }\n"
				"}\n"
				"// Relief of the detail: bump mapping from the screen derivatives of its height (no texture, no tangents).\n"
				"float3 DPX = ddx(WP), DPY = ddy(WP);\n"
				"float DHX = ddx(Bump), DHY = ddy(Bump);\n"
				"float3 R1 = cross(DPY, Nn), R2 = cross(Nn, DPX);\n"
				"float Det = dot(DPX, R1);\n"
				"OutNormal = normalize(abs(Det) * Nn - sign(Det) * (DHX * R1 + DHY * R2));\n"
				"if (any(isnan(OutNormal))) { OutNormal = Nn; }\n"
				"float Edge2 = smoothstep(0.9, 0.985, UV.x) * Heat * Outline;\n"
				"return lerp(C, C * 0.3, Edge2);"),
				CMOT_Float3, { {TEXT("VC"), VertexColor}, {TEXT("UV"), UV}, {TEXT("Heat"), Heat}, {TEXT("Outline"), Outline}, {TEXT("WP"), WorldPos}, {TEXT("Obj"), ObjectPos},
					{TEXT("N"), Normal}, {TEXT("WaterR"), WaterRadius}, {TEXT("Relief"), Relief}, {TEXT("SandCol"), Sand}, {TEXT("RockCol"), Rock}, {TEXT("SnowCol"), Snow},
					{TEXT("Beach"), BeachHeight}, {TEXT("RockS"), RockSlope}, {TEXT("Var"), Variation}, {TEXT("SnowA"), VertexColor},
					{TEXT("Cam"), Camera}, {TEXT("DNear"), DetailNear}, {TEXT("DFar"), DetailFar}, {TEXT("DStr"), DetailStrength}, {TEXT("T"), Time},
					{TEXT("SwellA"), SwellAmplitude}, {TEXT("WSpeed"), ShoreWaveSpeed}, {TEXT("SwashH"), SwashHeight}, {TEXT("WNear"), SwashNear}, {TEXT("WFar"), SwashFar} });
			if (UMaterialExpressionCustom* TerrainNode = Cast<UMaterialExpressionCustom>(Base))
			{
				// Second output: the world space normal with the close-up relief.
				FCustomOutput& Extra = TerrainNode->AdditionalOutputs.AddDefaulted_GetRef();
				Extra.OutputName = TEXT("OutNormal");
				Extra.OutputType = CMOT_Float3;
				// Third output: wetness of the shore (glossier ground).
				FCustomOutput& WetOut = TerrainNode->AdditionalOutputs.AddDefaulted_GetRef();
				WetOut.OutputName = TEXT("Wet");
				WetOut.OutputType = CMOT_Float1;
				TerrainNode->RebuildOutputs();
			}
			F.Material->bTangentSpaceNormal = false;
			FEvoMaterialFactory::UseOutput(Base, 15, 4);	// SnowA reads the vertex alpha
			UMaterialExpression* Emissive = F.Custom(TEXT("Heatmap glow + ambient"), TEXT("return Color * Heat * 0.45 + Color * Ambient.rgb;"), CMOT_Float3,
				{ {TEXT("Color"), Base}, {TEXT("Heat"), Heat}, {TEXT("Ambient"), F.Ambient(Collection)} });
			UMaterialExpression* Roughness = F.Custom(TEXT("Roughness"), TEXT("return lerp(lerp(0.92, 0.55, saturate(dot(C, float3(0.33, 0.33, 0.33)) * 1.6 - 0.8)), 0.18, saturate(Wet));"), CMOT_Float1,
				{ {TEXT("C"), Base}, {TEXT("Wet"), Base} });
			FEvoMaterialFactory::UseOutput(Roughness, 1, 2);	// Wet reads the third output
			F.Connect(Base, MP_BaseColor);
			F.Connect(Base, MP_Normal, 1);
			F.Connect(Emissive, MP_EmissiveColor);
			F.Connect(Roughness, MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.3f), MP_Specular);
			F.Finish();
		}
	}

	// ---- Water: clear jade water. The ground under the surface is seen through it (scene colour, wobbling with the
	// ripples) and absorbed along the light path, red first then blue: sandy shallows turn pale jade, depths deep teal-green.
	// The light scattered by the water body takes over with depth; foam along the shore, sun glints on animated ripples.
	// Near the camera, breakers roll in over the shallows: crests travel towards the shore (lines of equal depth of the
	// sea floor), lighten as they rise and turn to foam where they break. M_Terrain runs each breaker up the beach in time
	// (the terrain component copies WaveAmplitude and ShoreWaveSpeed into it).
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Water"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->BlendMode = BLEND_Translucent;
			M->TranslucencyLightingMode = TLM_Surface;
			M->bTangentSpaceNormal = false;

			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			UMaterialExpression* ObjectPos = F.Add(UMaterialExpressionObjectPositionWS::StaticClass());
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			UMaterialExpression* SceneDepth = F.Add(UMaterialExpressionSceneDepth::StaticClass());
			UMaterialExpression* PixelDepth = F.Add(UMaterialExpressionPixelDepth::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* Scatter = F.Vector(TEXT("ScatterColor"), FLinearColor(0.018f, 0.20f, 0.17f));
			UMaterialExpression* Absorption = F.Vector(TEXT("AbsorptionDistance"), FLinearColor(34.f, 150.f, 95.f));
			UMaterialExpression* SkyTint = F.Vector(TEXT("ReflectionTint"), FLinearColor(0.16f, 0.36f, 0.38f));
			UMaterialExpression* Foam = F.Vector(TEXT("FoamColor"), FLinearColor(0.92f, 0.97f, 0.96f));
			UMaterialExpression* FoamWidth = F.Scalar(TEXT("FoamWidth"), 7.f);
			UMaterialExpression* CameraPos = F.Add(UMaterialExpressionCameraPositionWS::StaticClass());
			UMaterialExpression* ShoreDepth = F.Scalar(TEXT("ShoreWaveDepth"), 30.f);
			UMaterialExpression* ShoreSpacing = F.Scalar(TEXT("ShoreWaveSpacing"), 7.f);
			UMaterialExpression* ShoreSpeed = F.Scalar(TEXT("ShoreWaveSpeed"), 0.2f);
			UMaterialExpression* ShoreFoam = F.Scalar(TEXT("ShoreWaveFoam"), 0.9f);
			UMaterialExpression* WaveNear = F.Scalar(TEXT("ShoreWaveNear"), 1500.f);
			UMaterialExpression* WaveFar = F.Scalar(TEXT("ShoreWaveFar"), 4200.f);
			UMaterialExpression* WaveAmplitude = F.Scalar(TEXT("WaveAmplitude"), 3.f);
			UMaterialExpression* RippleStrength = F.Scalar(TEXT("RippleStrength"), 0.075f);
			UMaterialExpression* Distortion = F.Scalar(TEXT("Distortion"), 0.008f);
			UMaterialExpression* Sun = F.SunDirection(Collection);

			UMaterialExpression* RippleNormal = F.Custom(TEXT("Ripples"),
				NoiseLib + TEXT(
					"float3 P = WP - Obj;\n"
					"float3 Up = normalize(P);\n"
					// Bend long crests in world space with slow, non-periodic variation.
					"float3 Flow = P / 290.0 + float3(T * 0.015, 0, 0);\n"
					"float2 Bend = float2(Nz.Value(Flow), Nz.Value(Flow + float3(13.7, 5.2, 9.1)));\n"
					"float3 K1 = float3(0.017, 0.009, 0.012);\n"
					"float3 K2 = float3(-0.008, 0.020, 0.011);\n"
					"float3 K3 = float3(0.036, -0.026, 0.047);\n"
					"float Phase1 = dot(P, K1) + T * 1.2 + Bend.x * 8.0;\n"
					"float Phase2 = dot(P, K2) + T * 0.83 + Bend.y * 10.0;\n"
					"float Phase3 = dot(P, K3) - T * 1.9 + (Bend.x - Bend.y) * 13.0;\n"
					// Fade any wave that the current pixel footprint cannot resolve.
					"float3 Phases = float3(Phase1, Phase2, Phase3);\n"
					"float3 Visible = 1 - smoothstep(0.5, 2.2, fwidth(Phases));\n"
					"float3 G = K1 * cos(Phase1) * Visible.x * lerp(0.65, 1.35, Bend.y)\n"
					"         + K2 * cos(Phase2) * Visible.y * lerp(0.25, 0.75, Bend.x)\n"
					"         + K3 * cos(Phase3) * Visible.z * 0.22;\n"
					"G -= Up * dot(G, Up);\n"
					"return normalize(Up - G * Strength * 24.0);"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("Obj"), ObjectPos}, {TEXT("T"), Time}, {TEXT("Strength"), RippleStrength} });
			// The ground behind is looked up a little aside where the ripples tilt the surface (refraction).
			UMaterialExpression* Offset = F.Custom(TEXT("Refraction offset"),
				TEXT("float3 Up = normalize(WP - Obj);\nfloat3 D = normalize(N) - Up;\n"
					 "float3 A = normalize(cross(Up, normalize(V)) + float3(1e-4, 0, 0));\nfloat3 B = cross(normalize(V), A);\n"
					 "float Depth = max(SceneD - PixelD, 0);\n"
					 "return float2(dot(D, A), dot(D, B)) * Strength * saturate(Depth / 40.0);"),
				CMOT_Float2, { {TEXT("WP"), WorldPos}, {TEXT("Obj"), ObjectPos}, {TEXT("N"), RippleNormal}, {TEXT("V"), Camera}, {TEXT("SceneD"), SceneDepth}, {TEXT("PixelD"), PixelDepth},
					{TEXT("Strength"), Distortion} });
			UMaterialExpressionSceneColor* Behind = Cast<UMaterialExpressionSceneColor>(F.Add(UMaterialExpressionSceneColor::StaticClass()));
			Behind->InputMode = EMaterialSceneAttributeInputMode::OffsetFraction;
			Behind->Input.Connect(0, Offset);

			UMaterialExpression* Color = F.Custom(TEXT("Water body"), NoiseLib + TEXT(
				"float Depth = max(SceneD - PixelD, 0);\n"
				"float3 Up = normalize(WP - Obj);\n"
				"float CosV = saturate(dot(Up, normalize(V)));\n"
				// Light path in the water: down to the ground and back up, longer at grazing views.
				"float Path = Depth * (1.0 + 0.6 * (1 - CosV));\n"
				"float3 Tr = exp(-Path / max(Absorb.rgb, 1.0));\n"
				"float Fresnel = 0.03 + 0.97 * pow(1 - saturate(dot(normalize(N), normalize(V))), 5);\n"
				"float3 P = WP - Obj;\n"
				// Vertical depth of the sea floor (where the view ray meets it): the same whatever the view angle.
				"float3 Floor = Cam + (WP - Cam) * (SceneD / max(PixelD, 1.0));\n"
				"float VD = Depth > 2500 ? Depth : clamp(length(P) - length(Floor - Obj), 0, Depth);\n"
				"float Breakup = Nz.Value(P / 9.0 + float3(0, T * 0.35, 0)) * 0.6 + Nz.Value(P / 23.0 - float3(T * 0.2, 0, 0)) * 0.4;\n"
				"float FoamMask = saturate((1 - smoothstep(0, FoamWidth, VD)) * 1.1 - Breakup * 0.6) * 0.85;\n"
				// Breakers near the camera: the phase grows with depth and time, so each crest moves towards the shore; the
				// along-shore noise bends the crests (same phase as the swash of M_Terrain at depth 0).
				"float Near = 1 - smoothstep(WaveNear, WaveFar, length(WP - Cam));\n"
				"float Shallow = 1 - smoothstep(ShoreDepth * 0.6, ShoreDepth, VD);\n"
				"float F = frac(VD / max(Spacing, 0.1) + T * Speed + Nz.Fbm(P / 160.0, 2) * 2.0);\n"
				// Each crest is higher in some stretches than in others; across a period the wave rises quickly at the crest and
				// slopes gently behind it.
				"float Set = smoothstep(0.3, 0.7, Nz.Fbm(P / 90.0 + float3(T * 0.05, 0, 0), 2));\n"
				"float Wave = smoothstep(0.0, 0.06, F) * pow(saturate(1 - F), 3) * (0.35 + 0.65 * Set);\n"
				"float Break = 1 - smoothstep(ShoreDepth * 0.15, ShoreDepth * 0.7, VD);\n"
				// Foam where it breaks: a broken white line along the crest, scattered patches left behind it.
				"float Lace = Nz.Value(P / 6.0 + float3(T * 0.6, 0, 0)) * 0.55 + Nz.Value(P / 16.0 - float3(0, T * 0.3, 0)) * 0.45;\n"
				"float CrestLine = smoothstep(0.0, 0.025, F) * (1 - smoothstep(0.05, 0.16, F));\n"
				"float Trail = pow(saturate(1 - F), 6) * smoothstep(0.58, 0.68, Lace);\n"
				"float WaveFoam = saturate((CrestLine * smoothstep(0.35, 0.6, Lace) * 1.4 + Trail * 0.6) * (0.4 + 0.6 * Set)) * Break * Near * Shallow * WaveFoamK;\n"
				"FoamMask = max(FoamMask, WaveFoam);\n"
				// Far away, a still second band of foam instead of the breakers.
				"float Band = (1 - smoothstep(FoamWidth * 1.2, FoamWidth * 2.6, VD)) * smoothstep(FoamWidth * 0.9, FoamWidth * 1.4, VD);\n"
				"FoamMask = max(FoamMask, Band * step(0.66, Breakup) * 0.35 * (1 - Near));\n"
				"float Day = saturate(dot(Up, normalize(Sun.xyz)) * 1.5 + 0.25);\n"
				// Second output: the ground seen through, absorbed, dimmed where the surface reflects or foams.
				"Through = Behind * Tr * (1 - Fresnel) * (1 - FoamMask);\n"
				// The rising face of a wave is thinner: it glows a lighter jade before it breaks.
				"float Lift = Wave * Shallow * (1 - Break * 0.5) * Near;\n"
				"float3 Body = Scatter * ((1 - Tr) + Lift * 0.7) + Sky * Fresnel * Day;\n"
				"return lerp(Body, Foam, FoamMask);"),
				CMOT_Float3, { {TEXT("SceneD"), SceneDepth}, {TEXT("PixelD"), PixelDepth}, {TEXT("Behind"), Behind}, {TEXT("Scatter"), Scatter}, {TEXT("Absorb"), Absorption},
					{TEXT("Sky"), SkyTint}, {TEXT("Foam"), Foam}, {TEXT("FoamWidth"), FoamWidth}, {TEXT("WP"), WorldPos}, {TEXT("Obj"), ObjectPos}, {TEXT("T"), Time},
					{TEXT("N"), RippleNormal}, {TEXT("V"), Camera}, {TEXT("Sun"), Sun}, {TEXT("Cam"), CameraPos}, {TEXT("ShoreDepth"), ShoreDepth},
					{TEXT("Spacing"), ShoreSpacing}, {TEXT("Speed"), ShoreSpeed}, {TEXT("WaveFoamK"), ShoreFoam}, {TEXT("WaveNear"), WaveNear}, {TEXT("WaveFar"), WaveFar} });
			if (UMaterialExpressionCustom* WaterNode = Cast<UMaterialExpressionCustom>(Color))
			{
				FCustomOutput& Extra = WaterNode->AdditionalOutputs.AddDefaulted_GetRef();
				Extra.OutputName = TEXT("Through");
				Extra.OutputType = CMOT_Float3;
				WaterNode->RebuildOutputs();
			}
			UMaterialExpression* Waves = F.Custom(TEXT("Swell"),
				TEXT("float3 P = WP * 0.0016;\nfloat W = sin(P.x * 1.7 + P.y * 1.3 + T * 1.1) + 0.6 * sin(P.y * 2.1 - P.z * 1.6 + T * 1.4) + 0.4 * sin(P.z * 2.6 + P.x * 0.9 - T * 0.9);\n"
					 "return N * W * Amp * smoothstep(WaveNear, WaveFar, length(WP - Cam));"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("N"), Normal}, {TEXT("T"), Time}, {TEXT("Amp"), WaveAmplitude}, {TEXT("Cam"), CameraPos},
					{TEXT("WaveNear"), WaveNear}, {TEXT("WaveFar"), WaveFar} });
			// The ground seen through is already lit: it goes to the emissive, the water body is lit by the sun and the sky.
			UMaterialExpression* Glow = F.Custom(TEXT("Through + scattering"), TEXT("return Through + C * Ambient.rgb * 0.8;"), CMOT_Float3,
				{ {TEXT("Through"), Color}, {TEXT("C"), Color}, {TEXT("Ambient"), F.Ambient(Collection)} });
			FEvoMaterialFactory::UseOutput(Glow, 0, 1);

			F.Connect(Color, MP_BaseColor);
			F.Connect(F.Constant(1.f), MP_Opacity);
			F.Connect(RippleNormal, MP_Normal);
			F.Connect(Waves, MP_WorldPositionOffset);
			F.Connect(Glow, MP_EmissiveColor);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.11f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.6f), MP_Specular);
			F.Finish();
		}
	}

	// ---- Atmosphere halo: additive glow peaking at the planet limb, warmer at the terminator.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Atmosphere"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->BlendMode = BLEND_Additive;
			M->SetShadingModel(MSM_Unlit);
			M->bUseTranslucencyVertexFog = false;

			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			UMaterialExpression* Sun = F.SunDirection(Collection);
			UMaterialExpression* AirColor = F.Vector(TEXT("AtmosphereColor"), FLinearColor(0.30f, 0.72f, 0.80f));
			UMaterialExpression* SunsetColor = F.Vector(TEXT("SunsetColor"), FLinearColor(1.f, 0.72f, 0.45f));
			UMaterialExpression* Intensity = F.Scalar(TEXT("Intensity"), 0.85f);
			UMaterialExpression* ShellScale = F.Scalar(TEXT("ShellScale"), 1.13f);
			UMaterialExpression* Glow = F.Custom(TEXT("Atmosphere glow"),
				TEXT("float NdV = saturate(dot(normalize(N), normalize(V)));\n"
					 "float Limb = sqrt(saturate(1 - 1 / (Shell * Shell)));\n"
					 "float Profile = NdV < Limb ? pow(NdV / Limb, 2.0) : pow(saturate((1 - NdV) / (1 - Limb)), 5.0);\n"
					 "float SunDot = dot(normalize(N), normalize(Sun.xyz));\n"
					 "float Lit = saturate(SunDot * 0.9 + 0.3);\n"
					 "float Sunset = saturate(1 - abs(SunDot) * 2.5);\n"
					 "float3 C = AirColor * Lit + SunsetColor * Sunset * 0.25;\n"
					 "return C * Profile * Intensity;"),
				CMOT_Float3, { {TEXT("N"), Normal}, {TEXT("V"), Camera}, {TEXT("Sun"), Sun}, {TEXT("AirColor"), AirColor}, {TEXT("SunsetColor"), SunsetColor}, {TEXT("Intensity"), Intensity}, {TEXT("Shell"), ShellScale} });
			F.Connect(Glow, MP_EmissiveColor);
			F.Finish();
		}
	}

	// ---- Sky dome: a teal backdrop that brightens around the planet (whatever the zoom), a few small stars.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Sky"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->SetShadingModel(MSM_Unlit);
			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			UMaterialExpression* CameraPos = F.Add(UMaterialExpressionCameraPositionWS::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* Brightness = F.Scalar(TEXT("StarBrightness"), 0.6f);
			UMaterialExpression* Outer = F.Vector(TEXT("OuterColor"), FLinearColor(0.008f, 0.055f, 0.068f));
			UMaterialExpression* Inner = F.Vector(TEXT("InnerColor"), FLinearColor(0.09f, 0.30f, 0.31f));
			UMaterialExpression* PlanetRadius = F.Scalar(TEXT("PlanetRadius"), 6000.f);
			UMaterialExpression* HaloWidth = F.Scalar(TEXT("HaloWidth"), 1.6f);
			UMaterialExpression* Sky = F.Custom(TEXT("Sky"),
				TEXT("float3 V = normalize(WP - Cam);\n"
					 "float Dist = max(length(Cam), PlanetR * 1.01);\n"
					 "float3 ToPlanet = -Cam / Dist;\n"
					 "float AngR = asin(saturate(PlanetR / Dist));\n"
					 "float A = acos(clamp(dot(V, ToPlanet), -1, 1));\n"
					 "float T = saturate((A - AngR) / max(AngR * Halo, 0.05));\n"
					 "float Glow = exp(-T * 2.6) * (1 - T * 0.25);\n"
					 "float3 C = lerp(OuterC, InnerC, Glow);\n"
					 "float3 D = V;\n"
					 "for (int Layer = 0; Layer < 2; Layer++)\n"
					 "{\n"
					 "  float Scale = Layer == 0 ? 70.0 : 160.0;\n"
					 "  float3 P = D * Scale;\n"
					 "  float3 I = floor(P);\n"
					 "  float3 Fr = frac(P);\n"
					 "  float H = frac(sin(dot(I, float3(127.1, 311.7, 74.7))) * 43758.5453);\n"
					 "  float3 O = float3(frac(H * 13.17), frac(H * 71.33), frac(H * 37.91)) * 0.7 + 0.15;\n"
					 "  float Dd = length(Fr - O);\n"
					 "  float Size = Layer == 0 ? 0.07 : 0.1;\n"
					 "  float Star = smoothstep(Size, 0.0, Dd) * step(Layer == 0 ? 0.86 : 0.93, H);\n"
					 "  float Twinkle = 0.75 + 0.25 * sin(T2 * (1.0 + H * 3.0) + H * 40.0);\n"
					 "  C += float3(0.9, 0.97, 1.0) * Star * Twinkle * (Layer == 0 ? 2.2 : 0.9) * Bright * (1 - Glow * 0.8);\n"
					 "}\n"
					 "return C;"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("Cam"), CameraPos}, {TEXT("T2"), Time}, {TEXT("Bright"), Brightness}, {TEXT("OuterC"), Outer}, {TEXT("InnerC"), Inner},
					{TEXT("PlanetR"), PlanetRadius}, {TEXT("Halo"), HaloWidth} });
			F.Connect(Sky, MP_EmissiveColor);
			F.Finish();
		}
	}

	// ---- Creatures: colour from per-instance data, soft rim light.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Creature"));
		if (F.IsNew())
		{
			F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			UMaterialExpression* Color = F.InstanceColor();
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			UMaterialExpression* RimStrength = F.Scalar(TEXT("RimStrength"), 0.35f);
			UMaterialExpression* Rim = F.Custom(TEXT("Rim"), TEXT("float R = pow(1 - saturate(dot(normalize(N), normalize(V))), 3);\nreturn C * R * Strength + C * Ambient.rgb * 1.3;"), CMOT_Float3,
				{ {TEXT("C"), Color}, {TEXT("N"), Normal}, {TEXT("V"), Camera}, {TEXT("Strength"), RimStrength}, {TEXT("Ambient"), F.Ambient(Collection)} });
			F.Connect(Color, MP_BaseColor);
			F.Connect(Rim, MP_EmissiveColor);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.55f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.4f), MP_Specular);
			F.Finish();
		}
	}
	// ---- Creature skin (skeleton pieces and organs, Blender pieces): lineage colour from per-instance data, vertex colour
	// R = skin (1) or keratin (0: hooves, claws, horn tips), G = occlusion baked in Blender; lighter belly, darker back
	// (countershading along the instance's up axis), soft rim light. Custom data 4 ("tube", beads of the spine): the normal
	// loses its component along the bead's axis, so overlapping beads shade as one continuous body (no rings); custom data 5
	// gives it back the body's taper (radius change along the axis).
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_CreatureSkin"));
		if (F.IsNew())
		{
			F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			F.Material->bTangentSpaceNormal = false;
			UMaterialExpression* Color = F.InstanceColor();
			UMaterialExpressionPerInstanceCustomData* Tube = Cast<UMaterialExpressionPerInstanceCustomData>(F.Add(UMaterialExpressionPerInstanceCustomData::StaticClass()));
			Tube->DataIndex = 4;
			Tube->ConstDefaultValue = 0.f;
			UMaterialExpressionPerInstanceCustomData* Slope = Cast<UMaterialExpressionPerInstanceCustomData>(F.Add(UMaterialExpressionPerInstanceCustomData::StaticClass()));
			Slope->DataIndex = 5;
			Slope->ConstDefaultValue = 0.f;
			UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
			UMaterialExpression* VertexNormal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			auto LocalAxis = [&F](const FLinearColor& Axis)
			{
				UMaterialExpressionConstant3Vector* Local = Cast<UMaterialExpressionConstant3Vector>(F.Add(UMaterialExpressionConstant3Vector::StaticClass()));
				Local->Constant = Axis;
				UMaterialExpressionTransform* World = Cast<UMaterialExpressionTransform>(F.Add(UMaterialExpressionTransform::StaticClass()));
				World->TransformSourceType = TRANSFORMSOURCE_Local;
				World->TransformType = TRANSFORM_World;
				World->Input.Connect(0, Local);
				return World;
			};
			UMaterialExpression* UpWS = LocalAxis(FLinearColor(0.f, 0.f, 1.f));
			UMaterialExpression* AxisWS = LocalAxis(FLinearColor(1.f, 0.f, 0.f));
			UMaterialExpression* Normal = F.Custom(TEXT("Tube normal"), TEXT(
				"float3 n = normalize(N);\n"
				"float3 a = normalize(Ax);\n"
				"float3 t = n - a * dot(n, a);\n"
				"float l = length(t);\n"
				"float3 tn = l > 1e-3 ? normalize(t / l - a * Sl) : n;\n"
				"return normalize(lerp(n, tn, saturate(W)));"),
				CMOT_Float3, { {TEXT("N"), VertexNormal}, {TEXT("Ax"), AxisWS}, {TEXT("W"), Tube}, {TEXT("Sl"), Slope} });
			UMaterialExpression* Keratin = F.Vector(TEXT("KeratinColor"), FLinearColor(0.11f, 0.085f, 0.065f));
			UMaterialExpression* KeratinTint = F.Scalar(TEXT("KeratinTint"), 0.25f);
			UMaterialExpression* Belly = F.Scalar(TEXT("BellyLight"), 1.22f);
			UMaterialExpression* BackShade = F.Scalar(TEXT("BackShade"), 0.88f);
			UMaterialExpression* Occlusion = F.Scalar(TEXT("Occlusion"), 0.85f);
			UMaterialExpression* Skin = F.Custom(TEXT("Skin"), TEXT(
				"float3 K = lerp(Ker.rgb, C, Tint);\n"
				"float3 Col = lerp(K, C, saturate(VC.r));\n"
				"float U = dot(normalize(N), normalize(Up));\n"
				"Col *= lerp(1, BellyL, saturate(-U)) * lerp(1, BackS, saturate(U));\n"
				"return Col * lerp(1, VC.g, Occ);"),
				CMOT_Float3, { {TEXT("C"), Color}, {TEXT("VC"), VertexColor}, {TEXT("N"), Normal}, {TEXT("Up"), UpWS}, {TEXT("Ker"), Keratin},
					{TEXT("Tint"), KeratinTint}, {TEXT("BellyL"), Belly}, {TEXT("BackS"), BackShade}, {TEXT("Occ"), Occlusion} });
			UMaterialExpression* RimStrength = F.Scalar(TEXT("RimStrength"), 0.3f);
			UMaterialExpression* Rim = F.Custom(TEXT("Rim"), TEXT("float R = pow(1 - saturate(dot(normalize(N), normalize(V))), 3);\nreturn C * R * Strength + C * Ambient.rgb * 1.3;"), CMOT_Float3,
				{ {TEXT("C"), Skin}, {TEXT("N"), Normal}, {TEXT("V"), Camera}, {TEXT("Strength"), RimStrength}, {TEXT("Ambient"), F.Ambient(Collection)} });
			F.Connect(Skin, MP_BaseColor);
			F.Connect(Rim, MP_EmissiveColor);
			F.Connect(Normal, MP_Normal);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.6f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.35f), MP_Specular);
			F.Finish();
		}
	}
	// ---- Specks (insects, flies, embers, sparkles): unlit, colour from per-instance data, readable day and night.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Speck"));
		if (F.IsNew())
		{
			F.Material->SetShadingModel(MSM_Unlit);
			F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			UMaterialExpression* Color = F.InstanceColor();
			UMaterialExpression* Glow = F.Custom(TEXT("Speck"), TEXT("return C * Glow;"), CMOT_Float3, { {TEXT("C"), Color}, {TEXT("Glow"), F.Scalar(TEXT("Glow"), 1.6f)} });
			F.Connect(Glow, MP_EmissiveColor);
			F.Finish();
		}
	}
	auto SimpleLit = [](const TCHAR* Path, const FLinearColor& Color, float Roughness, float Specular, const FLinearColor& Emissive, bool bInstanced)
	{
		FEvoMaterialFactory F(Path);
		if (F.IsNew())
		{
			if (bInstanced) { F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes); }
			F.Connect(F.Vector(TEXT("BaseColor"), Color), MP_BaseColor);
			F.Connect(F.Scalar(TEXT("Roughness"), Roughness), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), Specular), MP_Specular);
			if (!Emissive.Equals(FLinearColor::Black))
			{
				F.Connect(F.Vector(TEXT("Emissive"), Emissive), MP_EmissiveColor);
			}
			F.Finish();
		}
	};
	SimpleLit(TEXT("/Game/Materials/M_CreatureEye"), FLinearColor(0.92f, 0.93f, 0.9f), 0.15f, 0.8f, FLinearColor(0.05f, 0.05f, 0.05f), true);
	SimpleLit(TEXT("/Game/Materials/M_CreaturePupil"), FLinearColor(0.01f, 0.012f, 0.02f), 0.08f, 1.f, FLinearColor::Black, true);
	// ---- Clouds: soft white puffs, wrapped light on the sunny side and a cool rim (no hard terminator).
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Cloud"));
		if (F.IsNew())
		{
			F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			UMaterialExpression* Sun = F.SunDirection(Collection);
			UMaterialExpression* Base = F.Vector(TEXT("BaseColor"), FLinearColor(0.92f, 0.95f, 0.97f));
			UMaterialExpression* Soft = F.Custom(TEXT("Soft light"),
				TEXT("float3 Nn = normalize(N);\nfloat Wrap = saturate(dot(Nn, normalize(Sun.xyz)) * 0.5 + 0.5);\n"
					 "float Rim = pow(1 - saturate(dot(Nn, normalize(V))), 3);\n"
					 "return C * (Ambient.rgb * 1.6 + Wrap * Wrap * 0.22 + Rim * 0.12);"),
				CMOT_Float3, { {TEXT("N"), Normal}, {TEXT("V"), Camera}, {TEXT("Sun"), Sun}, {TEXT("C"), Base}, {TEXT("Ambient"), F.Ambient(Collection)} });
			F.Connect(Base, MP_BaseColor);
			F.Connect(Soft, MP_EmissiveColor);
			F.Connect(F.Scalar(TEXT("Roughness"), 1.f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.05f), MP_Specular);
			F.Finish();
		}
	}

	// ---- Spray of the breakers (shore ground cover): white puffs at the water line that burst up, swell and fade, each on its
	// own beat (per-instance random), lit by the sky colour and the sun; translucent, drawn over the sea (sort priority 1).
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Spray"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->BlendMode = BLEND_Translucent;
			M->SetShadingModel(MSM_Unlit);
			M->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* Random = F.Add(UMaterialExpressionPerInstanceRandom::StaticClass());
			// The instance's up axis (spray stands upright on the sea).
			UMaterialExpressionConstant3Vector* LocalUp = Cast<UMaterialExpressionConstant3Vector>(F.Add(UMaterialExpressionConstant3Vector::StaticClass()));
			LocalUp->Constant = FLinearColor(0.f, 0.f, 1.f);
			UMaterialExpressionTransform* UpWS = Cast<UMaterialExpressionTransform>(F.Add(UMaterialExpressionTransform::StaticClass()));
			UpWS->TransformSourceType = TRANSFORMSOURCE_Local;
			UpWS->TransformType = TRANSFORM_World;
			UpWS->Input.Connect(0, LocalUp);
			UMaterialExpression* Rate = F.Scalar(TEXT("BurstRate"), 0.28f);
			UMaterialExpression* Rise = F.Scalar(TEXT("Rise"), 5.f);
			UMaterialExpression* Swell = F.Scalar(TEXT("Swell"), 2.5f);
			UMaterialExpression* Strength = F.Scalar(TEXT("Opacity"), 0.75f);
			UMaterialExpression* Sun = F.SunDirection(Collection);
			// Phase of the burst, the same in the vertex and the pixel shader.
			const FString PhaseCode = TEXT("float Ph = frac(T * Rate * (0.8 + 0.4 * Rnd) + Rnd * 7.31);\n");
			UMaterialExpression* Offset = F.Custom(TEXT("Spray burst"), PhaseCode + TEXT(
				"float Grow = smoothstep(0.0, 0.45, Ph);\n"
				"return normalize(UpW) * Rise * Grow + normalize(N) * Swell * Grow;"),
				CMOT_Float3, { {TEXT("T"), Time}, {TEXT("Rnd"), Random}, {TEXT("Rate"), Rate}, {TEXT("UpW"), UpWS}, {TEXT("N"), Normal}, {TEXT("Rise"), Rise}, {TEXT("Swell"), Swell} });
			UMaterialExpression* Opacity = F.Custom(TEXT("Spray fade"), NoiseLib + PhaseCode + TEXT(
				"float Env = smoothstep(0.0, 0.07, Ph) * (1 - smoothstep(0.2, 0.7, Ph));\n"
				"float Edge = saturate(abs(dot(normalize(N), normalize(V))));\n"
				"float Mist = Nz.Value(WP / 2.5 + float3(0, 0, T * 3.0));\n"
				"return saturate(Env * Edge * Edge * (0.55 + 0.6 * Mist) * K);"),
				CMOT_Float1, { {TEXT("T"), Time}, {TEXT("Rnd"), Random}, {TEXT("Rate"), Rate}, {TEXT("N"), Normal}, {TEXT("V"), Camera}, {TEXT("WP"), WorldPos}, {TEXT("K"), Strength} });
			UMaterialExpression* Glow = F.Custom(TEXT("Spray light"),
				TEXT("float Day = saturate(dot(normalize(UpW), normalize(Sun.xyz)) * 1.5 + 0.25);\n"
					 "float Wrap = saturate(dot(normalize(N), normalize(Sun.xyz)) * 0.5 + 0.5);\n"
					 "return C * (0.45 + Day * (0.5 + 0.35 * Wrap)) + Ambient.rgb * 0.4;"),
				CMOT_Float3, { {TEXT("UpW"), UpWS}, {TEXT("Sun"), Sun}, {TEXT("N"), Normal}, {TEXT("C"), F.InstanceColor()}, {TEXT("Ambient"), F.Ambient(Collection)} });
			F.Connect(Glow, MP_EmissiveColor);
			F.Connect(Opacity, MP_Opacity);
			F.Connect(Offset, MP_WorldPositionOffset);
			F.Finish();
		}
	}

	// ---- Vegetation and grass: leaf colour per instance (vertex R), bark / pale bark / green stems for the other parts (vertex
	// B), hollows darkened by the vertex AO (G), light through the leaves on the sunny side, wind weighted by vertex A.
	// M_Grass is the two sided version for blades, fronds and petals: lit from the planet's up direction on both sides
	// (single sided geometry, half the triangles), with a stronger sway.
	auto BuildVegetation = [&](const TCHAR* Path, bool bGrass)
	{
		FEvoMaterialFactory F(Path);
		if (!F.IsNew())
		{
			return;
		}
		F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		if (bGrass)
		{
			F.Material->TwoSided = true;
			F.Material->bTangentSpaceNormal = false;
		}
		UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
		UMaterialExpression* Leaf = F.InstanceColor();
		UMaterialExpression* Trunk = F.Vector(TEXT("TrunkColor"), FLinearColor(0.20f, 0.11f, 0.05f));
		UMaterialExpression* Pale = F.Vector(TEXT("PaleBarkColor"), FLinearColor(0.50f, 0.47f, 0.41f));
		UMaterialExpression* StemColor = F.Vector(TEXT("StemColor"), FLinearColor(0.10f, 0.26f, 0.05f));
		UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
		UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
		UMaterialExpression* Sun = F.SunDirection(Collection);
		UMaterialExpression* WindStrength = F.Scalar(TEXT("WindStrength"), bGrass ? 3.5f : 2.5f);
		UMaterialExpression* Translucency = F.Scalar(TEXT("LeafTranslucency"), bGrass ? 0.2f : 0.12f);
		UMaterialExpression* Base = F.Custom(TEXT("Vegetation colour"),
			TEXT("float Mask = VC.r;\nfloat AO = VC.g;\n"
				 "float3 L = Leaf * (0.5 + 0.62 * AO);\n"
				 "float3 Other = lerp(lerp(Trunk, Pale, saturate(VC.b * 4 - 1)), Stem, saturate(VC.b * 4 - 3));\n"
				 "float3 Tr = Other * (0.65 + 0.35 * AO);\n"
				 "return lerp(Tr, L, Mask);"),
			CMOT_Float3, { {TEXT("VC"), VertexColor}, {TEXT("Leaf"), Leaf}, {TEXT("Trunk"), Trunk}, {TEXT("Pale"), Pale}, {TEXT("Stem"), StemColor} });
		// Pixel position: the planet sits at the origin (object position nodes give the bounds of the whole instanced component).
		UMaterialExpression* Wind = F.Custom(TEXT("Wind"),
			TEXT("float3 Up = normalize(WP);\nfloat3 Side = normalize(cross(Up, float3(0.31, 0.17, 0.93)));\nfloat3 Side2 = cross(Up, Side);\n"
				 "float Phase = dot(WP, float3(0.0041, 0.0053, 0.0037));\n"
				 "float S = sin(T * 1.7 + Phase) + 0.5 * sin(T * 2.9 + dot(WP, float3(-0.007, 0.004, 0.006)));\n"
				 "float G = Grass > 0.5 ? 0.6 * sin(T * 3.7 + dot(WP, float3(0.031, -0.027, 0.022))) : 0;\n"
				 "return (Side * S + Side2 * G) * Strength * VA * saturate(VC.r + VC.b);"),
			CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("T"), Time}, {TEXT("Strength"), WindStrength}, {TEXT("VC"), VertexColor}, {TEXT("Grass"), F.Constant(bGrass ? 1.f : 0.f)},
				{TEXT("VA"), VertexColor} });
		FEvoMaterialFactory::UseOutput(Wind, 5, 4);	// VA reads the vertex alpha (wind weight)
		UMaterialExpression* VegetationGlow = F.Custom(TEXT("Ambient and leaf glow"),
			TEXT("float3 Up = normalize(WP);\nfloat Day = saturate(dot(Up, normalize(Sun.xyz)) * 1.5 + 0.2);\n"
				 "return C * Ambient.rgb + C * saturate(VC.r + VC.b * 0.5) * Day * Glow * (0.6 + 0.4 * VC.g);"),
			CMOT_Float3, { {TEXT("C"), Base}, {TEXT("Ambient"), F.Ambient(Collection)}, {TEXT("WP"), WorldPos}, {TEXT("Sun"), Sun}, {TEXT("VC"), VertexColor}, {TEXT("Glow"), Translucency} });
		F.Connect(Base, MP_BaseColor);
		F.Connect(VegetationGlow, MP_EmissiveColor);
		F.Connect(Wind, MP_WorldPositionOffset);
		if (bGrass)
		{
			// World space normal, not flipped on back faces: blades are lit like the ground they cover, a little by their own side.
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* GrassNormal = F.Custom(TEXT("Grass normal"), TEXT("return normalize(normalize(WP) * 0.85 + normalize(N) * 0.3);"), CMOT_Float3,
				{ {TEXT("WP"), WorldPos}, {TEXT("N"), Normal} });
			F.Connect(GrassNormal, MP_Normal);
		}
		F.Connect(F.Scalar(TEXT("Roughness"), bGrass ? 0.8f : 0.75f), MP_Roughness);
		F.Connect(F.Scalar(TEXT("Specular"), bGrass ? 0.25f : 0.3f), MP_Specular);
		F.Finish();
	};
	BuildVegetation(TEXT("/Game/Materials/M_Vegetation"), false);
	BuildVegetation(TEXT("/Game/Materials/M_Grass"), true);

	// ---- Brush preview: pulsing translucent cells.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_BrushPreview"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->BlendMode = BLEND_Translucent;
			M->SetShadingModel(MSM_Unlit);
			M->bUseTranslucencyVertexFog = false;
			UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* Glow = F.Custom(TEXT("Brush glow"), TEXT("return VC.rgb * (1.3 + 0.5 * sin(T * 5.0));"), CMOT_Float3,
				{ {TEXT("VC"), VertexColor}, {TEXT("T"), Time} });
			UMaterialExpression* Opacity = F.Custom(TEXT("Brush opacity"), TEXT("return saturate(Alpha * Strength);"), CMOT_Float1,
				{ {TEXT("Alpha"), VertexColor}, {TEXT("Strength"), F.Scalar(TEXT("Opacity"), 0.45f)} });
			FEvoMaterialFactory::UseOutput(Opacity, 0, 4);
			F.Connect(Glow, MP_EmissiveColor);
			F.Connect(Opacity, MP_Opacity);
			F.Finish();
		}
	}

	// ---- Arrows of the wind map (phase 7E-3): translucent, a light that runs from the tail to the tip of each arrow.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_FieldArrows"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->BlendMode = BLEND_Translucent;
			M->SetShadingModel(MSM_Unlit);
			M->bUseTranslucencyVertexFog = false;
			UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* UV = F.Add(UMaterialExpressionTextureCoordinate::StaticClass());
			UMaterialExpression* Glow = F.Custom(TEXT("Arrow flow"), TEXT("float Run = frac(UV.x - T * Speed); return VC.rgb * (0.85 + 0.65 * Run * Run * Run);"), CMOT_Float3,
				{ {TEXT("VC"), VertexColor}, {TEXT("T"), Time}, {TEXT("UV"), UV}, {TEXT("Speed"), F.Scalar(TEXT("FlowSpeed"), 0.6f)} });
			UMaterialExpression* Opacity = F.Custom(TEXT("Arrow opacity"), TEXT("return saturate(Alpha * Strength);"), CMOT_Float1,
				{ {TEXT("Alpha"), VertexColor}, {TEXT("Strength"), F.Scalar(TEXT("Opacity"), 0.9f)} });
			FEvoMaterialFactory::UseOutput(Opacity, 0, 4);
			F.Connect(Glow, MP_EmissiveColor);
			F.Connect(Opacity, MP_Opacity);
			F.Finish();
		}
	}

	// ---- Additive FX (rings, particles, flashes): Color and Opacity driven by the effect actor.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_FX"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->BlendMode = BLEND_Additive;
			M->SetShadingModel(MSM_Unlit);
			M->TwoSided = true;
			M->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			M->bUseTranslucencyVertexFog = false;
			UMaterialExpression* Color = F.Vector(TEXT("Color"), FLinearColor(1.f, 1.f, 1.f));
			UMaterialExpression* Opacity = F.Scalar(TEXT("Opacity"), 1.f);
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			UMaterialExpression* Emissive = F.Custom(TEXT("FX"), TEXT("float Facing = abs(dot(normalize(N), normalize(V)));\nreturn C * O * (0.35 + 0.65 * Facing);"), CMOT_Float3,
				{ {TEXT("C"), Color}, {TEXT("O"), Opacity}, {TEXT("N"), Normal}, {TEXT("V"), Camera} });
			F.Connect(Emissive, MP_EmissiveColor);
			F.Finish();
		}
	}

	// ---- Sun disk and glowing meteor.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Sun"));
		if (F.IsNew())
		{
			F.Material->SetShadingModel(MSM_Unlit);
			F.Connect(F.Vector(TEXT("SunColor"), FLinearColor(60.f, 48.f, 32.f)), MP_EmissiveColor);
			F.Finish();
		}
	}
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Meteor"));
		if (F.IsNew())
		{
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
			UMaterialExpression* Lava = F.Vector(TEXT("LavaColor"), FLinearColor(1.f, 0.32f, 0.06f));
			UMaterialExpression* Glow = F.Custom(TEXT("Hot rock"), TEXT("float R = pow(1 - saturate(dot(normalize(N), normalize(V))), 2);\nreturn L * (1.5 + R * 8.0);"), CMOT_Float3,
				{ {TEXT("N"), Normal}, {TEXT("V"), Camera}, {TEXT("L"), Lava} });
			F.Connect(F.Vector(TEXT("BaseColor"), FLinearColor(0.1f, 0.08f, 0.07f)), MP_BaseColor);
			F.Connect(Glow, MP_EmissiveColor);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.9f), MP_Roughness);
			F.Finish();
		}
	}

	// ---- Interface: disc of a portrait (UEvoPortraitDisc) and small planet (UEvoMiniPlanetWidget). Lengths are pixels at 1080p.
	auto Interface = [](FEvoMaterialFactory& F)
	{
		F.Material->MaterialDomain = MD_UI;
		F.Material->BlendMode = BLEND_Translucent;
	};
	auto Picture = [](FEvoMaterialFactory& F, const TCHAR* Name, EMaterialSamplerType Sampler, const TCHAR* Default)
	{
		auto* Node = Cast<UMaterialExpressionTextureObjectParameter>(F.Add(UMaterialExpressionTextureObjectParameter::StaticClass()));
		Node->ParameterName = Name;
		Node->SamplerType = Sampler;
		Node->Texture = LoadObject<UTexture2D>(nullptr, Default);
		return Node;
	};
	auto Finish = [](FEvoMaterialFactory& F, UMaterialExpression* Result)
	{
		UMaterialExpression* Colour = F.Custom(TEXT("Colour"), TEXT("return V.rgb;"), CMOT_Float3, { {TEXT("V"), Result} });
		UMaterialExpression* Opacity = F.Custom(TEXT("Opacity"), TEXT("return V.a;"), CMOT_Float1, { {TEXT("V"), Result} });
		F.Connect(Colour, MP_EmissiveColor);
		F.Connect(Opacity, MP_Opacity);
		F.Finish();
	};
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_UIPortrait"));
		if (F.IsNew())
		{
			Interface(F);
			UMaterialExpression* UV = F.Add(UMaterialExpressionTextureCoordinate::StaticClass());
			// Picture: light in RGB, and in alpha what the animal leaves free (UEvoPortraitSubsystem).
			UMaterialExpression* Result = F.Custom(TEXT("Portrait"), TEXT(
				"float2 P = (UV - 0.5) * Size;\n"
				"float R = length(P), One = max(fwidth(R), 1e-3), Out = Size * 0.5;\n"
				"float Whole = saturate((Out - R) / One);\n"
				"float Rim = Whole * (1 - saturate((Out - RingWidth - R) / One));\n"
				"float InnerR = Out - (RingWidth + Gap) * step(0.01, RingWidth);\n"
				"float Disc = saturate((InnerR - R) / One);\n"
				"float2 In = P / (2 * InnerR) + 0.5;\n"
				"float3 Back = pow(lerp(pow(Light.rgb, 0.4545), pow(Dark.rgb, 0.4545), saturate(length(In - float2(0.5, 0.35)) / 0.82)), 2.2);\n"
				"float4 A = Texture2DSampleBias(Picture, PictureSampler, In, -0.35);\n"
				"A = lerp(float4(0, 0, 0, 1), A, Shown);\n"
				"float3 C = A.rgb * Exposure;\n"
				"C = C / (1 + 0.18 * C * C);\n"
				// No longer alive: neither colour nor light.
				"C = lerp(C, dot(C, float3(0.3, 0.59, 0.11)) * 0.62, Gone);\n"
				"float3 Animal = Back * saturate(A.a) + C;\n"
				"float RimA = Rim * Ring.a * (1 - Disc), Alpha = Disc + RimA;\n"
				"return float4((Animal * Disc + Ring.rgb * RimA) / max(Alpha, 1e-4), Alpha);"),
				CMOT_Float4, { {TEXT("UV"), UV}, {TEXT("Size"), F.Scalar(TEXT("Size"), 64.f)}, {TEXT("RingWidth"), F.Scalar(TEXT("RingWidth"), 1.5f)}, {TEXT("Gap"), F.Scalar(TEXT("Gap"), 3.f)},
					{TEXT("Light"), F.Vector(TEXT("Light"), FLinearColor::FromSRGBColor(FColor(0x4C, 0x63, 0x67)))}, {TEXT("Dark"), F.Vector(TEXT("Dark"), FLinearColor::FromSRGBColor(FColor(0x1B, 0x2C, 0x31)))},
					{TEXT("Ring"), F.Vector(TEXT("Ring"), FLinearColor(0.85f, 0.9f, 0.89f, 0.35f))}, {TEXT("Picture"), Picture(F, TEXT("Picture"), SAMPLERTYPE_LinearColor, TEXT("/Engine/EngineMaterials/BaseFlattenLinearColor.BaseFlattenLinearColor"))},
					{TEXT("Shown"), F.Scalar(TEXT("Shown"), 0.f)}, {TEXT("Exposure"), F.Scalar(TEXT("Exposure"), 1.f)}, {TEXT("Gone"), F.Scalar(TEXT("Gone"), 0.f)} });
			// The ring (sixth input, whatever is added after it) reads its opacity too.
			FEvoMaterialFactory::UseOutput(Result, 6, 5);
			Finish(F, Result);
		}
	}
	{
		// A whole animal cut out, over anything: the same picture and the same light as in the discs.
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_UIAnimal"));
		if (F.IsNew())
		{
			Interface(F);
			UMaterialExpression* UV = F.Add(UMaterialExpressionTextureCoordinate::StaticClass());
			UMaterialExpression* Result = F.Custom(TEXT("Animal"), TEXT(
				"float4 A = Texture2DSampleBias(Picture, PictureSampler, UV, -0.35);\n"
				"A = lerp(float4(0, 0, 0, 1), A, Shown);\n"
				"float3 C = A.rgb * Exposure;\n"
				"C = C / (1 + 0.18 * C * C);\n"
				"C = lerp(C, dot(C, float3(0.3, 0.59, 0.11)) * 0.62, Gone);\n"
				"float Alpha = saturate(1 - A.a);\n"
				// Its shadow on the floor, seen from the height of the photographer: long and flat, darkest between the feet.
				"float2 From = (UV - Stand.xy) / max(float2(Stand.z, Stand.z * 0.17), 1e-3);\n"
				"float Under = saturate(1 - length(From));\n"
				"float Dark = Shadow * Shown * Under * Under * (3 - 2 * Under);\n"
				"float Both = Alpha + (1 - Alpha) * Dark;\n"
				"return float4(C / max(Both, 1e-3), Both);"),
				CMOT_Float4, { {TEXT("UV"), UV}, {TEXT("Gone"), F.Scalar(TEXT("Gone"), 0.f)}, {TEXT("Stand"), F.Vector(TEXT("Stand"), FLinearColor(0.5f, 0.9f, 0.4f, 0.f))}, {TEXT("Shadow"), F.Scalar(TEXT("Shadow"), 0.f)}, {TEXT("Picture"), Picture(F, TEXT("Picture"), SAMPLERTYPE_LinearColor, TEXT("/Engine/EngineMaterials/BaseFlattenLinearColor.BaseFlattenLinearColor"))},
					{TEXT("Shown"), F.Scalar(TEXT("Shown"), 0.f)}, {TEXT("Exposure"), F.Scalar(TEXT("Exposure"), 1.f)} });
			Finish(F, Result);
		}
	}
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_UIGlobe"));
		if (F.IsNew())
		{
			Interface(F);
			UMaterialExpression* UV = F.Add(UMaterialExpressionTextureCoordinate::StaticClass());
			// Map: longitude across, latitude down; colour of the ground, and in alpha the height around the water line (FEvoGlobePainter).
			UMaterialExpression* Result = F.Custom(TEXT("Globe"), TEXT(
				"float2 P = (UV - 0.5) * Size;\n"
				"float R = length(P), One = max(fwidth(R), 1e-3), Out = Size * 0.5;\n"
				"float2 Q = P / Radius;\n"
				"float Z = sqrt(saturate(1 - dot(Q, Q)));\n"
				"float3 Dir = normalize(Right.xyz * Q.x - Up.xyz * Q.y + Front.xyz * Z);\n"
				"float2 At = float2(atan2(Dir.y, Dir.x) / 6.2831853 + 0.5, acos(clamp(Dir.z, -1, 1)) / 3.1415927);\n"
				"float4 M = Texture2DSampleLevel(Map, MapSampler, At, 0);\n"
				"float H = M.a * 2 - 1;\n"
				"float Land = smoothstep(-1, 1, H / max(fwidth(H) * 0.9, 0.012));\n"
				"float2 Slope = float2(ddx(H), ddy(H)) / One;\n"
				"float Relief = clamp(1 - dot(Slope, float2(0.7, 0.7)) * 4.5, 0.72, 1.3);\n"
				"float3 Water = lerp(Shallow.rgb, Deep.rgb, saturate(-H * 1.5));\n"
				"Water = lerp(Water, Shore.rgb, 0.5 * exp(-abs(H) * 22));\n"
				"float3 C = lerp(Water, M.rgb * Ground.rgb * Relief, Land);\n"
				"C *= lerp(0.42, 1.08, pow(Z, 0.55));\n"
				"C += Air.rgb * pow(1 - Z, 3) * 0.4;\n"
				"C = lerp(Deep.rgb, C, Ready);\n"
				"float Globe = saturate((Radius - R) / One + 0.5);\n"
				"float Whole = saturate((Out - R) / One), Rim = Whole * (1 - saturate((Out - RingWidth - R) / One));\n"
				"float BackA = Whole * Back.a * (1 - Rim), RimA = Rim * Ring.a;\n"
				"float Rest = (1 - Globe) * (BackA + RimA), Alpha = Globe + Rest;\n"
				"return float4((C * Globe + (1 - Globe) * (Back.rgb * BackA + Ring.rgb * RimA)) / max(Alpha, 1e-4), Alpha);"),
				CMOT_Float4, { {TEXT("UV"), UV}, {TEXT("Size"), F.Scalar(TEXT("Size"), 220.f)}, {TEXT("Radius"), F.Scalar(TEXT("Radius"), 103.f)}, {TEXT("RingWidth"), F.Scalar(TEXT("RingWidth"), 1.f)},
					{TEXT("Right"), F.Vector(TEXT("Right"), FLinearColor(0.f, 1.f, 0.f))}, {TEXT("Up"), F.Vector(TEXT("Up"), FLinearColor(0.f, 0.f, 1.f))}, {TEXT("Front"), F.Vector(TEXT("Front"), FLinearColor(1.f, 0.f, 0.f))},
					{TEXT("Map"), Picture(F, TEXT("Map"), SAMPLERTYPE_Color, TEXT("/Engine/EngineResources/Black.Black"))}, {TEXT("Ready"), F.Scalar(TEXT("Ready"), 0.f)},
					{TEXT("Shallow"), F.Vector(TEXT("Shallow"), FLinearColor(0.012f, 0.32f, 0.24f))}, {TEXT("Deep"), F.Vector(TEXT("Deep"), FLinearColor(0.004f, 0.12f, 0.14f))},
					{TEXT("Shore"), F.Vector(TEXT("Shore"), FLinearColor(0.62f, 0.68f, 0.52f))}, {TEXT("Air"), F.Vector(TEXT("Air"), FLinearColor(0.16f, 0.55f, 0.6f))},
					{TEXT("Back"), F.Vector(TEXT("Back"), FLinearColor(0.0037f, 0.0091f, 0.0116f, 0.8f))}, {TEXT("Ring"), F.Vector(TEXT("Ring"), FLinearColor(0.76f, 0.87f, 0.87f, 0.35f))},
					{TEXT("Ground"), F.Vector(TEXT("Ground"), FLinearColor(0.80f, 1.02f, 0.80f))} });
			FEvoMaterialFactory::UseOutput(Result, 13, 5);
			FEvoMaterialFactory::UseOutput(Result, 14, 5);
			Finish(F, Result);
		}
	}
}

void FEvoContentBuilder::BuildFoliageMaterial(const FString& PackagePath, UTexture2D* Paint)
{
	FEvoMaterialFactory F(PackagePath);
	if (!F.IsNew()) { return; }
	UMaterialParameterCollection* Collection = LoadAsset<UMaterialParameterCollection>(TEXT("/Game/Materials/MPC_Planet"));
	UMaterial* M = F.Material;
	M->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
	M->SetMaterialUsage(MATUSAGE_Nanite);
	M->TwoSided = true;
	M->bTangentSpaceNormal = false;
	// The wind moves nothing farther than this (world units): Nanite keeps the bounds of its clusters tight.
	M->MaxWorldPositionOffsetDisplacement = 8.f;

	UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
	UMaterialExpression* UV = F.Add(UMaterialExpressionTextureCoordinate::StaticClass());
	UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
	UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
	UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
	UMaterialExpression* Camera = F.Add(UMaterialExpressionCameraVectorWS::StaticClass());
	UMaterialExpressionTextureObjectParameter* Dabs = Cast<UMaterialExpressionTextureObjectParameter>(F.Add(UMaterialExpressionTextureObjectParameter::StaticClass()));
	Dabs->ParameterName = TEXT("Paint");
	Dabs->SamplerType = SAMPLERTYPE_LinearColor;
	Dabs->Texture = Paint;

	// Vertex colours of BuildLevels: R leaf (instance colour), G occlusion, B tone of a solid leaf, 0 on the bare volume (elsewhere: kind of wood), A wind.
	// Texture coordinates: across and along a solid leaf, else the painted texture (EvoFloraGenerator::PaintTexture), whose V runs down from the foot.
	// From the shade to the light the leaves turn from blue green to yellow green. Alpha: height of the painted relief.
	UMaterialExpression* Surface = F.Custom(TEXT("Foliage surface"), TEXT(
		"float4 P = Texture2DSample(Paint, PaintSampler, UV);\n"
		"float Solid = step(0.5, VC.r) * step(0.01, VC.b);\n"
		"float Tone = lerp(P.r, VC.b, Solid);\n"
		"float Open = lerp(P.g, 0.9 + 0.3 * smoothstep(0.12, 0.0, abs(UV.x - 0.5)), Solid);\n"
		"float Light = saturate(VC.g * 1.12 + (Tone - 0.5) * 0.42 - 0.24);\n"
		"float3 Low = Leaf * Shade.rgb, High = Leaf * Bright.rgb + Warm.rgb;\n"
		"High /= max(1, max(High.r, max(High.g, High.b)));\n"
		"float3 Crown = Light < 0.5 ? lerp(Low, Leaf, Light * 2) : lerp(Leaf, High, Light * 2 - 1);\n"
		"Crown *= (0.55 + 0.5 * Open) * (0.88 + 0.24 * P.a);\n"
		"float Foot = smoothstep(0.42, 0.04, -UV.y + (P.a - 0.5) * 0.35) * step(VC.b, 0.35);\n"
		"float3 Wood = lerp(lerp(Trunk.rgb, Pale.rgb, saturate(VC.b * 4 - 1)), Moss.rgb, Foot * 0.85);\n"
		"Wood = lerp(Wood * (0.55 + 0.9 * P.b), Stem.rgb, saturate(VC.b * 4 - 3)) * (0.65 + 0.35 * VC.g);\n"
		"return float4(lerp(Wood, Crown, VC.r), lerp(P.b, P.g, VC.r) * (1 - Solid));"),
		CMOT_Float4, { {TEXT("VC"), VertexColor}, {TEXT("Leaf"), F.InstanceColor()}, {TEXT("UV"), UV}, {TEXT("Paint"), Dabs},
			{TEXT("Shade"), F.Vector(TEXT("LeafShade"), FLinearColor(0.2f, 0.36f, 0.85f))}, {TEXT("Bright"), F.Vector(TEXT("LeafBright"), FLinearColor(1.4f, 1.25f, 1.f))},
			{TEXT("Warm"), F.Vector(TEXT("LeafWarm"), FLinearColor(0.1f, 0.06f, 0.f))}, {TEXT("Trunk"), F.Vector(TEXT("TrunkColor"), FLinearColor(0.20f, 0.11f, 0.05f))},
			{TEXT("Pale"), F.Vector(TEXT("PaleBarkColor"), FLinearColor(0.50f, 0.47f, 0.41f))}, {TEXT("Moss"), F.Vector(TEXT("MossColor"), FLinearColor(0.10f, 0.20f, 0.025f))},
			{TEXT("Stem"), F.Vector(TEXT("StemColor"), FLinearColor(0.10f, 0.26f, 0.05f))} });
	UMaterialExpression* Base = F.Custom(TEXT("Foliage colour"), TEXT("return S.rgb;"), CMOT_Float3, { {TEXT("S"), Surface} });

	// Relief of the painted dabs and of the bark, from its slope on the screen (world space normal). Solid leaves keep the normal of the crown.
	UMaterialExpression* Relief = F.Custom(TEXT("Foliage normal"), TEXT(
		"float3 Up = normalize(N);\n"
		"float H = S.a * Height;\n"
		"float3 DX = ddx(WP), DY = ddy(WP);\n"
		"float3 R1 = cross(DY, Up), R2 = cross(Up, DX);\n"
		"float Det = dot(DX, R1);\n"
		"float3 Slope = sign(Det) * (ddx(H) * R1 + ddy(H) * R2);\n"
		"return normalize(max(abs(Det), 1e-6) * Up - Slope);"),
		CMOT_Float3, { {TEXT("N"), Normal}, {TEXT("S"), Surface}, {TEXT("WP"), WorldPos}, {TEXT("Height"), F.Scalar(TEXT("PaintRelief"), 1.2f)} });

	// Ambient light of the planet, and the sun through the leaves, above all when looking towards it.
	UMaterialExpression* Glow = F.Custom(TEXT("Foliage glow"), TEXT(
		"float3 Up = normalize(WP), S = normalize(Sun.xyz);\n"
		"float Day = saturate(dot(Up, S) * 1.5 + 0.2);\n"
		"float Against = pow(saturate(-dot(normalize(V), S)), 3);\n"
		"return C * Ambient.rgb + C * VC.r * Day * (Through + ThroughAgainst * Against) * (0.4 + 0.6 * VC.g);"),
		CMOT_Float3, { {TEXT("C"), Base}, {TEXT("Ambient"), F.Ambient(Collection)}, {TEXT("WP"), WorldPos}, {TEXT("Sun"), F.SunDirection(Collection)}, {TEXT("VC"), VertexColor},
			{TEXT("V"), Camera}, {TEXT("Through"), F.Scalar(TEXT("LeafTranslucency"), 0.14f)}, {TEXT("ThroughAgainst"), F.Scalar(TEXT("LeafAgainstTheSun"), 0.6f)} });

	// The sway of M_Vegetation (same gusts, so that a wood moves as one), and each solid leaf that flutters about its foot.
	UMaterialExpression* Wind = F.Custom(TEXT("Foliage wind"), TEXT(
		"float3 Up = normalize(WP);\nfloat3 Side = normalize(cross(Up, float3(0.31, 0.17, 0.93)));\nfloat3 Side2 = cross(Up, Side);\n"
		"float Phase = dot(WP, float3(0.0041, 0.0053, 0.0037));\n"
		"float S = sin(T * 1.7 + Phase) + 0.5 * sin(T * 2.9 + dot(WP, float3(-0.007, 0.004, 0.006)));\n"
		"float Solid = step(0.5, VC.r) * step(0.01, VC.b);\n"
		"float Beat = sin(T * (4 + 3 * VC.b) + VC.b * 40 + Phase * 3) * Solid * saturate(UV.y);\n"
		"return Side * S * Strength * VA * saturate(VC.r + VC.b) + (Up * 0.7 + Side2 * 0.5) * Beat * Flutter;"),
		CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("T"), Time}, {TEXT("Strength"), F.Scalar(TEXT("WindStrength"), 3.f)}, {TEXT("VC"), VertexColor}, {TEXT("VA"), VertexColor},
			{TEXT("UV"), UV}, {TEXT("Flutter"), F.Scalar(TEXT("LeafFlutter"), 1.f)} });
	FEvoMaterialFactory::UseOutput(Wind, 4, 4);	// VA reads the vertex alpha (wind weight)

	F.Connect(Base, MP_BaseColor);
	F.Connect(Relief, MP_Normal);
	F.Connect(Glow, MP_EmissiveColor);
	F.Connect(Wind, MP_WorldPositionOffset);
	F.Connect(F.Scalar(TEXT("Roughness"), 0.62f), MP_Roughness);
	F.Connect(F.Scalar(TEXT("Specular"), 0.28f), MP_Specular);
	F.Finish();
}
