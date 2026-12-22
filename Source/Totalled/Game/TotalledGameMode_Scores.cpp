// The high score side of the game mode: asking for initials on the results screen, and the tables view on the menu.
// Input is read with Down() and this file's own edge detection. PollInput() uses up the Pressed() edges before
// these functions run, and nothing here depends on what PollInput makes of the keys.

#include "Game/TotalledGameMode.h"
#include "Game/TotalledGameInstance.h"
#include "Game/TotalledGarage.h"
#include "Game/TotalledAudio.h"
#include "Totalled.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	/** The letters the pad cycles through, in order. The last is a blank. */
	const TCHAR* const Charset = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ");

	struct FTypedKey
	{
		FKey Key;
		TCHAR Char;
	};

	const TArray<FTypedKey>& TypedKeys()
	{
		static TArray<FTypedKey> Keys;
		if (Keys.IsEmpty())
		{
			const FKey Letters[] = {
				EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::M,
				EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z };
			for (int32 Index = 0; Index < 26; ++Index)
			{
				Keys.Add({Letters[Index], (TCHAR)(TEXT('A') + Index)});
			}
			const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
			const FKey Pad[] = {EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
			for (int32 Index = 0; Index < 10; ++Index)
			{
				Keys.Add({Digits[Index], (TCHAR)(TEXT('0') + Index)});
				Keys.Add({Pad[Index], (TCHAR)(TEXT('0') + Index)});
			}
			Keys.Add({EKeys::SpaceBar, TEXT(' ')});
		}
		return Keys;
	}

	const FKey ControlKeys[] = {
		EKeys::Tab, EKeys::N, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_RightShoulder,
		EKeys::Enter, EKeys::Escape, EKeys::BackSpace, EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down,
		EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left,
		EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_Special_Right
	};

	int32 CharIndex(TCHAR C)
	{
		for (int32 Index = 0; Charset[Index] != 0; ++Index)
		{
			if (Charset[Index] == C)
			{
				return Index;
			}
		}
		return 0;
	}

	const float RepeatFirst = 0.42f;
	const float RepeatNext = 0.09f;
	/** How long the auto typer lets each letter stand. */
	const float AutoLetterEvery = 1.0f;

	/** One simulated key press of a -TotalledScoreInject script. */
	struct FInjectStep
	{
		FKey Key;
		float Hold = 0.12f;
		/** Instead of a key: step the current slot's letter with Up or Down until it shows this. */
		TCHAR Until = 0;
		/** Instead of a key: just wait. */
		float Wait = 0.0f;
	};

	TArray<FInjectStep> BuildInject(const FString& Name)
	{
		TArray<FInjectStep> Steps;
		auto Press = [&Steps](const FKey& Key, float Hold = 0.12f) { FInjectStep S; S.Key = Key; S.Hold = Hold; Steps.Add(S); };
		auto Until = [&Steps](TCHAR C) { FInjectStep S; S.Until = C; Steps.Add(S); };
		auto Wait = [&Steps](float Seconds) { FInjectStep S; S.Wait = Seconds; Steps.Add(S); };
		if (Name == TEXT("keys"))
		{
			// Type G, R (R opens the replay on a results screen: it must only type a letter), take it back, W, J, confirm, continue.
			Press(EKeys::G);
			Press(EKeys::R);
			Press(EKeys::BackSpace);
			Press(EKeys::W);
			Press(EKeys::J);
			Wait(1.0f);
			Press(EKeys::Enter);
			Wait(1.5f);
			Press(EKeys::Enter);
		}
		else if (Name == TEXT("pad"))
		{
			// A long hold on D-pad up (auto-repeat), then land on G, move on, W, step back and forward, J, confirm, continue.
			Press(EKeys::Gamepad_DPad_Up, 1.3f);
			Until(TEXT('G'));
			Press(EKeys::Gamepad_FaceButton_Bottom);
			Until(TEXT('W'));
			Press(EKeys::Gamepad_FaceButton_Bottom);
			Press(EKeys::Gamepad_FaceButton_Right);
			Press(EKeys::Gamepad_FaceButton_Bottom);
			Until(TEXT('J'));
			Wait(1.0f);
			Press(EKeys::Gamepad_FaceButton_Bottom);
			Wait(1.5f);
			Press(EKeys::Gamepad_FaceButton_Bottom);
		}
		else if (Name == TEXT("menu"))
		{
			// Open the tables with H, change level twice, press B (must close, not quit), open with X, close with X.
			Press(EKeys::H);
			Wait(1.0f);
			// Start must be ignored while the tables are up.
			Press(EKeys::Enter);
			Press(EKeys::Gamepad_FaceButton_Bottom);
			Press(EKeys::Right);
			Wait(0.8f);
			Press(EKeys::Right);
			Wait(0.8f);
			Press(EKeys::Gamepad_FaceButton_Right);
			Wait(0.8f);
			Press(EKeys::Gamepad_FaceButton_Left);
			Wait(0.8f);
			Press(EKeys::Gamepad_FaceButton_Left);
			Wait(0.8f);
			Press(EKeys::H);
			Wait(0.5f);
			Press(EKeys::Escape);
			Wait(0.8f);
		}
		return Steps;
	}
}

