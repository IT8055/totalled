// The options screen: a sub-screen of the main menu with GRAPHICS, AUDIO, GAMEPLAY and CONTROLS pages.
// It reads its own keys with its own edge detection, so the menu underneath never sees them, and menu
// navigation here is fixed (D-pad, left stick, arrows, A / Enter, B / Escape) so nobody can lock themselves out.

#include "Game/TotalledGameMode.h"
#include "Game/TotalledAudio.h"
#include "Game/TotalledGameInstance.h"
#include "Game/TotalledSave.h"
#include "Game/TotalledSettings.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Totalled.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"

namespace
{
	/**
	 * Loudness (RMS, 0..1) of a WAV the test recorded. The engine writes no file at all for a take that was pure silence,
	 * so a missing file counts as 0. Returns -1 for a file it cannot read.
	 */
	float WavRms(const FString& Path)
	{
		TArray<uint8> Bytes;
		if (!IFileManager::Get().FileExists(*Path))
		{
			return 0.0f;
		}
		if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 44)
		{
			return -1.0f;
		}
		auto U16 = [&Bytes](int32 At) { return (int32)Bytes[At] | ((int32)Bytes[At + 1] << 8); };
		auto U32 = [&Bytes](int32 At) { return (uint32)Bytes[At] | ((uint32)Bytes[At + 1] << 8) | ((uint32)Bytes[At + 2] << 16) | ((uint32)Bytes[At + 3] << 24); };
		int32 Format = 0;
		int32 Bits = 0;
		int32 At = 12;
		while (At + 8 <= Bytes.Num())
		{
			const uint32 Size = U32(At + 4);
			if (FMemory::Memcmp(&Bytes[At], "fmt ", 4) == 0 && At + 24 <= Bytes.Num())
			{
				Format = U16(At + 8);
				Bits = U16(At + 22);
			}
			else if (FMemory::Memcmp(&Bytes[At], "data", 4) == 0)
			{
				const int32 Start = At + 8;
				const int32 End = FMath::Min<int64>(Bytes.Num(), (int64)Start + Size);
				const int32 Step = Bits / 8;
				if (Step <= 0)
				{
					return -1.0f;
				}
				double Sum = 0.0;
				int64 Count = 0;
				for (int32 i = Start; i + Step <= End; i += Step)
				{
					double V = 0.0;
					if (Format == 3 && Bits == 32)
					{
						float F;
						FMemory::Memcpy(&F, &Bytes[i], 4);
						V = F;
					}
					else if (Bits == 16)
					{
						V = (int16)U16(i) / 32768.0;
					}
					else if (Bits == 32)
					{
						V = (int32)U32(i) / 2147483648.0;
					}
					Sum += V * V;
					++Count;
				}
				return Count > 0 ? (float)FMath::Sqrt(Sum / Count) : 0.0f;
			}
			At += 8 + Size + (Size & 1);
		}
		return -1.0f;
	}

	/** MD5 of a file of the test profile, or "missing". */
	FString ProfileFileHash(const TCHAR* Name)
	{
		const FString Path = TotalledSave::PathFor(Name);
		return IFileManager::Get().FileExists(*Path) ? LexToString(FMD5Hash::HashFile(*Path)) : FString(TEXT("missing"));
	}

	/** Every entry of every listed level's table, as one line, to compare tables before and after. */
	FString TablesSnapshot(const FTotalledHighScores& Scores, const TArray<FHighScoreLevel>& Levels)
	{
		FString Out;
		for (const FHighScoreLevel& Lv : Levels)
		{
			Out += Lv.Id + TEXT(":");
			for (const FHighScoreEntry& Entry : Scores.Table(Lv.Id))
			{
				Out += FString::Printf(TEXT("%s/%lld/%s/%d%d;"), *Entry.Initials, Entry.Score, *Entry.Vehicle.ToString(), Entry.bHouse ? 1 : 0, Entry.bImported ? 1 : 0);
			}
			Out += TEXT("|");
		}
		return Out;
	}

	/** Every session entry of every listed level, with the start time, as one line. */
	FString SessionSnapshot(const FTotalledHighScores& Scores, const TArray<FHighScoreLevel>& Levels)
	{
		FString Out = FString::Printf(TEXT("start %lld "), Scores.SessionStart());
		for (const FHighScoreLevel& Lv : Levels)
		{
			Out += Lv.Id + TEXT(":");
			for (const FHighScoreEntry& Entry : Scores.SessionTable(Lv.Id))
			{
				Out += FString::Printf(TEXT("%s/%lld/%s/%lld;"), *Entry.Initials, Entry.Score, *Entry.Vehicle.ToString(), Entry.Stamp);
			}
			Out += TEXT("|");
		}
		return Out;
	}

	/** True if every listed level holds ten house entries, no player entry, and the same scores a brand-new profile gets for its current targets. */
	bool TablesAreHouseOnly(const FTotalledHighScores& Scores, const TArray<FHighScoreLevel>& Levels, FString& Why)
	{
		if (Levels.IsEmpty())
		{
			Why = TEXT("no levels");
			return false;
		}
		for (const FHighScoreLevel& Lv : Levels)
		{
			FTotalledHighScores Fresh;
			Fresh.EnsureLevel(Lv.Id, Lv.Targets, 0);
			const TArray<FHighScoreEntry>& Have = Scores.Table(Lv.Id);
			const TArray<FHighScoreEntry>& Want = Fresh.Table(Lv.Id);
			if (Have.Num() != FTotalledHighScores::MaxEntries || Want.Num() != Have.Num())
			{
				Why = FString::Printf(TEXT("%s has %d entries"), *Lv.Id, Have.Num());
				return false;
			}
			for (int32 Index = 0; Index < Have.Num(); ++Index)
			{
				if (!Have[Index].bHouse || Have[Index].bImported || Have[Index].Initials != Want[Index].Initials || Have[Index].Score != Want[Index].Score || Have[Index].Vehicle != Want[Index].Vehicle)
				{
					Why = FString::Printf(TEXT("%s entry %d is %s %lld"), *Lv.Id, Index + 1, *Have[Index].Initials, Have[Index].Score);
					return false;
				}
			}
		}
		return true;
	}

	enum class EOptRow : uint8
	{
		DisplayMode,
		Resolution,
		ApplyDisplay,
		VSync,
		FrameLimit,
		ResScale,
		Preset,
		Shadows,
		Effects,
		PostProcess,
		AntiAliasing,
		Debris,
		ResetGraphics,
		Master,
		Music,
		SoundEffects,
		ResetAudio,
		Units,
		Vibration,
		Shake,
		Steering,
		DeadZone,
		InvertY,
		ResetGameplay,
		HeaderDriving,
		HeaderReplay,
		Binding,
		ResetControls,
		NewSession,
		MusicStyle,
		SoundStyle
	};

	enum EOptPage : int32
	{
		PageGraphics,
		PageAudio,
		PageGameplay,
		PageControls,
		PageCount
	};

	const TCHAR* PageNames[] = { TEXT("GRAPHICS"), TEXT("AUDIO"), TEXT("GAMEPLAY"), TEXT("CONTROLS") };
	const TCHAR* WindowModeNames[] = { TEXT("WINDOWED"), TEXT("BORDERLESS"), TEXT("FULL SCREEN") };
	const TCHAR* ShakeNames[] = { TEXT("OFF"), TEXT("LOW"), TEXT("FULL") };
	const TCHAR* DebrisNames[] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH") };
	const TCHAR* SteeringNames[] = { TEXT("VERY GENTLE"), TEXT("GENTLE"), TEXT("STANDARD"), TEXT("QUICK"), TEXT("VERY QUICK") };

	constexpr float ListenSeconds = 5.0f;
	constexpr float ConfirmSeconds = 10.0f;

	/** The options screen's own navigation keys. Fixed, never rebindable. */
	const TArray<FKey>& NavKeys()
	{
		static const TArray<FKey> Keys = {
			EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
			EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Top,
			EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_Special_Right,
			EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::W, EKeys::A, EKeys::S, EKeys::D,
			EKeys::Enter, EKeys::SpaceBar, EKeys::Escape, EKeys::Q, EKeys::E, EKeys::O,
		};
		return Keys;
	}

	FString StepName(int32 Index, const TCHAR* const* Names, int32 Count)
	{
		return Names[FMath::Clamp(Index, 0, Count - 1)];
	}

	int32 PageFromName(const FString& Name)
	{
		for (int32 i = 0; i < PageCount; ++i)
		{
			if (Name.Equals(PageNames[i], ESearchCase::IgnoreCase))
			{
				return i;
			}
		}
		return FMath::Clamp(FCString::Atoi(*Name), 0, PageCount - 1);
	}
}

struct ATotalledGameMode::FOptionsRuntime
{
	struct FRowDef
	{
		EOptRow Kind = EOptRow::Binding;
		ETotalledAction Action = ETotalledAction::Count;
	};
	TArray<FRowDef> Rows;

	// The display rows only change these; APPLY tries them, and KEEP THESE SETTINGS? makes them stick.
	int32 PendingMode = 0;
	FIntPoint PendingRes = FIntPoint(1920, 1080);
	TArray<FIntPoint> ResList;
	int32 RevertMode = 0;
	FIntPoint RevertRes = FIntPoint(1920, 1080);

	// Own edge detection for the navigation keys, updated every frame in every phase so a key held from elsewhere never counts as a press.
	TMap<FKey, bool> Prev;
	TSet<FKey> Edges;
	bool bLatchX = false;
	bool bLatchY = false;
	int32 FlickX = 0;
	int32 FlickY = 0;
	/** Up / down held: repeats after a moment, for the long controls list. */
	int32 HoldDir = 0;
	float HoldTime = 0.0f;
	float RepeatTimer = 0.0f;

	/** Keys already down when listening began: they have to be let go and pressed again to count. */
	TSet<FKey> HeldAtListen;
	ETotalledAction ListenAction = ETotalledAction::Count;
	/** -TotalledOptionsListen: keeps listening for a screenshot instead of giving up. */
	bool bFreezeListen = false;
	bool bDirty = false;
	/** The column the player picked. Steering rows show the keyboard cell, and the cursor goes back to this one after them. */
	int32 WantColumn = 0;

	// Self-test
	bool bTest = false;
	bool bMuteInput = false;
	bool bTestStarted = false;
	struct FTestStep
	{
		int32 Frames = 2;
		float Seconds = 0.0f;
		TFunction<bool()> Run;
	};
	TArray<FTestStep> Steps;
	int32 StepIndex = 0;
	int32 WaitFrames = 0;
	float WaitSeconds = 0.0f;
	int32 Passes = 0;
	int32 Fails = 0;
	FKey TapKey;
	int32 TapStage = 0;
	int32 TapFrames = 0;
	FString TestShotDir;
	FTotalledSettings Backup;
	TArray<FKey> InjectedDown;

	bool Edge(const FKey& Key) const { return Edges.Contains(Key); }
};

// ---------------------------------------------------------------------------------------------
// Start-up

