#pragma once

#include "CoreMinimal.h"

/** Colour families for bonus toasts and tally lines. */
enum class EBonusStyle : uint8
{
	/** Plain damage line (or unset). */
	None = 0,
	/** Banked on the drive in: pays only if the crash is big enough. */
	Risk,
	/** Earned in the crash: sets, chains, blast. */
	Crash,
	/** Jackpot vehicle, full set, skill shots: the gold ones. */
	Gold,
	/** Lost or forfeited. */
	Lost
};

/** A small corner toast. Drawn at the screen edge, never over the middle. */
struct FHudToast
{
	FString Label;
	/** Already formatted, for example "+1,500" with a pound sign. May be empty. */
	FString Amount;
	EBonusStyle Style = EBonusStyle::Risk;
	/** 0 left edge, 1 right edge. */
	int32 Side = 0;
	float Age = 0.0f;
	float Life = 2.4f;
};

/** One line of the skill shot checklist on the results screen. */
struct FHudSkillShot
{
	FString Label;
	/** Short how-to, for example "INVOLVE 12 VEHICLES IN 8 S". */
	FString Detail;
	int32 Value = 0;
	bool bDone = false;
};

/** One bonus category earned this attempt, for the records panel on the results screen. */
struct FHudBonusRecord
{
	FString Label;
	int32 Amount = 0;
	/** Beat the best this level has seen. */
	bool bRecord = false;
	/** First time this bonus has ever been earned. */
	bool bFirst = false;
};

/** Everything the bonus layer of the HUD needs. Written by FTotalledScoring, read by the HUD widget. */
struct FHudBonusState
{
	TArray<FHudToast> Toasts;

	// Risk bank chip (drive in and pile-up).
	bool bShowRisk = false;
	int64 RiskBank = 0;
	int32 RiskHave = 0;
	int32 RiskNeed = 0;
	/** 0 nothing banked yet, 1 banked and waiting, 2 paid, 3 forfeited. */
	int32 RiskState = 0;
	int32 Tokens = 0;
	/** Wreck tokens in this level and how many the player's wreck has collected (shown in the pile-up). */
	int32 WreckTotal = 0;
	int32 WreckHave = 0;

	// Live chips on the drive in.
	int32 NearChain = 0;
	/** 1 when a near miss has just landed, falling to 0 as the chain window closes. */
	float NearChainLeft = 0.0f;
	bool bWrongSide = false;
	float WrongSideSeconds = 0.0f;

	// Results.
	TArray<FHudSkillShot> Skill;
	TArray<FHudBonusRecord> Records;
	/** "TRY NEXT: ..." hint pointing at an unearned skill shot. Empty for none. */
	FString TryNext;
};
