#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TotalledGround.generated.h"

class UDynamicMeshComponent;
class UTexture2D;
class UMaterialInstanceDynamic;
struct FLevelDef;

/**
 * The level floor: roads, pavements and markings painted into a texture at one texel per voxel,
 * on a mesh with raised kerbs. Not destructible, which keeps the biggest surface in the level cheap.
 */
UCLASS()
class TOTALLED_API ATotalledGround : public AActor
{
	GENERATED_BODY()

public:
	ATotalledGround();

	void Build(const FLevelDef& Def);

	/** True if the point is on a raised surface (pavement, island). */
	bool IsRaised(const FVector2D& WorldXY) const;
	float GetHeightAt(const FVector2D& WorldXY) const;
	/** True if the point is carriageway. */
	bool IsRoad(const FVector2D& WorldXY) const;

	FVector2D GetExtent() const { return Extent; }
	/** Index of the ground type painted at a point (see GetTypeName), or INDEX_NONE off the ground. */
	int32 GetTypeIndexAt(const FVector2D& WorldXY) const;
	/** Name of a ground type index ("road", "pavement", ...), or NAME_None past the last. */
	static FName GetTypeName(int32 Index);

private:
	int32 CellIndex(const FVector2D& WorldXY) const;

	UPROPERTY()
	TObjectPtr<UDynamicMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<UTexture2D> Texture;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Material;

	int32 W = 0;
	int32 H = 0;
	FVector2D Extent = FVector2D::ZeroVector;
	TArray<uint8> Types;
	TArray<uint8> Heights;
};