void ATotalledGameMode::StartOptions()
{
	Opt = MakeShared<FOptionsRuntime>();
	FTotalledSettings& S = FTotalledSettings::Get();
	if (S.bFromFile)
	{
		UE_LOG(LogTotalled, Display, TEXT("Settings: loaded %s: %s"), *FTotalledSettings::FilePath(), *S.Describe());
		TotalledSettingsApply::Graphics(S);
		TotalledSettingsApply::Display(S);
		TotalledSettingsApply::World(S, GetWorld());
	}
	else
	{
		// The display rows start from whatever the game was launched at, so saving a volume change does not move the window.
		TotalledSettingsApply::CurrentDisplay(S.WindowMode, S.Resolution);
		UE_LOG(LogTotalled, Display, TEXT("Settings: no settings file at %s, nothing applied. Engine as launched: %s"), *FTotalledSettings::FilePath(), *TotalledSettingsApply::EngineState());
	}
	for (const TCHAR* Name : PageNames)
	{
		Hud->Options.Pages.Add(Name);
	}
	RefreshInputLabels();

	// Test hooks: open the screen on a page and row, listening or asking to keep the display, for screenshots.
	const TCHAR* Cmd = FCommandLine::Get();
	Opt->bTest = FParse::Param(Cmd, TEXT("TotalledOptionsTest"));
	FParse::Value(Cmd, TEXT("TotalledOptionsTestShots="), Opt->TestShotDir);
	if (FParse::Param(Cmd, TEXT("TotalledOptionsKeyboard")))
	{
		// Keyboard prompts until a controller is touched (the menu's prompt row too).
		Hud->bGamepad = false;
	}
	if (FParse::Param(Cmd, TEXT("TotalledOptions")) && Phase == ETotalledPhase::Menu)
	{
		SetOptionsOpen(true);
		FString PageName;
		if (FParse::Value(Cmd, TEXT("TotalledOptionsPage="), PageName))
		{
			SetOptionsPage(PageFromName(PageName));
		}
		int32 Row = -1;
		if (FParse::Value(Cmd, TEXT("TotalledOptionsRow="), Row))
		{
			Hud->Options.Row = FMath::Clamp(Row, 0, FMath::Max(0, Opt->Rows.Num() - 1));
			MoveOptionsCursor(0, 0);
		}
		int32 Column = 0;
		if (FParse::Value(Cmd, TEXT("TotalledOptionsColumn="), Column))
		{
			Hud->Options.Column = FMath::Clamp(Column, 0, 1);
			Opt->WantColumn = Hud->Options.Column;
			MoveOptionsCursor(0, 0);
		}
		if (FParse::Param(Cmd, TEXT("TotalledOptionsListen")))
		{
			Opt->bFreezeListen = true;
			PressOptionRow();
		}
		if (FParse::Param(Cmd, TEXT("TotalledOptionsConfirm")))
		{
			Opt->RevertMode = FTotalledSettings::Get().WindowMode;
			Opt->RevertRes = FTotalledSettings::Get().Resolution;
			Hud->Options.bConfirm = true;
			Hud->Options.ConfirmLeft = 7.4f;
		}
		if (FParse::Param(Cmd, TEXT("TotalledOptionsSessionConfirm")))
		{
			// For screenshots: the START A NEW SESSION? step, on NEW SESSION with -TotalledOptionsSessionStart.
			Hud->Options.bSessionConfirm = true;
			Hud->Options.SessionChoice = FParse::Param(Cmd, TEXT("TotalledOptionsSessionStart")) ? 1 : 0;
		}
		FString Toast;
		int32 Nudge = 0;
		if (FParse::Value(Cmd, TEXT("TotalledOptionsNudge="), Nudge))
		{
			// For screenshots: the selected row stepped as if right (or left, negative) were pressed that many times.
			for (int32 i = 0; i < FMath::Abs(Nudge); ++i)
			{
				ChangeOptionValue(Nudge > 0 ? 1 : -1);
			}
		}
		if (FParse::Value(Cmd, TEXT("TotalledOptionsToast="), Toast))
		{
			OptionsToast(Toast.Replace(TEXT("_"), TEXT(" ")).ToUpper(), false);
		}
		BuildOptionsRows();
	}
}

void ATotalledGameMode::RefreshInputLabels()
{
	const FTotalledSettings& S = FTotalledSettings::Get();
	FHudOptionsState& H = Hud->Options;
	H.PadLabels.SetNum(TotalledInput::NumActions);
	H.KeyLabels.SetNum(TotalledInput::NumActions);
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		const TotalledInput::FActionInfo& Info = TotalledInput::Info((ETotalledAction)i);
		H.PadLabels[i] = Info.PadFixed ? FString(Info.PadFixed) : TotalledInput::KeyLabel(S.Bindings.Pad[i]);
		H.KeyLabels[i] = TotalledInput::KeyLabel(S.Bindings.Keys[i]);
	}
	H.bKmh = S.bKmh;
}

// ---------------------------------------------------------------------------------------------
// Frame

void ATotalledGameMode::TickOptions(float Dt)
{
	if (!Opt.IsValid())
	{
		return;
	}
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;

	// Edges for the navigation keys, every frame and in every phase.
	O.Edges.Reset();
	for (const FKey& Key : NavKeys())
	{
		const bool bNow = Down(Key);
		bool& bWas = O.Prev.FindOrAdd(Key);
		if (bNow && !bWas)
		{
			O.Edges.Add(Key);
		}
		bWas = bNow;
	}
	const float LX = TotalledInput::DeadZone(Axis(EKeys::Gamepad_LeftX));
	const float LY = TotalledInput::DeadZone(Axis(EKeys::Gamepad_LeftY));
	O.FlickX = 0;
	O.FlickY = 0;
	if (FMath::Abs(LX) > 0.6f)
	{
		O.FlickX = O.bLatchX ? 0 : (LX > 0.0f ? 1 : -1);
		O.bLatchX = true;
	}
	else if (FMath::Abs(LX) < 0.3f)
	{
		O.bLatchX = false;
	}
	if (FMath::Abs(LY) > 0.6f)
	{
		O.FlickY = O.bLatchY ? 0 : (LY > 0.0f ? -1 : 1);
		O.bLatchY = true;
	}
	else if (FMath::Abs(LY) < 0.3f)
	{
		O.bLatchY = false;
	}

	H.OpenAge += Dt;
	H.MoveAge += Dt;
	H.PageAge += Dt;
	H.ToastAge += Dt;

	if (O.bTest)
	{
		TickOptionsTest(Dt);
	}

	auto HoldMenu = [this]()
	{
		// The menu underneath must not move, start or quit while the options are up.
		In.bLeft = In.bRight = In.bVehPrev = In.bVehNext = In.bConfirm = In.bBack = In.bNext = false;
	};

	if (!H.bOpen)
	{
		const bool bOpenPressed = O.Edge(EKeys::Gamepad_FaceButton_Top) || O.Edge(EKeys::O);
		// Not over the high score view, which has the screen to itself, nor the game menu (Start belongs to that now).
		if (Phase == ETotalledPhase::Menu && PhaseTime > 0.3f && bOpenPressed && !O.bMuteInput && !Hud->HighScores.Active() && !Hud->GameMenu.bOpen && !Hud->Replays.bOpen)
		{
			Hud->bGamepad = !O.Edge(EKeys::O);
			SetOptionsOpen(true);
			HoldMenu();
		}
		return;
	}
	if (Phase != ETotalledPhase::Menu && !bPauseOpen)
	{
		// Away from the main menu the options only exist inside the pause menu.
		SetOptionsOpen(false);
		return;
	}
	HoldMenu();
	if (O.bMuteInput)
	{
		return;
	}

	// Prompts follow the device last used.
	for (const FKey& Key : O.Edges)
	{
		Hud->bGamepad = Key.IsGamepadKey();
	}
	if (O.FlickX != 0 || O.FlickY != 0)
	{
		Hud->bGamepad = true;
	}

	if (H.bConfirm)
	{
		TickOptionsConfirm(Dt);
		return;
	}
	if (H.bSessionConfirm)
	{
		TickOptionsNewSession();
		return;
	}
	if (H.bListening)
	{
		TickOptionsListen(Dt);
		return;
	}

	if (O.Edge(EKeys::Gamepad_FaceButton_Right) || O.Edge(EKeys::Escape))
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_back"));
		}
		SetOptionsOpen(false);
		return;
	}
	if (O.Edge(EKeys::Gamepad_LeftShoulder) || O.Edge(EKeys::Q))
	{
		SetOptionsPage((H.Page + PageCount - 1) % PageCount);
		return;
	}
	if (O.Edge(EKeys::Gamepad_RightShoulder) || O.Edge(EKeys::E))
	{
		SetOptionsPage((H.Page + 1) % PageCount);
		return;
	}

	int32 RowStep = 0;
	if (O.Edge(EKeys::Gamepad_DPad_Up) || O.Edge(EKeys::Up) || O.Edge(EKeys::W) || O.FlickY < 0)
	{
		RowStep = -1;
	}
	else if (O.Edge(EKeys::Gamepad_DPad_Down) || O.Edge(EKeys::Down) || O.Edge(EKeys::S) || O.FlickY > 0)
	{
		RowStep = 1;
	}
	// Holding up or down runs through the list.
	const int32 HeldDir = (Down(EKeys::Gamepad_DPad_Up) || Down(EKeys::Up) || LY > 0.6f) ? -1 : ((Down(EKeys::Gamepad_DPad_Down) || Down(EKeys::Down) || LY < -0.6f) ? 1 : 0);
	if (HeldDir != 0 && HeldDir == O.HoldDir)
	{
		O.HoldTime += Dt;
		if (O.HoldTime > 0.4f)
		{
			O.RepeatTimer -= Dt;
			if (O.RepeatTimer <= 0.0f)
			{
				O.RepeatTimer = 0.09f;
				RowStep = HeldDir;
			}
		}
	}
	else
	{
		O.HoldDir = HeldDir;
		O.HoldTime = 0.0f;
		O.RepeatTimer = 0.0f;
	}

	int32 SideStep = 0;
	if (O.Edge(EKeys::Gamepad_DPad_Left) || O.Edge(EKeys::Left) || O.Edge(EKeys::A) || O.FlickX < 0)
	{
		SideStep = -1;
	}
	else if (O.Edge(EKeys::Gamepad_DPad_Right) || O.Edge(EKeys::Right) || O.Edge(EKeys::D) || O.FlickX > 0)
	{
		SideStep = 1;
	}

	if (RowStep != 0)
	{
		MoveOptionsCursor(RowStep, 0);
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_move"), 0.6f);
		}
	}
	else if (SideStep != 0 && O.Rows.IsValidIndex(H.Row))
	{
		if (O.Rows[H.Row].Kind == EOptRow::Binding)
		{
			MoveOptionsCursor(0, SideStep);
		}
		else if (O.Rows[H.Row].Kind != EOptRow::ApplyDisplay && O.Rows[H.Row].Kind != EOptRow::ResetGraphics && O.Rows[H.Row].Kind != EOptRow::ResetAudio
			&& O.Rows[H.Row].Kind != EOptRow::ResetGameplay && O.Rows[H.Row].Kind != EOptRow::ResetControls && O.Rows[H.Row].Kind != EOptRow::NewSession)
		{
			ChangeOptionValue(SideStep);
		}
	}
	else if (O.Edge(EKeys::Gamepad_FaceButton_Bottom) || O.Edge(EKeys::Enter) || O.Edge(EKeys::SpaceBar))
	{
		PressOptionRow();
	}
}

void ATotalledGameMode::SetOptionsOpen(bool bOpen)
{
	FHudOptionsState& H = Hud->Options;
	FOptionsRuntime& O = *Opt;
	if (bOpen == H.bOpen)
	{
		return;
	}
	H.bOpen = bOpen;
	H.OpenAge = 0.0f;
	H.bListening = false;
	H.bConfirm = false;
	H.bSessionConfirm = false;
	H.ToastAge = 10.0f;
	const FTotalledSettings& S = FTotalledSettings::Get();
	if (bOpen)
	{
		O.PendingMode = S.WindowMode;
		O.PendingRes = S.Resolution;
		O.ResList = TotalledSettingsApply::Resolutions();
		if (!O.ResList.Contains(O.PendingRes))
		{
			O.ResList.Add(O.PendingRes);
		}
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_select"));
		}
		SetOptionsPage(H.Page);
		UE_LOG(LogTotalled, Display, TEXT("Options: opened"));
	}
	else
	{
		if (O.bDirty)
		{
			O.bDirty = false;
			FTotalledSettings::Get().Save();
		}
		UE_LOG(LogTotalled, Display, TEXT("Options: closed, %s"), *FTotalledSettings::Get().Describe());
	}
}

void ATotalledGameMode::SetOptionsPage(int32 Page)
{
	FHudOptionsState& H = Hud->Options;
	const bool bChanged = Page != H.Page;
	H.Page = FMath::Clamp(Page, 0, PageCount - 1);
	H.PageAge = 0.0f;
	H.Row = 0;
	H.Scroll = 0;
	H.Column = Hud->bGamepad ? 0 : 1;
	Opt->WantColumn = H.Column;
	// Unapplied display choices are dropped when the page is left: only APPLY changes the window.
	Opt->PendingMode = FTotalledSettings::Get().WindowMode;
	Opt->PendingRes = FTotalledSettings::Get().Resolution;
	BuildOptionsRows();
	MoveOptionsCursor(0, 0);
	if (bChanged)
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_move"));
		}
	}
}

void ATotalledGameMode::OptionsToast(const FString& Text, bool bWarn)
{
	Hud->Options.Toast = Text;
	Hud->Options.ToastAge = 0.0f;
	Hud->Options.bToastWarn = bWarn;
	UE_LOG(LogTotalled, Display, TEXT("Options: %s"), *Text);
}

// ---------------------------------------------------------------------------------------------
// Rows

