#pragma once

#include "CoreMinimal.h"

/** One row of a high score table as the HUD draws it. */
struct FHudScoreRow
{
	FString Initials;
	int64 Score = 0;
	/** Vehicle name for the table, empty when it was never recorded. */
	FString Vehicle;
	/** "", "BRONZE", "SILVER", "GOLD" or "PLATINUM": the medal this score is worth. */
	FString Medal;
	/** ALL TIME board: the date it was set ("22 DEC 2026"). SESSION board: the time of day ("14:32"). Empty for house entries and undated ones. */
	FString When;
	/** The row the player has just earned (pulses). */
	bool bMine = false;
};

enum class EHudScoresMode : uint8
{
	None,
	/** Results screen: typing initials. */
	Entry,
	/** Results screen: the table with the new row lit. */
	Table,
	/** Main menu: browsing the tables. */
	Browse
};

/** The high score layer: the initials entry, and the table (after an entry, or from the main menu). Written by the game mode. */
struct FHudHighScores
{
	EHudScoresMode Mode = EHudScoresMode::None;
	/** Real seconds since this mode (or the level shown) began. */
	float Age = 0.0f;

	// Table
	FString LevelName;
	TArray<FHudScoreRow> Rows;
	/** Browse only: show the arrows for changing level. */
	bool bCanChangeLevel = false;
	/** The board on show: SESSION (true) or ALL TIME. */
	bool bSession = false;
	/** When the session began ("22 DEC 2026  14:05"), empty if it was never stamped. */
	FString SessionStarted;
	/** Browse, SESSION board: the START A NEW SESSION? step, and which button is chosen (0 CANCEL, 1 NEW SESSION). Opens on CANCEL. */
	bool bConfirm = false;
	int32 ConfirmChoice = 0;
	/** A short note such as NEW SESSION STARTED, and its age. */
	FString Note;
	float NoteAge = 10.0f;

	// Entry
	/** "3RD" */
	FString RankText;
	/** Where the score placed on each board, for the initials screen and the table after it: "SESSION 1ST", "ALL TIME: NOT IN THE TOP 10". */
	FString SessionText;
	FString AllTimeText;
	/** The score made the all-time board (the full celebration). False for a session-only entry. */
	bool bAllTime = true;
	int64 Score = 0;
	FString Medal;
	/** Always three characters, a space is a blank slot. */
	FString Letters = TEXT("   ");
	/** 0 to 2. */
	int32 Slot = 0;
	/** Real seconds since a letter or the slot last changed, for the pop. */
	float ChangeAge = 10.0f;
	/** Real seconds since a confirm was refused (all slots blank). */
	float DenyAge = 10.0f;
	/** The auto test driver is typing: hides the controls. */
	bool bAutoTyping = false;
	/** The cursor is on the last slot, so A confirms. */
	bool bLastSlot = false;

	bool Active() const { return Mode != EHudScoresMode::None; }
};
