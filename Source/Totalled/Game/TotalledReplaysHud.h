#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** One saved replay as the REPLAYS screen lists it. */
struct FHudReplayRow
{
	FString Level;
	FString Score;
	/** "", "BRONZE", "SILVER", "GOLD" or "PLATINUM". */
	FString Medal;
	FString Vehicle;
	FString Date;
	FString Length;
	/** 0 can be watched, 1 made before its level changed (OLD VERSION), 2 cannot be read (UNREADABLE). */
	int32 State = 0;
};

/** The REPLAYS screen on the main menu: the saved replays, newest first, and the DELETE REPLAY? step. Written by the game mode. */
struct FHudReplays
{
	bool bOpen = false;
	TArray<FHudReplayRow> Rows;
	int32 Selected = 0;
	/** First row in view. */
	int32 Scroll = 0;
	/** The DELETE REPLAY? step is showing. */
	bool bConfirm = false;
	/** Selected button of the delete step: 0 CANCEL, 1 DELETE. */
	int32 Choice = 0;
	/** A saved replay is being opened. */
	bool bLoading = false;
	/** Line under the list ("THIS REPLAY WAS MADE BEFORE THE LEVEL CHANGED..."), and whether it is bad news. */
	FString Message;
	bool bMessageBad = false;
	float MessageAge = 10.0f;
	/** Real seconds since it opened, since the cursor last moved and since the step last changed. */
	float OpenAge = 10.0f;
	float MoveAge = 10.0f;
	float StepAge = 10.0f;
};

/** The files behind the list, kept by the game mode (Game/TotalledGameMode_Replays.cpp). */
struct FReplaysList;

/** What the game mode keeps between frames for the REPLAYS screen. Not read by the HUD. */
struct FReplaysFlow
{
	/** Key edges, so a key held through another screen is never a fresh press here. */
	TMap<FKey, bool> Prev;
	int32 VerticalDir = 0;
	float VerticalNext = 0.0f;
	int32 HorizontalDir = 0;
	float HorizontalNext = 0.0f;
	/** Open on the next menu frame (GAME MENU row, or back from watching one). */
	bool bRequestOpen = false;
	/** Put the cursor back on this file when the list opens again. */
	FString ReselectPath;
	/** Open the chosen replay on the next frame, after one frame of LOADING. */
	int32 PendingWatch = INDEX_NONE;
	int32 PendingFrames = 0;
	TSharedPtr<FReplaysList> List;
};
