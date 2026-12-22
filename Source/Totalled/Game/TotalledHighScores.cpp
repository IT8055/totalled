#include "Game/TotalledHighScores.h"
#include "Game/TotalledGarage.h"
#include "Game/TotalledReplayFile.h"
#include "Game/TotalledSave.h"
#include "Totalled.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Math/RandomStream.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	// Road and crash tags that read as words, so no house entry can look like a real person. Sixteen: the picking code steps by five.
	const TCHAR* const HouseInitials[] = {
		TEXT("BUS"), TEXT("CAB"), TEXT("VAN"), TEXT("HGV"), TEXT("TOW"), TEXT("JAM"), TEXT("ZAP"), TEXT("POW"),
		TEXT("BAM"), TEXT("REV"), TEXT("RPM"), TEXT("MPH"), TEXT("AXL"), TEXT("SKD"), TEXT("DNT"), TEXT("MOT")
	};
	const int32 NumHouseInitials = UE_ARRAY_COUNT(HouseInitials);

	/** One table as the JSON array it is saved as. */
	TArray<TSharedPtr<FJsonValue>> WriteEntries(const TArray<FHighScoreEntry>& Rows)
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		for (const FHighScoreEntry& Entry : Rows)
		{
			const TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
			Obj->SetStringField(TEXT("i"), Entry.Initials);
			Obj->SetNumberField(TEXT("s"), (double)Entry.Score);
			Obj->SetStringField(TEXT("v"), Entry.Vehicle.IsNone() ? FString() : Entry.Vehicle.ToString());
			Obj->SetBoolField(TEXT("h"), Entry.bHouse);
			Obj->SetBoolField(TEXT("y"), Entry.bImported);
			Obj->SetNumberField(TEXT("q"), (double)Entry.Seq);
			// The date and time it was set. Left out for entries that have none, so an old file's entries stay undated.
			if (Entry.Stamp > 0)
			{
				Obj->SetNumberField(TEXT("t"), (double)Entry.Stamp);
			}
			Items.Add(MakeShared<FJsonValueObject>(Obj));
		}
		return Items;
	}

	/** Reads a saved table. Raises NextSeq past every entry read. */
	void ReadEntries(const TArray<TSharedPtr<FJsonValue>>& Items, TArray<FHighScoreEntry>& Rows, int64& NextSeq)
	{
		for (const TSharedPtr<FJsonValue>& Item : Items)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!Item.IsValid() || !Item->TryGetObject(Obj) || !Obj)
			{
				continue;
			}
			FHighScoreEntry Entry;
			FString Vehicle;
			double Score = 0.0;
			double Order = 0.0;
			double Stamp = 0.0;
			(*Obj)->TryGetStringField(TEXT("i"), Entry.Initials);
			(*Obj)->TryGetNumberField(TEXT("s"), Score);
			(*Obj)->TryGetStringField(TEXT("v"), Vehicle);
			(*Obj)->TryGetBoolField(TEXT("h"), Entry.bHouse);
			(*Obj)->TryGetBoolField(TEXT("y"), Entry.bImported);
			(*Obj)->TryGetNumberField(TEXT("q"), Order);
			(*Obj)->TryGetNumberField(TEXT("t"), Stamp);
			Entry.Score = (int64)Score;
			Entry.Seq = (int64)Order;
			Entry.Stamp = (int64)Stamp;
			Entry.Vehicle = Vehicle.IsEmpty() ? FName() : FName(*Vehicle);
			NextSeq = FMath::Max(NextSeq, Entry.Seq + 1);
			Rows.Add(Entry);
		}
	}
}

FString FTotalledHighScores::GetPath()
{
	return TotalledSave::PathFor(TEXT("TotalledHighScores.json"));
}

void FTotalledHighScores::Reset()
{
	Tables.Reset();
	LastEntered.Reset();
	bNamed = false;
	NextSeq = 1;
	Session.Reset();
	SessionStartStamp = 0;
}

void FTotalledHighScores::Sort(TArray<FHighScoreEntry>& Rows) const
{
	Rows.StableSort([](const FHighScoreEntry& A, const FHighScoreEntry& B)
	{
		return A.Score != B.Score ? A.Score > B.Score : A.Seq < B.Seq;
	});
}

FString FTotalledHighScores::CleanInitials(const FString& Text)
{
	FString Out;
	for (const TCHAR C : Text.ToUpper())
	{
		if (Out.Len() >= 3)
		{
			break;
		}
		if ((C >= TEXT('A') && C <= TEXT('Z')) || (C >= TEXT('0') && C <= TEXT('9')) || C == TEXT(' '))
		{
			Out.AppendChar(C);
		}
	}
	Out.TrimEndInline();
	return Out;
}

