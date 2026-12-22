#pragma once

#include "CoreMinimal.h"

/** One line of a level's high score table. */
struct FHighScoreEntry
{
	/** Up to three characters, A-Z, 0-9 and spaces. */
	FString Initials;
	/** Pounds. */
	int64 Score = 0;
	/** Roster id of the vehicle used. None for imported bests, whose vehicle was never recorded. */
	FName Vehicle;
	/** A made-up entry that seeds a new table so there is something to beat. */
	bool bHouse = false;
	/** The player's best from before the tables existed. Shown as YOU until the player enters real initials. */
	bool bImported = false;
	/** Order of arrival. Equal scores rank by this, so the older entry stays on top. */
	int64 Seq = 0;
	/** When it was set: a unix timestamp of the local clock (see FTotalledHighScores::NowStamp). 0 for house entries and for entries from files that held no date. */
	int64 Stamp = 0;
};

/** Medal targets of a level, used to scale the house scores. */
struct FScoreTargets
{
	int64 Bronze = 0;
	int64 Silver = 0;
	int64 Gold = 0;
	int64 Platinum = 0;
};

/** One level as the tables see it: its id, its current medal targets and the player's stored best. */
struct FHighScoreLevel
{
	FString Id;
	FScoreTargets Targets;
	/** The best score on file (TotalledScores.json). Start-up imports it into a new table; a reset ignores it. */
	int64 Best = 0;
};

/**
 * Top ten per level, with initials. Lives in the game instance beside the best scores and is saved to
 * TotalledHighScores.json. The single best score per level (TotalledScores.json) is separate and unchanged.
 */
class FTotalledHighScores
{
public:
	static constexpr int32 MaxEntries = 10;

	/** Read the file. Returns false if there was none (or it could not be read), leaving the tables empty. */
	bool Load();
	/** Write the file. Unattended runs without a test profile never write (see TotalledSave::MayWrite). */
	void Save(bool bForce = false) const;

	/**
	 * Clears every table and seeds each listed level again with house entries only (the stored best is NOT imported).
	 * The remembered initials stay. The caller saves.
	 */
	void ResetToHouse(const TArray<FHighScoreLevel>& Levels);

	/**
	 * Make sure a level has a table: ten house entries scaled to its medal targets, then the player's old
	 * best (if any) imported as YOU. Returns true if the table was created, so the caller can save.
	 */
	bool EnsureLevel(const FString& LevelId, const FScoreTargets& Targets, int64 ImportBest);

	const TArray<FHighScoreEntry>& Table(const FString& LevelId) const;

	// The SESSION board: up to ten player entries per level, no house entries and no imported best.
	// It lives in the same file ("session" section) and stays until NewSession().
	const TArray<FHighScoreEntry>& SessionTable(const FString& LevelId) const;
	/** The place (1 is the top) this score would take on the session board, or 0 if it does not make it. */
	int32 SessionRankFor(const FString& LevelId, int64 Score) const;
	/** Adds the score to the session board only. Returns the place it took, or 0. Insert() has already taken care of the initials. */
	int32 InsertSession(const FString& LevelId, const FString& Initials, int64 Score, FName Vehicle);
	/** True if any level's session table holds an entry. */
	bool SessionHasEntries() const;
	/** When the session began (unix timestamp of the local clock), 0 if it never was stamped. */
	int64 SessionStart() const { return SessionStartStamp; }
	/** Empties every level's session table and stamps the start time. The all-time tables are not touched. The caller saves. */
	void NewSession();

	/** Now, as the unix timestamp of the local clock that entries and the session start are stamped with. */
	static int64 NowStamp();
	/** "22 DEC 2026", or empty for 0. */
	static FString DateText(int64 Stamp);
	/** "14:32", or empty for 0. */
	static FString TimeText(int64 Stamp);
	/** "22 DEC 2026  14:05", or empty for 0. */
	static FString DateTimeText(int64 Stamp);

	/** The place (1 is the top) this score would take, or 0 if it does not make the table. */
	int32 RankFor(const FString& LevelId, int64 Score) const;

	/** Adds the score. Returns the place it took (1 is the top), or 0 if it did not make the table. Renames YOU on the first entry. */
	int32 Insert(const FString& LevelId, const FString& Initials, int64 Score, FName Vehicle);

	const FString& LastInitials() const { return LastEntered; }
	bool HasNamed() const { return bNamed; }

	/** "1ST", "2ND", "3RD", "4TH" ... */
	static FString RankText(int32 Rank);
	/** Upper case, A-Z 0-9 and spaces only, at most three characters, no trailing spaces. */
	static FString CleanInitials(const FString& Text);

	static FString GetPath();
	/** Where Load and Save go. Tests point this somewhere else. */
	FString PathOverride;

	/** Wipe everything (tests). */
	void Reset();

private:
	friend bool TotalledScoresSelfTest();
	FString FilePath() const { return PathOverride.IsEmpty() ? GetPath() : PathOverride; }
	void Sort(TArray<FHighScoreEntry>& Rows) const;

	TMap<FString, TArray<FHighScoreEntry>> Tables;
	FString LastEntered;
	bool bNamed = false;
	int64 NextSeq = 1;
	TMap<FString, TArray<FHighScoreEntry>> Session;
	int64 SessionStartStamp = 0;
};

/** The table logic checked against a throwaway file in the test profile. Logs "ScoreTest: PASS/FAIL" lines. Returns true if all passed. */
bool TotalledScoresSelfTest();
