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
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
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
			UMaterialExpression* Base = F.Custom(TEXT("Terrain colour"), NoiseLib + TEXT(
				"float3 C = VC.rgb;\n"
				"float3 P = WP - Obj.xyz; float R = length(P); float3 Up = P / max(R, 1.0);\n"
				"if (Heat < 0.5)\n{\n"
				"  float H = (R - WaterR) / max(Relief, 1.0);\n"
				"  float Slope = 1 - saturate(dot(normalize(N), Up));\n"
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
				"}\n"
				"float Edge2 = smoothstep(0.9, 0.985, UV.x) * Heat * Outline;\n"
				"return lerp(C, C * 0.3, Edge2);"),
				CMOT_Float3, { {TEXT("VC"), VertexColor}, {TEXT("UV"), UV}, {TEXT("Heat"), Heat}, {TEXT("Outline"), Outline}, {TEXT("WP"), WorldPos}, {TEXT("Obj"), ObjectPos},
					{TEXT("N"), Normal}, {TEXT("WaterR"), WaterRadius}, {TEXT("Relief"), Relief}, {TEXT("SandCol"), Sand}, {TEXT("RockCol"), Rock}, {TEXT("SnowCol"), Snow},
					{TEXT("Beach"), BeachHeight}, {TEXT("RockS"), RockSlope}, {TEXT("Var"), Variation}, {TEXT("SnowA"), VertexColor} });
			FEvoMaterialFactory::UseOutput(Base, 15, 4);	// SnowA reads the vertex alpha
			UMaterialExpression* Emissive = F.Custom(TEXT("Heatmap glow + ambient"), TEXT("return Color * Heat * 0.45 + Color * Ambient.rgb;"), CMOT_Float3,
				{ {TEXT("Color"), Base}, {TEXT("Heat"), Heat}, {TEXT("Ambient"), F.Ambient(Collection)} });
			UMaterialExpression* Roughness = F.Custom(TEXT("Roughness"), TEXT("return lerp(0.92, 0.55, saturate(dot(C, float3(0.33, 0.33, 0.33)) * 1.6 - 0.8));"), CMOT_Float1, { {TEXT("C"), Base} });
			F.Connect(Base, MP_BaseColor);
			F.Connect(Emissive, MP_EmissiveColor);
			F.Connect(Roughness, MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.3f), MP_Specular);
			F.Finish();
		}
	}

	// ---- Water: turquoise shallows, teal depths, foam along the shore, animated ripples catching the sun, smooth sphere.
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
			UMaterialExpression* Shallow = F.Vector(TEXT("ShallowColor"), FLinearColor(0.12f, 0.60f, 0.55f));
			UMaterialExpression* Mid = F.Vector(TEXT("MidColor"), FLinearColor(0.03f, 0.40f, 0.42f));
			UMaterialExpression* Deep = F.Vector(TEXT("DeepColor"), FLinearColor(0.012f, 0.16f, 0.24f));
			UMaterialExpression* Foam = F.Vector(TEXT("FoamColor"), FLinearColor(0.92f, 0.97f, 0.96f));
			UMaterialExpression* DepthRange = F.Scalar(TEXT("DepthRange"), 320.f);
			UMaterialExpression* FoamWidth = F.Scalar(TEXT("FoamWidth"), 14.f);
			UMaterialExpression* OpacityShallow = F.Scalar(TEXT("OpacityShallow"), 0.42f);
			UMaterialExpression* OpacityDeep = F.Scalar(TEXT("OpacityDeep"), 0.93f);
			UMaterialExpression* WaveAmplitude = F.Scalar(TEXT("WaveAmplitude"), 3.f);
			UMaterialExpression* RippleStrength = F.Scalar(TEXT("RippleStrength"), 0.09f);

			UMaterialExpression* Color = F.Custom(TEXT("Water colour"), NoiseLib + TEXT(
				"float Depth = max(SceneD - PixelD, 0);\n"
				"float D = saturate(Depth / DepthRange);\n"
				"float3 C = D < 0.3 ? lerp(Shallow, Mid, D / 0.3) : lerp(Mid, Deep, saturate((D - 0.3) / 0.7));\n"
				"float3 P = WP - Obj;\n"
				"float Breakup = Nz.Value(P / 9.0 + float3(0, T * 0.35, 0)) * 0.6 + Nz.Value(P / 23.0 - float3(T * 0.2, 0, 0)) * 0.4;\n"
				"float FoamMask = saturate((1 - smoothstep(0, FoamWidth, Depth)) * 1.25 - Breakup * 0.55);\n"
				"float Band = (1 - smoothstep(FoamWidth * 1.2, FoamWidth * 2.6, Depth)) * smoothstep(FoamWidth * 0.9, FoamWidth * 1.4, Depth);\n"
				"FoamMask = max(FoamMask, Band * step(0.62, Breakup) * 0.6);\n"
				"return lerp(C, Foam, FoamMask);"),
				CMOT_Float3, { {TEXT("SceneD"), SceneDepth}, {TEXT("PixelD"), PixelDepth}, {TEXT("Shallow"), Shallow}, {TEXT("Mid"), Mid}, {TEXT("Deep"), Deep}, {TEXT("Foam"), Foam},
					{TEXT("DepthRange"), DepthRange}, {TEXT("FoamWidth"), FoamWidth}, {TEXT("WP"), WorldPos}, {TEXT("Obj"), ObjectPos}, {TEXT("T"), Time} });
			UMaterialExpression* Opacity = F.Custom(TEXT("Water opacity"),
				TEXT("float Depth = max(SceneD - PixelD, 0);\nfloat D = saturate(Depth / DepthRange);\nfloat FoamMask = 1 - smoothstep(0, FoamWidth, Depth);\n"
					 "float Fresnel = pow(1 - saturate(dot(normalize(N), normalize(V))), 4);\n"
					 "return saturate(lerp(OpShallow, OpDeep, sqrt(D)) + FoamMask * 0.45 + Fresnel * 0.35);"),
				CMOT_Float1, { {TEXT("SceneD"), SceneDepth}, {TEXT("PixelD"), PixelDepth}, {TEXT("DepthRange"), DepthRange}, {TEXT("FoamWidth"), FoamWidth},
					{TEXT("OpShallow"), OpacityShallow}, {TEXT("OpDeep"), OpacityDeep}, {TEXT("N"), Normal}, {TEXT("V"), Camera} });
			UMaterialExpression* RippleNormal = F.Custom(TEXT("Ripples"),
				TEXT("float3 P = WP - Obj;\nfloat3 Up = normalize(P);\n"
					 "float3 G = 0;\n"
					 "float3 K1 = float3(0.021, 0.013, 0.017), K2 = float3(-0.011, 0.025, 0.009), K3 = float3(0.017, -0.009, 0.027), K4 = float3(0.052, 0.041, -0.035);\n"
					 "G += K1 * cos(dot(P, K1) + T * 1.3); G += K2 * cos(dot(P, K2) - T * 1.1); G += K3 * cos(dot(P, K3) + T * 0.9); G += K4 * 0.35 * cos(dot(P, K4) + T * 2.1);\n"
					 "G -= Up * dot(G, Up);\n"
					 "return normalize(Up - G * Strength * 24.0);"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("Obj"), ObjectPos}, {TEXT("T"), Time}, {TEXT("Strength"), RippleStrength} });
			UMaterialExpression* Waves = F.Custom(TEXT("Swell"),
				TEXT("float3 P = WP * 0.0016;\nfloat W = sin(P.x * 1.7 + P.y * 1.3 + T * 1.1) + 0.6 * sin(P.y * 2.1 - P.z * 1.6 + T * 1.4) + 0.4 * sin(P.z * 2.6 + P.x * 0.9 - T * 0.9);\nreturn N * W * Amp;"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("N"), Normal}, {TEXT("T"), Time}, {TEXT("Amp"), WaveAmplitude} });
			UMaterialExpression* Glow = F.Custom(TEXT("Scattering"), TEXT("return C * (0.06 + Ambient.rgb * 0.6);"), CMOT_Float3, { {TEXT("C"), Color}, {TEXT("Ambient"), F.Ambient(Collection)} });

			F.Connect(Color, MP_BaseColor);
			F.Connect(Opacity, MP_Opacity);
			F.Connect(RippleNormal, MP_Normal);
			F.Connect(Waves, MP_WorldPositionOffset);
			F.Connect(Glow, MP_EmissiveColor);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.06f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.65f), MP_Specular);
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

	// ---- Vegetation: leaf colour per instance, trunk colour, hollows darkened by the vertex AO, light through the leaves
	// on the sunny side, wind in world position offset.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Vegetation"));
		if (F.IsNew())
		{
			F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
			UMaterialExpression* Leaf = F.InstanceColor();
			UMaterialExpression* Trunk = F.Vector(TEXT("TrunkColor"), FLinearColor(0.20f, 0.11f, 0.05f));
			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			// Pixel position: the planet sits at the origin (object position nodes give the bounds of the whole instanced component).
			UMaterialExpression* ObjectPos = WorldPos;
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* Sun = F.SunDirection(Collection);
			UMaterialExpression* WindStrength = F.Scalar(TEXT("WindStrength"), 2.5f);
			UMaterialExpression* Translucency = F.Scalar(TEXT("LeafTranslucency"), 0.12f);
			UMaterialExpression* Base = F.Custom(TEXT("Vegetation colour"),
				TEXT("float Mask = VC.r;\nfloat AO = VC.g;\nfloat3 L = Leaf * (0.5 + 0.62 * AO);\nfloat3 Tr = Trunk * (0.65 + 0.35 * AO);\nreturn lerp(Tr, L, Mask);"),
				CMOT_Float3, { {TEXT("VC"), VertexColor}, {TEXT("Leaf"), Leaf}, {TEXT("Trunk"), Trunk} });
			UMaterialExpression* Wind = F.Custom(TEXT("Wind"),
				TEXT("float3 Up = normalize(WP);\nfloat3 Side = normalize(cross(Up, float3(0.31, 0.17, 0.93)));\n"
					 "float S = sin(T * 1.7 + dot(WP, float3(0.0041, 0.0053, 0.0037))) + 0.5 * sin(T * 2.9 + dot(WP, float3(-0.007, 0.004, 0.006)));\n"
					 "return Side * S * Strength * VC.r;"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("T"), Time}, {TEXT("Strength"), WindStrength}, {TEXT("VC"), VertexColor} });
			UMaterialExpression* VegetationGlow = F.Custom(TEXT("Ambient and leaf glow"),
				TEXT("float3 Up = normalize(Obj);\nfloat Day = saturate(dot(Up, normalize(Sun.xyz)) * 1.5 + 0.2);\n"
					 "return C * Ambient.rgb + C * VC.r * Day * Glow;"),
				CMOT_Float3, { {TEXT("C"), Base}, {TEXT("Ambient"), F.Ambient(Collection)}, {TEXT("Obj"), ObjectPos}, {TEXT("Sun"), Sun}, {TEXT("VC"), VertexColor}, {TEXT("Glow"), Translucency} });
			F.Connect(Base, MP_BaseColor);
			F.Connect(VegetationGlow, MP_EmissiveColor);
			F.Connect(Wind, MP_WorldPositionOffset);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.75f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.3f), MP_Specular);
			F.Finish();
		}
	}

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
}