FString FTotalledHighScores::RankText(int32 Rank)
{
	const int32 Last = Rank % 10;
	const bool bTeen = (Rank % 100) >= 11 && (Rank % 100) <= 13;
	const TCHAR* Suffix = bTeen ? TEXT("TH") : (Last == 1 ? TEXT("ST") : Last == 2 ? TEXT("ND") : Last == 3 ? TEXT("RD") : TEXT("TH"));
	return FString::Printf(TEXT("%d%s"), Rank, Suffix);
}

const TArray<FHighScoreEntry>& FTotalledHighScores::Table(const FString& LevelId) const
{
	static const TArray<FHighScoreEntry> Empty;
	const TArray<FHighScoreEntry>* Found = Tables.Find(LevelId);
	return Found ? *Found : Empty;
}

const TArray<FHighScoreEntry>& FTotalledHighScores::SessionTable(const FString& LevelId) const
{
	static const TArray<FHighScoreEntry> Empty;
	const TArray<FHighScoreEntry>* Found = Session.Find(LevelId);
	return Found ? *Found : Empty;
}

int32 FTotalledHighScores::SessionRankFor(const FString& LevelId, int64 Score) const
{
	if (Score <= 0)
	{
		return 0;
	}
	// Same rule as the all-time board: a new entry is the newest, so it goes below every equal score.
	int32 Place = 1;
	for (const FHighScoreEntry& Row : SessionTable(LevelId))
	{
		if (Row.Score >= Score)
		{
			++Place;
		}
	}
	return Place <= MaxEntries ? Place : 0;
}

int32 FTotalledHighScores::InsertSession(const FString& LevelId, const FString& Initials, int64 Score, FName Vehicle)
{
	const int32 Rank = SessionRankFor(LevelId, Score);
	if (Rank == 0)
	{
		return 0;
	}
	FHighScoreEntry Entry;
	Entry.Initials = CleanInitials(Initials).IsEmpty() ? FString(TEXT("???")) : CleanInitials(Initials);
	Entry.Score = Score;
	Entry.Vehicle = Vehicle;
	Entry.Seq = NextSeq++;
	Entry.Stamp = NowStamp();
	if (SessionStartStamp == 0)
	{
		// The first entry of a profile that never had a session starts one.
		SessionStartStamp = Entry.Stamp;
	}
	TArray<FHighScoreEntry>& Rows = Session.FindOrAdd(LevelId);
	Rows.Add(Entry);
	Sort(Rows);
	if (Rows.Num() > MaxEntries)
	{
		Rows.SetNum(MaxEntries);
	}
	return Rank;
}

bool FTotalledHighScores::SessionHasEntries() const
{
	for (const TPair<FString, TArray<FHighScoreEntry>>& Pair : Session)
	{
		if (!Pair.Value.IsEmpty())
		{
			return true;
		}
	}
	return false;
}

void FTotalledHighScores::NewSession()
{
	Session.Reset();
	SessionStartStamp = NowStamp();
}

int64 FTotalledHighScores::NowStamp()
{
	return FDateTime::Now().ToUnixTimestamp();
}

FString FTotalledHighScores::DateTimeText(int64 Stamp)
{
	return Stamp > 0 ? TotalledReplayFile::DateText(FDateTime::FromUnixTimestamp(Stamp)) : FString();
}

FString FTotalledHighScores::DateText(int64 Stamp)
{
	const FString Full = DateTimeText(Stamp);
	const int32 Gap = Full.Find(TEXT("  "));
	return Gap != INDEX_NONE ? Full.Left(Gap) : Full;
}

FString FTotalledHighScores::TimeText(int64 Stamp)
{
	const FString Full = DateTimeText(Stamp);
	return Full.Len() >= 5 ? Full.Right(5) : FString();
}

int32 FTotalledHighScores::RankFor(const FString& LevelId, int64 Score) const
{
	if (Score <= 0)
	{
		return 0;
	}
	const TArray<FHighScoreEntry>& Rows = Table(LevelId);
	// A new entry is the newest, so it goes below every entry with an equal score.
	int32 Place = 1;
	for (const FHighScoreEntry& Row : Rows)
	{
		if (Row.Score >= Score)
		{
			++Place;
		}
	}
	return Place <= MaxEntries ? Place : 0;
}