void ATotalledGameMode::ScoreSound(const TCHAR* Name)
{
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		Audio->Play2D(Name);
	}
}

bool ATotalledGameMode::ScorePressed(const FKey& Key)
{
	const bool bNow = Down(Key);
	bool& bWas = ScoreFlow.Prev.FindOrAdd(Key);
	const bool bEdge = bNow && !bWas;
	bWas = bNow;
	return bEdge;
}

void ATotalledGameMode::PrimeScoreKeys()
{
	// A button that is still held from the results screen must not count as a press on this one.
	for (const FTypedKey& Typed : TypedKeys())
	{
		ScorePressed(Typed.Key);
	}
	for (const FKey& Key : ControlKeys)
	{
		ScorePressed(Key);
	}
}

bool ATotalledGameMode::RepeatStep(FScoreFlow::FRepeat& State, int32 Dir, float Dt)
{
	if (Dir == 0)
	{
		State.Dir = 0;
		return false;
	}
	if (Dir != State.Dir)
	{
		State.Dir = Dir;
		State.Next = RepeatFirst;
		return true;
	}
	State.Next -= Dt;
	if (State.Next <= 0.0f)
	{
		State.Next = RepeatNext;
		return true;
	}
	return false;
}

void ATotalledGameMode::ScoresStartup()
{
	FScoreFlow& F = ScoreFlow;
	FString Initials;
	FParse::Value(FCommandLine::Get(), TEXT("TotalledInitials="), Initials);
	F.AutoInitials = FTotalledHighScores::CleanInitials(Initials);
	FParse::Value(FCommandLine::Get(), TEXT("TotalledScoreInject="), F.InjectScript);

	if (FParse::Param(FCommandLine::Get(), TEXT("TotalledScoreTest")))
	{
		const bool bOk = TotalledScoresSelfTest();
		UE_LOG(LogTotalled, Display, TEXT("ScoreTest: finished, %s"), bOk ? TEXT("PASS") : TEXT("FAIL"));
		FPlatformMisc::RequestExit(false);
		return;
	}

	// Every level gets a table: house scores from its medal targets, then the player's old best.
	UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
	if (!GI)
	{
		return;
	}
	// -TotalledResetHighScores: a deliberate maintenance run. Reseeds every table from house scores, saves, quits.
	if (FParse::Param(FCommandLine::Get(), TEXT("TotalledResetHighScores")))
	{
		const int32 Count = ResetHighScores(true);
		UE_LOG(LogTotalled, Display, TEXT("HighScores: reset to house scores (%d levels)"), Count);
		FPlatformMisc::RequestExitWithStatus(false, 0);
		return;
	}
	bool bCreated = false;
	TArray<FHighScoreLevel> Levels;
	HighScoreLevels(Levels);
	for (const FHighScoreLevel& Lv : Levels)
	{
		bCreated |= GI->HighScores.EnsureLevel(Lv.Id, Lv.Targets, Lv.Best);
	}
	if (bCreated)
	{
		GI->HighScores.Save();
		UE_LOG(LogTotalled, Display, TEXT("High scores: new tables made"));
	}
}

