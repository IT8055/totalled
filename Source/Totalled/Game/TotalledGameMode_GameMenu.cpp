// The GAME MENU of the main menu: a small overlay (RESUME, REPLAYS, OPTIONS, HIGH SCORES, EXIT GAME) with an EXIT TO DESKTOP? step.
// Input is read with Down() and this file's own edge detection, so it never depends on what PollInput has used up.

#include "Game/TotalledGameMode.h"
#include "Game/TotalledAudio.h"
#include "Totalled.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	const TArray<FKey>& GameMenuKeys()
	{
		static const TArray<FKey> Keys = {
			EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
			EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_Special_Right,
			EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::W, EKeys::A, EKeys::S, EKeys::D,
			EKeys::Enter, EKeys::SpaceBar, EKeys::Escape,
		};
		return Keys;
	}

	/** One step of a held direction: at once, again after a pause, then quickly. */
	int32 RepeatDir(int32 Dir, int32& State, float& Next, float Dt)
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
}

bool ATotalledGameMode::TickGameMenu(float Dt)
{
	FGameMenuFlow& G = GameMenuFlow;
	FHudGameMenu& H = Hud->GameMenu;

	// Edges of the navigation keys, every frame, so a key held through another screen is never a fresh press here.
	TSet<FKey> Edges;
	for (const FKey& Key : GameMenuKeys())
	{
		const bool bNow = Down(Key);
		bool& bWas = G.Prev.FindOrAdd(Key);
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

	auto Open = [&](int32 Row, bool bConfirmStep)
	{
		H = FHudGameMenu();
		H.bOpen = true;
		H.bConfirm = bConfirmStep;
		H.Row = Row;
		H.OpenAge = 0.0f;
		H.MoveAge = 0.0f;
		H.StepAge = 0.0f;
		G.VerticalDir = G.HorizontalDir = 0;
		ScoreSound(TEXT("ui_select"));
		UE_LOG(LogTotalled, Display, TEXT("GameMenu: opened on %s"), Row == static_cast<int32>(EGameMenuRow::ExitGame) ? TEXT("EXIT GAME") : TEXT("RESUME"));
	};
	auto Close = [&](const TCHAR* Why, bool bSound)
	{
		H = FHudGameMenu();
		if (bSound)
		{
			ScoreSound(TEXT("ui_back"));
		}
		UE_LOG(LogTotalled, Display, TEXT("GameMenu: closed (%s)"), Why);
	};

	if (!G.bFlagsApplied)
	{
		// Test hooks: -TotalledGameMenu opens it, -TotalledGameMenuRow=<n> picks the row, -TotalledGameMenuConfirm shows the exit step.
		G.bFlagsApplied = true;
		const TCHAR* Cmd = FCommandLine::Get();
		if (FParse::Param(Cmd, TEXT("TotalledGameMenuTest")))
		{
			G.bTest = true;
			BuildGameMenuTest();
		}
		const bool bConfirmFlag = FParse::Param(Cmd, TEXT("TotalledGameMenuConfirm"));
		if (FParse::Param(Cmd, TEXT("TotalledGameMenu")) || bConfirmFlag)
		{
			int32 Row = bConfirmFlag ? static_cast<int32>(EGameMenuRow::ExitGame) : 0;
			FParse::Value(Cmd, TEXT("TotalledGameMenuRow="), Row);
			Open(FMath::Clamp(Row, 0, static_cast<int32>(EGameMenuRow::Count) - 1), bConfirmFlag);
			if (bConfirmFlag)
			{
				H.Choice = FParse::Param(Cmd, TEXT("TotalledGameMenuExitChoice")) ? 1 : 0;
			}
			return true;
		}
	}

	const float LX = TotalledInput::DeadZone(Axis(EKeys::Gamepad_LeftX));
	const float LY = TotalledInput::DeadZone(Axis(EKeys::Gamepad_LeftY));

	if (!H.bOpen)
	{
		// The options screen and the tables have the screen to themselves.
		if (Hud->Options.bOpen || Hud->HighScores.Active() || Hud->Replays.bOpen || ReplaysFlow.PendingWatch != INDEX_NONE || PhaseTime < 0.3f)
		{
			return false;
		}
		const bool bStart = Edge(EKeys::Gamepad_Special_Right);
		if (bStart || In.bBack)
		{
			Hud->bGamepad = bStart || Edge(EKeys::Gamepad_FaceButton_Right);
			Open(bStart ? static_cast<int32>(EGameMenuRow::Resume) : static_cast<int32>(EGameMenuRow::ExitGame), false);
			return true;
		}
		return false;
	}

	// Open. Prompts follow the device last used.
	for (const FKey& Key : Edges)
	{
		Hud->bGamepad = Key.IsGamepadKey();
	}
	if (FMath::Abs(LX) > 0.6f || FMath::Abs(LY) > 0.6f)
	{
		Hud->bGamepad = true;
	}

	const bool bConfirmPressed = Edge(EKeys::Gamepad_FaceButton_Bottom) || Edge(EKeys::Enter) || Edge(EKeys::SpaceBar);
	const bool bBackPressed = Edge(EKeys::Gamepad_FaceButton_Right) || Edge(EKeys::Escape);
	const bool bStartPressed = Edge(EKeys::Gamepad_Special_Right);

	if (H.bConfirm)
	{
		const int32 Side = RepeatDir(
			((Down(EKeys::Gamepad_DPad_Right) || Down(EKeys::Right) || Down(EKeys::D) || LX > 0.6f) ? 1 : 0)
			- ((Down(EKeys::Gamepad_DPad_Left) || Down(EKeys::Left) || Down(EKeys::A) || LX < -0.6f) ? 1 : 0),
			G.HorizontalDir, G.HorizontalNext, Dt);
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
		if (bBackPressed || bStartPressed)
		{
			H.bConfirm = false;
			H.StepAge = 0.0f;
			ScoreSound(TEXT("ui_back"));
			UE_LOG(LogTotalled, Display, TEXT("GameMenu: exit cancelled (back)"));
		}
		else if (bConfirmPressed)
		{
			if (H.Choice == 1)
			{
				ExitToDesktop();
			}
			else
			{
				H.bConfirm = false;
				H.StepAge = 0.0f;
				ScoreSound(TEXT("ui_back"));
				UE_LOG(LogTotalled, Display, TEXT("GameMenu: exit cancelled"));
			}
		}
		return true;
	}

	const int32 Rows = static_cast<int32>(EGameMenuRow::Count);
	const int32 Step = RepeatDir(
		((Down(EKeys::Gamepad_DPad_Down) || Down(EKeys::Down) || Down(EKeys::S) || LY < -0.6f) ? 1 : 0)
		- ((Down(EKeys::Gamepad_DPad_Up) || Down(EKeys::Up) || Down(EKeys::W) || LY > 0.6f) ? 1 : 0),
		G.VerticalDir, G.VerticalNext, Dt);
	if (Step != 0)
	{
		H.Row = (H.Row + Step + Rows) % Rows;
		H.MoveAge = 0.0f;
		ScoreSound(TEXT("ui_move"));
	}

	if (bBackPressed || bStartPressed)
	{
		Close(TEXT("back"), true);
	}
	else if (bConfirmPressed)
	{
		switch (static_cast<EGameMenuRow>(H.Row))
		{
		case EGameMenuRow::Resume:
			Close(TEXT("resume"), true);
			break;
		case EGameMenuRow::Replays:
			Close(TEXT("replays"), false);
			ReplaysFlow.bRequestOpen = true;
			break;
		case EGameMenuRow::Options:
			Close(TEXT("options"), false);
			SetOptionsOpen(true);
			break;
		case EGameMenuRow::HighScores:
			Close(TEXT("high scores"), false);
			ScoreFlow.bRequestBrowse = true;
			break;
		default:
			H.bConfirm = true;
			H.Choice = 0;
			H.StepAge = 0.0f;
			ScoreSound(TEXT("ui_select"));
			UE_LOG(LogTotalled, Display, TEXT("GameMenu: asking to exit"));
			break;
		}
	}
	return true;
}

void ATotalledGameMode::ExitToDesktop()
{
	UE_LOG(LogTotalled, Display, TEXT("GameMenu: exit to desktop requested"));
	FPlatformMisc::RequestExit(false);
	if (GameMenuFlow.bTest)
	{
		GameMenuTestCheck(TEXT("EXIT requests exit"), true);
		UE_LOG(LogTotalled, Display, TEXT("GameMenuTest: DONE pass=%d fail=%d"), GameMenuFlow.Passes, GameMenuFlow.Fails);
		GameMenuFlow.bTest = false;
	}
}

// ---------------------------------------------------------------------------------------------
// -TotalledGameMenuTest

void ATotalledGameMode::GameMenuTestCheck(const FString& Name, bool bOk)
{
	FGameMenuFlow& G = GameMenuFlow;
	(bOk ? G.Passes : G.Fails)++;
	UE_LOG(LogTotalled, Display, TEXT("GameMenuTest: %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Name);
}

void ATotalledGameMode::TickGameMenuTestSteps()
{
	FGameMenuFlow& G = GameMenuFlow;
	// Let the menu settle first.
	if (Phase == ETotalledPhase::Menu && PhaseTime < 2.0f && G.StepIndex == 0)
	{
		return;
	}
	if (G.WaitFrames > 0)
	{
		--G.WaitFrames;
		return;
	}
	if (G.StepIndex >= G.Steps.Num())
	{
		return;
	}
	const FGameMenuFlow::FStep& Step = G.Steps[G.StepIndex++];
	Step.Run();
	G.WaitFrames = Step.Frames;
}

void ATotalledGameMode::BuildGameMenuTest()
{
	UE_LOG(LogTotalled, Display, TEXT("GameMenuTest: start"));
	APlayerController* PC = GetWorld()->GetFirstPlayerController();

	auto Add = [this](int32 Frames, TFunction<void()> Run)
	{
		GameMenuFlow.Steps.Add({Frames, MoveTemp(Run)});
	};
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
	};
	// A press held for a few frames, then released, so every system sees both edges.
	auto Tap = [Add, Inject](const FKey& Key)
	{
		Add(4, [Inject, Key]() { Inject(Key, 1.0f); });
		Add(6, [Inject, Key]() { Inject(Key, 0.0f); });
	};
	auto Check = [this, Add](const FString& Name, TFunction<bool()> Test)
	{
		Add(1, [this, Name, Test]() { GameMenuTestCheck(Name, Test()); });
	};

	auto IsClosed = [this]() { return Phase == ETotalledPhase::Menu && !Hud->GameMenu.bOpen && !Hud->Options.bOpen && !Hud->HighScores.Active() && !Hud->Replays.bOpen; };
	auto IsList = [this](int32 Row) { return Phase == ETotalledPhase::Menu && Hud->GameMenu.bOpen && !Hud->GameMenu.bConfirm && Hud->GameMenu.Row == Row; };
	auto IsConfirm = [this](int32 Choice) { return Phase == ETotalledPhase::Menu && Hud->GameMenu.bOpen && Hud->GameMenu.bConfirm && Hud->GameMenu.Choice == Choice; };
	const FKey Start = EKeys::Gamepad_Special_Right;
	const FKey PadA = EKeys::Gamepad_FaceButton_Bottom;
	const FKey PadB = EKeys::Gamepad_FaceButton_Right;

	Check(TEXT("starts closed on the main menu"), IsClosed);

	// Opening and moving.
	Tap(Start);
	Check(TEXT("Start opens the game menu on RESUME"), [IsList]() { return IsList(0); });
	Check(TEXT("opening with a pad switches to pad prompts"), [this]() { return Hud->bGamepad; });
	Tap(EKeys::Gamepad_DPad_Up);
	Check(TEXT("D-pad up from RESUME wraps to EXIT GAME"), [IsList]() { return IsList(4); });
	Tap(EKeys::Gamepad_DPad_Down);
	Check(TEXT("D-pad down from EXIT GAME wraps to RESUME"), [IsList]() { return IsList(0); });
	Tap(EKeys::W);
	Check(TEXT("W moves up (wraps to EXIT GAME)"), [IsList]() { return IsList(4); });
	Check(TEXT("a key press switches to keyboard prompts"), [this]() { return !Hud->bGamepad; });
	Tap(EKeys::S);
	Check(TEXT("S moves down (wraps to RESUME)"), [IsList]() { return IsList(0); });
	Tap(EKeys::Down);
	Check(TEXT("arrow down moves to REPLAYS"), [IsList]() { return IsList(1); });
	Tap(EKeys::Up);
	Check(TEXT("arrow up moves to RESUME"), [IsList]() { return IsList(0); });
	Add(4, [Inject]() { Inject(EKeys::Gamepad_LeftY, -1.0f); });
	Add(6, [Inject]() { Inject(EKeys::Gamepad_LeftY, 0.0f); });
	Check(TEXT("left stick down moves to REPLAYS"), [IsList]() { return IsList(1); });
	Add(4, [Inject]() { Inject(EKeys::Gamepad_LeftY, 1.0f); });
	Add(6, [Inject]() { Inject(EKeys::Gamepad_LeftY, 0.0f); });
	Check(TEXT("left stick up moves to RESUME"), [IsList]() { return IsList(0); });

	// Closing, and what a closing press must not do.
	Tap(PadA);
	Check(TEXT("A on RESUME closes without starting a level"), IsClosed);
	Tap(PadB);
	Check(TEXT("pad B opens the game menu on EXIT GAME"), [IsList]() { return IsList(4); });
	Tap(PadB);
	Check(TEXT("pad B closes it without leaving the menu"), IsClosed);
	Tap(EKeys::Escape);
	Check(TEXT("ESC opens the game menu on EXIT GAME"), [IsList]() { return IsList(4); });
	Check(TEXT("ESC does not switch to pad prompts"), [this]() { return !Hud->bGamepad; });
	Tap(EKeys::Escape);
	Check(TEXT("ESC closes it"), IsClosed);
	Tap(Start);
	Tap(Start);
	Check(TEXT("Start closes it"), IsClosed);
	Tap(Start);
	Tap(EKeys::Enter);
	Check(TEXT("Enter on RESUME closes without starting a level"), IsClosed);
	Tap(Start);
	Tap(EKeys::SpaceBar);
	Check(TEXT("Space on RESUME closes without starting a level"), IsClosed);

	// REPLAYS, OPTIONS and HIGH SCORES.
	Tap(Start);
	Tap(EKeys::Gamepad_DPad_Down);
	Tap(PadA);
	Check(TEXT("REPLAYS closes the game menu and opens the saved replays"), [this]() { return Phase == ETotalledPhase::Menu && Hud->Replays.bOpen && !Hud->GameMenu.bOpen; });
	Tap(PadB);
	Check(TEXT("closing the replays returns to the plain menu"), IsClosed);
	Tap(Start);
	Tap(EKeys::Gamepad_DPad_Down);
	Tap(EKeys::Gamepad_DPad_Down);
	Tap(PadA);
	Check(TEXT("OPTIONS closes the game menu and opens the options screen"), [this]() { return Phase == ETotalledPhase::Menu && Hud->Options.bOpen && !Hud->GameMenu.bOpen; });
	Tap(EKeys::Escape);
	Check(TEXT("closing the options returns to the plain menu"), IsClosed);
	Tap(Start);
	Tap(EKeys::Down);
	Tap(EKeys::Down);
	Tap(EKeys::Down);
	Tap(EKeys::SpaceBar);
	Check(TEXT("HIGH SCORES closes the game menu and opens the tables"), [this]() { return Phase == ETotalledPhase::Menu && Hud->HighScores.Mode == EHudScoresMode::Browse && !Hud->GameMenu.bOpen; });
	Tap(PadB);
	Check(TEXT("closing the tables returns to the plain menu"), IsClosed);

	// EXIT GAME and its confirm step.
	Tap(Start);
	Tap(EKeys::Gamepad_DPad_Up);
	Tap(PadA);
	Check(TEXT("EXIT GAME shows the confirm step with CANCEL selected"), [IsConfirm]() { return IsConfirm(0); });
	Tap(EKeys::Gamepad_DPad_Right);
	Check(TEXT("D-pad right selects EXIT"), [IsConfirm]() { return IsConfirm(1); });
	Tap(EKeys::A);
	Check(TEXT("A key selects CANCEL"), [IsConfirm]() { return IsConfirm(0); });
	Tap(EKeys::D);
	Check(TEXT("D key selects EXIT"), [IsConfirm]() { return IsConfirm(1); });
	Tap(EKeys::Left);
	Check(TEXT("arrow left selects CANCEL"), [IsConfirm]() { return IsConfirm(0); });
	Tap(PadA);
	Check(TEXT("CANCEL returns to the list on EXIT GAME"), [IsList]() { return IsList(4); });
	Tap(PadA);
	Tap(PadB);
	Check(TEXT("B returns from the confirm step to the list"), [IsList]() { return IsList(4); });
	Tap(EKeys::Enter);
	Tap(EKeys::Escape);
	Check(TEXT("ESC returns from the confirm step to the list"), [IsList]() { return IsList(4); });
	Tap(PadA);
	Tap(EKeys::Gamepad_DPad_Right);
	Check(TEXT("confirm step ready on EXIT"), [IsConfirm]() { return IsConfirm(1); });
	// The final press: ExitToDesktop() logs the last check and the DONE line, then the process ends.
	Tap(PadA);
	Add(120, []() {});
	Add(1, [this]() { GameMenuTestCheck(TEXT("EXIT requests exit (never reached)"), false); UE_LOG(LogTotalled, Display, TEXT("GameMenuTest: DONE pass=%d fail=%d"), GameMenuFlow.Passes, GameMenuFlow.Fails); FPlatformMisc::RequestExit(false); });
}
