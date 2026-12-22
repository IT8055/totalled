// The REPLAYS screen of the main menu: every saved replay, newest first, with WATCH, DELETE (after a DELETE REPLAY? step) and BACK.
// Opened with View on a pad or R on a keyboard, or from the GAME MENU. Input is read with Down() and this file's own edge detection.

#include "Game/TotalledGameMode.h"
#include "Game/TotalledReplay.h"
#include "Game/TotalledReplayFile.h"
#include "Game/TotalledAudio.h"
#include "Totalled.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

struct FReplaysList
{
	TArray<FReplayFileEntry> Entries;
	/** Files whose header reads but whose body turned out to be damaged when watched, with their size then. */
	TMap<FString, int64> Damaged;
};

namespace
{
	const TArray<FKey>& ReplaysKeys()
	{
		static const TArray<FKey> Keys = {
			EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
			EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left,
			EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right,
			EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::W, EKeys::A, EKeys::S, EKeys::D,
			EKeys::Enter, EKeys::SpaceBar, EKeys::Escape, EKeys::Delete, EKeys::R,
		};
		return Keys;
	}

	/** One step of a held direction: at once, again after a pause, then quickly. */
	int32 ReplaysRepeat(int32 Dir, int32& State, float& Next, float Dt)
	{
		if (Dir == 0)
		{
			State = 0;
			return 0;
		}
		if (Dir != State)
		{
			State = Dir;
			Next = 0.42f;
			return Dir;
		}
		Next -= Dt;
		if (Next <= 0.0f)
		{
			Next = 0.09f;
			return Dir;
		}
		return 0;
	}

	/** Rows of the list in view at once (UI/STotalledHud_Replays.inl draws this many). */
	constexpr int32 ReplaysVisibleRows = 6;
}

void ATotalledGameMode::ReplaysMessage(const FString& Text, bool bBad)
{
	Hud->Replays.Message = Text;
	Hud->Replays.bMessageBad = bBad;
	Hud->Replays.MessageAge = 0.0f;
}

void ATotalledGameMode::RefreshReplaysList(const FString& KeepPath)
{
	FReplaysFlow& F = ReplaysFlow;
	FHudReplays& H = Hud->Replays;
	if (!F.List.IsValid())
	{
		F.List = MakeShared<FReplaysList>();
	}
	TArray<FReplayFileEntry>& Entries = F.List->Entries;
	TotalledReplayFile::List(Entries);

	H.Rows.Reset();
	int32 Keep = INDEX_NONE;
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		FReplayFileEntry& E = Entries[i];
		const FReplayFileHeader& R = E.Header;
		FHudReplayRow& Row = H.Rows.AddDefaulted_GetRef();
		bool bKnownDamaged = false;
		if (const int64* Size = F.List->Damaged.Find(E.Path))
		{
			// Found damaged when watched, and not replaced since. Its header still reads, so it keeps its name and date.
			if (*Size == E.FileBytes && E.bReadable)
			{
				E.bReadable = false;
				E.Problem = TEXT("damaged");
				bKnownDamaged = true;
			}
		}
		if (E.bReadable)
		{
			const bool bLevel = LevelIds.Contains(R.LevelId);
			E.bOldVersion = !bLevel || R.LevelSignature != TotalledReplayFile::LevelSignature(R.LevelId);
			Row.Level = R.LevelName.IsEmpty() ? R.LevelId.ToUpper() : R.LevelName.ToUpper();
			Row.Score = FString::Printf(TEXT("\u00A3%s"), *FText::AsNumber(R.Score).ToString());
			Row.Medal = R.Medal;
			Row.Vehicle = R.VehicleName.ToUpper();
			Row.Date = TotalledReplayFile::DateText(R.SavedAt);
			const int32 Secs = FMath::Max(0, FMath::RoundToInt32(R.Length));
			Row.Length = FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60);
			Row.State = E.bOldVersion ? 1 : 0;
		}
		else
		{
			// The file name without the date and time it starts with (the SAVED column shows those), so it stays readable.
			FString Name = FPaths::GetBaseFilename(E.Path);
			if (Name.Len() > 16 && Name[8] == TEXT('_') && Name[15] == TEXT('_') && Name.Left(8).IsNumeric() && Name.Mid(9, 6).IsNumeric())
			{
				Name.RightChopInline(16);
			}
			Row.Level = bKnownDamaged ? (R.LevelName.IsEmpty() ? R.LevelId.ToUpper() : R.LevelName.ToUpper()) : Name.Replace(TEXT("_"), TEXT(" ")).ToUpper();
			Row.Date = TotalledReplayFile::DateText(bKnownDamaged ? R.SavedAt : E.FileTime);
			Row.State = 2;
		}
		if (!KeepPath.IsEmpty() && E.Path == KeepPath)
		{
			Keep = i;
		}
	}
	H.Selected = Keep != INDEX_NONE ? Keep : FMath::Clamp(H.Selected, 0, FMath::Max(0, H.Rows.Num() - 1));
	H.Scroll = FMath::Clamp(H.Scroll, FMath::Max(0, H.Selected - ReplaysVisibleRows + 1), H.Selected);
	H.Scroll = FMath::Clamp(H.Scroll, 0, FMath::Max(0, H.Rows.Num() - ReplaysVisibleRows));
}