void ATotalledGameMode::HighScoreLevels(TArray<FHighScoreLevel>& Out) const
{
	const UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
	Out.Reset();
	for (int32 Index = 0; Index < LevelIds.Num() && MenuInfo.IsValidIndex(Index); ++Index)
	{
		const FHudMenuLevel& Info = MenuInfo[Index];
		FHighScoreLevel& Lv = Out.AddDefaulted_GetRef();
		Lv.Id = LevelIds[Index];
		Lv.Targets = FScoreTargets{Info.Bronze, Info.Silver, Info.Gold, Info.Platinum};
		Lv.Best = GI ? GI->GetBestScore(LevelIds[Index]) : 0;
	}
}

int32 ATotalledGameMode::ResetHighScores(bool bForceWrite)
{
	UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
	if (!GI)
	{
		return 0;
	}
	TArray<FHighScoreLevel> Levels;
	HighScoreLevels(Levels);
	GI->HighScores.ResetToHouse(Levels);
	GI->HighScores.Save(bForceWrite);
	return Levels.Num();
}

int32 ATotalledGameMode::StartNewSession()
{
	UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
	if (!GI)
	{
		return 0;
	}
	GI->HighScores.NewSession();
	GI->HighScores.Save();
	return LevelIds.Num();
}

void ATotalledGameMode::FillScoreRows(int32 LevelIdx, int32 Highlight, bool bSession)
{
	UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
	FHudHighScores& H = Hud->HighScores;
	H.Rows.Reset();
	if (!GI || !LevelIds.IsValidIndex(LevelIdx))
	{
		return;
	}
	const FHudMenuLevel& Info = MenuInfo[LevelIdx];
	H.LevelName = Info.Name;
	H.bSession = bSession;
	H.SessionStarted = FTotalledHighScores::DateTimeText(GI->HighScores.SessionStart());
	const TArray<FHighScoreEntry>& Table = bSession ? GI->HighScores.SessionTable(LevelIds[LevelIdx]) : GI->HighScores.Table(LevelIds[LevelIdx]);
	for (int32 Index = 0; Index < Table.Num(); ++Index)
	{
		const FHighScoreEntry& Entry = Table[Index];
		FHudScoreRow Row;
		Row.Initials = Entry.Initials;
		Row.Score = Entry.Score;
		Row.When = bSession ? FTotalledHighScores::TimeText(Entry.Stamp) : FTotalledHighScores::DateText(Entry.Stamp);
		if (const FGarageVehicle* Vehicle = Entry.Vehicle.IsNone() ? nullptr : TotalledGarage::Find(Entry.Vehicle))
		{
			Row.Vehicle = Vehicle->Name;
		}
		Row.Medal = Entry.Score >= Info.Platinum ? TEXT("PLATINUM") : Entry.Score >= Info.Gold ? TEXT("GOLD") : Entry.Score >= Info.Silver ? TEXT("SILVER") : Entry.Score >= Info.Bronze ? TEXT("BRONZE") : TEXT("");
		Row.bMine = Index == Highlight;
		H.Rows.Add(Row);
	}
}

// ---------------------------------------------------------------------------------------------
// Results screen

