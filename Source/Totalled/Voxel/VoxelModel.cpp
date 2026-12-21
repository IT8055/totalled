#include "Voxel/VoxelModel.h"
#include "Totalled.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	//                                  Rough  Metal  Emis  Hard  Dens
	const FVoxMatInfo GMatInfo[(int32)EVoxMat::Count] =
	{
		/* Paint      */ { 0.32f, 0.15f, 0.0f, 1.0f, 1.0f },
		/* Metal      */ { 0.45f, 0.90f, 0.0f, 1.8f, 2.5f },
		/* Chrome     */ { 0.15f, 1.00f, 0.0f, 1.3f, 2.0f },
		/* Glass      */ { 0.06f, 0.60f, 0.0f, 0.5f, 0.6f },
		/* Rubber     */ { 0.95f, 0.00f, 0.0f, 1.2f, 0.8f },
		/* Plastic    */ { 0.60f, 0.00f, 0.0f, 0.9f, 0.6f },
		/* LightHead  */ { 0.30f, 0.00f, 1.0f, 0.6f, 0.5f },
		/* LightTail  */ { 0.30f, 0.00f, 0.8f, 0.6f, 0.5f },
		/* LightAmber */ { 0.30f, 0.00f, 0.8f, 0.6f, 0.5f },
		/* LightSign  */ { 0.30f, 0.00f, 0.7f, 0.6f, 0.5f },
		/* Interior   */ { 0.90f, 0.00f, 0.0f, 0.8f, 0.4f },
		/* Cargo      */ { 0.80f, 0.00f, 0.0f, 0.7f, 0.6f },
		/* Fuel       */ { 0.40f, 0.00f, 0.0f, 0.8f, 0.9f },
		/* Wood       */ { 0.85f, 0.00f, 0.0f, 0.8f, 0.6f },
		/* Cloth      */ { 0.95f, 0.00f, 0.0f, 0.6f, 0.3f },
		/* Concrete   */ { 0.90f, 0.00f, 0.0f, 1.5f, 2.2f },
		/* Brick      */ { 0.88f, 0.00f, 0.0f, 1.3f, 1.9f },
		/* Stone      */ { 0.80f, 0.00f, 0.0f, 1.6f, 2.4f },
		/* Foliage    */ { 0.95f, 0.00f, 0.0f, 0.4f, 0.2f },
		/* Skin       */ { 0.70f, 0.00f, 0.0f, 1.0f, 1.0f },
	};

	struct FMatName
	{
		const TCHAR* Name;
		EVoxMat Mat;
	};

	const FMatName GMatNames[] =
	{
		{ TEXT("paint"), EVoxMat::Paint },
		{ TEXT("metal"), EVoxMat::Metal },
		{ TEXT("chrome"), EVoxMat::Chrome },
		{ TEXT("glass"), EVoxMat::Glass },
		{ TEXT("rubber"), EVoxMat::Rubber },
		{ TEXT("plastic"), EVoxMat::Plastic },
		{ TEXT("light_head"), EVoxMat::LightHead },
		{ TEXT("light_tail"), EVoxMat::LightTail },
		{ TEXT("light_amber"), EVoxMat::LightAmber },
		{ TEXT("light_sign"), EVoxMat::LightSign },
		{ TEXT("interior"), EVoxMat::Interior },
		{ TEXT("cargo"), EVoxMat::Cargo },
		{ TEXT("fuel"), EVoxMat::Fuel },
		{ TEXT("wood"), EVoxMat::Wood },
		{ TEXT("cloth"), EVoxMat::Cloth },
		{ TEXT("concrete"), EVoxMat::Concrete },
		{ TEXT("brick"), EVoxMat::Brick },
		{ TEXT("stone"), EVoxMat::Stone },
		{ TEXT("foliage"), EVoxMat::Foliage },
		{ TEXT("skin"), EVoxMat::Skin },
	};

	int32 ReadInt32(const TArray<uint8>& Bytes, int32 Offset)
	{
		int32 V = 0;
		FMemory::Memcpy(&V, Bytes.GetData() + Offset, 4);
		return V;
	}

	bool ReadVec(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FVector& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj->TryGetArrayField(Key, Arr) && Arr->Num() >= 3)
		{
			Out = FVector((*Arr)[0]->AsNumber(), (*Arr)[1]->AsNumber(), (*Arr)[2]->AsNumber());
			return true;
		}
		return false;
	}
}

const FVoxMatInfo& GetVoxMatInfo(EVoxMat Mat)
{
	return GMatInfo[FMath::Clamp((int32)Mat, 0, (int32)EVoxMat::Count - 1)];
}

