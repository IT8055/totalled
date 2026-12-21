#pragma once

#include "CoreMinimal.h"
#include "ProfilingDebugging/CsvProfiler.h"

/** Frame-capture timings (csvprofile start) for the destruction and replay code. */
CSV_DECLARE_CATEGORY_EXTERN(Totalled);

namespace Vox
{
	/** Edge length of one voxel in Unreal units (cm). */
	constexpr float Size = 15.0f;
	constexpr float InvSize = 1.0f / 15.0f;

	/** Palette indices 1..127 are authored colours. Index | ScorchBit is the scorched variant. */
	constexpr uint8 ScorchBit = 0x80;
	constexpr uint8 IndexMask = 0x7F;
}

/** What a voxel is made of. Drives rendering, strength, debris and scoring. */
enum class EVoxMat : uint8
{
	Paint,
	Metal,
	Chrome,
	Glass,
	Rubber,
	Plastic,
	LightHead,
	LightTail,
	LightAmber,
	LightSign,
	Interior,
	Cargo,
	Fuel,
	Wood,
	Cloth,
	Concrete,
	Brick,
	Stone,
	Foliage,
	Skin,
	Count
};

struct FVoxMatInfo
{
	/** Surface roughness and metallic sent to the material through UV0. */
	float Roughness;
	float Metallic;
	/** 0..1 emissive strength stored in vertex alpha. */
	float Emissive;
	/** Carve resistance: voxels of this kind survive unless within Radius / Hardness of the impact. */
	float Hardness;
	/** Relative density, used for mass of broken-off chunks. */
	float Density;
};

const FVoxMatInfo& GetVoxMatInfo(EVoxMat Mat);
EVoxMat VoxMatFromName(const FString& Name);

/** Dense voxel grid. Cell value 0 is empty, otherwise a palette index (optionally with ScorchBit). */
struct FVoxelGrid
{
	FIntVector Dim = FIntVector::ZeroValue;
	TArray<uint8> Cells;

	void Init(const FIntVector& InDim)
	{
		Dim = InDim;
		Cells.Reset();
		Cells.SetNumZeroed(Dim.X * Dim.Y * Dim.Z);
	}

	FORCEINLINE int32 Num() const { return Cells.Num(); }
	FORCEINLINE int32 Index(int32 X, int32 Y, int32 Z) const { return X + Dim.X * (Y + Dim.Y * Z); }
	FORCEINLINE bool InBounds(int32 X, int32 Y, int32 Z) const
	{
		return (uint32)X < (uint32)Dim.X && (uint32)Y < (uint32)Dim.Y && (uint32)Z < (uint32)Dim.Z;
	}
	FORCEINLINE uint8 Get(int32 X, int32 Y, int32 Z) const { return InBounds(X, Y, Z) ? Cells[Index(X, Y, Z)] : 0; }
	FORCEINLINE bool Solid(int32 X, int32 Y, int32 Z) const { return InBounds(X, Y, Z) && Cells[Index(X, Y, Z)] != 0; }
	FORCEINLINE void Set(int32 X, int32 Y, int32 Z, uint8 V)
	{
		if (InBounds(X, Y, Z))
		{
			Cells[Index(X, Y, Z)] = V;
		}
	}
	FORCEINLINE FIntVector Coord(int32 Idx) const
	{
		const int32 Z = Idx / (Dim.X * Dim.Y);
		const int32 R = Idx - Z * Dim.X * Dim.Y;
		return FIntVector(R % Dim.X, R / Dim.X, Z);
	}

	int32 CountSolid() const
	{
		int32 N = 0;
		for (uint8 C : Cells)
		{
			N += (C != 0);
		}
		return N;
	}
};

/** Integer box, Min inclusive, Max exclusive, in cells. */
struct FVoxBox
{
	FIntVector Min = FIntVector::ZeroValue;
	FIntVector Max = FIntVector::ZeroValue;

	FVoxBox() = default;
	FVoxBox(const FIntVector& InMin, const FIntVector& InMax) : Min(InMin), Max(InMax) {}

	FORCEINLINE FIntVector Extent() const { return Max - Min; }
	FORCEINLINE int32 Volume() const
	{
		const FIntVector E = Extent();
		return E.X * E.Y * E.Z;
	}
	FORCEINLINE bool IsEmpty() const { return Max.X <= Min.X || Max.Y <= Min.Y || Max.Z <= Min.Z; }
};

/** Render-ready geometry for a voxel mesh, produced by the mesher. */
struct FVoxMeshData
{
	TArray<FVector3f> Positions;
	TArray<FVector3f> Normals;
	TArray<FColor> Colors;
	TArray<FVector2f> UVs;
	TArray<int32> Indices;

	void Reset()
	{
		Positions.Reset();
		Normals.Reset();
		Colors.Reset();
		UVs.Reset();
		Indices.Reset();
	}
	int32 NumQuads() const { return Positions.Num() / 4; }
};

/** Resolved per-instance look-up tables for the 256 possible cell values. */
struct FVoxPaletteLUT
{
	FColor Color[256];
	FVector2f RoughMetal[256];
	uint8 Emissive[256];
	EVoxMat Mat[256];
};