bool ATotalledGameMode::TickHighScoreFlow(float Dt)
{
	FScoreFlow& F = ScoreFlow;
	FHudHighScores& H = Hud->HighScores;
	TickScoreInject(Dt);

	switch (F.Stage)
	{
	case FScoreFlow::EStage::Idle:
	{
		UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
		const bool bWanted = !bAuto || !F.AutoInitials.IsEmpty() || !F.InjectScript.IsEmpty();
		F.Rank = (GI && bWanted) ? GI->HighScores.RankFor(LevelIds[LevelIndex], FinalScore) : 0;
		F.SessionRank = (GI && bWanted) ? GI->HighScores.SessionRankFor(LevelIds[LevelIndex], FinalScore) : 0;
		if (F.Rank == 0 && F.SessionRank == 0)
		{
			// Does not make either board (or an unattended run): the results screen carries on exactly as before.
			F.Stage = FScoreFlow::EStage::Done;
			return true;
		}
		F.Stage = FScoreFlow::EStage::Entry;
		F.StageTime = 0.0f;
		const FString Last = GI->HighScores.LastInitials();
		F.Letters = Last.IsEmpty() ? FString(TEXT("AAA")) : Last + FString(TEXT("   ")).Left(3 - Last.Len());
		F.Slot = 0;
		H = FHudHighScores();
		H.Mode = EHudScoresMode::Entry;
		H.LevelName = MenuInfo[LevelIndex].Name;
		H.RankText = FTotalledHighScores::RankText(F.Rank > 0 ? F.Rank : F.SessionRank);
		H.bAllTime = F.Rank > 0;
		H.SessionText = F.SessionRank > 0 ? FString(TEXT("SESSION ")) + FTotalledHighScores::RankText(F.SessionRank) : FString(TEXT("SESSION: NOT IN THE TOP 10"));
		H.AllTimeText = F.Rank > 0 ? FString(TEXT("ALL TIME ")) + FTotalledHighScores::RankText(F.Rank) : FString(TEXT("ALL TIME: NOT IN THE TOP 10"));
		H.Score = FinalScore;
		H.Medal = Hud->Medal;
		H.Letters = F.Letters;
		H.bAutoTyping = bAuto && !F.AutoInitials.IsEmpty();
		if (H.bAutoTyping)
		{
			F.Letters = TEXT("   ");
			H.Letters = F.Letters;
		}
		PrimeScoreKeys();
		ScoreSound(TEXT("medal_gold"));
		UE_LOG(LogTotalled, Display, TEXT("HighScore: %lld on %s makes the table: %s, %s"), FinalScore, *LevelIds[LevelIndex], *H.SessionText, *H.AllTimeText);
		return false;
	}
	case FScoreFlow::EStage::Entry:
		TickScoreEntry(Dt);
		return false;
	case FScoreFlow::EStage::Table:
	{
		F.StageTime += Dt;
		H.Age += Dt;
		if (ScorePressed(EKeys::Tab) | ScorePressed(EKeys::Gamepad_FaceButton_Top))
		{
			// The other board, with the new row lit where it is.
			F.bSessionBoard = !F.bSessionBoard;
			FillScoreRows(LevelIndex, (F.bSessionBoard ? F.SessionRank : F.Rank) - 1, F.bSessionBoard);
			ScoreSound(TEXT("ui_move"));
		}
		const bool bAutoDone = bAuto && F.StageTime > 4.5f && F.InjectScript.IsEmpty();
		const bool bContinue = F.StageTime > 0.8f && (ScorePressed(EKeys::Enter) | ScorePressed(EKeys::SpaceBar) | ScorePressed(EKeys::Gamepad_FaceButton_Bottom));
		if (bAutoDone || bContinue)
		{
			ScoreSound(TEXT("ui_select"));
			H.Mode = EHudScoresMode::None;
			F.Stage = FScoreFlow::EStage::Done;
			// The key that got us here is also this frame's retry: the prompts wait for the next frame.
		}
		return false;
	}
	case FScoreFlow::EStage::Done:
	default:
		return true;
	}
}

