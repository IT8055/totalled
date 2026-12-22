#pragma once

#include "CoreMinimal.h"

/**
 * The one list of level ids, in menu order. Everything that walks the levels (the menu, the high score tables,
 * NEXT LEVEL, the garage's "on every level" unlocks) goes through here.
 */
namespace TotalledLevels
{
	/** Every level the game knows about, in order, whether or not its file is installed. */
	const TArray<FString>& All();

	/** True if TotalledData/Levels/<Id>.json is on disk. */
	bool IsInstalled(const FString& Id);

	/** The ids from All() whose level file is on disk, in order. */
	TArray<FString> Installed();
}
