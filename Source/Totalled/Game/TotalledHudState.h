#pragma once

#include "CoreMinimal.h"
#include "Game/TotalledBonusHud.h"
#include "Game/TotalledGarageHud.h"
#include "Game/TotalledOptionsHud.h"
#include "Game/TotalledGameMenuHud.h"
#include "Game/TotalledHighScoreHud.h"
#include "Game/TotalledReplaysHud.h"

/** Where the game is in one attempt. */
enum class ETotalledPhase : uint8
{
	/** Level select. */
	Menu,
	/** Short fly-in and 3-2-1 countdown. The car is already rolling. */
	Intro,
	/** Driving towards the junction. Ends when the player's car is totalled, or fails when time runs out. */
	Run,
	/** The crash is unfolding in slow motion. The player steers the wreck and may detonate once. */
	Pileup,
	/** The camera tours the wreckage while the damage is totalled up. */
	Tally,
	/** Final score, medal and the retry / next / menu prompt. */
	Results,
	/** The player never crashed. */
	Failed,
	/** Watching the action replay of the attempt from the results screen. */
	Replay
};

/** Replay viewer overlay state, see Game/TotalledReplayHud.h. */
struct FTotalledReplayHud;

/** A floating score label anchored to a point in the world. */
struct FHudPopup
{
	/** Position in the viewport, 0..1 on each axis. Only valid if bOnScreen. */
	FVector2D Screen01 = FVector2D(0.5, 0.5);
	bool bOnScreen = false;
	/** For example "DOUBLE-DECKER BUS". May be empty for plain cash popups. */
	FString Label;
	/** Pounds. Drawn as "+£12,500". Zero hides the amount. */
	int32 Amount = 0;
	/** Seconds since it appeared, in real (undilated) time, and how long it lives. */
	float Age = 0.0f;
	float Life = 1.6f;
	/** 0 small (debris, street furniture) .. 2 huge (bus, tanker, explosion). Drives size and colour. */
	int32 Tier = 0;
};

/** One line of the damage tally. */
struct FHudTallyLine
{
	FString Label;
	/** Shown as "x3" when above 1. */
	int32 Count = 1;
	int32 Amount = 0;
	/** Seconds since the line was revealed (real time). */
	float Age = 0.0f;
	/** Bonus lines are drawn in a different colour to plain damage lines. */
	bool bBonus = false;
	/** Colour family of a scoring bonus line (see EBonusStyle). None keeps the plain bonus look. */
	EBonusStyle Style = EBonusStyle::None;
	/** First time this bonus has ever been earned: draws a NEW tag. */
	bool bFirst = false;
};

struct FHudMenuLevel
{
	FString Name;
	FString Subtitle;
	int32 Best = 0;
	/** "", "BRONZE", "SILVER", "GOLD" or "PLATINUM". */
	FString BestMedal;
	int32 Bronze = 0;
	int32 Silver = 0;
	int32 Gold = 0;
	int32 Platinum = 0;
};

/** Everything the HUD needs to draw one frame. Written by the game mode, read by the HUD widget. */
struct FTotalledHudState
{
	ETotalledPhase Phase = ETotalledPhase::Menu;
	/** Real seconds since the phase began. */
	float PhaseTime = 0.0f;
	/** True if the last input came from a gamepad (selects which button prompts to show). */
	bool bGamepad = true;

	// Level
	FString LevelName;
	FString LevelSubtitle;
	FString Hint;

	// Intro
	/** 3, 2, 1, then 0 for GO. Negative when nothing should be shown. */
	int32 Countdown = -1;
	/** Real seconds since the countdown number last changed. */
	float CountdownAge = 0.0f;

	// Run
	float SpeedMph = 0.0f;
	float Boost01 = 1.0f;
	bool bBoosting = false;
	float Health01 = 1.0f;
	float RunTimeLeft = 0.0f;
	float RunTimeTotal = 1.0f;