void ATotalledGameMode::OpenReplaysMenu()
{
	FReplaysFlow& F = ReplaysFlow;
	FHudReplays& H = Hud->Replays;
	const int32 Keep = H.Selected;
	H = FHudReplays();
	H.Selected = Keep;
	H.bOpen = true;
	H.OpenAge = 0.0f;
	H.MoveAge = 0.0f;
	H.StepAge = 0.0f;
	RefreshReplaysList(F.ReselectPath);
	F.ReselectPath.Reset();
	F.VerticalDir = F.HorizontalDir = 0;
	// A key still held from the press that opened the screen is not a fresh press here.
	for (const FKey& Key : ReplaysKeys())
	{
		F.Prev.Add(Key, Down(Key));
	}
	ScoreSound(TEXT("ui_select"));
	int32 Old = 0;
	int32 Bad = 0;
	for (const FHudReplayRow& Row : H.Rows)
	{
		Old += Row.State == 1 ? 1 : 0;
		Bad += Row.State == 2 ? 1 : 0;
	}
	UE_LOG(LogTotalled, Display, TEXT("Replays: opened, %d saved replays (%d old version, %d unreadable) in %s"), H.Rows.Num(), Old, Bad, *TotalledReplayFile::Folder());
}

void ATotalledGameMode::CloseReplaysMenu(const TCHAR* Why)
{
	Hud->Replays.bOpen = false;
	Hud->Replays.bConfirm = false;
	Hud->Replays.bLoading = false;
	ScoreSound(TEXT("ui_back"));
	UE_LOG(LogTotalled, Display, TEXT("Replays: closed (%s)"), Why);
}

void ATotalledGameMode::ReturnToReplaysMenu(const FString& Path)
{
	ReplaysFlow.ReselectPath = Path;
	ReplaysFlow.bRequestOpen = true;
	EnterPhase(ETotalledPhase::Menu);
}

void ATotalledGameMode::TickReplaysWatch()
{
	FReplaysFlow& F = ReplaysFlow;
	FHudReplays& H = Hud->Replays;
	const int32 Index = F.PendingWatch;
	F.PendingWatch = INDEX_NONE;
	H.bLoading = false;
	if (!F.List.IsValid() || !F.List->Entries.IsValidIndex(Index) || !Replay)
	{
		return;
	}
	const FString Path = F.List->Entries[Index].Path;
	FString Problem;
	int32 ListState = 0;
	if (Replay->OpenFromFile(Path, Problem, &ListState))
	{
		H.bOpen = false;
		H.bConfirm = false;
		F.ReselectPath = Path;
		UE_LOG(LogTotalled, Display, TEXT("Replays: watching %s"), *FPaths::GetCleanFilename(Path));
	}
	else
	{
		ReplaysMessage(Problem, true);
		ScoreSound(TEXT("ui_back"));
		// Damage past the header only shows when the whole file is read: from now on the list says so.
		if (ListState != 0 && H.Rows.IsValidIndex(Index))
		{
			FReplayFileEntry& E = F.List->Entries[Index];
			E.bReadable = ListState != 2;
			E.bOldVersion = ListState == 1;
			H.Rows[Index].State = ListState;
			if (ListState == 2)
			{
				H.Rows[Index].Score.Reset();
				E.Problem = TEXT("damaged");
				F.List->Damaged.Add(Path, E.FileBytes);
			}
		}
		// Whatever the attempt to open it did to the street behind the menu, the menu is still in charge.
		if (Phase == ETotalledPhase::Menu)
		{
			SpawnShowcase();
		}
	}
}

