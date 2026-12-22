#include "Game/TotalledLevelList.h"
#include "Voxel/VoxelLibrary.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace TotalledLevels
{
	const TArray<FString>& All()
	{
		static const TArray<FString> Ids = {
			TEXT("downtown"),
			TEXT("motorway"),
			TEXT("seaside"),
			TEXT("village"),
			TEXT("docklands"),
		};
		return Ids;
	}

	bool IsInstalled(const FString& Id)
	{
		const FString Path = UVoxelLibrary::GetDataDir() / TEXT("Levels") / (Id + TEXT(".json"));
		return IFileManager::Get().FileExists(*Path);
	}

	TArray<FString> Installed()
	{
		TArray<FString> Out;
		for (const FString& Id : All())
		{
			if (IsInstalled(Id))
			{
				Out.Add(Id);
			}
		}
		return Out;
	}
}