	// Pileup
	/** Damage so far in pounds. The game mode already smooths this so it rolls upwards. */
	int64 LiveTotal = 0;
	/** Real seconds since LiveTotal last jumped (for a pulse). */
	float LiveTotalPulseAge = 10.0f;
	int32 VehiclesInvolved = 0;
	int32 DetonateAt = 10;
	bool bDetonateReady = false;
	bool bDetonated = false;
	float PileupTimeLeft = 0.0f;
	TArray<FHudPopup> Popups;
	/** Where the player's own wreck is in the viewport during the pile-up, 0..1 on each axis, so it can be pointed out. */
	FVector2D WreckScreen01 = FVector2D(0.5, 0.5);
	bool bWreckOnScreen = false;
	/** Wreck tokens still to collect, as viewport positions (0..1, may lie outside when the token is out of shot). */
	TArray<FVector2D> WreckTokenScreen01;

	// Tally
	/** Lines revealed so far, oldest first. */
	TArray<FHudTallyLine> TallyLines;
	/** Rolling subtotal in pounds, before the multiplier. */
	int64 TallyTotal = 0;
	/** What the camera is looking at right now, for a caption. Empty for none. */
	FString FocusLabel;
	int32 FocusAmount = 0;
	float FocusAge = 0.0f;
	/** Multiplier reel: 0 hidden, 1 spinning, 2 stopped. */
	int32 ReelState = 0;
	float ReelAge = 0.0f;
	int32 Multiplier = 1;
	/** Why the multiplier is what it is, for example "14 VEHICLES". */
	FString MultiplierReason;

	// Results
	/** Rolling final score, and the real final score. */
	int64 DisplayScore = 0;
	int64 FinalScore = 0;
	/** "", "BRONZE", "SILVER", "GOLD" or "PLATINUM". Empty until the medal is stamped. */
	FString Medal;
	float MedalAge = 0.0f;
	bool bNewBest = false;
	int64 Best = 0;
	/** Next medal up and its target, empty when platinum is reached. */
	FString NextMedal;
	int64 NextTarget = 0;
	bool bShowResultPrompts = false;
	bool bHasNextLevel = false;

	/** Scoring extras: corner toasts, risk bank, skill shot checklist. Written by FTotalledScoring. */
	FHudBonusState Bonus;

	/** Vehicle choice: the menu picker, HUD wording, unlock news. Written by the game mode. */
	FHudGarageState Garage;

	/** The options screen, the speed unit and the current button names for every prompt. Written by the game mode. */
	FHudOptionsState Options;

	// Failed
	FString FailText;

	// Replay
	/** Owned by the replay viewer; null until a game mode sets it. */
	TSharedPtr<const FTotalledReplayHud> Replay;

	/** High score tables and the initials entry. Written by the game mode. */
	FHudHighScores HighScores;

	/** The GAME MENU overlay on the main menu. Written by the game mode. */
	FHudGameMenu GameMenu;
	/** The pause menu of an attempt. */
	FHudPause Pause;
	/** 0..1: how far the held RESTART button is from restarting the attempt. 0 when it is not held. */
	float RestartHold = 0.0f;

	/** The REPLAYS screen on the main menu. Written by the game mode. */
	FHudReplays Replays;

	// Menu
	TArray<FHudMenuLevel> MenuLevels;
	int32 MenuIndex = 0;
	/** Real seconds since the menu selection last changed. */
	float MenuMoveAge = 10.0f;
	/** The last level step (+1 right, -1 left), so the level strip slides the right way. */
	int32 MenuMoveStep = 0;

	// Loading
	/** 0 nothing, 1 a notice over the frozen frame while a level is built or reset, 2 the full-screen card at start-up. */
	int32 Loading = 0;
	/** What the notice says ("LOADING RUSH HOUR"); empty for plain LOADING. */
	FString LoadingText;

	// Effects
	/** 0..1 white flash over the whole screen (explosions, impact). */
	float Flash = 0.0f;
	/** 0..1 how slow time is running (1 = deepest slow motion), for a vignette or letterbox. */
	float SlowMo = 0.0f;
};
