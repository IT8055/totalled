// Self-tests for saved replays. Each logs "ReplayFileTest: PASS/FAIL <check>" lines and a DONE line, then quits.
//   -TotalledReplaySaveTest  after an attempt (use with -TotalledAuto): open the replay, record checksums and pictures at five
//                            moments, save with the keyboard key, press the pad key again, leave.
//   -TotalledReplayLoadTest  from the main menu: open REPLAYS with both keys, watch the newest replay, compare the same five
//                            moments with the saving run, drive every control with injected presses, return to the list.
//   -TotalledReplayListTest  from the main menu: open REPLAYS, try every entry (damaged ones must be refused), delete the last.
// -TotalledReplayShots=<folder> saves screenshots along the way. Always run with -TotalledSaveDir=<test profile>.

#include "Game/TotalledReplay.h"
#include "Game/TotalledReplayFile.h"
#include "Game/TotalledReplayHud.h"
#include "Game/TotalledGameMode.h"
#include "Totalled.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace ReplayFileTest
{
	const float Fractions[] = { 0.1f, 0.35f, 0.6f, 0.85f, 1.0f };
	constexpr int32 NumSamples = UE_ARRAY_COUNT(Fractions);
}

void UTotalledReplay::FileTestShot(const FString& Name)
{
	if (!FileTestShotDir.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(FileTestShotDir / (Name + TEXT(".png")), true, false);
		UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: shot %s"), *Name);
	}
}

void UTotalledReplay::FileTestPress(const FKey& Key, bool bDown)
{
	if (APlayerController* PC = Mode ? Mode->GetWorld()->GetFirstPlayerController() : nullptr)
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.0f : 0.0f));
	}
}

void UTotalledReplay::FileTestCheck(const FString& Name, bool bOk)
{
	(bOk ? FileTestPass : FileTestFail)++;
	UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Name);
}

int32 UTotalledReplay::FileTestCountFiles() const
{
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(TotalledReplayFile::Folder() / (FString(TEXT("*")) + TotalledReplayFile::Extension())), true, false);
	return Files.Num();
}

void UTotalledReplay::TickFileTest(float RealDt)
{
	FileTestTime += RealDt;
	FileTestWorstFrame = FMath::Max(FileTestWorstFrame, FApp::GetDeltaTime());
	if (FileTestSteps.Num() == 0 && FileTestStep == 0)
	{
		BuildFileTest();
	}
	if (FileTestTime > 600.0f && FileTestStep < FileTestSteps.Num())
	{
		FileTestCheck(TEXT("finished within ten minutes"), false);
		UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: DONE pass=%d fail=%d (timed out at step %d)"), FileTestPass, FileTestFail, FileTestStep);
		FileTestStep = FileTestSteps.Num() + 1;
		FPlatformMisc::RequestExit(false);
		return;
	}
	// Several instant steps may run in one frame; anything that waits returns false.
	for (int32 Guard = 0; Guard < 32 && FileTestSteps.IsValidIndex(FileTestStep); ++Guard)
	{
		const float InStep = FileTestTime - FileTestMark;
		TFunction<bool(float)> Step = FileTestSteps[FileTestStep];
		if (!Step(InStep))
		{
			break;
		}
		++FileTestStep;
		FileTestMark = FileTestTime;
	}
}