EVoxMat VoxMatFromName(const FString& Name)
{
	for (const FMatName& Entry : GMatNames)
	{
		if (Name.Equals(Entry.Name, ESearchCase::IgnoreCase))
		{
			return Entry.Mat;
		}
	}
	return EVoxMat::Paint;
}

FVoxelModel::FVoxelModel()
{
	for (int32 i = 0; i < 128; ++i)
	{
		Palette[i] = FColor(200, 200, 200);
		Mats[i] = EVoxMat::Paint;
		TintMul[i] = 0.0f;
	}
}

void FVoxelModel::BuildLUT(FVoxPaletteLUT& Out, const FColor* Tint) const
{
	const FColor UseTint = Tint ? *Tint : DefaultTint;
	for (int32 i = 0; i < 128; ++i)
	{
		const EVoxMat Mat = Mats[i];
		const FVoxMatInfo& Info = GetVoxMatInfo(Mat);
		FColor C = Palette[i];
		if (TintMul[i] > 0.0f)
		{
			C.R = (uint8)FMath::Clamp(FMath::RoundToInt(UseTint.R * TintMul[i]), 0, 255);
			C.G = (uint8)FMath::Clamp(FMath::RoundToInt(UseTint.G * TintMul[i]), 0, 255);
			C.B = (uint8)FMath::Clamp(FMath::RoundToInt(UseTint.B * TintMul[i]), 0, 255);
		}
		C.A = 255;
		Out.Color[i] = C;
		Out.RoughMetal[i] = FVector2f(Info.Roughness, Info.Metallic);
		Out.Emissive[i] = (uint8)FMath::RoundToInt(Info.Emissive * 255.0f);
		Out.Mat[i] = Mat;

		// Scorched variant: burnt, matte, lights dead.
		const int32 S = i | Vox::ScorchBit;
		const float Keep = (Mat == EVoxMat::Glass) ? 0.5f : 0.28f;
		Out.Color[S] = FColor(
			(uint8)(C.R * Keep + 26 * (1.0f - Keep)),
			(uint8)(C.G * Keep + 22 * (1.0f - Keep)),
			(uint8)(C.B * Keep + 20 * (1.0f - Keep)),
			255);
		Out.RoughMetal[S] = FVector2f(0.92f, Info.Metallic * 0.3f);
		Out.Emissive[S] = 0;
		Out.Mat[S] = Mat;
	}
}

bool FVoxelModel::ParseVox(const TArray<uint8>& Bytes, FVoxelGrid& OutGrid, FColor OutPalette[128], FString& OutError)
{
	if (Bytes.Num() < 20 || FMemory::Memcmp(Bytes.GetData(), "VOX ", 4) != 0)
	{
		OutError = TEXT("not a VOX file");
		return false;
	}

	FIntVector FileSize = FIntVector::ZeroValue;
	bool bHaveSize = false;
	bool bHaveVoxels = false;
	TArray<uint8> Raw;

	// Chunks after the 8 byte header: id[4], contentSize, childrenSize, content. MAIN has only children.
	int32 Pos = 8;
	while (Pos + 12 <= Bytes.Num())
	{
		const uint8* Id = Bytes.GetData() + Pos;
		const int32 ContentSize = ReadInt32(Bytes, Pos + 4);
		const int32 ContentStart = Pos + 12;
		if (ContentSize < 0 || ContentStart + ContentSize > Bytes.Num())
		{
			break;
		}

		if (FMemory::Memcmp(Id, "MAIN", 4) == 0)
		{
			Pos = ContentStart + ContentSize;
			continue;
		}
		if (FMemory::Memcmp(Id, "SIZE", 4) == 0 && !bHaveSize && ContentSize >= 12)
		{
			FileSize.X = ReadInt32(Bytes, ContentStart);
			FileSize.Y = ReadInt32(Bytes, ContentStart + 4);
			FileSize.Z = ReadInt32(Bytes, ContentStart + 8);
			bHaveSize = true;
		}
		else if (FMemory::Memcmp(Id, "XYZI", 4) == 0 && !bHaveVoxels && bHaveSize && ContentSize >= 4)
		{
			const int32 Count = ReadInt32(Bytes, ContentStart);
			if (Count < 0 || 4 + Count * 4 > ContentSize)
			{
				OutError = TEXT("corrupt XYZI chunk");
				return false;
			}
			Raw.Append(Bytes.GetData() + ContentStart + 4, Count * 4);
			bHaveVoxels = true;
		}
		else if (FMemory::Memcmp(Id, "RGBA", 4) == 0 && ContentSize >= 1024)
		{
			// File entry i is palette index i + 1.
			for (int32 i = 0; i < 127; ++i)
			{
				const uint8* P = Bytes.GetData() + ContentStart + i * 4;
				OutPalette[i + 1] = FColor(P[0], P[1], P[2], 255);
			}
		}
		Pos = ContentStart + ContentSize;
	}

	if (!bHaveSize || !bHaveVoxels || FileSize.X <= 0 || FileSize.Y <= 0 || FileSize.Z <= 0)
	{
		OutError = TEXT("missing SIZE or XYZI chunk");
		return false;
	}

	OutGrid.Init(FileSize);
	for (int32 i = 0; i + 3 < Raw.Num(); i += 4)
	{
		const int32 X = Raw[i];
		const int32 Y = FileSize.Y - 1 - Raw[i + 1]; // flip to Unreal handedness
		const int32 Z = Raw[i + 2];
		const uint8 C = Raw[i + 3] & Vox::IndexMask;
		if (C != 0)
		{
			OutGrid.Set(X, Y, Z, C);
		}
	}
	return true;
}