void ATotalledGameMode::BuildOptionsRows()
{
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;
	const FTotalledSettings& S = FTotalledSettings::Get();
	O.Rows.Reset();
	H.Rows.Reset();

	auto Add = [&](EOptRow Kind, const TCHAR* Label, const FString& Value, float Fill = -1.0f) -> FHudOptionsRow&
	{
		O.Rows.Add({ Kind, ETotalledAction::Count });
		FHudOptionsRow& R = H.Rows.AddDefaulted_GetRef();
		R.Kind = FHudOptionsRow::EKind::Value;
		R.Label = Label;
		R.Value = Value;
		R.Fill = Fill;
		return R;
	};
	auto AddButton = [&](EOptRow Kind, const TCHAR* Label, const FString& Value) -> FHudOptionsRow&
	{
		FHudOptionsRow& R = Add(Kind, Label, Value);
		R.Kind = FHudOptionsRow::EKind::Button;
		return R;
	};
	const TArray<FString>& Levels = FTotalledSettings::LevelNames();

	switch (H.Page)
	{
	case PageGraphics:
	{
		Add(EOptRow::DisplayMode, TEXT("DISPLAY MODE"), StepName(O.PendingMode, WindowModeNames, 3)).bPending = O.PendingMode != S.WindowMode;
		{
			const bool bDesktop = O.PendingMode == 1;
			FHudOptionsRow& R = Add(EOptRow::Resolution, TEXT("RESOLUTION"), bDesktop ? FString(TEXT("DESKTOP")) : FString::Printf(TEXT("%d x %d"), O.PendingRes.X, O.PendingRes.Y));
			R.bDisabled = bDesktop;
			R.bPending = !bDesktop && O.PendingRes != S.Resolution;
		}
		{
			const bool bPending = O.PendingMode != S.WindowMode || (O.PendingMode != 1 && O.PendingRes != S.Resolution);
			FHudOptionsRow& R = AddButton(EOptRow::ApplyDisplay, TEXT("APPLY DISPLAY"), bPending ? TEXT("APPLY") : TEXT("NO CHANGES"));
			R.bDisabled = !bPending;
		}
		Add(EOptRow::VSync, TEXT("V-SYNC"), S.bVSync ? TEXT("ON") : TEXT("OFF"));
		Add(EOptRow::FrameLimit, TEXT("FRAME RATE LIMIT"), S.FrameLimit > 0 ? FString::Printf(TEXT("%d FPS"), S.FrameLimit) : FString(TEXT("UNLIMITED")));
		Add(EOptRow::ResScale, TEXT("RESOLUTION SCALE"), FString::Printf(TEXT("%d%%"), S.ResolutionScale), (S.ResolutionScale - 50) / 50.0f);
		Add(EOptRow::Preset, TEXT("QUALITY PRESET"), Levels[FMath::Clamp(S.Preset, 0, 4)]);
		Add(EOptRow::Shadows, TEXT("SHADOWS"), Levels[FMath::Clamp(S.Shadows, 0, 3)]);
		Add(EOptRow::Effects, TEXT("EFFECTS"), Levels[FMath::Clamp(S.Effects, 0, 3)]);
		Add(EOptRow::PostProcess, TEXT("POST-PROCESSING"), Levels[FMath::Clamp(S.PostProcess, 0, 3)]);
		Add(EOptRow::AntiAliasing, TEXT("ANTI-ALIASING"), Levels[FMath::Clamp(S.AntiAliasing, 0, 3)]);
		Add(EOptRow::Debris, TEXT("DEBRIS DETAIL"), StepName(S.Debris, DebrisNames, 3));
		AddButton(EOptRow::ResetGraphics, TEXT("RESET TO DEFAULTS"), TEXT("RESET"));
		break;
	}
	case PageAudio:
		Add(EOptRow::Master, TEXT("MASTER VOLUME"), FString::FromInt(S.MasterVolume), S.MasterVolume / 100.0f);
		Add(EOptRow::Music, TEXT("MUSIC VOLUME"), FString::FromInt(S.MusicVolume), S.MusicVolume / 100.0f);
		Add(EOptRow::SoundEffects, TEXT("EFFECTS VOLUME"), FString::FromInt(S.EffectsVolume), S.EffectsVolume / 100.0f);
		Add(EOptRow::MusicStyle, TEXT("MUSIC"), FTotalledSettings::MusicStyleName(S.MusicStyle));
		Add(EOptRow::SoundStyle, TEXT("SOUND EFFECTS"), FTotalledSettings::SoundStyleName(S.SoundStyle));
		AddButton(EOptRow::ResetAudio, TEXT("RESET TO DEFAULTS"), TEXT("RESET"));
		break;
	case PageGameplay:
		Add(EOptRow::Units, TEXT("SPEED UNITS"), S.bKmh ? TEXT("KM/H") : TEXT("MPH"));
		Add(EOptRow::Vibration, TEXT("CONTROLLER VIBRATION"), S.bVibration ? TEXT("ON") : TEXT("OFF"));
		Add(EOptRow::Shake, TEXT("CAMERA SHAKE"), StepName(S.CameraShake, ShakeNames, 3));
		Add(EOptRow::Steering, TEXT("STEERING SENSITIVITY"), StepName(S.Steering, SteeringNames, 5), S.Steering / 4.0f);
		Add(EOptRow::DeadZone, TEXT("STICK DEAD ZONE"), FString::Printf(TEXT("%d%%"), S.DeadZone), (S.DeadZone - 10) / 20.0f);
		Add(EOptRow::InvertY, TEXT("INVERT REPLAY CAMERA Y"), S.bInvertReplayLookY ? TEXT("ON") : TEXT("OFF"));
		AddButton(EOptRow::ResetGameplay, TEXT("RESET TO DEFAULTS"), TEXT("RESET"));
		AddButton(EOptRow::NewSession, TEXT("NEW SESSION"), TEXT("START"));
		break;
	case PageControls:
	default:
	{
		auto AddHeader = [&](EOptRow Kind, const TCHAR* Label)
		{
			Add(Kind, Label, FString()).Kind = FHudOptionsRow::EKind::Header;
		};
		auto AddBinding = [&](ETotalledAction Action)
		{
			const TotalledInput::FActionInfo& Info = TotalledInput::Info(Action);
			O.Rows.Add({ EOptRow::Binding, Action });
			FHudOptionsRow& R = H.Rows.AddDefaulted_GetRef();
			R.Kind = FHudOptionsRow::EKind::Binding;
			R.Label = Info.Label;
			R.PadKey = Info.PadFixed ? FString() : TotalledInput::KeyLabel(S.Bindings.Pad[(int32)Action]);
			R.PadFixed = Info.PadFixed ? Info.PadFixed : TEXT("");
			R.KeyboardKey = TotalledInput::KeyLabel(S.Bindings.Keys[(int32)Action]);
		};
		AddHeader(EOptRow::HeaderDriving, TEXT("DRIVING"));
		for (int32 i = (int32)ETotalledAction::Accelerate; i <= (int32)ETotalledAction::Quit; ++i)
		{
			AddBinding((ETotalledAction)i);
		}
		AddHeader(EOptRow::HeaderReplay, TEXT("ACTION REPLAY"));
		for (int32 i = (int32)ETotalledAction::ReplayPlay; i <= (int32)ETotalledAction::ReplayExit; ++i)
		{
			AddBinding((ETotalledAction)i);
		}
		AddButton(EOptRow::ResetControls, TEXT("RESET TO DEFAULTS"), TEXT("RESET"));
		break;
	}
	}

	// What the selected row does.
	H.Help.Reset();
	if (O.Rows.IsValidIndex(H.Row))
	{
		const FOptionsRuntime::FRowDef& R = O.Rows[H.Row];
		switch (R.Kind)
		{
		case EOptRow::DisplayMode: H.Help = TEXT("CHOOSE, THEN APPLY. BORDERLESS FILLS THE SCREEN AT YOUR DESKTOP RESOLUTION."); break;
		case EOptRow::Resolution: H.Help = TEXT("CHOOSE, THEN APPLY. THE WINDOW GOES BACK BY ITSELF UNLESS YOU KEEP IT."); break;
		case EOptRow::ApplyDisplay: H.Help = TEXT("TRY THE NEW DISPLAY SETTINGS. YOU HAVE 10 SECONDS TO KEEP THEM."); break;
		case EOptRow::VSync: H.Help = TEXT("STOPS TEARING. IT CAN ADD A LITTLE INPUT LAG."); break;
		case EOptRow::FrameLimit: H.Help = TEXT("CAPS THE FRAME RATE TO SAVE POWER AND HEAT."); break;
		case EOptRow::ResScale: H.Help = TEXT("DRAWS THE 3D VIEW SMALLER AND SCALES IT UP. THE HUD STAYS SHARP."); break;
		case EOptRow::Preset: H.Help = TEXT("SETS SHADOWS, EFFECTS, POST-PROCESSING AND ANTI-ALIASING IN ONE GO."); break;
		case EOptRow::Shadows: H.Help = TEXT("HOW SHARP SHADOWS ARE AND HOW FAR AWAY THEY ARE DRAWN."); break;
		case EOptRow::Effects: H.Help = TEXT("REFLECTIONS, SEE-THROUGH SURFACES AND MATERIAL DETAIL."); break;
		case EOptRow::PostProcess: H.Help = TEXT("AMBIENT OCCLUSION, BLOOM AND THE OTHER WHOLE-SCREEN EFFECTS."); break;
		case EOptRow::AntiAliasing: H.Help = TEXT("SMOOTHS JAGGED EDGES."); break;
		case EOptRow::Debris: H.Help = TEXT("HOW MANY CRUMBS, SPARKS AND PUFFS OF SMOKE A CRASH THROWS. THE CRASH ITSELF STAYS THE SAME."); break;
		case EOptRow::ResetGraphics: H.Help = TEXT("PUTS THIS PAGE BACK AS THE GAME CAME. THE DISPLAY ROWS STILL NEED APPLY."); break;
		case EOptRow::Master: H.Help = TEXT("EVERYTHING YOU HEAR."); break;
		case EOptRow::Music: H.Help = TEXT("THE SOUNDTRACK."); break;
		case EOptRow::SoundEffects: H.Help = TEXT("ENGINES, CRASHES, BLASTS AND THE MENU SOUNDS."); break;
		case EOptRow::MusicStyle: H.Help = TEXT("THREE SOUNDTRACKS TO CHOOSE FROM. THE MUSIC CHANGES AS YOU PICK."); break;
		case EOptRow::SoundStyle: H.Help = TEXT("THREE SETS OF SCORING, MENU AND ENGINE SOUNDS. CRASHES AND BLASTS STAY THE SAME."); break;
		case EOptRow::ResetAudio: H.Help = TEXT("VOLUMES BACK TO 100, AND THE FIRST MUSIC AND SOUND SET."); break;
		case EOptRow::Units: H.Help = TEXT("THE SPEEDO AND EVERY SPEED IN THE SCORING."); break;
		case EOptRow::Vibration: H.Help = TEXT("CONTROLLER RUMBLE ON CRASHES AND BLASTS."); break;
		case EOptRow::Shake: H.Help = TEXT("HOW HARD THE CAMERA SHAKES ON IMPACTS AND EXPLOSIONS."); break;
		case EOptRow::Steering: H.Help = TEXT("SHAPES THE STICK ROUND THE CENTRE. FULL STICK IS ALWAYS FULL LOCK."); break;
		case EOptRow::DeadZone: H.Help = TEXT("HOW FAR A STICK MOVES BEFORE IT COUNTS. RAISE IT IF A WORN STICK DRIFTS."); break;
		case EOptRow::InvertY: H.Help = TEXT("PUSH UP TO LOOK DOWN WITH THE REPLAY'S FREE CAMERAS."); break;
		case EOptRow::ResetGameplay: H.Help = TEXT("PUTS THIS PAGE BACK AS THE GAME CAME."); break;
		case EOptRow::ResetControls: H.Help = TEXT("EVERY BUTTON AND KEY BACK AS THE GAME CAME."); break;
		case EOptRow::NewSession: H.Help = TEXT("ASKS FIRST, THEN CLEARS THE SESSION BOARD FOR EVERY LEVEL. ALL-TIME SCORES ARE KEPT."); break;
		case EOptRow::Binding: H.Help = TotalledInput::Info(R.Action).Help; break;
		default: break;
		}
	}
}

