#pragma once

#include "CoreMinimal.h"
#include "Voxel/VoxelTypes.h"

namespace UE::Geometry
{
	class FDynamicMesh3;
}
class UDynamicMeshComponent;
class FVoxelModel;
class UMaterialInterface;

namespace VoxelMesher
{
	/**
	 * Greedy mesh the cells in [Min, Max) of Grid, with baked per-vertex ambient occlusion.
	 * Faces against cells outside the region are still culled using the whole grid.
	 * Vertex position = (cell corner - PivotVox) * Vox::Size.
	 */
	void BuildMesh(const FVoxelGrid& Grid, const FIntVector& Min, const FIntVector& Max,
		const FVoxPaletteLUT& LUT, const FVector3f& PivotVox, FVoxMeshData& Out);

	/** Convert mesher output into a dynamic mesh with normal, colour and UV overlays. */
	void ToDynamicMesh(const FVoxMeshData& In, UE::Geometry::FDynamicMesh3& Out);

	/**
	 * Cover the solid cells of [Min, Max) with axis-aligned boxes for collision.
	 * bFillEnclosed treats sealed interior space as solid (whole-grid only), which keeps hollow vehicles cheap.
	 * If more than MaxBoxes result, only the largest are kept.
	 */
	void BuildBoxes(const FVoxelGrid& Grid, const FIntVector& Min, const FIntVector& Max,
		bool bFillEnclosed, int32 MaxBoxes, TArray<FVoxBox>& Out);

	/**
	 * Label 6-connected components of solid cells. OutLabels has one entry per cell (0 for empty, else 1..N).
	 * Returns the number of components and fills OutSizes[label - 1].
	 */
	int32 LabelComponents(const FVoxelGrid& Grid, TArray<int32>& OutLabels, TArray<int32>& OutSizes);

	/**
	 * Fill a plain dynamic mesh component with a model's mesh, for display only (no collision).
	 * The mesh is centred on the model's bounding box centre.
	 */
	void SetupVisual(UDynamicMeshComponent* Comp, const FVoxelModel& Model, const FColor* Tint, UMaterialInterface* Material);
}