int32 FTotalledHighScores::Insert(const FString& LevelId, const FString& Initials, int64 Score, FName Vehicle)
{
	const FString Clean = CleanInitials(Initials).IsEmpty() ? FString(TEXT("???")) : CleanInitials(Initials);
	LastEntered = Clean;
	if (!bNamed)
	{
		// The first real initials the player gives take over the bests that were imported as YOU.
		bNamed = true;
		for (TPair<FString, TArray<FHighScoreEntry>>& Pair : Tables)
		{
			for (FHighScoreEntry& Row : Pair.Value)
			{
				if (Row.bImported)
				{
					Row.Initials = Clean;
				}
			}
		}
	}
	const int32 Rank = RankFor(LevelId, Score);
	if (Rank == 0)
	{
		return 0;
	}
	FHighScoreEntry Entry;
	Entry.Initials = Clean;
	Entry.Score = Score;
	Entry.Vehicle = Vehicle;
	Entry.Seq = NextSeq++;
	Entry.Stamp = NowStamp();
	TArray<FHighScoreEntry>& Rows = Tables.FindOrAdd(LevelId);
	Rows.Add(Entry);
	Sort(Rows);
	if (Rows.Num() > MaxEntries)
	{
		Rows.SetNum(MaxEntries);
	}
	return Rank;
}

bool FTotalledHighScores::EnsureLevel(const FString& LevelId, const FScoreTargets& Targets, int64 ImportBest)
{
	if (Tables.Contains(LevelId))
	{
		return false;
	}
	TArray<FHighScoreEntry>& Rows = Tables.Add(LevelId);

	// From about half the bronze target up to about nine tenths of platinum, a little uneven so they are not round numbers.
	const double Low = FMath::Max<int64>(Targets.Bronze, 1000) * 0.5;
	double High = Targets.Platinum * 0.9;
	if (High < Low * 1.2)
	{
		High = Low * 1.2;
	}
	FRandomStream Rng((int32)GetTypeHash(LevelId));
	const int32 InitialsStart = Rng.RandRange(0, NumHouseInitials - 1);
	const TArray<FGarageVehicle>& Roster = TotalledGarage::All();
	const int32 VehicleStart = Rng.RandRange(0, FMath::Max(0, Roster.Num() - 1));
	int64 Previous = MAX_int64;
	for (int32 Index = 0; Index < MaxEntries; ++Index)
	{
		const double T = (double)(MaxEntries - 1 - Index) / (double)(MaxEntries - 1);
		const double Span = High - Low;
		double Value = Low + Span * FMath::Pow(T, 1.35) + (Rng.FRand() - 0.5) * 0.5 * Span / (double)MaxEntries;
		int64 Score = (int64)FMath::Clamp(Value, Low, High);
		Score = Score / 10 * 10 + Rng.RandRange(1, 9);
		if (Score >= Previous)
		{
			Score = Previous - Rng.RandRange(11, 97);
			if (Score % 10 == 0)
			{
				Score -= 3;
			}
		}
		Previous = Score;

		FHighScoreEntry Entry;
		Entry.Initials = HouseInitials[(InitialsStart + Index * 5) % NumHouseInitials];
		Entry.Score = Score;
		Entry.Vehicle = Roster.IsEmpty() ? FName() : Roster[(VehicleStart + Index * 3) % Roster.Num()].Id;
		Entry.bHouse = true;
		Entry.Seq = NextSeq++;
		Rows.Add(Entry);
	}

	if (ImportBest > 0)
	{
		FHighScoreEntry Entry;
		Entry.Initials = bNamed && !LastEntered.IsEmpty() ? LastEntered : FString(TEXT("YOU"));
		Entry.Score = ImportBest;
		Entry.bImported = !bNamed;
		Entry.Seq = NextSeq++;
		if (RankFor(LevelId, ImportBest) > 0)
		{
			Rows.Add(Entry);
		}
	}
	Sort(Rows);
	if (Rows.Num() > MaxEntries)
	{
		Rows.SetNum(MaxEntries);
	}
	return true;
}