void UTotalledReplay::BuildFileTest()
{
	using namespace ReplayFileTest;
	// Every helper appends to FileTestSteps through this, so they still work when a step adds more steps later.
	auto Do = [this](TFunction<void()> Fn) { FileTestSteps.Add([Fn](float) { Fn(); return true; }); };
	auto Wait = [this](float Seconds) { FileTestSteps.Add([Seconds](float T) { return T >= Seconds; }); };
	auto Until = [this](const FString& Name, float Timeout, TFunction<bool()> Cond)
	{
		FileTestSteps.Add([this, Name, Timeout, Cond](float T)
		{
			if (Cond())
			{
				return true;
			}
			if (T > Timeout)
			{
				FileTestCheck(Name + TEXT(" (timed out)"), false);
				return true;
			}
			return false;
		});
	};
	auto Check = [this, Do](const FString& Name, TFunction<bool()> Cond) { Do([this, Name, Cond]() { FileTestCheck(Name, Cond()); }); };
	auto Tap = [this, Do, Wait](const FKey& Key)
	{
		Do([this, Key]() { FileTestPress(Key, true); });
		Wait(0.15f);
		Do([this, Key]() { FileTestPress(Key, false); });
		Wait(0.35f);
	};
	auto Shot = [this, Do, Wait](const FString& Name)
	{
		Do([this, Name]() { FileTestShot(Name); });
		Wait(0.6f);
	};
	auto SampleT = [this](int32 K) { return K == NumSamples - 1 ? EndT : StartT + Fractions[K] * (EndT - StartT); };
	// The five moments, each from the recorded live camera on a clean screen.
	auto Samples = [this, Do, Wait, Until, Shot, SampleT](const FString& Prefix, bool bCompare)
	{
		for (int32 K = 0; K < NumSamples; ++K)
		{
			Do([this, K, SampleT]()
			{
				SetCamera(EReplayCam::Live);
				bClean = true;
				CleanAge = 10.0f;
				bPlaying = false;
				Seek(SampleT(K));
			});
			Wait(0.6f);
			Until(FString::Printf(TEXT("sample %d meshes built"), K), 20.0f, [this]() { return !bCatchUp; });
			Wait(0.3f);
			Do([this, K, Prefix, bCompare]()
			{
				TArray<FString> Rows;
				const FString Line = FString::Printf(TEXT("sample %d t=%.4f %s"), K, PlayT - StartT, *ChecksumAt(PlayT, true, &Rows));
				if (!FileTestShotDir.IsEmpty())
				{
					// Every drawn body, to find what differs if a comparison fails.
					FFileHelper::SaveStringArrayToFile(Rows, *(FileTestShotDir / FString::Printf(TEXT("%s_rows_%d.txt"), *Prefix, K)));
				}
				UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: %s %s"), *Prefix, *Line);
				// The sidecar holds each sample line, then "row K <body row>" for every body on screen.
				const FString RowTag = FString::Printf(TEXT("row %d "), K);
				if (bCompare)
				{
					const bool bSame = FileTestLines.IsValidIndex(K) && FileTestLines[K] == Line;
					if (!bSame)
					{
						UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: saving run had %s"), FileTestLines.IsValidIndex(K) ? *FileTestLines[K] : TEXT("nothing"));
					}
					FileTestCheck(FString::Printf(TEXT("sample %d (%.0f%% in) matches the saving run exactly"), K, Fractions[K] * 100.0f), bSame);

					// Where every body is drawn: same bodies, same voxel counts, within 2 cm and about half a degree.
					auto Parse = [](const FString& Row, int32& OutIndex, double* V, int32& OutCount)
					{
						TArray<FString> F;
						Row.ParseIntoArrayWS(F);
						if (F.Num() < 11)
						{
							return false;
						}
						OutIndex = FCString::Atoi(*F[0]);
						for (int32 j = 0; j < 9; ++j)
						{
							V[j] = FCString::Atod(*F[1 + j]);
						}
						OutCount = FCString::Atoi(*F[10]);
						return true;
					};
					TMap<int32, TPair<TArray<double>, int32>> Saved;
					for (const FString& L : FileTestLines)
					{
						if (L.StartsWith(RowTag))
						{
							int32 Index = 0, Count = 0;
							double V[9];
							if (Parse(L.Mid(RowTag.Len()), Index, V, Count))
							{
								Saved.Add(Index, TPair<TArray<double>, int32>(TArray<double>(V, 9), Count));
							}
						}
					}
					int32 Missing = 0, Extra = 0, CountDiff = 0, Far = 0;
					double MaxMove = 0.0, MaxAxis = 0.0;
					TSet<int32> Seen;
					for (const FString& R : Rows)
					{
						int32 Index = 0, Count = 0;
						double V[9];
						if (!Parse(R, Index, V, Count))
						{
							continue;
						}
						Seen.Add(Index);
						const TPair<TArray<double>, int32>* S = Saved.Find(Index);
						if (!S)
						{
							++Extra;
							continue;
						}
						CountDiff += S->Value != Count ? 1 : 0;
						const double Move = FVector(V[0] - S->Key[0], V[1] - S->Key[1], V[2] - S->Key[2]).Size();
						const double Axis = FMath::Max(FVector(V[3] - S->Key[3], V[4] - S->Key[4], V[5] - S->Key[5]).Size(), FVector(V[6] - S->Key[6], V[7] - S->Key[7], V[8] - S->Key[8]).Size());
						MaxMove = FMath::Max(MaxMove, Move);
						MaxAxis = FMath::Max(MaxAxis, Axis);
						Far += (Move > 2.0 || Axis > 0.01) ? 1 : 0;
					}
					for (const TPair<int32, TPair<TArray<double>, int32>>& S : Saved)
					{
						Missing += Seen.Contains(S.Key) ? 0 : 1;
					}
					UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: sample %d, %d drawn bodies against %d saved, %d missing, %d extra, %d with another voxel count, %d out of place, furthest %.2f cm and %.3f degrees"),
						K, Rows.Num(), Saved.Num(), Missing, Extra, CountDiff, Far, MaxMove, FMath::RadiansToDegrees(2.0 * FMath::Asin(FMath::Min(1.0, MaxAxis * 0.5))));
					FileTestCheck(FString::Printf(TEXT("sample %d, every body drawn where the saving run drew it"), K),
						Saved.Num() > 0 && Missing == 0 && Extra == 0 && CountDiff == 0 && Far == 0);
				}
				else
				{
					FileTestLines.Insert(Line, K);
					for (const FString& R : Rows)
					{
						FileTestLines.Add(RowTag + R);
					}
				}
			});
			Shot(FString::Printf(TEXT("%s_sample_%d"), *Prefix, K));
		}
		Do([this]() { bClean = false; });
	};
	auto Finish = [this, Do](const TCHAR* Name)
	{
		Do([this, Name]()
		{
			UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: DONE %s pass=%d fail=%d"), Name, FileTestPass, FileTestFail);
			FPlatformMisc::RequestExit(false);
		});
	};
	const FKey PadA = EKeys::Gamepad_FaceButton_Bottom;
	const FKey PadB = EKeys::Gamepad_FaceButton_Right;
	const FKey PadX = EKeys::Gamepad_FaceButton_Left;
	const FKey PadY = EKeys::Gamepad_FaceButton_Top;
	const FKey View = EKeys::Gamepad_Special_Left;
	auto InMenu = [this]() { return Mode->Phase == ETotalledPhase::Menu && Mode->PhaseTime > 2.5f; };
	TSharedRef<int32> FilesBefore = MakeShared<int32>(0);

	if (FileTestMode == 1)
	{
		UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: save test, replays go to %s"), *TotalledReplayFile::Folder());
		Until(TEXT("the attempt reaches the results"), 400.0f, [this]() { return RecState == ERecState::Ready && Mode->Phase == ETotalledPhase::Results && Mode->Hud->bShowResultPrompts; });
		Wait(1.0f);
		Do([this]() { OpenReplay(); });
		Wait(1.0f);
		Check(TEXT("the replay opens after the attempt"), [this]() { return bOpen && !bFromFile; });
		Samples(TEXT("save"), false);
		Do([this]()
		{
			SetCamera(EReplayCam::Trackside);
			Seek(FMath::Max(StartT, CrashT - 0.3f));
			SetSpeedIndex(3);
			bPlaying = true;
			Mode->Hud->bGamepad = true;
		});
		Wait(1.5f);
		Shot(TEXT("legend_pad"));
		Do([this]() { Mode->Hud->bGamepad = false; });
		Wait(0.3f);
		Shot(TEXT("legend_keys"));
		Do([this, FilesBefore]() { *FilesBefore = FileTestCountFiles(); FileTestWorstFrame = 0.0; });
		Tap(EKeys::P);
		Do([this]() { FileTestShot(TEXT("saving")); });
		Until(TEXT("the save finishes"), 30.0f, [this]() { return !SaveJob.IsValid() && (bSaved || HudState->bSaveMessageBad); });
		Wait(0.35f);
		Do([this]() { FileTestShot(TEXT("saved_toast")); });
		Check(TEXT("P (SAVE REPLAY) writes the replay"), [this]() { return bSaved && IFileManager::Get().FileExists(*SavedPath); });
		Check(TEXT("exactly one new file"), [this, FilesBefore]() { return FileTestCountFiles() == *FilesBefore + 1; });
		Check(TEXT("REPLAY SAVED is shown"), [this]() { return HudState->SaveMessage == TEXT("REPLAY SAVED"); });
		Check(TEXT("no frame took longer than half a second while saving"), [this]() { return FileTestWorstFrame < 0.5; });
		Do([this]()
		{
			UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: file %s is %lld bytes, worst frame while saving %.1f ms"), *FPaths::GetCleanFilename(SavedPath),
				IFileManager::Get().FileSize(*SavedPath), FileTestWorstFrame * 1000.0);
			// The checksums of this run, for the loading run to compare with.
			FFileHelper::SaveStringArrayToFile(FileTestLines, *(SavedPath + TEXT(".check")));
		});
		Wait(1.0f);
		Tap(View);
		Wait(0.3f);
		Check(TEXT("a second save on the pad says ALREADY SAVED"), [this]() { return HudState->SaveMessage == TEXT("ALREADY SAVED") && !SaveJob.IsValid(); });
		Check(TEXT("and writes nothing"), [this, FilesBefore]() { return FileTestCountFiles() == *FilesBefore + 1; });
		Do([this]() { FileTestShot(TEXT("already_saved")); });
		Wait(1.0f);
		Tap(PadB);
		Wait(0.8f);
		Check(TEXT("B leaves the replay for the results"), [this]() { return !bOpen && Mode->Phase == ETotalledPhase::Results; });
		Finish(TEXT("save"));
		return;
	}

	if (FileTestMode == 2)
	{
		UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: load test, replays read from %s"), *TotalledReplayFile::Folder());
		Until(TEXT("the main menu appears"), 60.0f, InMenu);
		Wait(0.5f);
		Do([this]() { Mode->Hud->bGamepad = true; });
		Shot(TEXT("menu_pad"));
		Do([this]() { Mode->Hud->bGamepad = false; });
		Wait(0.3f);
		Shot(TEXT("menu_keys"));
		Tap(EKeys::R);
		Check(TEXT("R opens the REPLAYS screen"), [this]() { return Mode->Hud->Replays.bOpen && Mode->Hud->Replays.Rows.Num() > 0; });
		Shot(TEXT("replays_keys"));
		Tap(EKeys::Escape);
		Check(TEXT("ESC closes it"), [this]() { return !Mode->Hud->Replays.bOpen && Mode->Phase == ETotalledPhase::Menu; });
		Tap(View);
		Check(TEXT("View opens it with pad prompts, newest first and selected"), [this]() { return Mode->Hud->Replays.bOpen && Mode->Hud->bGamepad && Mode->Hud->Replays.Selected == 0; });
		Shot(TEXT("replays_pad"));
		Tap(PadA);
		Until(TEXT("A opens the saved replay"), 60.0f, [this]() { return bOpen && bFromFile; });
		Check(TEXT("watching a saved replay from the menu"), [this]() { return bOpen && bFromFile && Mode->Phase == ETotalledPhase::Replay && !Mode->Hud->Replays.bOpen; });
		Do([this]()
		{
			FileTestLines.Reset();
			FFileHelper::LoadFileToStringArray(FileTestLines, *(FilePath + TEXT(".check")));
			UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: %d checksum lines from the saving run"), FileTestLines.Num());
		});
		Wait(2.0f);
		Shot(TEXT("viewer_from_menu"));
		Samples(TEXT("load"), true);

		// Every control, pressed on the pad as a player would.
		Do([this]()
		{
			SetCamera(EReplayCam::Trackside);
			SetSpeedIndex(3);
			Seek(StartT + 0.2f * (EndT - StartT));
			bPlaying = false;
			Mode->Hud->bGamepad = true;
		});
		Wait(0.5f);
		Tap(PadA);
		Check(TEXT("A plays"), [this]() { return bPlaying; });
		Tap(PadA);
		Check(TEXT("A pauses"), [this]() { return !bPlaying; });
		Tap(EKeys::Gamepad_DPad_Up);
		Check(TEXT("D-pad up is faster"), [this]() { return SpeedIndex == 4; });
		Tap(EKeys::Gamepad_DPad_Down);
		Tap(EKeys::Gamepad_DPad_Down);
		Check(TEXT("D-pad down is slower"), [this]() { return SpeedIndex == 2; });
		Tap(EKeys::Gamepad_RightShoulder);
		Check(TEXT("RB is the next camera"), [this]() { return Cam == EReplayCam::TopDown; });
		Tap(EKeys::Gamepad_LeftShoulder);
		Check(TEXT("LB is the previous camera"), [this]() { return Cam == EReplayCam::Trackside; });
		Tap(PadY);
		Check(TEXT("Y hides the HUD"), [this]() { return bClean; });
		Tap(PadY);
		Check(TEXT("Y shows it again"), [this]() { return !bClean; });
		TSharedRef<float> Mark = MakeShared<float>(0.0f);
		Do([this, Mark]() { SetSpeedIndex(3); Seek(StartT + 0.7f * (EndT - StartT)); bPlaying = true; *Mark = PlayT; FileTestPress(EKeys::Gamepad_DPad_Left, true); });
		Wait(1.0f);
		Do([this, Mark]() { FileTestPress(EKeys::Gamepad_DPad_Left, false); FileTestCheck(FString::Printf(TEXT("holding D-pad left rewinds (%.2fs back)"), *Mark - PlayT), PlayT < *Mark - 0.3f); });
		Wait(0.3f);
		Tap(PadX);
		Check(TEXT("X restarts from the top"), [this]() { return bPlaying && PlayT < StartT + 0.6f; });
		Do([this, FilesBefore]() { *FilesBefore = FileTestCountFiles(); });
		Tap(View);
		Check(TEXT("View (save) says ALREADY SAVED and writes nothing"), [this, FilesBefore]() { return HudState->SaveMessage == TEXT("ALREADY SAVED") && FileTestCountFiles() == *FilesBefore; });
		Do([this]() { SetCamera(EReplayCam::Orbit); SetSpeedIndex(4); Seek(FMath::Max(StartT, CrashT - 0.5f)); bPlaying = true; });
		Wait(1.2f);
		Shot(TEXT("viewer_orbit"));
		Until(TEXT("plays to the end"), 90.0f, [this]() { return PlayT >= EndT - 1.0e-3f; });
		Wait(0.3f);
		Check(TEXT("stops at the end"), [this]() { return !bPlaying && PlayT >= EndT - 1.0e-3f; });
		Shot(TEXT("load_end"));
		Tap(PadB);
		Until(TEXT("B goes back to the REPLAYS list"), 10.0f, [this]() { return Mode->Phase == ETotalledPhase::Menu && Mode->Hud->Replays.bOpen; });
		Check(TEXT("back on the list, on the same replay"), [this]() { return Mode->Hud->Replays.bOpen && Mode->Hud->Replays.Selected == 0 && !bOpen; });
		Wait(0.5f);
		Shot(TEXT("back_to_list"));
		Tap(PadX);
		Check(TEXT("X asks to delete, with CANCEL selected"), [this]() { return Mode->Hud->Replays.bConfirm && Mode->Hud->Replays.Choice == 0; });
		Shot(TEXT("delete_confirm"));
		Tap(PadB);
		Check(TEXT("B cancels the delete and keeps the file"), [this, FilesBefore]() { return !Mode->Hud->Replays.bConfirm && FileTestCountFiles() == *FilesBefore; });
		Tap(PadB);
		Check(TEXT("B closes the list"), [this]() { return !Mode->Hud->Replays.bOpen && Mode->Phase == ETotalledPhase::Menu; });
		Finish(TEXT("load"));
		return;
	}

	if (FileTestMode == 3)
	{
		UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: list test, replays read from %s"), *TotalledReplayFile::Folder());
		Until(TEXT("the main menu appears"), 60.0f, InMenu);
		Wait(0.5f);
		Do([this]() { Mode->Hud->bGamepad = false; });
		Tap(EKeys::R);
		Check(TEXT("R opens the REPLAYS screen"), [this]() { return Mode->Hud->Replays.bOpen; });
		Wait(0.5f);
		Shot(TEXT("list_open"));
		// Try every entry in turn, top to bottom. Built once the list is known.
		FileTestSteps.Add([this, Tap, Shot, Until, Check, Wait, Do](float)
		{
			const int32 Rows = Mode->Hud->Replays.Rows.Num();
			UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: the list has %d entries"), Rows);
			for (int32 i = 0; i < Rows; ++i)
			{
				const FHudReplayRow& R = Mode->Hud->Replays.Rows[i];
				UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest:   row %d: %s %s %s %s state=%d"), i, *R.Level, *R.Score, *R.Date, *R.Length, R.State);
			}
			if (Rows == 0)
			{
				return true;
			}
			// New steps are appended, then moved to just after this one.
			const int32 OldNum = FileTestSteps.Num();
			TSharedRef<TArray<int32>> Refused = MakeShared<TArray<int32>>();
			for (int32 i = 0; i < Rows; ++i)
			{
				const int32 State = Mode->Hud->Replays.Rows[i].State;
				Check(FString::Printf(TEXT("row %d is selected"), i), [this, i]() { return Mode->Hud->Replays.Selected == i; });
				Tap(EKeys::Enter);
				if (State == 0)
				{
					// A good header over a damaged body only shows when the whole file is read: then it is refused and marked.
					Until(FString::Printf(TEXT("row %d opens or is refused"), i), 60.0f, [this]()
					{
						return (bOpen && bFromFile) || (Mode->Hud->Replays.bOpen && Mode->ReplaysFlow.PendingWatch == INDEX_NONE && !Mode->Hud->Replays.bLoading && Mode->Hud->Replays.bMessageBad && !Mode->Hud->Replays.Message.IsEmpty());
					});
					FileTestSteps.Add([this, i, Shot, Wait, Tap, Until, Check, Refused](float)
					{
						// Decided now, so its own steps go in just after this one.
						const int32 Here = FileTestSteps.Num();
						if (bOpen && bFromFile)
						{
							Wait(1.5f);
							Shot(FString::Printf(TEXT("list_watch_%d"), i));
							Check(FString::Printf(TEXT("row %d plays"), i), [this]() { return bOpen && bFromFile && Mode->Phase == ETotalledPhase::Replay; });
							Tap(EKeys::Escape);
							Until(FString::Printf(TEXT("row %d returns to the list"), i), 10.0f, [this]() { return Mode->Phase == ETotalledPhase::Menu && Mode->Hud->Replays.bOpen; });
						}
						else
						{
							UE_LOG(LogTotalled, Display, TEXT("ReplayFileTest: row %d was refused when opened: %s"), i, *Mode->Hud->Replays.Message);
							Refused->Add(i);
							Check(FString::Printf(TEXT("row %d, damaged past its header, is refused and now listed as unreadable"), i),
								[this, i]() { return !bOpen && Mode->Phase == ETotalledPhase::Menu && Mode->Hud->Replays.Rows.IsValidIndex(i) && Mode->Hud->Replays.Rows[i].State == 2; });
							Wait(0.3f);
							Shot(FString::Printf(TEXT("list_refused_%d"), i));
						}
						TArray<TFunction<bool(float)>> Fresh;
						for (int32 j = Here; j < FileTestSteps.Num(); ++j)
						{
							Fresh.Add(MoveTemp(FileTestSteps[j]));
						}
						FileTestSteps.SetNum(Here);
						FileTestSteps.Insert(MoveTemp(Fresh), FileTestStep + 1);
						return true;
					});
				}
				else
				{
					Wait(0.5f);
					Check(FString::Printf(TEXT("row %d (%s) is refused with a message, still on the menu"), i, State == 1 ? TEXT("old version") : TEXT("unreadable")),
						[this]() { return !bOpen && Mode->Phase == ETotalledPhase::Menu && Mode->Hud->Replays.bOpen && Mode->Hud->Replays.bMessageBad && !Mode->Hud->Replays.Message.IsEmpty(); });
					Shot(FString::Printf(TEXT("list_refused_%d"), i));
				}
				Tap(EKeys::Down);
			}
			Check(TEXT("files found damaged when watched are still listed as unreadable after the list is read again"), [this, Refused]()
			{
				for (int32 i : *Refused)
				{
					if (!Mode->Hud->Replays.Rows.IsValidIndex(i) || Mode->Hud->Replays.Rows[i].State != 2)
					{
						return false;
					}
				}
				return true;
			});
			// Delete the last entry: up from the top wraps to it.
			TSharedRef<int32> Before = MakeShared<int32>(0);
			Do([this, Before]() { *Before = FileTestCountFiles(); });
			Wait(0.3f);
			Tap(EKeys::Up);
			Shot(TEXT("list_scrolled"));
			Tap(EKeys::Delete);
			Check(TEXT("DEL asks first, CANCEL selected"), [this]() { return Mode->Hud->Replays.bConfirm && Mode->Hud->Replays.Choice == 0; });
			Tap(EKeys::Right);
			Check(TEXT("right selects DELETE"), [this]() { return Mode->Hud->Replays.Choice == 1; });
			Shot(TEXT("list_delete_confirm"));
			Tap(EKeys::Enter);
			Check(TEXT("DELETE removes one file and one row"), [this, Before, Rows]() { return FileTestCountFiles() == *Before - 1 && Mode->Hud->Replays.Rows.Num() == Rows - 1; });
			Shot(TEXT("list_after_delete"));
			TArray<TFunction<bool(float)>> Fresh;
			for (int32 i = OldNum; i < FileTestSteps.Num(); ++i)
			{
				Fresh.Add(MoveTemp(FileTestSteps[i]));
			}
			FileTestSteps.SetNum(OldNum);
			FileTestSteps.Insert(MoveTemp(Fresh), FileTestStep + 1);
			return true;
		});
		Tap(EKeys::Escape);
		Check(TEXT("ESC closes the list"), [this]() { return !Mode->Hud->Replays.bOpen; });
		Finish(TEXT("list"));
		return;
	}
}
