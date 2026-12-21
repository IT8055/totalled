#include "Voxel/VoxelLibrary.h"
#include "Totalled.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Misc/Paths.h"

UVoxelLibrary* UVoxelLibrary::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVoxelLibrary>() : nullptr;
}

FString UVoxelLibrary::GetDataDir()
{
	return FPaths::ProjectContentDir() / TEXT("TotalledData");
}

void UVoxelLibrary::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	auto LoadMat = [](const TCHAR* Path) -> UMaterialInterface*
	{
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn);
		if (!Mat)
		{
			UE_LOG(LogTotalled, Warning, TEXT("Material %s not found, using the engine default. Run Tools/ue/build_assets.py."), Path);
			Mat = UMaterial::GetDefaultMaterial(MD_Surface);
		}
		return Mat;
	};
	VoxelMaterial = LoadMat(TEXT("/Game/Totalled/Materials/M_Voxel.M_Voxel"));
	CrumbMaterial = LoadMat(TEXT("/Game/Totalled/Materials/M_VoxelCrumb.M_VoxelCrumb"));
	FadeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Totalled/Materials/M_VoxelFade.M_VoxelFade"), nullptr, LOAD_NoWarn);
	if (!FadeMaterial)
	{
		FadeMaterial = VoxelMaterial;
	}
	GroundMaterial = LoadMat(TEXT("/Game/Totalled/Materials/M_Ground.M_Ground"));

	CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Totalled/Meshes/SM_Cube.SM_Cube"), nullptr, LOAD_NoWarn);
	if (!CubeMesh)
	{
		CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}

	BodyPhysMaterial = NewObject<UPhysicalMaterial>(this, TEXT("PM_VoxelBody"));
	BodyPhysMaterial->Friction = 0.55f;
	BodyPhysMaterial->StaticFriction = 0.6f;
	BodyPhysMaterial->Restitution = 0.12f;

	DebrisPhysMaterial = NewObject<UPhysicalMaterial>(this, TEXT("PM_VoxelDebris"));
	DebrisPhysMaterial->Friction = 0.7f;
	DebrisPhysMaterial->StaticFriction = 0.8f;
	DebrisPhysMaterial->Restitution = 0.22f;

	TyrePhysMaterial = NewObject<UPhysicalMaterial>(this, TEXT("PM_VoxelTyre"));
	TyrePhysMaterial->Friction = 0.05f;
	TyrePhysMaterial->StaticFriction = 0.05f;
	TyrePhysMaterial->Restitution = 0.05f;
}

void UVoxelLibrary::AddModel(const TSharedRef<FVoxelModel>& Model)
{
	Models.Add(Model->Name, Model);
	Missing.Remove(Model->Name);
}

TSharedPtr<const FVoxelModel> UVoxelLibrary::FindModel(FName Name)
{
	if (const TSharedPtr<FVoxelModel>* Found = Models.Find(Name))
	{
		return *Found;
	}
	if (Missing.Contains(Name))
	{
		return nullptr;
	}

	const FString Base = GetDataDir() / TEXT("Voxels") / Name.ToString();
	FString Error;
	TSharedPtr<FVoxelModel> Model = FVoxelModel::LoadFromFiles(Base + TEXT(".vox"), Base + TEXT(".json"), Error);
	if (!Model.IsValid())
	{
		UE_LOG(LogTotalled, Warning, TEXT("Voxel model '%s' failed to load: %s"), *Name.ToString(), *Error);
		Missing.Add(Name);
		return nullptr;
	}
	UE_LOG(LogTotalled, Log, TEXT("Loaded voxel model '%s' %dx%dx%d, %d voxels"), *Name.ToString(),
		Model->Grid.Dim.X, Model->Grid.Dim.Y, Model->Grid.Dim.Z, Model->SolidCount);
	Models.Add(Name, Model);
	return Model;
}