bool FTotalledHighScores::Load()
{
	Reset();
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FilePath()))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogTotalled, Warning, TEXT("High scores: %s could not be read, starting again"), *FilePath());
		return false;
	}
	Root->TryGetStringField(TEXT("lastInitials"), LastEntered);
	Root->TryGetBoolField(TEXT("named"), bNamed);
	double Seq = 1.0;
	Root->TryGetNumberField(TEXT("nextSeq"), Seq);
	NextSeq = (int64)Seq;
	const TSharedPtr<FJsonObject>* Levels = nullptr;
	if (Root->TryGetObjectField(TEXT("levels"), Levels) && Levels)
	{
		for (const auto& Pair : (*Levels)->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
			if (!Pair.Value.IsValid() || !Pair.Value->TryGetArray(Items))
			{
				continue;
			}
			TArray<FHighScoreEntry>& Rows = Tables.Add(FString(Pair.Key));
			ReadEntries(*Items, Rows, NextSeq);
			Sort(Rows);
			if (Rows.Num() > MaxEntries)
			{
				Rows.SetNum(MaxEntries);
			}
		}
	}
	// The session board. A file from before it existed has no such section: the session is then empty and unstamped.
	const TSharedPtr<FJsonObject>* SessionObj = nullptr;
	if (Root->TryGetObjectField(TEXT("session"), SessionObj) && SessionObj)
	{
		double Started = 0.0;
		(*SessionObj)->TryGetNumberField(TEXT("started"), Started);
		SessionStartStamp = (int64)Started;
		const TSharedPtr<FJsonObject>* SessionLevels = nullptr;
		if ((*SessionObj)->TryGetObjectField(TEXT("levels"), SessionLevels) && SessionLevels)
		{
			for (const auto& Pair : (*SessionLevels)->Values)
			{
				const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
				if (!Pair.Value.IsValid() || !Pair.Value->TryGetArray(Items))
				{
					continue;
				}
				TArray<FHighScoreEntry>& Rows = Session.Add(FString(Pair.Key));
				ReadEntries(*Items, Rows, NextSeq);
				Sort(Rows);
				if (Rows.Num() > MaxEntries)
				{
					Rows.SetNum(MaxEntries);
				}
			}
		}
	}
	return true;
}

void FTotalledHighScores::ResetToHouse(const TArray<FHighScoreLevel>& Levels)
{
	// Everything goes except the remembered initials, so the initials screen still pre-fills.
	Tables.Reset();
	NextSeq = 1;
	for (const FHighScoreLevel& Level : Levels)
	{
		EnsureLevel(Level.Id, Level.Targets, 0);
	}
}

void FTotalledHighScores::Save(bool bForce) const
{
	// bForce is for the deliberate -TotalledResetHighScores maintenance switch only.
	if (!bForce && !TotalledSave::MayWrite())
	{
		return;
	}
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("version"), 1);
	Root->SetStringField(TEXT("lastInitials"), LastEntered);
	Root->SetBoolField(TEXT("named"), bNamed);
	Root->SetNumberField(TEXT("nextSeq"), (double)NextSeq);
	const TSharedRef<FJsonObject> Levels = MakeShared<FJsonObject>();
	for (const TPair<FString, TArray<FHighScoreEntry>>& Pair : Tables)
	{
		Levels->SetArrayField(Pair.Key, WriteEntries(Pair.Value));
	}
	Root->SetObjectField(TEXT("levels"), Levels);
	const TSharedRef<FJsonObject> SessionObj = MakeShared<FJsonObject>();
	SessionObj->SetNumberField(TEXT("started"), (double)SessionStartStamp);
	const TSharedRef<FJsonObject> SessionLevels = MakeShared<FJsonObject>();
	for (const TPair<FString, TArray<FHighScoreEntry>>& Pair : Session)
	{
		SessionLevels->SetArrayField(Pair.Key, WriteEntries(Pair.Value));
	}
	SessionObj->SetObjectField(TEXT("levels"), SessionLevels);
	Root->SetObjectField(TEXT("session"), SessionObj);
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Root, Writer);
	FFileHelper::SaveStringToFile(Text, *FilePath());
}

// ---------------------------------------------------------------------------------------------
// Self test (-TotalledScoreTest)