bool ATotalledGameMode::TickReplaysMenu(float Dt)
{
	FReplaysFlow& F = ReplaysFlow;
	FHudReplays& H = Hud->Replays;

	// Edges every frame, so a key held through another screen is never a fresh press here.
	TSet<FKey> Edges;
	for (const FKey& Key : ReplaysKeys())
	{
		const bool bNow = Down(Key);
		bool& bWas = F.Prev.FindOrAdd(Key);
		if (bNow && !bWas)
		{
			Edges.Add(Key);
		}
		bWas = bNow;
	}
	auto Edge = [&Edges](const FKey& Key) { return Edges.Contains(Key); };
	H.OpenAge += Dt;
	H.MoveAge += Dt;
	H.StepAge += Dt;
	H.MessageAge += Dt;

	if (F.PendingWatch != INDEX_NONE)
	{
		// One frame of LOADING on screen before the level is rebuilt.
		if (--F.PendingFrames <= 0)
		{
			TickReplaysWatch();
		}
		return true;
	}

	if (!H.bOpen)
	{
		if (F.bRequestOpen)
		{
			F.bRequestOpen = false;
			OpenReplaysMenu();
			return true;
		}
		// The other screens have the screen to themselves.
		if (Hud->Options.bOpen || Hud->HighScores.Active() || Hud->GameMenu.bOpen || PhaseTime < 0.3f)
		{
			return false;
		}
		const bool bPad = Edge(EKeys::Gamepad_Special_Left);
		if (bPad || Edge(EKeys::R))
		{
			Hud->bGamepad = bPad;
			OpenReplaysMenu();
			return true;
		}
		return false;
	}

	// Open. Prompts follow the device last used.
	for (const FKey& Key : Edges)
	{
		Hud->bGamepad = Key.IsGamepadKey();
	}
	const float LX = TotalledInput::DeadZone(Axis(EKeys::Gamepad_LeftX));
	const float LY = TotalledInput::DeadZone(Axis(EKeys::Gamepad_LeftY));
	if (FMath::Abs(LX) > 0.6f || FMath::Abs(LY) > 0.6f)
	{
		Hud->bGamepad = true;
	}

	const bool bConfirmPressed = Edge(EKeys::Gamepad_FaceButton_Bottom) || Edge(EKeys::Enter) || Edge(EKeys::SpaceBar);
	const bool bBackPressed = Edge(EKeys::Gamepad_FaceButton_Right) || Edge(EKeys::Escape);
	const bool bDeletePressed = Edge(EKeys::Gamepad_FaceButton_Left) || Edge(EKeys::Delete);
	const bool bClosePressed = Edge(EKeys::Gamepad_Special_Left) || Edge(EKeys::Gamepad_Special_Right) || Edge(EKeys::R);
	const int32 Count = H.Rows.Num();

	if (H.bConfirm)
	{
		const int32 Side = ReplaysRepeat(
			((Down(EKeys::Gamepad_DPad_Right) || Down(EKeys::Right) || Down(EKeys::D) || LX > 0.6f) ? 1 : 0)
			- ((Down(EKeys::Gamepad_DPad_Left) || Down(EKeys::Left) || Down(EKeys::A) || LX < -0.6f) ? 1 : 0),
			F.HorizontalDir, F.HorizontalNext, Dt);
		if (Side != 0)
		{
			const int32 Next = Side > 0 ? 1 : 0;
			if (Next != H.Choice)
			{
				H.Choice = Next;
				H.MoveAge = 0.0f;
				ScoreSound(TEXT("ui_move"));
			}
		}
		if (bBackPressed)
		{
			H.bConfirm = false;
			H.StepAge = 0.0f;
			ScoreSound(TEXT("ui_back"));
			UE_LOG(LogTotalled, Display, TEXT("Replays: delete cancelled (back)"));
		}
		else if (bConfirmPressed)
		{
			H.bConfirm = false;
			H.StepAge = 0.0f;
			if (H.Choice == 1 && F.List.IsValid() && F.List->Entries.IsValidIndex(H.Selected))
			{
				const FString Path = F.List->Entries[H.Selected].Path;
				const bool bGone = IFileManager::Get().Delete(*Path, false, true, true);
				UE_LOG(LogTotalled, Display, TEXT("Replays: %s %s"), bGone ? TEXT("deleted") : TEXT("could not delete"), *FPaths::GetCleanFilename(Path));
				RefreshReplaysList(FString());
				ReplaysMessage(bGone ? TEXT("REPLAY DELETED") : TEXT("THAT REPLAY COULD NOT BE DELETED"), !bGone);
				ScoreSound(TEXT("ui_back"));
			}
			else
			{
				ScoreSound(TEXT("ui_back"));
				UE_LOG(LogTotalled, Display, TEXT("Replays: delete cancelled"));
			}
		}
		return true;
	}

	const int32 Step = ReplaysRepeat(
		((Down(EKeys::Gamepad_DPad_Down) || Down(EKeys::Down) || Down(EKeys::S) || LY < -0.6f) ? 1 : 0)
		- ((Down(EKeys::Gamepad_DPad_Up) || Down(EKeys::Up) || Down(EKeys::W) || LY > 0.6f) ? 1 : 0),
		F.VerticalDir, F.VerticalNext, Dt);
	if (Step != 0 && Count > 1)
	{
		H.Selected = (H.Selected + Step + Count) % Count;
		H.Scroll = FMath::Clamp(H.Scroll, FMath::Max(0, H.Selected - ReplaysVisibleRows + 1), H.Selected);
		H.MoveAge = 0.0f;
		ScoreSound(TEXT("ui_move"));
	}

	if (bBackPressed || bClosePressed)
	{
		CloseReplaysMenu(TEXT("back"));
		return true;
	}
	if (Count == 0 || !F.List.IsValid() || !F.List->Entries.IsValidIndex(H.Selected))
	{
		return true;
	}
	const FHudReplayRow& Row = H.Rows[H.Selected];
	if (bConfirmPressed)
	{
		if (Row.State == 0)
		{
			H.bLoading = true;
			F.PendingWatch = H.Selected;
			F.PendingFrames = 2;
			ScoreSound(TEXT("ui_select"));
		}
		else
		{
			ReplaysMessage(Row.State == 1 ? TEXT("THIS REPLAY WAS MADE BEFORE THE LEVEL CHANGED, SO IT CANNOT BE SHOWN.") : TEXT("THIS REPLAY FILE IS DAMAGED AND CANNOT BE PLAYED."), true);
			ScoreSound(TEXT("ui_back"));
			UE_LOG(LogTotalled, Display, TEXT("Replays: refused %s (%s)"), *FPaths::GetCleanFilename(F.List->Entries[H.Selected].Path),
				Row.State == 1 ? TEXT("old version") : *F.List->Entries[H.Selected].Problem);
		}
	}
	else if (bDeletePressed)
	{
		H.bConfirm = true;
		H.Choice = 0;
		H.StepAge = 0.0f;
		F.HorizontalDir = 0;
		ScoreSound(TEXT("ui_select"));
		UE_LOG(LogTotalled, Display, TEXT("Replays: asking to delete %s"), *FPaths::GetCleanFilename(F.List->Entries[H.Selected].Path));
	}
	return true;
}
