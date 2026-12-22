#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** The rows of the main menu's GAME MENU overlay, top to bottom. */
enum class EGameMenuRow : uint8
{
	Resume,
	/** The saved replays (TotalledReplaysHud.h). */
	Replays,
	Options,
	HighScores,
	ExitGame,
	Count
};

/** The GAME MENU overlay over the main menu (RESUME, REPLAYS, OPTIONS, HIGH SCORES, EXIT GAME) and its EXIT TO DESKTOP? step. Written by the game mode. */
struct FHudGameMenu
{
	bool bOpen = false;
	/** The EXIT TO DESKTOP? step is showing instead of the list. */
	bool bConfirm = false;
	/** Selected row of the list, an EGameMenuRow. */
	int32 Row = 0;
	/** Selected button of the confirm step: 0 CANCEL, 1 EXIT. */
	int32 Choice = 0;
	/** Real seconds since it opened, since the cursor last moved and since the step last changed. */
	float OpenAge = 10.0f;
	float MoveAge = 10.0f;
	float StepAge = 10.0f;
};

/** The rows of the pause menu of an attempt, top to bottom. */
enum class EPauseRow : uint8
{
	Resume,
	Restart,
	Options,
	MainMenu,
	Count
};

/** The PAUSED overlay over a frozen attempt. Written by the game mode (Game/TotalledGameMode_Pause.cpp). */
struct FHudPause
{
	bool bOpen = false;
	/** Selected row, an EPauseRow. */
	int32 Row = 0;
	/** Real seconds since it opened and since the cursor last moved. */
	float OpenAge = 10.0f;
	float MoveAge = 10.0f;
};

/** What the game mode keeps between frames for the pause menu. Not read by the HUD. */
struct FPauseFlow
{
	TMap<FKey, bool> Prev;
	int32 VerticalDir = 0;
	float VerticalNext = 0.0f;

	// Test hooks: -TotalledPauseAt=<s> pauses that far into the drive, -TotalledPauseFor=<s> real seconds later it does
	// -TotalledPauseDo=resume|restart|menu|options (options: opens them over the pause, closes them, then resumes).
	// -TotalledPauseDo=keys presses the real buttons instead: PAUSE to open it, down once, then A, which must restart.
	float TestAt = -1.0f;
	float TestFor = 3.0f;
	FString TestDo;
	bool bTestRunning = false;
	float TestAge = 0.0f;
	int32 TestStage = 0;
	/** Keys the test has pressed and the frames left until it lets each go. */
	TArray<TPair<FKey, int32>> TestReleases;
};

/** What the game mode keeps between frames for the overlay. Not read by the HUD. */
struct FGameMenuFlow
{
	/** Key edges, kept here so the overlay never depends on what the other screens have used up. */
	TMap<FKey, bool> Prev;
	/** Auto-repeat of a held up / down and left / right. */
	int32 VerticalDir = 0;
	float VerticalNext = 0.0f;
	int32 HorizontalDir = 0;
	float HorizontalNext = 0.0f;
	/** Start-up test flags have been read. */
	bool bFlagsApplied = false;

	// -TotalledGameMenuTest
	bool bTest = false;
	bool bTestBuilt = false;
	int32 Passes = 0;
	int32 Fails = 0;
	int32 StepIndex = 0;
	int32 WaitFrames = 0;
	struct FStep
	{
		int32 Frames = 1;
		TFunction<void()> Run;
	};
	TArray<FStep> Steps;
	TArray<FKey> InjectedDown;
};