bool TotalledScoresSelfTest()
{
	int32 Failures = 0;
	auto Check = [&Failures](bool bOk, const TCHAR* What)
	{
		UE_LOG(LogTotalled, Display, TEXT("ScoreTest: %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), What);
		Failures += bOk ? 0 : 1;
	};

	if (TotalledSave::SandboxDir().IsEmpty())
	{
		UE_LOG(LogTotalled, Display, TEXT("ScoreTest: FAIL needs -TotalledSaveDir=<folder> so the player's own files are never touched"));
		return false;
	}
	const FString TestFile = TotalledSave::PathFor(TEXT("TotalledHighScoresSelfTest.json"));
	IFileManager::Get().Delete(*TestFile);

	const FScoreTargets Targets{10000000, 20000000, 30000000, 40000000};
	const FString Level = TEXT("testlevel");

	FTotalledHighScores Scores;
	Scores.PathOverride = TestFile;
	Check(!Scores.Load(), TEXT("no file means Load reports false"));

	// Seeding and import.
	Check(Scores.EnsureLevel(Level, Targets, 25000000), TEXT("EnsureLevel creates a missing table"));
	Check(!Scores.EnsureLevel(Level, Targets, 99000000), TEXT("EnsureLevel leaves an existing table alone"));
	const TArray<FHighScoreEntry>& Rows = Scores.Table(Level);
	Check(Rows.Num() == FTotalledHighScores::MaxEntries, TEXT("table holds exactly 10 entries after seeding and import"));
	bool bSorted = true;
	bool bRange = true;
	int32 HouseCount = 0;
	int32 YouAt = -1;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		bSorted &= Index == 0 || Rows[Index - 1].Score > Rows[Index].Score;
		if (Rows[Index].bHouse)
		{
			++HouseCount;
			bRange &= Rows[Index].Score >= 4500000 && Rows[Index].Score <= 36500000 && Rows[Index].Score % 1000 != 0;
		}
		if (Rows[Index].bImported)
		{
			YouAt = Index;
		}
	}
	for (const FHighScoreEntry& Row : Rows)
	{
		UE_LOG(LogTotalled, Display, TEXT("ScoreTest: seeded %s %lld house=%d vehicle=%s"), *Row.Initials, Row.Score, Row.bHouse ? 1 : 0, *Row.Vehicle.ToString());
	}
	Check(bSorted, TEXT("seeded table is sorted high to low"));
	Check(bRange && HouseCount == 9, TEXT("9 house entries between half bronze and 90 percent of platinum, none round"));
	Check(YouAt >= 0 && Rows[YouAt].Initials == TEXT("YOU") && Rows[YouAt].Score == 25000000 && Rows[YouAt].Vehicle.IsNone(), TEXT("existing best imported as YOU with no vehicle"));
	Check(Scores.EnsureLevel(TEXT("emptylevel"), Targets, 0) && Scores.Table(TEXT("emptylevel")).Num() == 10, TEXT("no existing best gives ten house entries"));
	Check(Scores.EnsureLevel(TEXT("lowlevel"), Targets, 1000) && Scores.Table(TEXT("lowlevel")).Num() == 10 && !Scores.Table(TEXT("lowlevel")).Last().bImported, TEXT("an old best too low for the table is not imported"));

	// Qualifying.
	const int64 Tenth = Rows.Last().Score;
	Check(Scores.RankFor(Level, Tenth - 1) == 0, TEXT("a score below 10th does not qualify"));
	Check(Scores.RankFor(Level, Tenth) == 0, TEXT("a score equal to 10th does not qualify (older entry wins ties)"));
	Check(Scores.RankFor(Level, Tenth + 1) == 10, TEXT("a score just above 10th takes 10th place"));
	Check(Scores.RankFor(Level, 99000000) == 1, TEXT("a huge score takes 1st place"));
	Check(Scores.RankFor(Level, 0) == 0, TEXT("a zero score never qualifies"));

	// First entry renames YOU.
	const int32 Rank = Scores.Insert(Level, TEXT("tst"), 25000000, FName(TEXT("coupe")));
	const TArray<FHighScoreEntry>& After = Scores.Table(Level);
	Check(Rank >= 1 && After.Num() == 10 && After[Rank - 1].Initials == TEXT("TST") && After[Rank - 1].Score == 25000000 && !After[Rank - 1].bHouse, TEXT("Insert returns the rank and the row holds the cleaned initials"));
	Check(Rank >= 2 && After[Rank - 2].bImported && After[Rank - 2].Score == 25000000 && !After[Rank - 1].bImported, TEXT("tie with the imported entry: older entry ranks above the new one"));
	bool bYouLeft = false;
	for (const FHighScoreEntry& Row : After)
	{
		bYouLeft |= Row.Initials == TEXT("YOU");
	}
	Check(!bYouLeft && Scores.HasNamed() && Scores.LastInitials() == TEXT("TST"), TEXT("first initials rename the imported YOU entry and are remembered"));
	Check(Scores.Table(TEXT("emptylevel")).Num() == 10, TEXT("other levels untouched"));

	// The cap of 10, and a table where rank 1 pushes the tail off.
	const int64 OldTenth = After.Last().Score;
	const int32 Top = Scores.Insert(Level, TEXT("TOP"), 98000000, FName(TEXT("coupe")));
	Check(Top == 1 && Scores.Table(Level).Num() == 10 && Scores.Table(Level)[0].Initials == TEXT("TOP") && Scores.Table(Level).Last().Score > OldTenth, TEXT("1st place pushes the old 10th off, the cap of 10 holds"));
	Check(Scores.Insert(Level, TEXT("LOW"), 1000, FName(TEXT("coupe"))) == 0 && Scores.Table(Level).Num() == 10, TEXT("a non-qualifying Insert changes nothing"));
	Check(Scores.LastInitials() == TEXT("LOW"), TEXT("last initials follow the most recent entry"));

	// Ties among new entries.
	Scores.Insert(Level, TEXT("AAA"), 97000000, FName(TEXT("coupe")));
	const int32 TieRank = Scores.Insert(Level, TEXT("BBB"), 97000000, FName(TEXT("coupe")));
	Check(TieRank == 3 && Scores.Table(Level)[1].Initials == TEXT("AAA") && Scores.Table(Level)[2].Initials == TEXT("BBB"), TEXT("equal scores: the older entry is ranked higher"));

	// Initials cleaning.
	Check(FTotalledHighScores::CleanInitials(TEXT("a-b!cd")) == TEXT("ABC"), TEXT("CleanInitials drops odd characters and caps at 3"));
	Check(FTotalledHighScores::CleanInitials(TEXT("  ")) .IsEmpty(), TEXT("blank initials clean to empty"));
	Check(FTotalledHighScores::RankText(1) == TEXT("1ST") && FTotalledHighScores::RankText(2) == TEXT("2ND") && FTotalledHighScores::RankText(3) == TEXT("3RD") && FTotalledHighScores::RankText(10) == TEXT("10TH"), TEXT("rank text"));

	// Round trip through the file.
	Scores.Save();
	FTotalledHighScores Loaded;
	Loaded.PathOverride = TestFile;
	Check(Loaded.Load(), TEXT("saved file loads"));
	bool bSame = Loaded.LastInitials() == Scores.LastInitials() && Loaded.HasNamed() == Scores.HasNamed();
	for (const TPair<FString, TArray<FHighScoreEntry>>& Pair : Scores.Tables)
	{
		const TArray<FHighScoreEntry>& Other = Loaded.Table(Pair.Key);
		bSame &= Other.Num() == Pair.Value.Num();
		for (int32 Index = 0; bSame && Index < Pair.Value.Num(); ++Index)
		{
			const FHighScoreEntry& A = Pair.Value[Index];
			const FHighScoreEntry& B = Other[Index];
			bSame &= A.Initials == B.Initials && A.Score == B.Score && A.Vehicle == B.Vehicle && A.bHouse == B.bHouse && A.bImported == B.bImported && A.Seq == B.Seq;
		}
	}
	Check(bSame && Loaded.Tables.Num() == Scores.Tables.Num(), TEXT("save and reload round trip keeps every entry, flag and the last initials"));
	Check(!Loaded.EnsureLevel(Level, Targets, 1), TEXT("a loaded level is not seeded again"));
	const int32 Next = Loaded.Insert(Level, TEXT("CCC"), 97000000, FName(TEXT("coupe")));
	Check(Next == 4 && Loaded.Table(Level)[3].Initials == TEXT("CCC"), TEXT("order of arrival survives the reload: a later tie ranks below"));

	IFileManager::Get().Delete(*TestFile);
	// ---- The session board, dates, and files from before either existed.
	{
		const FString OldFile = TotalledSave::PathFor(TEXT("TotalledHighScoresOldFormatTest.json"));
		const FString OldText = TEXT("{\"version\":1,\"lastInitials\":\"TST\",\"named\":true,\"nextSeq\":30,\"levels\":{\"oldlevel\":[{\"i\":\"TST\",\"s\":9000000,\"v\":\"coupe\",\"h\":false,\"y\":false,\"q\":22},{\"i\":\"BUS\",\"s\":5000000,\"v\":\"\",\"h\":true,\"y\":false,\"q\":3}]}}");
		FFileHelper::SaveStringToFile(OldText, *OldFile);
		FTotalledHighScores Old;
		Old.PathOverride = OldFile;
		Check(Old.Load(), TEXT("a file in the old format (no session section, no dates) loads"));
		const TArray<FHighScoreEntry>& OldRows = Old.Table(TEXT("oldlevel"));
		Check(OldRows.Num() == 2 && OldRows[0].Initials == TEXT("TST") && OldRows[0].Score == 9000000 && OldRows[0].Vehicle == FName(TEXT("coupe")) && !OldRows[0].bHouse
			&& OldRows[1].Initials == TEXT("BUS") && OldRows[1].Score == 5000000 && OldRows[1].bHouse && Old.LastInitials() == TEXT("TST") && Old.HasNamed(), TEXT("old format: the all-time tables load unchanged"));
		Check(OldRows.Num() == 2 && OldRows[0].Stamp == 0 && OldRows[1].Stamp == 0 && FTotalledHighScores::DateText(OldRows[0].Stamp).IsEmpty() && FTotalledHighScores::TimeText(OldRows[0].Stamp).IsEmpty(), TEXT("old format: the entries have empty dates, none invented"));
		Check(!Old.SessionHasEntries() && Old.SessionStart() == 0 && Old.SessionTable(TEXT("oldlevel")).IsEmpty(), TEXT("old format: the session board is empty and has no start time"));
		Old.Save();
		FTotalledHighScores OldAgain;
		OldAgain.PathOverride = OldFile;
		const bool bAgainLoaded = OldAgain.Load();
		const TArray<FHighScoreEntry>& Again = OldAgain.Table(TEXT("oldlevel"));
		Check(bAgainLoaded && Again.Num() == 2 && Again[0].Score == 9000000 && Again[0].Stamp == 0 && Again[1].bHouse && !OldAgain.SessionHasEntries(), TEXT("old format: saved by this version and read again, all-time data and empty dates are kept"));
		IFileManager::Get().Delete(*OldFile);

		const FScoreTargets Targets2{10000000, 20000000, 30000000, 40000000};
		const FString L = TEXT("sessionlevel");
		FTotalledHighScores S;
		S.PathOverride = TotalledSave::PathFor(TEXT("TotalledHighScoresSessionTest.json"));
		S.EnsureLevel(L, Targets2, 0);
		Check(!S.SessionHasEntries() && S.SessionTable(L).IsEmpty() && S.SessionRankFor(L, 1) == 1, TEXT("a new session board is empty, and any score above zero would be 1st"));
		Check(S.SessionRankFor(L, 0) == 0, TEXT("a zero score never makes the session board"));
		// A small score: on the session board, not on the all-time one (its house scores are all higher).
		Check(S.RankFor(L, 20000) == 0 && S.SessionRankFor(L, 20000) == 1, TEXT("a score can make the session board without making the all-time one"));
		Check(S.InsertSession(L, TEXT("tst"), 20000, FName()) == 1 && S.SessionTable(L).Num() == 1 && S.SessionTable(L)[0].Initials == TEXT("TST"), TEXT("the first score on an empty session board takes 1st"));
		Check(S.Table(L).Num() == 10 && S.Table(L)[0].bHouse, TEXT("the session insert leaves the all-time table alone"));
		for (int32 Index = 1; Index <= 9; ++Index)
		{
			S.InsertSession(L, TEXT("AAA"), 20000 + Index * 1000, FName());
		}
		Check(S.SessionTable(L).Num() == 10, TEXT("ten scores fill the session board"));
		Check(S.SessionRankFor(L, 10000) == 0 && S.InsertSession(L, TEXT("ZZZ"), 10000, FName()) == 0 && S.SessionTable(L).Num() == 10, TEXT("an eleventh, lower score misses the session board"));
		Check(S.SessionRankFor(L, 20000) == 0, TEXT("a score equal to the tenth misses (the older entry stays)"));
		Check(S.SessionRankFor(L, 20500) == 10, TEXT("a score just above the tenth takes 10th"));
		bool bPlayersOnly = true;
		for (const FHighScoreEntry& Row : S.SessionTable(L))
		{
			bPlayersOnly &= !Row.bHouse && !Row.bImported && Row.Stamp > 0;
		}
		Check(bPlayersOnly, TEXT("the session board holds player entries only, each with a date"));
		const int64 Now = FTotalledHighScores::NowStamp();
		Check(FMath::Abs(S.SessionTable(L)[0].Stamp - Now) <= 5 && S.SessionStart() > 0 && FMath::Abs(S.SessionStart() - Now) <= 5, TEXT("a new session entry is stamped with the current date and time, and the first one starts the session"));
		// Both boards.
		Check(S.RankFor(L, 99000000) == 1 && S.SessionRankFor(L, 99000000) == 1, TEXT("a big score makes both boards"));
		const int32 AllRank = S.Insert(L, TEXT("TST"), 99000000, FName(TEXT("coupe")));
		const int32 SessionRank = S.InsertSession(L, TEXT("TST"), 99000000, FName(TEXT("coupe")));
		Check(AllRank == 1 && SessionRank == 1 && S.Table(L)[0].Stamp > 0 && FMath::Abs(S.Table(L)[0].Stamp - FTotalledHighScores::NowStamp()) <= 5, TEXT("a score entered on both boards takes 1st on each, and the all-time entry is dated"));
		bool bHouseUndated = true;
		for (const FHighScoreEntry& Row : S.Table(L))
		{
			bHouseUndated &= !Row.bHouse || Row.Stamp == 0;
		}
		Check(bHouseUndated, TEXT("house entries have no date"));
		Check(S.SessionTable(L).Num() == 10 && S.SessionTable(L)[0].Score == 99000000, TEXT("only the top ten stay on the session board"));
		// The file: dates and the session survive.
		S.Save();
		FTotalledHighScores R;
		R.PathOverride = S.PathOverride;
		bool bSessionSame = R.Load() && R.SessionStart() == S.SessionStart() && R.SessionTable(L).Num() == S.SessionTable(L).Num();
		for (int32 Index = 0; bSessionSame && Index < S.SessionTable(L).Num(); ++Index)
		{
			const FHighScoreEntry& A = S.SessionTable(L)[Index];
			const FHighScoreEntry& B = R.SessionTable(L)[Index];
			bSessionSame &= A.Initials == B.Initials && A.Score == B.Score && A.Stamp == B.Stamp && A.Vehicle == B.Vehicle;
		}
		Check(bSessionSame, TEXT("save and load keep the session entries, their dates and the session start"));
		bool bStampsSame = R.Table(L).Num() == S.Table(L).Num();
		for (int32 Index = 0; bStampsSame && Index < S.Table(L).Num(); ++Index)
		{
			bStampsSame &= S.Table(L)[Index].Stamp == R.Table(L)[Index].Stamp && S.Table(L)[Index].bHouse == R.Table(L)[Index].bHouse;
		}
		Check(bStampsSame, TEXT("save and load keep the date and time of every all-time entry (house entries stay undated)"));
		// Date text.
		const int64 Fixed = FDateTime(2026, 12, 22, 14, 5, 30).ToUnixTimestamp();
		Check(FTotalledHighScores::DateText(Fixed) == TEXT("22 DEC 2026") && FTotalledHighScores::TimeText(Fixed) == TEXT("14:05") && FTotalledHighScores::DateTimeText(Fixed) == TEXT("22 DEC 2026  14:05"), TEXT("date and time text"));
		// The all-time reset leaves the session alone; NEW SESSION leaves the all-time tables alone.
		const FString SessionLeadBefore = S.SessionTable(L)[0].Initials;
		const int32 SessionCountBefore = S.SessionTable(L).Num();
		S.ResetToHouse({ FHighScoreLevel{ L, Targets2, 0 } });
		Check(S.SessionTable(L).Num() == SessionCountBefore && S.SessionTable(L)[0].Initials == SessionLeadBefore && S.SessionStart() > 0, TEXT("the all-time reset leaves the session board unchanged"));
		Check(S.Table(L).Num() == 10 && S.Table(L)[0].bHouse, TEXT("after the all-time reset the table is house entries again"));
		S.Insert(L, TEXT("TST"), 99000000, FName());
		const int32 AllTimeCount = S.Table(L).Num();
		const int64 AllTimeLead = S.Table(L)[0].Score;
		const int64 Before = FTotalledHighScores::NowStamp();
		S.NewSession();
		Check(!S.SessionHasEntries() && S.SessionTable(L).IsEmpty() && S.SessionStart() >= Before && S.SessionStart() <= Before + 5, TEXT("NEW SESSION empties every session table and stamps the start time"));
		Check(S.Table(L).Num() == AllTimeCount && S.Table(L)[0].Score == AllTimeLead && S.LastInitials() == TEXT("TST"), TEXT("NEW SESSION leaves the all-time tables and the remembered initials alone"));
		IFileManager::Get().Delete(*S.PathOverride);
	}

	UE_LOG(LogTotalled, Display, TEXT("ScoreTest: %s (%d failures)"), Failures == 0 ? TEXT("ALL PASS") : TEXT("FAILED"), Failures);
	return Failures == 0;
}
