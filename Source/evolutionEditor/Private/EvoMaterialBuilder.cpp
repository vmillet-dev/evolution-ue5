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
			Node->Inputs[InputIndex].Input.OutputIndex = OutputIndex;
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
		Ambient.DefaultValue = FLinearColor(0.07f, 0.085f, 0.12f, 0.f);
		Collection->PostEditChange();
		SaveAsset(Collection);
	}

	// ---- Terrain: vertex colours, flat facets, heatmap outlines.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Terrain"));
		if (F.IsNew())
		{
			UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
			UMaterialExpression* UV = F.Add(UMaterialExpressionTextureCoordinate::StaticClass());
			UMaterialExpression* Heat = F.Scalar(TEXT("HeatmapAmount"), 0.f);
			UMaterialExpression* Outline = F.Scalar(TEXT("OutlineStrength"), 0.65f);
			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			UMaterialExpression* Detail = F.Scalar(TEXT("GroundDetail"), 0.16f);
			// Organic ground: two octaves of value noise (patches) and fine speckles, faded out on heatmaps.
			UMaterialExpression* Base = F.Custom(TEXT("Terrain colour"),
				TEXT("float3 P = WP / 140.0;\n"
					 "float N = 0;\nfloat Amp = 0.6;\n"
					 "for (int O = 0; O < 2; ++O)\n{\n"
					 "  float3 I = floor(P); float3 Fr = frac(P); Fr = Fr * Fr * (3 - 2 * Fr);\n"
					 "  float H000 = frac(sin(dot(I, float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float H100 = frac(sin(dot(I + float3(1,0,0), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float H010 = frac(sin(dot(I + float3(0,1,0), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float H110 = frac(sin(dot(I + float3(1,1,0), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float H001 = frac(sin(dot(I + float3(0,0,1), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float H101 = frac(sin(dot(I + float3(1,0,1), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float H011 = frac(sin(dot(I + float3(0,1,1), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float H111 = frac(sin(dot(I + float3(1,1,1), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "  float V = lerp(lerp(lerp(H000, H100, Fr.x), lerp(H010, H110, Fr.x), Fr.y), lerp(lerp(H001, H101, Fr.x), lerp(H011, H111, Fr.x), Fr.y), Fr.z);\n"
					 "  N += (V - 0.5) * Amp; Amp *= 0.5; P *= 3.1;\n}\n"
					 "float Speck = frac(sin(dot(floor(WP / 9.0), float3(12.9898, 78.233, 37.719))) * 43758.5453);\n"
					 "float Grain = N * 2.0 + (Speck - 0.5) * 0.35;\n"
					 "float3 C = Color * (1 + Grain * Detail * (1 - Heat));\n"
					 "float Edge = smoothstep(0.86, 0.97, UV.x) * Heat * Outline;\nreturn lerp(C, C * 0.3, Edge);"),
				CMOT_Float3, { {TEXT("Color"), VertexColor}, {TEXT("UV"), UV}, {TEXT("Heat"), Heat}, {TEXT("Outline"), Outline}, {TEXT("WP"), WorldPos}, {TEXT("Detail"), Detail} });
			UMaterialExpression* Emissive = F.Custom(TEXT("Heatmap glow + ambient"), TEXT("return Color * Heat * 0.45 + Color * Ambient.rgb;"), CMOT_Float3,
				{ {TEXT("Color"), Base}, {TEXT("Heat"), Heat}, {TEXT("Ambient"), F.Ambient(Collection)} });
			F.Connect(Base, MP_BaseColor);
			F.Connect(Emissive, MP_EmissiveColor);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.9f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.25f), MP_Specular);
			F.Finish();
		}
	}

	// ---- Water: depth tinted translucency, shoreline foam, low poly waves.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Water"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->BlendMode = BLEND_Translucent;
			M->TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
			M->bTangentSpaceNormal = false;

			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			UMaterialExpression* Normal = F.Add(UMaterialExpressionVertexNormalWS::StaticClass());
			UMaterialExpression* SceneDepth = F.Add(UMaterialExpressionSceneDepth::StaticClass());
			UMaterialExpression* PixelDepth = F.Add(UMaterialExpressionPixelDepth::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* Shallow = F.Vector(TEXT("ShallowColor"), FLinearColor(0.10f, 0.55f, 0.62f));
			UMaterialExpression* Deep = F.Vector(TEXT("DeepColor"), FLinearColor(0.015f, 0.08f, 0.24f));
			UMaterialExpression* Foam = F.Vector(TEXT("FoamColor"), FLinearColor(0.9f, 0.96f, 1.f));
			UMaterialExpression* DepthRange = F.Scalar(TEXT("DepthRange"), 260.f);
			UMaterialExpression* FoamWidth = F.Scalar(TEXT("FoamWidth"), 16.f);
			UMaterialExpression* OpacityShallow = F.Scalar(TEXT("OpacityShallow"), 0.3f);
			UMaterialExpression* OpacityDeep = F.Scalar(TEXT("OpacityDeep"), 0.9f);
			UMaterialExpression* WaveAmplitude = F.Scalar(TEXT("WaveAmplitude"), 7.f);
			UMaterialExpression* WaveScale = F.Scalar(TEXT("WaveScale"), 0.0016f);

			UMaterialExpression* Color = F.Custom(TEXT("Water colour"),
				TEXT("float Depth = max(SceneD - PixelD, 0);\nfloat D = saturate(Depth / DepthRange);\nfloat FoamMask = 1 - smoothstep(0, FoamWidth, Depth);\nfloat3 C = lerp(Shallow, Deep, sqrt(D));\nreturn lerp(C, Foam, FoamMask * 0.75);"),
				CMOT_Float3, { {TEXT("SceneD"), SceneDepth}, {TEXT("PixelD"), PixelDepth}, {TEXT("Shallow"), Shallow}, {TEXT("Deep"), Deep}, {TEXT("Foam"), Foam}, {TEXT("DepthRange"), DepthRange}, {TEXT("FoamWidth"), FoamWidth} });
			UMaterialExpression* Opacity = F.Custom(TEXT("Water opacity"),
				TEXT("float Depth = max(SceneD - PixelD, 0);\nfloat D = saturate(Depth / DepthRange);\nfloat FoamMask = 1 - smoothstep(0, FoamWidth, Depth);\nreturn saturate(lerp(OpShallow, OpDeep, sqrt(D)) + FoamMask * 0.45);"),
				CMOT_Float1, { {TEXT("SceneD"), SceneDepth}, {TEXT("PixelD"), PixelDepth}, {TEXT("DepthRange"), DepthRange}, {TEXT("FoamWidth"), FoamWidth}, {TEXT("OpShallow"), OpacityShallow}, {TEXT("OpDeep"), OpacityDeep} });
			UMaterialExpression* FacetNormal = F.Custom(TEXT("Flat facet normal"),
				TEXT("float3 P = WP;\nfloat3 N = normalize(cross(ddy(P), ddx(P)));\nfloat3 Up = normalize(P);\nreturn dot(N, Up) < 0 ? -N : N;"),
				CMOT_Float3, { {TEXT("WP"), WorldPos} });
			UMaterialExpression* Waves = F.Custom(TEXT("Low poly waves"),
				TEXT("float3 P = WP * Scale;\nfloat W = sin(P.x * 1.7 + P.y * 1.3 + T * 1.1) + 0.6 * sin(P.y * 2.1 - P.z * 1.6 + T * 1.4) + 0.4 * sin(P.z * 2.6 + P.x * 0.9 - T * 0.9);\nreturn N * W * Amp;"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("N"), Normal}, {TEXT("T"), Time}, {TEXT("Amp"), WaveAmplitude}, {TEXT("Scale"), WaveScale} });
			UMaterialExpression* Glow = F.Custom(TEXT("Night glow"), TEXT("return C * 0.05;"), CMOT_Float3, { {TEXT("C"), Color} });

			F.Connect(Color, MP_BaseColor);
			F.Connect(Opacity, MP_Opacity);
			F.Connect(FacetNormal, MP_Normal);
			F.Connect(Waves, MP_WorldPositionOffset);
			F.Connect(Glow, MP_EmissiveColor);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.07f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.7f), MP_Specular);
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
			UMaterialExpression* AirColor = F.Vector(TEXT("AtmosphereColor"), FLinearColor(0.22f, 0.48f, 1.f));
			UMaterialExpression* SunsetColor = F.Vector(TEXT("SunsetColor"), FLinearColor(1.f, 0.50f, 0.25f));
			UMaterialExpression* Intensity = F.Scalar(TEXT("Intensity"), 1.2f);
			UMaterialExpression* ShellScale = F.Scalar(TEXT("ShellScale"), 1.13f);
			UMaterialExpression* Glow = F.Custom(TEXT("Atmosphere glow"),
				TEXT("float NdV = saturate(dot(normalize(N), normalize(V)));\n"
					 "float Limb = sqrt(saturate(1 - 1 / (Shell * Shell)));\n"
					 "float Profile = NdV < Limb ? pow(NdV / Limb, 2.0) : pow(saturate((1 - NdV) / (1 - Limb)), 5.0);\n"
					 "float SunDot = dot(normalize(N), normalize(Sun.xyz));\n"
					 "float Lit = saturate(SunDot * 0.9 + 0.3);\n"
					 "float Sunset = saturate(1 - abs(SunDot) * 2.5);\n"
					 "float3 C = AirColor * Lit + SunsetColor * Sunset * 0.45;\n"
					 "return C * Profile * Intensity;"),
				CMOT_Float3, { {TEXT("N"), Normal}, {TEXT("V"), Camera}, {TEXT("Sun"), Sun}, {TEXT("AirColor"), AirColor}, {TEXT("SunsetColor"), SunsetColor}, {TEXT("Intensity"), Intensity}, {TEXT("Shell"), ShellScale} });
			F.Connect(Glow, MP_EmissiveColor);
			F.Finish();
		}
	}

	// ---- Starry sky dome with a faint nebula.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Sky"));
		if (F.IsNew())
		{
			UMaterial* M = F.Material;
			M->SetShadingModel(MSM_Unlit);
			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* Brightness = F.Scalar(TEXT("StarBrightness"), 1.f);
			UMaterialExpression* Stars = F.Custom(TEXT("Stars"),
				TEXT("float3 D = normalize(WP);\n"
					 "float N1 = sin(D.x * 3.1 + sin(D.y * 2.3) * 1.7) * sin(D.z * 2.7 + D.x * 1.3);\n"
					 "float N2 = sin(D.y * 4.3 + D.z * 1.9) * sin(D.x * 3.7 - D.y * 2.1);\n"
					 "float3 C = float3(0.018, 0.026, 0.06);\n"
					 "C += float3(0.10, 0.04, 0.16) * pow(saturate(N1 * 0.5 + 0.5), 3) * 0.35;\n"
					 "C += float3(0.02, 0.07, 0.14) * pow(saturate(N2 * 0.5 + 0.5), 3) * 0.3;\n"
					 "for (int Layer = 0; Layer < 2; Layer++)\n"
					 "{\n"
					 "  float Scale = Layer == 0 ? 80.0 : 190.0;\n"
					 "  float3 P = D * Scale;\n"
					 "  float3 I = floor(P);\n"
					 "  float3 Fr = frac(P);\n"
					 "  float H = frac(sin(dot(I, float3(127.1, 311.7, 74.7))) * 43758.5453);\n"
					 "  float3 O = float3(frac(H * 13.17), frac(H * 71.33), frac(H * 37.91)) * 0.7 + 0.15;\n"
					 "  float Dist = length(Fr - O);\n"
					 "  float Size = Layer == 0 ? 0.09 : 0.13;\n"
					 "  float Star = smoothstep(Size, 0.0, Dist) * step(Layer == 0 ? 0.82 : 0.88, H);\n"
					 "  float Twinkle = 0.7 + 0.3 * sin(T * (1.0 + H * 3.0) + H * 40.0);\n"
					 "  float3 Tint = lerp(float3(0.7, 0.8, 1.0), float3(1.0, 0.85, 0.7), frac(H * 5.3));\n"
					 "  C += Tint * Star * Twinkle * (Layer == 0 ? 7.0 : 2.0) * Brightness;\n"
					 "}\n"
					 "return C;"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("T"), Time}, {TEXT("Brightness"), Brightness} });
			F.Connect(Stars, MP_EmissiveColor);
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
	SimpleLit(TEXT("/Game/Materials/M_Cloud"), FLinearColor(0.95f, 0.96f, 1.f), 1.f, 0.1f, FLinearColor(0.035f, 0.045f, 0.07f), true);

	// ---- Vegetation: leaf colour per instance, trunk colour, wind in world position offset.
	{
		FEvoMaterialFactory F(TEXT("/Game/Materials/M_Vegetation"));
		if (F.IsNew())
		{
			F.Material->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
			UMaterialExpression* VertexColor = F.Add(UMaterialExpressionVertexColor::StaticClass());
			UMaterialExpression* Leaf = F.InstanceColor();
			UMaterialExpression* Trunk = F.Vector(TEXT("TrunkColor"), FLinearColor(0.28f, 0.18f, 0.10f));
			UMaterialExpression* WorldPos = F.Add(UMaterialExpressionWorldPosition::StaticClass());
			UMaterialExpression* Time = F.Add(UMaterialExpressionTime::StaticClass());
			UMaterialExpression* WindStrength = F.Scalar(TEXT("WindStrength"), 3.5f);
			UMaterialExpression* Base = F.Custom(TEXT("Vegetation colour"),
				TEXT("float Mask = VC.r;\nfloat AO = VC.g;\nfloat3 L = Leaf * (0.6 + 0.4 * AO);\nfloat3 Tr = Trunk * (0.7 + 0.3 * AO);\nreturn lerp(Tr, L, Mask);"),
				CMOT_Float3, { {TEXT("VC"), VertexColor}, {TEXT("Leaf"), Leaf}, {TEXT("Trunk"), Trunk} });
			UMaterialExpression* Wind = F.Custom(TEXT("Wind"),
				TEXT("float3 Up = normalize(WP);\nfloat3 Side = normalize(cross(Up, float3(0.31, 0.17, 0.93)));\n"
					 "float S = sin(T * 1.7 + dot(WP, float3(0.0041, 0.0053, 0.0037))) + 0.5 * sin(T * 2.9 + dot(WP, float3(-0.007, 0.004, 0.006)));\n"
					 "return Side * S * Strength * VC.r;"),
				CMOT_Float3, { {TEXT("WP"), WorldPos}, {TEXT("T"), Time}, {TEXT("Strength"), WindStrength}, {TEXT("VC"), VertexColor} });
			UMaterialExpression* VegetationAmbient = F.Custom(TEXT("Ambient"), TEXT("return C * Ambient.rgb;"), CMOT_Float3, { {TEXT("C"), Base}, {TEXT("Ambient"), F.Ambient(Collection)} });
			F.Connect(Base, MP_BaseColor);
			F.Connect(VegetationAmbient, MP_EmissiveColor);
			F.Connect(Wind, MP_WorldPositionOffset);
			F.Connect(F.Scalar(TEXT("Roughness"), 0.8f), MP_Roughness);
			F.Connect(F.Scalar(TEXT("Specular"), 0.25f), MP_Specular);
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