void ATotalledGameMode::MoveOptionsCursor(int32 RowStep, int32 ColumnStep)
{
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;
	const int32 Num = H.Rows.Num();
	if (Num == 0)
	{
		return;
	}
	auto Selectable = [&](int32 i)
	{
		return H.Rows[i].Kind != FHudOptionsRow::EKind::Header && !H.Rows[i].bDisabled;
	};
	int32 Row = FMath::Clamp(H.Row, 0, Num - 1);
	const int32 Dir = RowStep < 0 ? -1 : 1;
	if (RowStep != 0)
	{
		Row = (Row + RowStep + Num) % Num;
	}
	for (int32 Guard = 0; Guard < Num && !Selectable(Row); ++Guard)
	{
		Row = (Row + Dir + Num) % Num;
	}
	if (Row != H.Row || RowStep != 0)
	{
		H.MoveAge = 0.0f;
	}
	H.Row = Row;

	// Steering has no controller cell to pick: the left stick is not rebindable.
	const bool bPadFixed = O.Rows.IsValidIndex(Row) && O.Rows[Row].Kind == EOptRow::Binding && TotalledInput::Info(O.Rows[Row].Action).PadFixed;
	if (ColumnStep != 0 && !bPadFixed)
	{
		const int32 Column = FMath::Clamp(H.Column + ColumnStep, 0, 1);
		if (Column != H.Column)
		{
			H.MoveAge = 0.0f;
			if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
			{
				Audio->Play2D(TEXT("ui_move"), 0.6f);
			}
		}
		O.WantColumn = Column;
	}
	H.Column = bPadFixed ? 1 : O.WantColumn;

	const int32 Visible = H.Page == PageControls ? OptionsVisibleBindingRows : OptionsVisibleRows;
	int32 Top = H.Row;
	// Keep the heading above the first row of a section in view.
	if (Top > 0 && H.Rows[Top - 1].Kind == FHudOptionsRow::EKind::Header)
	{
		--Top;
	}
	if (Top < H.Scroll)
	{
		H.Scroll = Top;
	}
	if (H.Row >= H.Scroll + Visible)
	{
		H.Scroll = H.Row - Visible + 1;
	}
	H.Scroll = FMath::Clamp(H.Scroll, 0, FMath::Max(0, Num - Visible));
	BuildOptionsRows();
}

void ATotalledGameMode::ChangeOptionValue(int32 Step)
{
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;
	if (!O.Rows.IsValidIndex(H.Row) || Step == 0)
	{
		return;
	}
	FTotalledSettings& S = FTotalledSettings::Get();
	const FTotalledSettings Before = S;
	const int32 PendingModeBefore = O.PendingMode;
	const FIntPoint PendingResBefore = O.PendingRes;
	auto Cycle = [](int32 V, int32 InStep, int32 N) { return ((V + InStep) % N + N) % N; };
	bool bGraphics = false;
	bool bWorld = false;

	switch (O.Rows[H.Row].Kind)
	{
	case EOptRow::DisplayMode:
		O.PendingMode = Cycle(O.PendingMode, Step, 3);
		break;
	case EOptRow::Resolution:
	{
		int32 Index = O.ResList.IndexOfByKey(O.PendingRes);
		Index = Index == INDEX_NONE ? 0 : FMath::Clamp(Index + Step, 0, O.ResList.Num() - 1);
		O.PendingRes = O.ResList.IsValidIndex(Index) ? O.ResList[Index] : O.PendingRes;
		break;
	}
	case EOptRow::VSync:
		S.bVSync = !S.bVSync;
		bGraphics = true;
		break;
	case EOptRow::FrameLimit:
	{
		const TArray<int32>& Limits = FTotalledSettings::FrameLimits();
		const int32 Index = FMath::Max(0, Limits.IndexOfByKey(S.FrameLimit));
		S.FrameLimit = Limits[Cycle(Index, Step, Limits.Num())];
		bGraphics = true;
		break;
	}
	case EOptRow::ResScale:
		S.ResolutionScale = FMath::Clamp(S.ResolutionScale + Step * 5, 50, 100);
		bGraphics = true;
		break;
	case EOptRow::Preset:
		S.SetPreset(Cycle(S.Preset == 4 ? S.PresetBase : S.Preset, Step, 4));
		bGraphics = true;
		break;
	case EOptRow::Shadows:
		S.Shadows = FMath::Clamp(S.Shadows + Step, 0, 3);
		S.UpdatePreset();
		bGraphics = true;
		break;
	case EOptRow::Effects:
		S.Effects = FMath::Clamp(S.Effects + Step, 0, 3);
		S.UpdatePreset();
		bGraphics = true;
		break;
	case EOptRow::PostProcess:
		S.PostProcess = FMath::Clamp(S.PostProcess + Step, 0, 3);
		S.UpdatePreset();
		bGraphics = true;
		break;
	case EOptRow::AntiAliasing:
		S.AntiAliasing = FMath::Clamp(S.AntiAliasing + Step, 0, 3);
		S.UpdatePreset();
		bGraphics = true;
		break;
	case EOptRow::Debris:
		S.Debris = FMath::Clamp(S.Debris + Step, 0, 2);
		bWorld = true;
		break;
	case EOptRow::Master:
		S.MasterVolume = FMath::Clamp(S.MasterVolume + Step * 10, 0, 100);
		bWorld = true;
		break;
	case EOptRow::Music:
		S.MusicVolume = FMath::Clamp(S.MusicVolume + Step * 10, 0, 100);
		bWorld = true;
		break;
	case EOptRow::SoundEffects:
		S.EffectsVolume = FMath::Clamp(S.EffectsVolume + Step * 10, 0, 100);
		bWorld = true;
		break;
	case EOptRow::MusicStyle:
		S.MusicStyle = (S.MusicStyle + (Step < 0 ? -1 : 1) + FTotalledSettings::NumAudioStyles) % FTotalledSettings::NumAudioStyles;
		bWorld = true;
		break;
	case EOptRow::SoundStyle:
		S.SoundStyle = (S.SoundStyle + (Step < 0 ? -1 : 1) + FTotalledSettings::NumAudioStyles) % FTotalledSettings::NumAudioStyles;
		bWorld = true;
		break;
	case EOptRow::Units:
		S.bKmh = !S.bKmh;
		break;
	case EOptRow::Vibration:
		S.bVibration = !S.bVibration;
		break;
	case EOptRow::Shake:
		S.CameraShake = FMath::Clamp(S.CameraShake + Step, 0, 2);
		break;
	case EOptRow::Steering:
		S.Steering = FMath::Clamp(S.Steering + Step, 0, 4);
		break;
	case EOptRow::DeadZone:
		S.DeadZone = FMath::Clamp(S.DeadZone + Step * 4, 10, 30);
		break;
	case EOptRow::InvertY:
		S.bInvertReplayLookY = !S.bInvertReplayLookY;
		break;
	default:
		return;
	}

	const bool bChanged = !S.SameAs(Before) || O.PendingMode != PendingModeBefore || O.PendingRes != PendingResBefore;
	if (!bChanged)
	{
		// At the end of its range: a dull knock instead of the usual click.
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_move"), 0.35f, 0.7f);
		}
		return;
	}
	O.bDirty = O.bDirty || !S.SameAs(Before);
	if (bGraphics)
	{
		TotalledSettingsApply::Graphics(S);
	}
	if (bWorld)
	{
		TotalledSettingsApply::World(S, GetWorld());
	}
	// Show what the setting does straight away.
	const EOptRow Kind = O.Rows[H.Row].Kind;
	if (Kind == EOptRow::SoundStyle)
	{
		// A taste of the set just picked.
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("tally_item_big"));
		}
	}
	if (Kind == EOptRow::Vibration && S.bVibration)
	{
		Rumble(0.6f, 0.25f);
	}
	if (Kind == EOptRow::Shake)
	{
		Shake = 0.9f;
	}
	RefreshInputLabels();
	BuildOptionsRows();
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		Audio->Play2D(TEXT("ui_move"));
	}
}

void ATotalledGameMode::PressOptionRow()
{
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;
	if (!O.Rows.IsValidIndex(H.Row))
	{
		return;
	}
	FTotalledSettings& S = FTotalledSettings::Get();
	UTotalledAudio* Audio = UTotalledAudio::Get(this);
	const FOptionsRuntime::FRowDef Row = O.Rows[H.Row];
	switch (Row.Kind)
	{
	case EOptRow::ApplyDisplay:
	{
		O.RevertMode = S.WindowMode;
		O.RevertRes = S.Resolution;
		S.WindowMode = O.PendingMode;
		S.Resolution = O.PendingRes;
		TotalledSettingsApply::Display(S);
		H.bConfirm = true;
		H.ConfirmLeft = ConfirmSeconds;
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_select"));
		}
		break;
	}
	case EOptRow::ResetGraphics:
	{
		S.ResetGraphics();
		TotalledSettingsApply::Graphics(S);
		TotalledSettingsApply::World(S, GetWorld());
		// The window is only ever changed through APPLY and its check, so the default display waits there.
		const FTotalledSettings Defaults;
		O.PendingMode = Defaults.WindowMode;
		O.PendingRes = Defaults.Resolution;
		O.bDirty = true;
		const bool bDisplayWaits = O.PendingMode != S.WindowMode || O.PendingRes != S.Resolution;
		OptionsToast(bDisplayWaits ? TEXT("GRAPHICS RESET. APPLY DISPLAY TO RESET THE WINDOW TOO") : TEXT("GRAPHICS RESET TO DEFAULTS"), false);
		break;
	}
	case EOptRow::ResetAudio:
		S.ResetAudio();
		TotalledSettingsApply::World(S, GetWorld());
		O.bDirty = true;
		OptionsToast(TEXT("AUDIO RESET TO DEFAULTS"), false);
		break;
	case EOptRow::ResetGameplay:
		S.ResetGameplay();
		O.bDirty = true;
		OptionsToast(TEXT("GAMEPLAY RESET TO DEFAULTS"), false);
		break;
	case EOptRow::ResetControls:
		S.ResetControls();
		O.bDirty = true;
		OptionsToast(TEXT("CONTROLS RESET TO DEFAULTS"), false);
		break;
	case EOptRow::NewSession:
		// Asks first, and always opens on CANCEL.
		H.bSessionConfirm = true;
		H.SessionChoice = 0;
		break;
	case EOptRow::Binding:
	{
		const bool bPad = H.Column == 0;
		if (bPad && TotalledInput::Info(Row.Action).PadFixed)
		{
			return;
		}
		H.bListening = true;
		H.bListenPad = bPad;
		H.ListenLeft = ListenSeconds;
		O.ListenAction = Row.Action;
		O.HeldAtListen.Reset();
		for (const FKey& Key : TotalledInput::PadCandidates())
		{
			if (Down(Key))
			{
				O.HeldAtListen.Add(Key);
			}
		}
		for (const FKey& Key : TotalledInput::KeyboardCandidates())
		{
			if (Down(Key))
			{
				O.HeldAtListen.Add(Key);
			}
		}
		for (const FKey& Key : { EKeys::Escape, EKeys::Gamepad_Special_Right })
		{
			if (Down(Key))
			{
				O.HeldAtListen.Add(Key);
			}
		}
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_select"));
		}
		UE_LOG(LogTotalled, Display, TEXT("Options: listening for a %s for %s"), bPad ? TEXT("button") : TEXT("key"), TotalledInput::Info(Row.Action).Label);
		return;
	}
	default:
		// A value row: A steps it on, like right.
		ChangeOptionValue(1);
		return;
	}
	if (Audio && Row.Kind != EOptRow::ApplyDisplay)
	{
		Audio->Play2D(TEXT("ui_select"));
	}
	RefreshInputLabels();
	BuildOptionsRows();
	MoveOptionsCursor(0, 0);
}

void ATotalledGameMode::TickOptionsListen(float Dt)
{
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;
	UTotalledAudio* Audio = UTotalledAudio::Get(this);
	if (!O.bFreezeListen)
	{
		H.ListenLeft -= Dt;
	}
	auto Fresh = [&](const FKey& Key)
	{
		const bool bDown = Down(Key);
		if (!bDown)
		{
			O.HeldAtListen.Remove(Key);
			return false;
		}
		return !O.HeldAtListen.Contains(Key);
	};
	if (Fresh(EKeys::Escape) || Fresh(EKeys::Gamepad_Special_Right))
	{
		H.bListening = false;
		OptionsToast(TEXT("CANCELLED, NOTHING CHANGED"), false);
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_back"));
		}
		return;
	}
	if (H.ListenLeft <= 0.0f)
	{
		H.bListening = false;
		OptionsToast(H.bListenPad ? TEXT("NO BUTTON PRESSED, NOTHING CHANGED") : TEXT("NO KEY PRESSED, NOTHING CHANGED"), true);
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_back"));
		}
		return;
	}

	FKey Got;
	for (const FKey& Key : H.bListenPad ? TotalledInput::PadCandidates() : TotalledInput::KeyboardCandidates())
	{
		if (Fresh(Key) && !Got.IsValid())
		{
			Got = Key;
		}
	}
	// Keys of the other device are not taken, but they must stop counting as held once let go.
	for (const FKey& Key : H.bListenPad ? TotalledInput::KeyboardCandidates() : TotalledInput::PadCandidates())
	{
		Fresh(Key);
	}
	if (!Got.IsValid())
	{
		return;
	}

	H.bListening = false;
	FTotalledSettings& S = FTotalledSettings::Get();
	const ETotalledAction Action = O.ListenAction;
	const FKey NewKey = H.bListenPad ? TotalledInput::StoredPadKey(Got) : Got;
	TArray<ETotalledAction> Swapped;
	const FString Name = TotalledInput::Info(Action).Label;
	if (!S.Bindings.Rebind(Action, H.bListenPad, NewKey, Swapped))
	{
		OptionsToast(FString::Printf(TEXT("%s CANNOT GO THERE: IT WOULD LEAVE TWO ACTIONS ON ONE %s"), *Name, H.bListenPad ? TEXT("BUTTON") : TEXT("KEY")), true);
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_back"));
		}
	}
	else
	{
		O.bDirty = true;
		if (Swapped.Num() > 0)
		{
			FString Moved;
			for (const ETotalledAction Other : Swapped)
			{
				Moved += (Moved.IsEmpty() ? TEXT("") : TEXT(" AND ")) + FString(TotalledInput::Info(Other).Label);
			}
			OptionsToast(FString::Printf(TEXT("SWAPPED: %s NOW ON %s"), *Moved, *TotalledInput::KeyLabel(S.Bindings.Get(Swapped[0], H.bListenPad))), false);
		}
		else
		{
			OptionsToast(FString::Printf(TEXT("%s IS NOW %s"), *Name, *TotalledInput::KeyLabel(NewKey)), false);
		}
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_select"));
		}
		UE_LOG(LogTotalled, Display, TEXT("Options: %s %s bound to %s"), *Name, H.bListenPad ? TEXT("controller") : TEXT("keyboard"), *NewKey.GetFName().ToString());
	}
	RefreshInputLabels();
	BuildOptionsRows();
}

