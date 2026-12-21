#pragma once

#include "CoreMinimal.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

/** Where the save files live, and whether this run may write them. Every save file goes through here. */
namespace TotalledSave
{
	/** -TotalledSaveDir=<folder>: a test profile. Every save file is read from and written to that folder, never the player's own. */
	inline FString SandboxDir()
	{
		FString Dir;
		FParse::Value(FCommandLine::Get(), TEXT("TotalledSaveDir="), Dir);
		return Dir;
	}

	/** Full path of a save file, for example PathFor(TEXT("TotalledScores.json")). */
	inline FString PathFor(const TCHAR* FileName)
	{
		const FString Sandbox = SandboxDir();
		return (Sandbox.IsEmpty() ? FPaths::ProjectSavedDir() : Sandbox) / FileName;
	}

	/**
	 * Unattended runs (-TotalledAuto, -TotalledIdle) and -TotalledNoSave never write the player's files,
	 * so a test cannot leave scores behind for the player to beat. A test profile may always be written.
	 */
	inline bool MayWrite()
	{
		if (!SandboxDir().IsEmpty())
		{
			return true;
		}
		const TCHAR* Cmd = FCommandLine::Get();
		return !(FParse::Param(Cmd, TEXT("TotalledAuto")) || FParse::Param(Cmd, TEXT("TotalledIdle")) || FParse::Param(Cmd, TEXT("TotalledNoSave")));
	}
}
