#include "Game/TotalledHighScores.h"
#include "Game/TotalledGarage.h"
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
	const TCHAR* const HouseInitials[] = {
		TEXT("ACE"), TEXT("BOZ"), TEXT("KIT"), TEXT("MAX"), TEXT("ZED"), TEXT("POP"), TEXT("RIO"), TEXT("DEX"),
		TEXT("LOU"), TEXT("TAZ"), TEXT("NAN"), TEXT("FLO"), TEXT("JET"), TEXT("BUS"), TEXT("VIC"), TEXT("SAM")
	};
	const int32 NumHouseInitials = UE_ARRAY_COUNT(HouseInitials);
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
			for (const TSharedPtr<FJsonValue>& Item : *Items)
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
				(*Obj)->TryGetStringField(TEXT("i"), Entry.Initials);
				(*Obj)->TryGetNumberField(TEXT("s"), Score);
				(*Obj)->TryGetStringField(TEXT("v"), Vehicle);
				(*Obj)->TryGetBoolField(TEXT("h"), Entry.bHouse);
				(*Obj)->TryGetBoolField(TEXT("y"), Entry.bImported);
				(*Obj)->TryGetNumberField(TEXT("q"), Order);
				Entry.Score = (int64)Score;
				Entry.Seq = (int64)Order;
				Entry.Vehicle = Vehicle.IsEmpty() ? FName() : FName(*Vehicle);
				NextSeq = FMath::Max(NextSeq, Entry.Seq + 1);
				Rows.Add(Entry);
			}
			Sort(Rows);
			if (Rows.Num() > MaxEntries)
			{
				Rows.SetNum(MaxEntries);
			}
		}
	}
	return true;
}

void FTotalledHighScores::Save() const
{
	if (!TotalledSave::MayWrite())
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
		TArray<TSharedPtr<FJsonValue>> Items;
		for (const FHighScoreEntry& Entry : Pair.Value)
		{
			const TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
			Obj->SetStringField(TEXT("i"), Entry.Initials);
			Obj->SetNumberField(TEXT("s"), (double)Entry.Score);
			Obj->SetStringField(TEXT("v"), Entry.Vehicle.IsNone() ? FString() : Entry.Vehicle.ToString());
			Obj->SetBoolField(TEXT("h"), Entry.bHouse);
			Obj->SetBoolField(TEXT("y"), Entry.bImported);
			Obj->SetNumberField(TEXT("q"), (double)Entry.Seq);
			Items.Add(MakeShared<FJsonValueObject>(Obj));
		}
		Levels->SetArrayField(Pair.Key, Items);
	}
	Root->SetObjectField(TEXT("levels"), Levels);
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
	const int32 Rank = Scores.Insert(Level, TEXT("bus"), 25000000, FName(TEXT("coupe")));
	const TArray<FHighScoreEntry>& After = Scores.Table(Level);
	Check(Rank >= 1 && After.Num() == 10 && After[Rank - 1].Initials == TEXT("BUS") && After[Rank - 1].Score == 25000000 && !After[Rank - 1].bHouse, TEXT("Insert returns the rank and the row holds the cleaned initials"));
	Check(Rank >= 2 && After[Rank - 2].bImported && After[Rank - 2].Score == 25000000 && !After[Rank - 1].bImported, TEXT("tie with the imported entry: older entry ranks above the new one"));
	bool bYouLeft = false;
	for (const FHighScoreEntry& Row : After)
	{
		bYouLeft |= Row.Initials == TEXT("YOU");
	}
	Check(!bYouLeft && Scores.HasNamed() && Scores.LastInitials() == TEXT("BUS"), TEXT("first initials rename the imported YOU entry and are remembered"));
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
	UE_LOG(LogTotalled, Display, TEXT("ScoreTest: %s (%d failures)"), Failures == 0 ? TEXT("ALL PASS") : TEXT("FAILED"), Failures);
	return Failures == 0;
}
