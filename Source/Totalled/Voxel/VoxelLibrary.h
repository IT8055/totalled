#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Voxel/VoxelModel.h"
#include "VoxelLibrary.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UPhysicalMaterial;

/** Loads and caches voxel models and the shared rendering and physics assets. */
UCLASS()
class TOTALLED_API UVoxelLibrary : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UVoxelLibrary* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Returns a cached model, loading TotalledData/Voxels/<Name>.vox on first use. Null if missing. */
	TSharedPtr<const FVoxelModel> FindModel(FName Name);

	/** Register a model built in code (procedural buildings, test shapes). */
	void AddModel(const TSharedRef<FVoxelModel>& Model);

	UMaterialInterface* GetVoxelMaterial() const { return VoxelMaterial; }
	UMaterialInterface* GetCrumbMaterial() const { return CrumbMaterial; }
	/** Voxel material that can dither away (buildings in front of the camera). */
	UMaterialInterface* GetFadeMaterial() const { return FadeMaterial; }
	UMaterialInterface* GetGroundMaterial() const { return GroundMaterial; }
	UStaticMesh* GetCubeMesh() const { return CubeMesh; }

	UPhysicalMaterial* GetBodyPhysMaterial() const { return BodyPhysMaterial; }
	UPhysicalMaterial* GetDebrisPhysMaterial() const { return DebrisPhysMaterial; }
	UPhysicalMaterial* GetTyrePhysMaterial() const { return TyrePhysMaterial; }

	static FString GetDataDir();

private:
	TMap<FName, TSharedPtr<FVoxelModel>> Models;
	TSet<FName> Missing;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> VoxelMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> CrumbMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FadeMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> GroundMaterial;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UPhysicalMaterial> BodyPhysMaterial;

	UPROPERTY()
	TObjectPtr<UPhysicalMaterial> DebrisPhysMaterial;

	UPROPERTY()
	TObjectPtr<UPhysicalMaterial> TyrePhysMaterial;
};