void ATotalledGameMode::TickScoreEntry(float Dt)
{
	FScoreFlow& F = ScoreFlow;
	FHudHighScores& H = Hud->HighScores;
	F.StageTime += Dt;
	H.Age += Dt;
	H.ChangeAge += Dt;
	H.DenyAge += Dt;

	auto Sync = [&]()
	{
		H.Letters = F.Letters;
		H.Slot = F.Slot;
		H.bLastSlot = F.Slot == 2;
		H.ChangeAge = 0.0f;
	};

	if (H.bAutoTyping)
	{
		// Unattended: one letter every second so a screenshot can catch it half done, then confirm.
		const float Start = 1.2f;
		const int32 Want = FMath::Clamp(FMath::FloorToInt32((F.StageTime - Start) / AutoLetterEvery) + 1, 0, 3);
		while (F.AutoTyped < Want && F.AutoTyped < 3)
		{
			F.Slot = F.AutoTyped;
			F.Letters[F.Slot] = F.AutoInitials.IsValidIndex(F.AutoTyped) ? F.AutoInitials[F.AutoTyped] : TEXT(' ');
			++F.AutoTyped;
			Sync();
			ScoreSound(TEXT("ui_move"));
		}
		if (F.StageTime > Start + 3.0f * AutoLetterEvery + 0.9f)
		{
			FinishScoreEntry(F.Letters);
		}
		return;
	}

	bool bPad = false;
	bool bKeyboard = false;
	bool bChanged = false;

	// Typed letters and digits fill the slot and move on.
	for (const FTypedKey& Typed : TypedKeys())
	{
		if (ScorePressed(Typed.Key))
		{
			bKeyboard = true;
			F.Letters[F.Slot] = Typed.Char;
			F.bAdvancedByTyping = F.Slot < 2;
			F.Slot = FMath::Min(F.Slot + 1, 2);
			bChanged = true;
		}
	}
	if (ScorePressed(EKeys::BackSpace))
	{
		bKeyboard = true;
		if (F.bAdvancedByTyping && F.Slot > 0)
		{
			--F.Slot;
			F.Letters[F.Slot] = TEXT(' ');
		}
		else if (F.Letters[F.Slot] != TEXT(' '))
		{
			F.Letters[F.Slot] = TEXT(' ');
		}
		else if (F.Slot > 0)
		{
			--F.Slot;
			F.Letters[F.Slot] = TEXT(' ');
		}
		F.bAdvancedByTyping = false;
		bChanged = true;
	}

	// Up and down step the letter, held buttons repeat.
	const float LX = Axis(EKeys::Gamepad_LeftX);
	const float LY = Axis(EKeys::Gamepad_LeftY);
	const bool bPadUp = Down(EKeys::Gamepad_DPad_Up) || LY > 0.6f;
	const bool bPadDown = Down(EKeys::Gamepad_DPad_Down) || LY < -0.6f;
	const bool bPadLeft = Down(EKeys::Gamepad_DPad_Left) || LX < -0.6f;
	const bool bPadRight = Down(EKeys::Gamepad_DPad_Right) || LX > 0.6f;
	const int32 Vertical = ((bPadUp || Down(EKeys::Up)) ? 1 : 0) - ((bPadDown || Down(EKeys::Down)) ? 1 : 0);
	const int32 Horizontal = ((bPadRight || Down(EKeys::Right)) ? 1 : 0) - ((bPadLeft || Down(EKeys::Left)) ? 1 : 0);
	bPad |= bPadUp || bPadDown || bPadLeft || bPadRight;
	bKeyboard |= Down(EKeys::Up) || Down(EKeys::Down) || Down(EKeys::Left) || Down(EKeys::Right);
	if (RepeatStep(F.Vertical, Vertical, Dt))
	{
		const int32 Index = (CharIndex(F.Letters[F.Slot]) + Vertical + 37) % 37;
		F.Letters[F.Slot] = Charset[Index];
		F.bAdvancedByTyping = false;
		bChanged = true;
	}
	if (RepeatStep(F.Horizontal, Horizontal, Dt))
	{
		F.Slot = FMath::Clamp(F.Slot + Horizontal, 0, 2);
		F.bAdvancedByTyping = false;
		bChanged = true;
	}

	bool bConfirm = ScorePressed(EKeys::Enter);
	if (ScorePressed(EKeys::Gamepad_FaceButton_Bottom))
	{
		bPad = true;
		if (F.Slot < 2)
		{
			++F.Slot;
			F.bAdvancedByTyping = false;
			bChanged = true;
		}
		else
		{
			bConfirm = true;
		}
	}
	if (ScorePressed(EKeys::Gamepad_FaceButton_Right))
	{
		bPad = true;
		if (F.Slot > 0)
		{
			--F.Slot;
			F.bAdvancedByTyping = false;
			bChanged = true;
		}
	}
	if (bPad)
	{
		Hud->bGamepad = true;
	}
	else if (bKeyboard || bConfirm)
	{
		Hud->bGamepad = false;
	}

	if (bChanged)
	{
		Sync();
		ScoreSound(TEXT("ui_move"));
		UE_LOG(LogTotalled, Verbose, TEXT("HighScore entry: '%s' slot %d"), *F.Letters, F.Slot);
	}
	if (bConfirm && F.StageTime > 0.3f)
	{
		const FString Clean = FTotalledHighScores::CleanInitials(F.Letters);
		if (Clean.IsEmpty())
		{
			H.DenyAge = 0.0f;
			ScoreSound(TEXT("ui_back"));
		}
		else
		{
			FinishScoreEntry(Clean);
		}
	}
}

