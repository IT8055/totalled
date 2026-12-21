#pragma once

#include "CoreMinimal.h"
#include "Voxel/VoxelTypes.h"

struct FVoxWheelDef
{
	/** Wheel centre in grid coordinates (Unreal handed: X forward, Y right, Z up). */
	FVector PosVox = FVector::ZeroVector;
	FName Model;
	bool bSteer = false;
	bool bDrive = false;
};

/**
 * Immutable voxel model loaded from a MagicaVoxel .vox file plus a JSON sidecar.
 * The grid is stored in Unreal handed coordinates: the file's +Y (vehicle left) is flipped on load.
 */
class FVoxelModel
{
public:
	FName Name;
	FName Category;
	FVoxelGrid Grid;
	FColor Palette[128];
	EVoxMat Mats[128];
	float TintMul[128];
	bool bHasDefaultTint = false;
	FColor DefaultTint = FColor(200, 200, 200);
	float GroundZVox = 0.0f;
	TArray<FVoxWheelDef> Wheels;
	float MassKg = 1000.0f;
	float Value = 1000.0f;
	bool bHasHitch = false;
	FVector HitchVox = FVector::ZeroVector;
	int32 SolidCount = 0;

	FVoxelModel();

	/**
	 * Model origin for vehicles: centre of the footprint, at road level.
	 * Kept on whole voxels so the material's voxel grid lines up with the geometry.
	 */
	FVector DefaultPivotVox() const
	{
		return FVector(Grid.Dim.X / 2, Grid.Dim.Y / 2, FMath::RoundToInt(GroundZVox));
	}

	/** Height of the pivot above the road in cm (non-zero only when GroundZVox is fractional). */
	float PivotHeightCm() const
	{
		return ((float)FMath::RoundToInt(GroundZVox) - GroundZVox) * Vox::Size;
	}

	/** Resolve the palette for one instance. Tint may be null to use the default tint. */
	void BuildLUT(FVoxPaletteLUT& Out, const FColor* Tint) const;

	/** Load a model. JsonPath may point at a missing file, in which case defaults are used. */
	static TSharedPtr<FVoxelModel> LoadFromFiles(const FString& VoxPath, const FString& JsonPath, FString& OutError);

	/** Parse just the voxel data of a .vox file. */
	static bool ParseVox(const TArray<uint8>& Bytes, FVoxelGrid& OutGrid, FColor OutPalette[128], FString& OutError);
};
