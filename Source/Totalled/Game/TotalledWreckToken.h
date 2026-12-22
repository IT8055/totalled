#pragma once

#include "CoreMinimal.h"
#include "Game/TotalledHudState.h"

class ATotalledLevel;
class ATotalledPickup;
class UWorld;

/**
 * The multiplier tokens that only the player's wreck can collect. They float in the crash zone from the
 * start of the level so the drive in can be planned around them, and are ignored until the pile-up.
 * Owned by FTotalledScoring, which turns a collection into sounds, toasts and the multiplier.
 */
class FWreckTokens
{
public:
	/** Spawn the actors for the level's "wreck_mult" pickups. Call again for a new level. */
	void SetLevel(UWorld* InWorld, ATotalledLevel* InLevel);
	void Clear();
	/** A new attempt: every token is back and untaken. */
	void Reset();
	/** Spin and bob, and show or hide for this phase (shown from the menu to the end of the pile-up). */
	void TickVisuals(ETotalledPhase Phase);
	/** Test the wreck's move for touching tokens. Collected tokens are hidden and their world positions are appended. */
	int32 Scan(const FVector& From, const FVector& To, float Reach, TArray<FVector>& OutCollected);
	/** Nearest token not yet collected, for the unattended test driver. */
	bool NearestUntaken(const FVector& From, FVector& Out) const;
	/** Where every token not yet collected is, for the on-screen pointers. */
	void Untaken(TArray<FVector>& Out) const
	{
		for (const FToken& T : Tokens)
		{
			if (!T.bTaken)
			{
				Out.Add(T.Pos);
			}
		}
	}
	int32 Total() const { return Tokens.Num(); }
	int32 Taken() const { return NumTaken; }

private:
	struct FToken
	{
		TWeakObjectPtr<ATotalledPickup> Actor;
		FVector Pos = FVector::ZeroVector;
		bool bTaken = false;
	};

	UWorld* World = nullptr;
	TArray<FToken> Tokens;
	int32 NumTaken = 0;
};