void ATotalledGameMode::FinishScoreEntry(const FString& Initials)
{
	FScoreFlow& F = ScoreFlow;
	FHudHighScores& H = Hud->HighScores;
	UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
	if (!GI)
	{
		F.Stage = FScoreFlow::EStage::Done;
		H.Mode = EHudScoresMode::None;
		return;
	}
	const FString& LevelId = LevelIds[LevelIndex];
	// One set of initials, entered once, goes on every board the score makes.
	const int32 Rank = GI->HighScores.Insert(LevelId, Initials, FinalScore, ActiveVehicle());
	const int32 SessionRank = GI->HighScores.InsertSession(LevelId, Initials, FinalScore, ActiveVehicle());
	GI->HighScores.Save();
	F.Rank = Rank;
	F.SessionRank = SessionRank;
	UE_LOG(LogTotalled, Display, TEXT("HighScore: entered '%s' on %s, all-time rank %d, session rank %d, score %lld"), *FTotalledHighScores::CleanInitials(Initials), *LevelId, Rank, SessionRank, FinalScore);

	// Straight after: the board the new entry is on, SESSION first.
	F.bSessionBoard = SessionRank > 0;
	FillScoreRows(LevelIndex, (F.bSessionBoard ? SessionRank : Rank) - 1, F.bSessionBoard);
	H.Mode = EHudScoresMode::Table;
	H.Age = 0.0f;
	F.Stage = FScoreFlow::EStage::Table;
	F.StageTime = 0.0f;
	PrimeScoreKeys();
	if (Rank > 0)
	{
		ScoreSound(TEXT("jackpot"));
		Rumble(0.8f, 0.4f);
		Flash = 0.35f;
	}
	else
	{
		// A session-only entry is a quieter moment.
		ScoreSound(TEXT("ui_select"));
	}
}

// ---------------------------------------------------------------------------------------------
// Main menu

