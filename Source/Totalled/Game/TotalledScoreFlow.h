#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** Where the high score screens are, and what they remember between frames. Owned by the game mode (TotalledGameMode_Scores.cpp). */
struct FScoreFlow
{
	enum class EStage : uint8
	{
		/** Results: the score has not been checked against the table yet. */
		Idle,
		/** Results: typing initials. */
		Entry,
		/** Results: showing the table with the new row lit. */
		Table,
		/** Results: nothing (more) to show, the normal prompts may come up. */
		Done
	};

	EStage Stage = EStage::Idle;
	/** Real seconds in this stage. */
	float StageTime = 0.0f;
	/** Where the score places on the all-time board (Rank) and on the session board, 0 for neither. */
	int32 Rank = 0;
	int32 SessionRank = 0;
	FString Letters = TEXT("AAA");
	int32 Slot = 0;

	/** True when the last letter was typed on a keyboard and moved the cursor on, so Backspace takes it back. */
	bool bAdvancedByTyping = false;

	/** Forget the last attempt's results screen. Leaves the test flags alone. */
	void RestartResults()
	{
		Stage = EStage::Idle;
		StageTime = 0.0f;
		Rank = 0;
		SessionRank = 0;
		Slot = 0;
		bAdvancedByTyping = false;
		AutoTyped = 0;
		Vertical = FRepeat();
		Horizontal = FRepeat();
		InjectStep = 0;
		InjectTimer = 0.0f;
		bInjectHeld = false;
		bInjectStarted = false;
	}

	/** Key edges, kept here because PollInput's own Pressed() calls use them up before this code runs. */
	TMap<FKey, bool> Prev;

	/** Auto-repeat of held up / down and left / right. */
	struct FRepeat
	{
		int32 Dir = 0;
		float Next = 0.0f;
	};
	FRepeat Vertical;
	FRepeat Horizontal;

	// Unattended: -TotalledInitials=<abc>
	FString AutoInitials;
	int32 AutoTyped = 0;

	// Main menu view
	bool bBrowsing = false;
	int32 BrowseLevel = 0;
	bool bShowFlagApplied = false;
	bool bBrowseStickLatched = false;
	/** The board on show: the session one (true) or ALL TIME. Browse view, and the table after an entry. */
	bool bSessionBoard = false;
	/** The game menu asked for the tables: the next menu tick opens them. */
	bool bRequestBrowse = false;

	// -TotalledScoreInject=<keys|pad|menu>: simulated key presses, to test the real input path.
	FString InjectScript;
	int32 InjectStep = 0;
	float InjectTimer = 0.0f;
	bool bInjectHeld = false;
	FKey InjectKey;
	bool bInjectStarted = false;
};