void ATotalledGameMode::TickOptionsConfirm(float Dt)
{
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;
	FTotalledSettings& S = FTotalledSettings::Get();
	H.ConfirmLeft -= Dt;
	if (O.Edge(EKeys::Gamepad_FaceButton_Bottom) || O.Edge(EKeys::Enter) || O.Edge(EKeys::SpaceBar))
	{
		H.bConfirm = false;
		O.bDirty = true;
		S.Save();
		O.bDirty = false;
		OptionsToast(TEXT("DISPLAY SETTINGS KEPT"), false);
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_select"));
		}
	}
	else if (O.Edge(EKeys::Gamepad_FaceButton_Right) || O.Edge(EKeys::Escape) || H.ConfirmLeft <= 0.0f)
	{
		H.bConfirm = false;
		S.WindowMode = O.RevertMode;
		S.Resolution = O.RevertRes;
		TotalledSettingsApply::Display(S);
		OptionsToast(TEXT("DISPLAY PUT BACK AS IT WAS"), false);
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_back"));
		}
	}
	else
	{
		return;
	}
	O.PendingMode = S.WindowMode;
	O.PendingRes = S.Resolution;
	BuildOptionsRows();
	MoveOptionsCursor(0, 0);
}

void ATotalledGameMode::TickOptionsNewSession()
{
	FOptionsRuntime& O = *Opt;
	FHudOptionsState& H = Hud->Options;
	UTotalledAudio* Audio = UTotalledAudio::Get(this);
	if (O.Edge(EKeys::Gamepad_FaceButton_Right) || O.Edge(EKeys::Escape))
	{
		H.bSessionConfirm = false;
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_back"));
		}
		return;
	}
	if (O.Edge(EKeys::Gamepad_DPad_Left) || O.Edge(EKeys::Left) || O.Edge(EKeys::A) || O.FlickX < 0)
	{
		H.SessionChoice = 0;
	}
	else if (O.Edge(EKeys::Gamepad_DPad_Right) || O.Edge(EKeys::Right) || O.Edge(EKeys::D) || O.FlickX > 0)
	{
		H.SessionChoice = 1;
	}
	else if (O.Edge(EKeys::Gamepad_FaceButton_Bottom) || O.Edge(EKeys::Enter) || O.Edge(EKeys::SpaceBar))
	{
		H.bSessionConfirm = false;
		if (H.SessionChoice == 1)
		{
			const int32 Count = StartNewSession();
			UE_LOG(LogTotalled, Display, TEXT("Options: new session started (%d levels)"), Count);
			OptionsToast(TEXT("NEW SESSION STARTED."), false);
			if (Audio)
			{
				Audio->Play2D(TEXT("ui_select"));
			}
		}
		else if (Audio)
		{
			Audio->Play2D(TEXT("ui_back"));
		}
		return;
	}
	else
	{
		return;
	}
	if (Audio)
	{
		Audio->Play2D(TEXT("ui_move"), 0.6f);
	}
}

// ---------------------------------------------------------------------------------------------
// -TotalledOptionsTest