bool ATotalledGameMode::TickScoresMenu(float Dt)
{
	FScoreFlow& F = ScoreFlow;
	FHudHighScores& H = Hud->HighScores;
	TickScoreInject(Dt);

	auto Open = [&]()
	{
		F.bBrowsing = true;
		F.BrowseLevel = LevelIndex;
		H = FHudHighScores();
		H.Mode = EHudScoresMode::Browse;
		H.bCanChangeLevel = LevelIds.Num() > 1;
		// SESSION first when it has anything on any level.
		const UTotalledGameInstance* OpenGI = Cast<UTotalledGameInstance>(GetGameInstance());
		F.bSessionBoard = OpenGI && OpenGI->HighScores.SessionHasEntries();
		FillScoreRows(F.BrowseLevel, -1, F.bSessionBoard);
		PrimeScoreKeys();
		ScoreSound(TEXT("ui_select"));
		UE_LOG(LogTotalled, Display, TEXT("HighScores view opened on %s"), *LevelIds[F.BrowseLevel]);
	};

	if (!F.bShowFlagApplied)
	{
		F.bShowFlagApplied = true;
		if (FParse::Param(FCommandLine::Get(), TEXT("TotalledShowScores")))
		{
			Open();
			return true;
		}
	}

	if (!F.bBrowsing)
	{
		// X on a pad, H on a keyboard.
		const bool bPadX = ScorePressed(EKeys::Gamepad_FaceButton_Left);
		const bool bKeyH = ScorePressed(EKeys::H);
		if (bPadX || bKeyH || F.bRequestBrowse)
		{
			if (!F.bRequestBrowse)
			{
				Hud->bGamepad = bPadX;
			}
			F.bRequestBrowse = false;
			Open();
			return true;
		}
		return false;
	}

	H.Age += Dt;
	H.NoteAge += Dt;
	if (H.bConfirm)
	{
		// START A NEW SESSION?: nothing else on the screen reacts. Opens on CANCEL.
		if (ScorePressed(EKeys::Gamepad_FaceButton_Right) | ScorePressed(EKeys::Escape))
		{
			H.bConfirm = false;
			ScoreSound(TEXT("ui_back"));
		}
		else if (ScorePressed(EKeys::Gamepad_DPad_Left) | ScorePressed(EKeys::Left) | ScorePressed(EKeys::A))
		{
			H.ConfirmChoice = 0;
			ScoreSound(TEXT("ui_move"));
		}
		else if (ScorePressed(EKeys::Gamepad_DPad_Right) | ScorePressed(EKeys::Right) | ScorePressed(EKeys::D))
		{
			H.ConfirmChoice = 1;
			ScoreSound(TEXT("ui_move"));
		}
		else if (ScorePressed(EKeys::Gamepad_FaceButton_Bottom) | ScorePressed(EKeys::Enter) | ScorePressed(EKeys::SpaceBar))
		{
			H.bConfirm = false;
			if (H.ConfirmChoice == 1)
			{
				const int32 Count = StartNewSession();
				UE_LOG(LogTotalled, Display, TEXT("HighScores: new session started (%d levels)"), Count);
				FillScoreRows(F.BrowseLevel, -1, true);
				H.Note = TEXT("NEW SESSION STARTED.");
				H.NoteAge = 0.0f;
				ScoreSound(TEXT("ui_select"));
			}
			else
			{
				ScoreSound(TEXT("ui_back"));
			}
		}
		else
		{
			// Keep the edges of the other keys current so one held through the step does not count afterwards.
			PrimeScoreKeys();
		}
		return true;
	}
	if (ScorePressed(EKeys::Tab) | ScorePressed(EKeys::Gamepad_FaceButton_Top))
	{
		F.bSessionBoard = !F.bSessionBoard;
		FillScoreRows(F.BrowseLevel, -1, F.bSessionBoard);
		H.Age = 0.15f;
		ScoreSound(TEXT("ui_move"));
		UE_LOG(LogTotalled, Display, TEXT("HighScores view board %s"), F.bSessionBoard ? TEXT("SESSION") : TEXT("ALL TIME"));
		return true;
	}
	if (F.bSessionBoard && (ScorePressed(EKeys::N) | ScorePressed(EKeys::Gamepad_RightShoulder)))
	{
		H.bConfirm = true;
		H.ConfirmChoice = 0;
		ScoreSound(TEXT("ui_select"));
		return true;
	}
	const bool bClose = ScorePressed(EKeys::Gamepad_FaceButton_Right) | ScorePressed(EKeys::Gamepad_Special_Right) | ScorePressed(EKeys::Escape)
		| ScorePressed(EKeys::Gamepad_FaceButton_Left) | ScorePressed(EKeys::H);
	if (bClose)
	{
		F.bBrowsing = false;
		H = FHudHighScores();
		ScoreSound(TEXT("ui_back"));
		UE_LOG(LogTotalled, Display, TEXT("HighScores view closed"));
		return true;
	}

	int32 Step = (ScorePressed(EKeys::Gamepad_DPad_Right) | ScorePressed(EKeys::Right) | ScorePressed(EKeys::D) ? 1 : 0)
		- (ScorePressed(EKeys::Gamepad_DPad_Left) | ScorePressed(EKeys::Left) | ScorePressed(EKeys::A) ? 1 : 0);
	const float LX = Axis(EKeys::Gamepad_LeftX);
	if (FMath::Abs(LX) > 0.6f)
	{
		if (!F.bBrowseStickLatched)
		{
			F.bBrowseStickLatched = true;
			Step += LX > 0.0f ? 1 : -1;
		}
	}
	else if (FMath::Abs(LX) < 0.3f)
	{
		F.bBrowseStickLatched = false;
	}
	if (Step != 0 && LevelIds.Num() > 1)
	{
		F.BrowseLevel = (F.BrowseLevel + (Step > 0 ? 1 : -1) + LevelIds.Num()) % LevelIds.Num();
		FillScoreRows(F.BrowseLevel, -1, F.bSessionBoard);
		H.Age = 0.15f;
		ScoreSound(TEXT("ui_move"));
		UE_LOG(LogTotalled, Display, TEXT("HighScores view level %s"), *LevelIds[F.BrowseLevel]);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
// -TotalledScoreInject=<keys|pad|menu>

void ATotalledGameMode::TickScoreInject(float Dt)
{
	FScoreFlow& F = ScoreFlow;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (F.InjectScript.IsEmpty() || !PC)
	{
		return;
	}
	const bool bMenuScript = F.InjectScript == TEXT("menu");
	if (bMenuScript != (Phase == ETotalledPhase::Menu))
	{
		return;
	}
	static TArray<FInjectStep> Steps;
	static FString Built;
	if (Built != F.InjectScript)
	{
		Built = F.InjectScript;
		Steps = BuildInject(Built);
	}
	if (!F.bInjectStarted)
	{
		if (bMenuScript ? PhaseTime > 2.0f : F.Stage == FScoreFlow::EStage::Entry)
		{
			F.bInjectStarted = true;
			F.InjectTimer = 0.8f;
			UE_LOG(LogTotalled, Display, TEXT("ScoreInject: script '%s' starts (%d steps)"), *F.InjectScript, Steps.Num());
		}
		return;
	}
	if (F.InjectStep >= Steps.Num())
	{
		return;
	}
	const FInjectStep& Step = Steps[F.InjectStep];
	F.InjectTimer -= Dt;
	if (F.bInjectHeld)
	{
		if (F.InjectTimer <= 0.0f)
		{
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(F.InjectKey, IE_Released, 0.0f));
			F.bInjectHeld = false;
			F.InjectTimer = 0.2f;
			if (!Step.Until)
			{
				UE_LOG(LogTotalled, Display, TEXT("ScoreInject: pressed %s, letters '%s' slot %d stage %d phase %d"), *F.InjectKey.ToString(), *F.Letters, F.Slot, (int32)F.Stage, (int32)Phase);
				++F.InjectStep;
			}
		}
		return;
	}
	if (F.InjectTimer > 0.0f)
	{
		return;
	}
	FKey Key = Step.Key;
	float Hold = Step.Hold;
	if (Step.Until)
	{
		if (F.Letters.IsValidIndex(F.Slot) && F.Letters[F.Slot] == Step.Until)
		{
			UE_LOG(LogTotalled, Display, TEXT("ScoreInject: reached '%c', letters '%s' slot %d"), Step.Until, *F.Letters, F.Slot);
			++F.InjectStep;
			F.InjectTimer = 0.2f;
			return;
		}
		// Whichever way round the alphabet is shorter.
		const int32 From = CharIndex(F.Letters[F.Slot]);
		const int32 To = CharIndex(Step.Until);
		Key = ((To - From + 37) % 37) <= 18 ? FKey(EKeys::Gamepad_DPad_Up) : FKey(EKeys::Gamepad_DPad_Down);
		Hold = 0.12f;
	}
	else if (!Key.IsValid())
	{
		F.InjectTimer = Step.Wait;
		++F.InjectStep;
		return;
	}
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
	F.InjectKey = Key;
	F.bInjectHeld = true;
	F.InjectTimer = Hold;
}