TSharedPtr<FVoxelModel> FVoxelModel::LoadFromFiles(const FString& VoxPath, const FString& JsonPath, FString& OutError)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *VoxPath))
	{
		OutError = FString::Printf(TEXT("cannot read %s"), *VoxPath);
		return nullptr;
	}

	TSharedPtr<FVoxelModel> Model = MakeShared<FVoxelModel>();
	if (!ParseVox(Bytes, Model->Grid, Model->Palette, OutError))
	{
		return nullptr;
	}
	Model->Name = FName(*FPaths::GetBaseFilename(VoxPath));
	Model->SolidCount = Model->Grid.CountSolid();
	const double SizeY = Model->Grid.Dim.Y;

	FString JsonText;
	if (FFileHelper::LoadFileToString(JsonText, *JsonPath))
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			FString Category;
			if (Root->TryGetStringField(TEXT("category"), Category))
			{
				Model->Category = FName(*Category);
			}
			double Num = 0.0;
			if (Root->TryGetNumberField(TEXT("ground_z_vox"), Num))
			{
				Model->GroundZVox = (float)Num;
			}
			if (Root->TryGetNumberField(TEXT("mass_kg"), Num))
			{
				Model->MassKg = (float)Num;
			}
			if (Root->TryGetNumberField(TEXT("value"), Num))
			{
				Model->Value = (float)Num;
			}

			const TSharedPtr<FJsonObject>* Mats = nullptr;
			if (Root->TryGetObjectField(TEXT("materials"), Mats))
			{
				for (const auto& Pair : (*Mats)->Values)
				{
					const int32 Idx = FCString::Atoi(*Pair.Key);
					if (Idx > 0 && Idx < 128 && Pair.Value.IsValid())
					{
						Model->Mats[Idx] = VoxMatFromName(Pair.Value->AsString());
					}
				}
			}

			const TSharedPtr<FJsonObject>* Tint = nullptr;
			if (Root->TryGetObjectField(TEXT("tint"), Tint))
			{
				for (const auto& Pair : (*Tint)->Values)
				{
					const int32 Idx = FCString::Atoi(*Pair.Key);
					if (Idx > 0 && Idx < 128 && Pair.Value.IsValid())
					{
						Model->TintMul[Idx] = (float)Pair.Value->AsNumber();
					}
				}
			}

			FVector V;
			if (ReadVec(Root, TEXT("default_tint"), V))
			{
				Model->bHasDefaultTint = true;
				Model->DefaultTint = FColor((uint8)V.X, (uint8)V.Y, (uint8)V.Z, 255);
			}
			if (ReadVec(Root, TEXT("hitch_vox"), V))
			{
				Model->bHasHitch = true;
				Model->HitchVox = FVector(V.X, SizeY - V.Y, V.Z);
			}

			const TArray<TSharedPtr<FJsonValue>>* Wheels = nullptr;
			if (Root->TryGetArrayField(TEXT("wheels"), Wheels))
			{
				for (const TSharedPtr<FJsonValue>& Value : *Wheels)
				{
					const TSharedPtr<FJsonObject>* WheelObj = nullptr;
					if (!Value.IsValid() || !Value->TryGetObject(WheelObj))
					{
						continue;
					}
					FVoxWheelDef Def;
					FVector P;
					if (ReadVec(*WheelObj, TEXT("pos_vox"), P))
					{
						Def.PosVox = FVector(P.X, SizeY - P.Y, P.Z);
					}
					FString ModelName;
					if ((*WheelObj)->TryGetStringField(TEXT("model"), ModelName))
					{
						Def.Model = FName(*ModelName);
					}
					(*WheelObj)->TryGetBoolField(TEXT("steer"), Def.bSteer);
					(*WheelObj)->TryGetBoolField(TEXT("drive"), Def.bDrive);
					Model->Wheels.Add(Def);
				}
			}
		}
		else
		{
			UE_LOG(LogTotalled, Warning, TEXT("Bad JSON sidecar %s"), *JsonPath);
		}
	}

	return Model;
}