void ATotalledGameMode::TickOptionsTest(float Dt)
{
	FOptionsRuntime& O = *Opt;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || Phase != ETotalledPhase::Menu)
	{
		return;
	}

	auto Inject = [this, PC](const FKey& Key, float Value)
	{
		FViewport* Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
		const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(PC->GetPlatformUserId());
		if (Key.IsAxis1D())
		{
			PC->InputKey(FInputKeyEventArgs(Viewport, Device, Key, Value, 0.016f, 1, FPlatformTime::Cycles64()));
		}
		else
		{
			PC->InputKey(FInputKeyEventArgs(Viewport, Device, Key, Value > 0.5f ? IE_Pressed : IE_Released, Value > 0.5f ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
		}
		if (Value > 0.5f)
		{
			Opt->InjectedDown.AddUnique(Key);
		}
		else
		{
			Opt->InjectedDown.Remove(Key);
		}
	};

	// Puts player entries (on both boards) and a best score into every level of the test profile, so a reset has something to remove.
	auto SeedPlayer = [this]() -> int32
	{
		UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
		TArray<FHighScoreLevel> Levels;
		HighScoreLevels(Levels);
		for (const FHighScoreLevel& Lv : Levels)
		{
			const int64 Big = Lv.Targets.Platinum * 2 + 12345;
			GI->HighScores.Insert(Lv.Id, TEXT("TST"), Big, FName());
			GI->HighScores.Insert(Lv.Id, TEXT("TSU"), Lv.Targets.Gold, FName(TEXT("bus_double")));
			GI->HighScores.InsertSession(Lv.Id, TEXT("TST"), Big, FName());
			GI->HighScores.InsertSession(Lv.Id, TEXT("TSU"), Lv.Targets.Gold, FName(TEXT("bus_double")));
			GI->SubmitScore(Lv.Id, (int32)Big);
		}
		GI->HighScores.Save();
		return Levels.Num();
	};

	if (!O.bTestStarted && FParse::Param(FCommandLine::Get(), TEXT("TotalledOptionsTestSeedOnly")))
	{
		O.bTestStarted = true;
		const int32 Count = SeedPlayer();
		UE_LOG(LogTotalled, Display, TEXT("OptionsTest: seeded player entries and a best score in %d levels, profile %s"), Count, *FTotalledHighScores::GetPath());
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (!O.bTestStarted && FParse::Param(FCommandLine::Get(), TEXT("TotalledOptionsTestAfterRestart")))
	{
		// A fresh start on the profile the reset test left behind: the tables must still be the reset ones.
		O.bTestStarted = true;
		UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
		TArray<FHighScoreLevel> Levels;
		HighScoreLevels(Levels);
		auto Check = [&O](const FString& Name, bool bOk, const FString& Detail = FString())
		{
			(bOk ? O.Passes : O.Fails)++;
			UE_LOG(LogTotalled, Display, TEXT("OptionsTest: %s %s%s%s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Name, Detail.IsEmpty() ? TEXT("") : TEXT(": "), *Detail);
		};
		FString Why;
		const bool bHouse = TablesAreHouseOnly(GI->HighScores, Levels, Why);
		Check(TEXT("after a restart every table is still house entries only, as a brand-new profile gets them"), bHouse, Why);
		bool bBest = !Levels.IsEmpty();
		for (const FHighScoreLevel& Lv : Levels)
		{
			bBest &= GI->GetBestScore(Lv.Id) > 0 && Lv.Best > 0;
		}
		Check(TEXT("after a restart the stored best scores are still there, and were not imported back"), bBest);
		Check(TEXT("after a restart the remembered initials are still there"), GI->HighScores.LastInitials() == TEXT("TSU") && GI->HighScores.HasNamed());
		FTotalledHighScores OnDisk;
		OnDisk.PathOverride = FTotalledHighScores::GetPath();
		Check(TEXT("the file on disk holds the reset tables"), OnDisk.Load() && TablesAreHouseOnly(OnDisk, Levels, Why), Why);
		// The session board and its start time survive a restart: compared with what the test run wrote down before it quit.
		FString Expect;
		FFileHelper::LoadFileToString(Expect, *TotalledSave::PathFor(TEXT("OptionsTestExpect.txt")));
		int32 Newline = INDEX_NONE;
		Expect.FindChar(TEXT('\n'), Newline);
		const int64 ExpectStart = Newline > 0 ? FCString::Atoi64(*Expect.Left(Newline)) : 0;
		const FString ExpectSnap = Newline > 0 ? Expect.Mid(Newline + 1) : FString();
		Check(TEXT("after a restart the session board is the one that was saved, with its entries and dates"), !ExpectSnap.IsEmpty() && SessionSnapshot(GI->HighScores, Levels) == ExpectSnap, SessionSnapshot(GI->HighScores, Levels));
		Check(TEXT("after a restart the session start time is the one that was saved"), ExpectStart > 0 && GI->HighScores.SessionStart() == ExpectStart, FString::Printf(TEXT("%lld vs %lld"), GI->HighScores.SessionStart(), ExpectStart));
		UE_LOG(LogTotalled, Display, TEXT("OptionsTest: RESTART DONE pass=%d fail=%d"), O.Passes, O.Fails);
		FPlatformMisc::RequestExit(false);
		return;
	}

	if (!O.bTestStarted)
	{
		O.bTestStarted = true;
		O.Backup = FTotalledSettings::Get();
		UE_LOG(LogTotalled, Display, TEXT("OptionsTest: start, profile %s"), *FTotalledSettings::FilePath());
		const FString LaunchState = TotalledSettingsApply::EngineState();
		// An off-screen test window never has focus, and the engine mutes an unfocused game: the recordings would all be silent.
		FApp::SetUnfocusedVolumeMultiplier(1.0f);

		auto Check = [this](const FString& Name, bool bOk, const FString& Detail = FString())
		{
			FOptionsRuntime& R = *Opt;
			(bOk ? R.Passes : R.Fails)++;
			UE_LOG(LogTotalled, Display, TEXT("OptionsTest: %s %s%s%s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Name, Detail.IsEmpty() ? TEXT("") : TEXT(": "), *Detail);
		};
		auto Shot = [this](const FString& Name)
		{
			if (!Opt->TestShotDir.IsEmpty())
			{
				FScreenshotRequest::RequestScreenshot(Opt->TestShotDir / (Name + TEXT(".png")), true, false);
			}
		};
		auto Add = [this](int32 Frames, TFunction<bool()> Run, float Seconds = 0.0f)
		{
			Opt->Steps.Add({ Frames, Seconds, MoveTemp(Run) });
		};
		// A press held for a few frames and a release, so the player input sees both edges.
		auto Tap = [Add, Inject](const FKey& Key)
		{
			Add(1, [Inject, Key]() { Inject(Key, 1.0f); return true; });
			Add(4, [Inject, Key]() { Inject(Key, 0.0f); return true; });
			Add(4, []() { return true; });
		};
		// Taps Key until the condition holds (one tap per pass).
		auto TapUntil = [this, Inject](const FKey& Key, TFunction<bool()> Done, int32 MaxTaps = 40)
		{
			Opt->Steps.Add({ 1, 0.0f, [this, Inject, Key, Done, MaxTaps]()
			{
				FOptionsRuntime& R = *Opt;
				if (R.TapStage == 0)
				{
					if (Done() || R.TapFrames >= MaxTaps)
					{
						R.TapFrames = 0;
						return true;
					}
					Inject(Key, 1.0f);
					R.TapStage = 1;
					R.WaitFrames = 4;
					return false;
				}
				if (R.TapStage == 1)
				{
					Inject(Key, 0.0f);
					R.TapStage = 0;
					R.WaitFrames = 4;
					++R.TapFrames;
					return false;
				}
				return true;
			} });
		};
		auto RowIs = [this](ETotalledAction Action)
		{
			const FOptionsRuntime& R = *Opt;
			return R.Rows.IsValidIndex(Hud->Options.Row) && R.Rows[Hud->Options.Row].Kind == EOptRow::Binding && R.Rows[Hud->Options.Row].Action == Action;
		};
		auto RowKindIs = [this](EOptRow Kind)
		{
			const FOptionsRuntime& R = *Opt;
			return R.Rows.IsValidIndex(Hud->Options.Row) && R.Rows[Hud->Options.Row].Kind == Kind;
		};

		// 1. Volumes: record the game's output at full, with music and effects off, and at half master, while the menu music plays.
		auto Record = [this, Add](const FString& Name, int32 Master, int32 Music, int32 Effects, bool bClicks = false)
		{
			Add(2, [this, Master, Music, Effects]()
			{
				FTotalledSettings& Set = FTotalledSettings::Get();
				Set.MasterVolume = Master;
				Set.MusicVolume = Music;
				Set.EffectsVolume = Effects;
				TotalledSettingsApply::World(Set, GetWorld());
				return true;
			});
			Add(1, [this]() { UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 2.0f); return true; }, 0.6f);
			if (bClicks)
			{
				// Menu sounds are effects: three of them inside the take.
				for (int32 Click = 0; Click < 3; ++Click)
				{
					Add(1, [this]() { if (UTotalledAudio* Audio = UTotalledAudio::Get(this)) { Audio->Play2D(TEXT("ui_select")); } return true; }, 0.4f);
				}
			}
			Add(1, [this, Name]()
			{
				const FString Dir = FPaths::GetPath(FTotalledSettings::FilePath());
				UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, Name, Dir);
				const UTotalledAudio* Audio = UTotalledAudio::Get(this);
				UE_LOG(LogTotalled, Display, TEXT("OptionsTest: recorded %s, %s"), *(Dir / Name + TEXT(".wav")), Audio ? *Audio->DescribeVolumes() : TEXT("no audio"));
				return true;
			}, 1.5f);
		};
		const TArray<FString> Takes = { TEXT("audio_full"), TEXT("audio_music_off"), TEXT("audio_effects_off"), TEXT("audio_master_half"), TEXT("audio_full_again"),
			TEXT("audio_clicks_only"), TEXT("audio_clicks_muted") };
		Add(30, [Takes]()
		{
			// Old takes go first: a silent take writes no file, and a stale one would be measured instead.
			const FString Dir = FPaths::GetPath(FTotalledSettings::FilePath());
			for (const FString& Take : Takes)
			{
				IFileManager::Get().Delete(*(Dir / Take + TEXT(".wav")), false, true, true);
			}
			return true;
		}, 1.0f);
		// Only the menu music plays here, so music off must be silent and effects off must not change it.
		Record(Takes[0], 100, 100, 100);
		Record(Takes[1], 100, 0, 100);
		Record(Takes[2], 100, 100, 0);
		Record(Takes[3], 50, 100, 100);
		// Full again, to see how much the music itself varies between the takes.
		Record(Takes[4], 100, 100, 100);
		// Music off with menu clicks: heard with effects up, silent with effects down.
		Record(Takes[5], 100, 0, 100, true);
		Record(Takes[6], 100, 0, 0, true);
		Add(10, [Takes, Check]()
		{
			const FString Dir = FPaths::GetPath(FTotalledSettings::FilePath());
			TArray<float> Rms;
			for (const FString& Take : Takes)
			{
				Rms.Add(WavRms(Dir / Take + TEXT(".wav")));
			}
			const float Full = 0.5f * (Rms[0] + Rms[4]);
			const FString Detail = FString::Printf(TEXT("rms full %.4f, music off %.4f, effects off %.4f, master 50 %.4f, full again %.4f"), Rms[0], Rms[1], Rms[2], Rms[3], Rms[4]);
			Check(TEXT("the recordings hear the menu music"), Rms[0] > 0.01f && Rms[4] > 0.01f, Detail);
			Check(TEXT("music volume 0 silences the playing music"), Rms[1] >= 0.0f && Rms[1] < 0.001f, Detail);
			Check(TEXT("effects volume 0 leaves the music alone"), Rms[2] > 0.6f * FMath::Min(Rms[0], Rms[4]), Detail);
			Check(TEXT("master volume 50 roughly halves the output"), Rms[3] > 0.3f * Full && Rms[3] < 0.7f * Full, Detail);
			const FString ClickDetail = FString::Printf(TEXT("rms clicks with effects 100 %.4f, with effects 0 %.4f"), Rms[5], Rms[6]);
			Check(TEXT("menu sounds play at effects volume 100"), Rms[5] > 0.002f, ClickDetail);
			Check(TEXT("effects volume 0 silences menu sounds"), Rms[6] >= 0.0f && Rms[6] < 0.001f, ClickDetail);
			return true;
		});
		Add(2, [this]()
		{
			FTotalledSettings& Set = FTotalledSettings::Get();
			Set.MasterVolume = Set.MusicVolume = Set.EffectsVolume = 100;
			TotalledSettingsApply::World(Set, GetWorld());
			return true;
		});

		// 2. Round trip through the file, and the values reaching the engine.
		Add(2, [this, Check]()
		{
			FTotalledSettings& Set = FTotalledSettings::Get();
			Set.MasterVolume = 70;
			Set.MusicVolume = 40;
			Set.EffectsVolume = 90;
			Set.bKmh = true;
			Set.CameraShake = 1;
			Set.Steering = 3;
			Set.DeadZone = 26;
			Set.bInvertReplayLookY = true;
			Set.SetPreset(0);
			Set.Shadows = 1;
			Set.UpdatePreset();
			Set.ResolutionScale = 80;
			Set.Debris = 0;
			Set.FrameLimit = 144;
			Set.bVibration = false;
			TArray<ETotalledAction> Swapped;
			Set.Bindings.Rebind(ETotalledAction::ReplayHideHud, false, EKeys::G, Swapped);
			const bool bSaved = Set.Save();
			FTotalledSettings Read;
			const bool bRead = Read.LoadFrom(FTotalledSettings::FilePath());
			Check(TEXT("settings saved and read back"), bSaved && bRead, FTotalledSettings::FilePath());
			Check(TEXT("settings round trip"), Read.SameAs(Set), Read.Describe());
			Check(TEXT("preset becomes CUSTOM when one group differs"), Read.Preset == 4 && Read.Shadows == 1 && Read.Effects == 0);
			TotalledSettingsApply::Graphics(Set);
			TotalledSettingsApply::World(Set, GetWorld());
			return true;
		});
		Add(5, [this, Check]()
		{
			const IConsoleVariable* Pct = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
			const IConsoleVariable* Sh = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.ShadowQuality"));
			const IConsoleVariable* Pp = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.PostProcessQuality"));
			const UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
			Check(TEXT("graphics reach the engine"), Pct && FMath::IsNearlyEqual(Pct->GetFloat(), 80.0f) && Sh && Sh->GetInt() == 1 && Pp && Pp->GetInt() == 0 && FMath::IsNearlyEqual(GEngine->GetMaxFPS(), 144.0f),
				TotalledSettingsApply::EngineState());
			Check(TEXT("debris cap reaches the governor"), VW && FMath::IsNearlyEqual(VW->MaxDetail, 0.5f) && VW->GetDetail() <= 0.5f + KINDA_SMALL_NUMBER,
				FString::Printf(TEXT("MaxDetail=%.2f Detail=%.2f"), VW ? VW->MaxDetail : -1.0f, VW ? VW->GetDetail() : -1.0f));
			Check(TEXT("speed text in km/h"), FTotalledSettings::SpeedText(60.0f) == TEXT("97 KM/H"), FTotalledSettings::SpeedText(60.0f));
			Check(TEXT("dead zone 26 percent"), TotalledInput::DeadZone(0.25f) == 0.0f && TotalledInput::DeadZone(0.27f) > 0.0f && FMath::IsNearlyEqual(TotalledInput::DeadZone(1.0f), 1.0f));
			// Back to the defaults for the rest, so every check below starts from the shipped bindings.
			FTotalledSettings& Set = FTotalledSettings::Get();
			const FTotalledSettings Defaults;
			const int32 Mode = Set.WindowMode;
			const FIntPoint Res = Set.Resolution;
			Set = Defaults;
			Set.WindowMode = Mode;
			Set.Resolution = Res;
			TotalledSettingsApply::Graphics(Set);
			TotalledSettingsApply::World(Set, GetWorld());
			RefreshInputLabels();
			return true;
		});

		Add(2, [Check, LaunchState]()
		{
			const FString Now = TotalledSettingsApply::EngineState();
			Check(TEXT("defaults put the engine back exactly as launched"), Now == LaunchState, Now);
			return true;
		});

		// 3. Open with Y, go to CONTROLS with RB.
		Tap(EKeys::Gamepad_FaceButton_Top);
		Add(2, [this, Check]() { Check(TEXT("Y opens the options"), Hud->Options.bOpen); return true; });
		TapUntil(EKeys::Gamepad_RightShoulder, [this]() { return Hud->Options.Page == PageControls; }, 6);
		Add(2, [this, Check]() { Check(TEXT("RB pages to CONTROLS"), Hud->Options.Page == PageControls); return true; });

		// 4. Controller: HANDBRAKE onto A, which BOOST had: they swap, DETONATE (pile-up only) keeps A.
		TapUntil(EKeys::Gamepad_DPad_Down, [RowIs]() { return RowIs(ETotalledAction::Handbrake); });
		Add(2, [this, Check, RowIs]() { Check(TEXT("D-pad reaches HANDBRAKE"), RowIs(ETotalledAction::Handbrake) && Hud->Options.Column == 0); return true; });
		Add(1, [Inject]() { Inject(EKeys::Gamepad_FaceButton_Bottom, 1.0f); return true; });
		Add(3, [this, Check, Shot]() { Check(TEXT("A starts listening for a button"), Hud->Options.bListening && Hud->Options.bListenPad); Shot(TEXT("test_listening")); return true; });
		Add(10, [this, Check]() { Check(TEXT("the A that started listening does not count"), Hud->Options.bListening); return true; });
		Add(1, [Inject]() { Inject(EKeys::Gamepad_FaceButton_Bottom, 0.0f); return true; });
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Add(2, [this, Check, Shot]()
		{
			const FTotalledBindings& B = FTotalledSettings::Get().Bindings;
			Check(TEXT("controller rebind HANDBRAKE to A"), !Hud->Options.bListening && B.Pad[(int32)ETotalledAction::Handbrake] == EKeys::Gamepad_FaceButton_Bottom);
			Check(TEXT("swap rule: BOOST takes X"), B.Pad[(int32)ETotalledAction::Boost] == EKeys::Gamepad_FaceButton_Left, Hud->Options.Toast);
			Check(TEXT("DETONATE keeps A (pile-up only)"), B.Pad[(int32)ETotalledAction::Detonate] == EKeys::Gamepad_FaceButton_Bottom);
			Check(TEXT("swap is shown"), Hud->Options.Toast.Contains(TEXT("BOOST")), Hud->Options.Toast);
			Check(TEXT("HUD labels follow"), Hud->Options.Label(ETotalledAction::Handbrake, true) == TEXT("A") && Hud->Options.Label(ETotalledAction::Boost, true) == TEXT("X"),
				Hud->Options.Label(ETotalledAction::Handbrake, true) + TEXT(" / ") + Hud->Options.Label(ETotalledAction::Boost, true));
			Check(TEXT("bindings stay valid"), B.IsValid());
			Shot(TEXT("test_swapped"));
			return true;
		});

		// 5. Keyboard: DETONATE onto K, then BOOST onto SPACE (HANDBRAKE's): they swap.
		Tap(EKeys::Gamepad_DPad_Right);
		TapUntil(EKeys::Gamepad_DPad_Down, [RowIs]() { return RowIs(ETotalledAction::Detonate); });
		Tap(EKeys::Enter);
		Add(2, [this, Check]() { Check(TEXT("ENTER starts listening for a key"), Hud->Options.bListening && !Hud->Options.bListenPad); return true; });
		Tap(EKeys::Gamepad_FaceButton_Left);
		Add(2, [this, Check]() { Check(TEXT("a controller button is ignored while listening for a key"), Hud->Options.bListening); return true; });
		Tap(EKeys::K);
		Add(2, [this, Check]()
		{
			const FTotalledBindings& B = FTotalledSettings::Get().Bindings;
			Check(TEXT("keyboard rebind DETONATE to K"), B.Keys[(int32)ETotalledAction::Detonate] == EKeys::K && Hud->Options.Label(ETotalledAction::Detonate, false) == TEXT("K"));
			return true;
		});
		TapUntil(EKeys::Gamepad_DPad_Up, [RowIs]() { return RowIs(ETotalledAction::Boost); });
		Tap(EKeys::Enter);
		Tap(EKeys::SpaceBar);
		Add(2, [this, Check]()
		{
			const FTotalledBindings& B = FTotalledSettings::Get().Bindings;
			Check(TEXT("keyboard swap: BOOST on SPACE, HANDBRAKE on L SHIFT"), B.Keys[(int32)ETotalledAction::Boost] == EKeys::SpaceBar && B.Keys[(int32)ETotalledAction::Handbrake] == EKeys::LeftShift, Hud->Options.Toast);
			Check(TEXT("PILE-UP SLOW MOTION keeps L SHIFT (pile-up only)"), B.Keys[(int32)ETotalledAction::SlowMotion] == EKeys::LeftShift);
			return true;
		});

		// 6. Escape cancels, and listening gives up after five seconds.
		Tap(EKeys::Enter);
		Tap(EKeys::Escape);
		Add(2, [this, Check]()
		{
			Check(TEXT("ESC cancels listening and stays on the screen"), !Hud->Options.bListening && Hud->Options.bOpen && FTotalledSettings::Get().Bindings.Keys[(int32)ETotalledAction::Boost] == EKeys::SpaceBar);
			return true;
		});
		Tap(EKeys::Enter);
		Add(1, []() { return true; }, ListenSeconds + 0.5f);
		Add(2, [this, Check]() { Check(TEXT("listening gives up after 5 seconds"), !Hud->Options.bListening && Hud->Options.Toast.Contains(TEXT("NOTHING CHANGED")), Hud->Options.Toast); return true; });

		// 7. The new keys drive the actions and the old ones do not. The screen stops reading keys for this part.
		Add(1, [this]() { Opt->bMuteInput = true; return true; });
		auto Drive = [Add, Inject, Check, this](const FString& Name, const FKey& Key, float Value, TFunction<bool()> Expect)
		{
			Add(1, [Inject, Key, Value]() { Inject(Key, Value); return true; });
			Add(4, [Check, Name, Expect, this]()
			{
				Check(Name, Expect(), FString::Printf(TEXT("throttle=%.2f boost=%d handbrake=%d detonate=%d"), In.Throttle, In.bBoost ? 1 : 0, In.bHandbrake ? 1 : 0, ActionEdges.Held(ETotalledAction::Detonate) ? 1 : 0));
				return true;
			});
			Add(1, [Inject, Key]() { Inject(Key, 0.0f); return true; });
			Add(4, []() { return true; });
		};
		Drive(TEXT("pad A now holds the handbrake, not boost"), EKeys::Gamepad_FaceButton_Bottom, 1.0f, [this]() { return In.bHandbrake && !In.bBoost; });
		Drive(TEXT("pad X now boosts, not the handbrake"), EKeys::Gamepad_FaceButton_Left, 1.0f, [this]() { return In.bBoost && !In.bHandbrake; });
		Drive(TEXT("key K now detonates"), EKeys::K, 1.0f, [this]() { return ActionEdges.Held(ETotalledAction::Detonate); });
		Drive(TEXT("ENTER no longer detonates"), EKeys::Enter, 1.0f, [this]() { return !ActionEdges.Held(ETotalledAction::Detonate); });
		Drive(TEXT("SPACE now boosts, not the handbrake"), EKeys::SpaceBar, 1.0f, [this]() { return In.bBoost && !In.bHandbrake; });
		Drive(TEXT("L SHIFT now holds the handbrake"), EKeys::LeftShift, 1.0f, [this]() { return In.bHandbrake && !In.bBoost; });
		Drive(TEXT("right trigger half way is half throttle"), EKeys::Gamepad_RightTriggerAxis, 0.5f, [this]() { return FMath::IsNearlyEqual(In.Throttle, 0.5f, 0.02f); });
		Add(1, [this]() { Opt->bMuteInput = false; return true; });

		// 8. ACCELERATE onto RB (a button: full or nothing), then back onto the right trigger (analogue again).
		TapUntil(EKeys::Gamepad_DPad_Left, [this]() { return Hud->Options.Column == 0; }, 3);
		TapUntil(EKeys::Gamepad_DPad_Up, [RowIs]() { return RowIs(ETotalledAction::Accelerate); });
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Tap(EKeys::Gamepad_RightShoulder);
		Add(1, [this]() { Opt->bMuteInput = true; return true; });
		Drive(TEXT("ACCELERATE on RB is full throttle"), EKeys::Gamepad_RightShoulder, 1.0f, [this]() { return FMath::IsNearlyEqual(In.Throttle, 1.0f); });
		Drive(TEXT("the right trigger no longer accelerates"), EKeys::Gamepad_RightTriggerAxis, 0.5f, [this]() { return In.Throttle < 0.01f; });
		Add(1, [this]() { Opt->bMuteInput = false; return true; });
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Tap(EKeys::Gamepad_RightTrigger);
		Add(2, [this, Check]()
		{
			Check(TEXT("a trigger press is stored as the analogue axis"), FTotalledSettings::Get().Bindings.Pad[(int32)ETotalledAction::Accelerate] == EKeys::Gamepad_RightTriggerAxis);
			return true;
		});
		Add(1, [this]() { Opt->bMuteInput = true; return true; });
		Drive(TEXT("ACCELERATE back on the trigger is analogue"), EKeys::Gamepad_RightTriggerAxis, 0.5f, [this]() { return FMath::IsNearlyEqual(In.Throttle, 0.5f, 0.02f); });
		Add(1, [this]() { Opt->bMuteInput = false; return true; });

		// 9. Scroll to the bottom of the list for a screenshot, then RESET TO DEFAULTS.
		TapUntil(EKeys::Gamepad_DPad_Down, [RowKindIs]() { return RowKindIs(EOptRow::ResetControls); }, 40);
		Add(3, [this, Check, Shot]() { Check(TEXT("the list scrolls"), Hud->Options.Scroll > 0, FString::Printf(TEXT("scroll=%d row=%d"), Hud->Options.Scroll, Hud->Options.Row)); Shot(TEXT("test_scrolled")); return true; });
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Add(2, [this, Check]()
		{
			Check(TEXT("RESET TO DEFAULTS restores every binding"), FTotalledSettings::Get().Bindings == FTotalledBindings() && Hud->Options.Label(ETotalledAction::Boost, true) == TEXT("A"));
			return true;
		});

		// 9b. NEW SESSION on the GAMEPLAY page: a confirm step that opens on CANCEL, with pad and keyboard.
		const TSharedRef<FString> TablesBefore = MakeShared<FString>();
		const TSharedRef<FString> SessionBefore = MakeShared<FString>();
		const TSharedRef<FString> OthersBefore = MakeShared<FString>();
		const TSharedRef<int64> StartBefore = MakeShared<int64>(0);
		auto OthersHash = []()
		{
			return ProfileFileHash(TEXT("TotalledScores.json")) + TEXT(",") + ProfileFileHash(TEXT("TotalledGarage.json")) + TEXT(",") + ProfileFileHash(TEXT("TotalledBonuses.json")) + TEXT(",") + ProfileFileHash(TEXT("TotalledSettings.json"));
		};
		auto Scores = [this]() -> FTotalledHighScores& { return Cast<UTotalledGameInstance>(GetGameInstance())->HighScores; };
		auto Snap = [this, Scores]()
		{
			TArray<FHighScoreLevel> Levels;
			HighScoreLevels(Levels);
			return TablesSnapshot(Scores(), Levels);
		};
		auto SessionSnap = [this, Scores]()
		{
			TArray<FHighScoreLevel> Levels;
			HighScoreLevels(Levels);
			return SessionSnapshot(Scores(), Levels);
		};
		// Player entries on both boards in every level, then remember how everything stands.
		auto Seed = [this, Check, SeedPlayer, Snap, SessionSnap, Scores, TablesBefore, SessionBefore, StartBefore, OthersBefore, OthersHash]()
		{
			const int32 Count = SeedPlayer();
			TArray<FHighScoreLevel> Levels;
			HighScoreLevels(Levels);
			UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
			bool bPlayer = Count > 0;
			for (const FHighScoreLevel& Lv : Levels)
			{
				bool bHas = false;
				for (const FHighScoreEntry& Entry : GI->HighScores.Table(Lv.Id))
				{
					bHas |= !Entry.bHouse;
				}
				bPlayer &= bHas && GI->HighScores.SessionTable(Lv.Id).Num() >= 2 && GI->GetBestScore(Lv.Id) > 0;
			}
			Check(TEXT("the test profile holds player entries on both boards and a best score in every level"), bPlayer, FString::Printf(TEXT("%d levels"), Count));
			Hud->Options.Toast.Reset();
			*TablesBefore = Snap();
			*SessionBefore = SessionSnap();
			*StartBefore = Scores().SessionStart();
			*OthersBefore = OthersHash();
			return true;
		};
		auto Unchanged = [this, Check, Snap, SessionSnap, Scores, TablesBefore, SessionBefore, StartBefore, OthersHash, OthersBefore](const FString& Name, bool bOptionsOpen)
		{
			Check(Name, Snap() == *TablesBefore && SessionSnap() == *SessionBefore && Scores().SessionStart() == *StartBefore && OthersHash() == *OthersBefore
				&& (!bOptionsOpen || Hud->Options.bOpen) && !Hud->Options.bSessionConfirm && !Hud->HighScores.bConfirm && !Hud->Options.Toast.Contains(TEXT("NEW SESSION STARTED")), Hud->Options.Toast);
		};
		auto Started = [this, Check, Scores, Snap, TablesBefore, StartBefore, OthersHash, OthersBefore](const FString& Device)
		{
			TArray<FHighScoreLevel> Levels;
			HighScoreLevels(Levels);
			UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
			bool bEmpty = !Levels.IsEmpty() && !Scores().SessionHasEntries();
			for (const FHighScoreLevel& Lv : Levels)
			{
				bEmpty &= Scores().SessionTable(Lv.Id).IsEmpty();
			}
			Check(FString::Printf(TEXT("%s: NEW SESSION empties every level's session table"), *Device), bEmpty);
			Check(FString::Printf(TEXT("%s: NEW SESSION stamps a later start time"), *Device), Scores().SessionStart() > *StartBefore, FString::Printf(TEXT("%lld after %lld"), Scores().SessionStart(), *StartBefore));
			Check(FString::Printf(TEXT("%s: NEW SESSION leaves the all-time tables unchanged"), *Device), Snap() == *TablesBefore);
			Check(FString::Printf(TEXT("%s: NEW SESSION leaves scores, garage, bonuses and settings files byte for byte unchanged"), *Device), OthersHash() == *OthersBefore, OthersHash() + TEXT(" vs ") + *OthersBefore);
			FTotalledHighScores OnDisk;
			OnDisk.PathOverride = FTotalledHighScores::GetPath();
			Check(FString::Printf(TEXT("%s: the file on disk holds the empty session and the new start time"), *Device), OnDisk.Load() && !OnDisk.SessionHasEntries() && OnDisk.SessionStart() == Scores().SessionStart() && TablesSnapshot(OnDisk, Levels) == *TablesBefore);
			bool bBest = !Levels.IsEmpty();
			for (const FHighScoreLevel& Lv : Levels)
			{
				bBest &= GI->GetBestScore(Lv.Id) >= Lv.Targets.Platinum * 2;
			}
			Check(FString::Printf(TEXT("%s: stored bests are kept"), *Device), bBest);
		};
		auto Settle = [Add]() { Add(4, []() { return true; }); };

		Add(2, [Seed]() { return Seed(); });
		TapUntil(EKeys::Gamepad_LeftShoulder, [this]() { return Hud->Options.Page == PageGameplay; }, 6);
		TapUntil(EKeys::Gamepad_DPad_Down, [RowKindIs]() { return RowKindIs(EOptRow::NewSession); }, 20);
		Add(3, [this, Check, Shot]()
		{
			const FHudOptionsState& H = Hud->Options;
			const bool bRow = H.Rows.IsValidIndex(H.Row) && H.Rows[H.Row].Label == TEXT("NEW SESSION") && H.Rows[H.Row].Value == TEXT("START") && H.Rows[H.Row].Kind == FHudOptionsRow::EKind::Button;
			bool bOnlyOne = true;
			for (const FHudOptionsRow& Row : H.Rows)
			{
				bOnlyOne &= !Row.Label.Contains(TEXT("HIGH SCORES")) && !Row.Label.Contains(TEXT("ALL-TIME"));
			}
			Check(TEXT("pad: the D-pad reaches the NEW SESSION row on the GAMEPLAY page, and no all-time reset row exists"), bRow && bOnlyOne && Hud->bGamepad && H.Page == PageGameplay, H.Help);
			Shot(TEXT("hs_1_row_pad"));
			return true;
		});
		Settle();
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Add(3, [this, Check, Shot]()
		{
			Check(TEXT("pad: A opens the confirm step, on CANCEL, and nothing changes yet"), Hud->Options.bSessionConfirm && Hud->Options.SessionChoice == 0);
			Shot(TEXT("hs_2_confirm_cancel"));
			return true;
		});
		Settle();
		// Nothing else on the screen reacts while the confirm is open.
		Tap(EKeys::Gamepad_DPad_Up);
		Tap(EKeys::Gamepad_RightShoulder);
		Add(2, [this, Check]()
		{
			Check(TEXT("pad: while the confirm is open the cursor and the page do not move"), Hud->Options.bSessionConfirm && Hud->Options.Page == PageGameplay && Opt->Rows.IsValidIndex(Hud->Options.Row) && Opt->Rows[Hud->Options.Row].Kind == EOptRow::NewSession);
			return true;
		});
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Add(2, [Unchanged]() { Unchanged(TEXT("pad: choosing CANCEL changes nothing"), true); return true; });
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Tap(EKeys::Gamepad_FaceButton_Right);
		Add(2, [Unchanged]() { Unchanged(TEXT("pad: B closes the confirm, keeps the options open and changes nothing"), true); return true; });
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Tap(EKeys::Gamepad_DPad_Right);
		Add(3, [this, Check, Shot]()
		{
			Check(TEXT("pad: the D-pad moves to NEW SESSION, which still changes nothing"), Hud->Options.bSessionConfirm && Hud->Options.SessionChoice == 1);
			Shot(TEXT("hs_3_confirm_start"));
			return true;
		});
		Settle();
		Add(1, []() { return true; }, 1.2f);
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Add(3, [this, Check, Started, Shot]()
		{
			Started(TEXT("pad"));
			Check(TEXT("pad: the options screen confirms it"), !Hud->Options.bSessionConfirm && Hud->Options.bOpen && Hud->Options.Toast == TEXT("NEW SESSION STARTED."), Hud->Options.Toast);
			Shot(TEXT("hs_4_after_start_pad"));
			return true;
		});
		Settle();

		// The same with the keyboard: new player entries first.
		Add(2, [Seed]() { return Seed(); });
		Tap(EKeys::Up);
		Tap(EKeys::Down);
		Add(3, [this, Check, Shot]()
		{
			Check(TEXT("keyboard: the arrows reach the NEW SESSION row and the prompts switch to the keyboard"), !Hud->bGamepad && Opt->Rows.IsValidIndex(Hud->Options.Row) && Opt->Rows[Hud->Options.Row].Kind == EOptRow::NewSession);
			Shot(TEXT("hs_5_row_keyboard"));
			return true;
		});
		Settle();
		Tap(EKeys::Enter);
		Add(3, [this, Check, Shot]()
		{
			Check(TEXT("keyboard: ENTER opens the confirm step, on CANCEL"), Hud->Options.bSessionConfirm && Hud->Options.SessionChoice == 0);
			Shot(TEXT("hs_6_confirm_cancel_keyboard"));
			return true;
		});
		Settle();
		Tap(EKeys::Escape);
		Add(2, [Unchanged]() { Unchanged(TEXT("keyboard: ESC closes the confirm, keeps the options open and changes nothing"), true); return true; });
		Tap(EKeys::Enter);
		Tap(EKeys::Enter);
		Add(2, [Unchanged]() { Unchanged(TEXT("keyboard: ENTER on CANCEL changes nothing"), true); return true; });
		Tap(EKeys::Enter);
		Tap(EKeys::D);
		Add(3, [this, Check, Shot]()
		{
			Check(TEXT("keyboard: D moves to NEW SESSION"), Hud->Options.bSessionConfirm && Hud->Options.SessionChoice == 1);
			Shot(TEXT("hs_7_confirm_start_keyboard"));
			return true;
		});
		Settle();
		Tap(EKeys::A);
		Add(2, [this, Check]() { Check(TEXT("keyboard: A moves back to CANCEL"), Hud->Options.bSessionConfirm && Hud->Options.SessionChoice == 0); return true; });
		Tap(EKeys::Right);
		Add(1, []() { return true; }, 1.2f);
		Tap(EKeys::Enter);
		Add(3, [this, Check, Started, Shot]()
		{
			Started(TEXT("keyboard"));
			Check(TEXT("keyboard: the options screen confirms it"), !Hud->Options.bSessionConfirm && Hud->Options.bOpen && Hud->Options.Toast == TEXT("NEW SESSION STARTED."), Hud->Options.Toast);
			Shot(TEXT("hs_8_after_start_keyboard"));
			return true;
		});
		Settle();

		// 10. Leave with B: saved. Put the profile back as it was and quit.
		Tap(EKeys::Gamepad_FaceButton_Right);
		Add(2, [this, Check]()
		{
			FTotalledSettings Read;
			const bool bRead = Read.LoadFrom(FTotalledSettings::FilePath());
			Check(TEXT("B closes the options and saves"), !Hud->Options.bOpen && bRead && Read.Bindings == FTotalledBindings() && Phase == ETotalledPhase::Menu);
			return true;
		});
		// 9c. The high scores screen: SESSION and ALL TIME boards, NEW SESSION, with keyboard and pad. The options are closed by now.
		Add(2, [Seed]() { return Seed(); });
		Tap(EKeys::H);
		Add(1, []() { return true; }, 1.2f);
		Add(3, [this, Check, Shot]()
		{
			const FHudHighScores& S = Hud->HighScores;
			Check(TEXT("keyboard: H opens the scores on SESSION, because the session has entries"), ScoreFlow.bBrowsing && S.bSession && S.Rows.Num() >= 2 && !S.SessionStarted.IsEmpty(), S.SessionStarted);
			Shot(TEXT("ss_1_session"));
			return true;
		});
		Settle();
		Tap(EKeys::Tab);
		Add(1, []() { return true; }, 1.2f);
		Add(3, [this, Check, Shot]()
		{
			const FHudHighScores& S = Hud->HighScores;
			Check(TEXT("keyboard: TAB switches to ALL TIME, which still has its ten rows, house entries included"), ScoreFlow.bBrowsing && !S.bSession && S.Rows.Num() == 10);
			bool bDated = false;
			bool bUndated = false;
			for (const FHudScoreRow& Row : S.Rows)
			{
				bDated |= !Row.When.IsEmpty();
				bUndated |= Row.When.IsEmpty();
			}
			Check(TEXT("ALL TIME shows a date for the player entries and none for the house entries"), bDated && bUndated);
			Shot(TEXT("ss_2_alltime"));
			return true;
		});
		Settle();
		Tap(EKeys::N);
		Add(2, [this, Check]() { Check(TEXT("keyboard: N does nothing on the ALL TIME board"), !Hud->HighScores.bConfirm); return true; });
		Tap(EKeys::Gamepad_FaceButton_Top);
		Add(3, [this, Check]() { Check(TEXT("pad: Y switches back to SESSION"), Hud->HighScores.bSession); return true; });
		Tap(EKeys::N);
		Add(3, [this, Check, Shot]()
		{
			Check(TEXT("keyboard: N opens START A NEW SESSION?, on CANCEL"), Hud->HighScores.bConfirm && Hud->HighScores.ConfirmChoice == 0);
			Shot(TEXT("ss_3_confirm"));
			return true;
		});
		Settle();
		Tap(EKeys::Right);
		Tap(EKeys::Tab);
		Add(2, [this, Check]() { Check(TEXT("keyboard: while the confirm is open the board and the level do not change"), Hud->HighScores.bConfirm && Hud->HighScores.bSession && ScoreFlow.BrowseLevel == LevelIndex); return true; });
		Tap(EKeys::Escape);
		Add(2, [this, Unchanged]() { Unchanged(TEXT("keyboard: ESC cancels the confirm and changes nothing"), false); return true; });
		Add(2, [this, Check]() { Check(TEXT("keyboard: ESC on the confirm leaves the scores screen open"), ScoreFlow.bBrowsing); return true; });
		Tap(EKeys::N);
		Tap(EKeys::Enter);
		Add(2, [Unchanged]() { Unchanged(TEXT("keyboard: ENTER on CANCEL changes nothing"), false); return true; });
		Tap(EKeys::N);
		Tap(EKeys::D);
		Add(1, []() { return true; }, 1.2f);
		Tap(EKeys::Enter);
		Add(3, [this, Check, Started, Shot]()
		{
			Started(TEXT("scores screen keyboard"));
			const FHudHighScores& S = Hud->HighScores;
			Check(TEXT("scores screen: the empty SESSION board is on show with its note"), ScoreFlow.bBrowsing && S.bSession && S.Rows.IsEmpty() && !S.bConfirm && S.Note == TEXT("NEW SESSION STARTED."), S.Note);
			Shot(TEXT("ss_4_empty_session"));
			return true;
		});
		Settle();
		Tap(EKeys::Tab);
		Tap(EKeys::Escape);
		Add(2, [this, Check]() { Check(TEXT("keyboard: ESC closes the scores screen"), !ScoreFlow.bBrowsing); return true; });
		// Pad.
		Add(2, [Seed]() { return Seed(); });
		Tap(EKeys::Gamepad_FaceButton_Left);
		Add(3, [this, Check]() { Check(TEXT("pad: X opens the scores on SESSION"), ScoreFlow.bBrowsing && Hud->HighScores.bSession && Hud->bGamepad); return true; });
		Tap(EKeys::Gamepad_RightShoulder);
		Add(3, [this, Check, Shot]()
		{
			Check(TEXT("pad: RB opens START A NEW SESSION?, on CANCEL"), Hud->HighScores.bConfirm && Hud->HighScores.ConfirmChoice == 0);
			Shot(TEXT("ss_5_confirm_pad"));
			return true;
		});
		Settle();
		Tap(EKeys::Gamepad_FaceButton_Right);
		Add(2, [this, Unchanged]() { Unchanged(TEXT("pad: B cancels the confirm and changes nothing"), false); return true; });
		Add(2, [this, Check]() { Check(TEXT("pad: B on the confirm leaves the scores screen open"), ScoreFlow.bBrowsing); return true; });
		Tap(EKeys::Gamepad_RightShoulder);
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Add(2, [Unchanged]() { Unchanged(TEXT("pad: A on CANCEL changes nothing"), false); return true; });
		Tap(EKeys::Gamepad_RightShoulder);
		Tap(EKeys::Gamepad_DPad_Right);
		Add(1, []() { return true; }, 1.2f);
		Tap(EKeys::Gamepad_FaceButton_Bottom);
		Add(3, [this, Started]() { Started(TEXT("scores screen pad")); return true; });
		Tap(EKeys::Gamepad_FaceButton_Right);
		Add(2, [this, Check]() { Check(TEXT("pad: B closes the scores screen"), !ScoreFlow.bBrowsing); return true; });

		// The -TotalledResetHighScores maintenance reset leaves the session board alone. Then leave the profile for the restart check.
		Add(2, [this, Check, Seed, Snap, SessionSnap, Scores]()
		{
			Seed();
			const FString SessionNow = SessionSnap();
			const int64 StartNow = Scores().SessionStart();
			TArray<FHighScoreLevel> Levels;
			HighScoreLevels(Levels);
			ResetHighScores();
			FString Why;
			Check(TEXT("the all-time reset (the command line switch) leaves the session board and its start time unchanged"), SessionSnap() == SessionNow && Scores().SessionStart() == StartNow && !SessionNow.IsEmpty());
			Check(TEXT("the all-time reset still leaves house entries only"), TablesAreHouseOnly(Scores(), Levels, Why), Why);
			FTotalledHighScores OnDisk;
			OnDisk.PathOverride = FTotalledHighScores::GetPath();
			Check(TEXT("the file on disk keeps the session board through the all-time reset"), OnDisk.Load() && SessionSnapshot(OnDisk, Levels) == SessionNow && OnDisk.SessionStart() == StartNow);
			FFileHelper::SaveStringToFile(FString::Printf(TEXT("%lld\n%s"), StartNow, *SessionNow), *TotalledSave::PathFor(TEXT("OptionsTestExpect.txt")));
			return true;
		});

		Add(2, [this]()
		{
			FTotalledSettings& Set = FTotalledSettings::Get();
			Set = Opt->Backup;
			if (Set.bFromFile)
			{
				Set.Save();
			}
			else
			{
				IFileManager::Get().Delete(*FTotalledSettings::FilePath());
			}
			TotalledSettingsApply::Graphics(Set);
			TotalledSettingsApply::World(Set, GetWorld());
			UE_LOG(LogTotalled, Display, TEXT("OptionsTest: DONE pass=%d fail=%d"), Opt->Passes, Opt->Fails);
			FPlatformMisc::RequestExit(false);
			return true;
		});
		O.WaitFrames = O.Steps[0].Frames;
		O.WaitSeconds = O.Steps[0].Seconds;
	}

	// Run the steps: each waits its frames and seconds, then runs until it says it is done.
	if (O.StepIndex >= O.Steps.Num())
	{
		return;
	}
	if (O.WaitFrames > 0 || O.WaitSeconds > 0.0f)
	{
		--O.WaitFrames;
		O.WaitSeconds -= Dt;
		return;
	}
	if (O.Steps[O.StepIndex].Run())
	{
		++O.StepIndex;
		if (O.Steps.IsValidIndex(O.StepIndex))
		{
			O.WaitFrames = O.Steps[O.StepIndex].Frames;
			O.WaitSeconds = O.Steps[O.StepIndex].Seconds;
		}
	}
}
