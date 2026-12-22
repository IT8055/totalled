// The pause menu of an attempt: PAUSED over the frozen game, with RESUME, RESTART, OPTIONS and MAIN MENU.
// The game itself is paused through the engine, so physics, traffic, debris and world sounds all stand still, and
// ATotalledGameMode::Tick runs nothing but TickPause until it closes. Input is read with Down() and this file's own
// edge detection, like the GAME MENU of the main menu.

#include "Game/TotalledGameMode.h"
#include "Game/TotalledAudio.h"
#include "Game/TotalledInput.h"
#include "Totalled.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TArray<FKey>& PauseKeys()
	{
		static const TArray<FKey> Keys = {
			EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down,
			EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_Special_Right,
			EKeys::Up, EKeys::Down, EKeys::W, EKeys::S,
			EKeys::Enter, EKeys::SpaceBar, EKeys::Escape,
		};
		return Keys;
	}

	/** One step of a held direction: at once, again after a pause, then quickly. */
	int32 PauseRepeat(int32 Dir, int32& State, float& Next, float Dt)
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

void ATotalledGameMode::OpenPause()
{
	if (bPauseOpen)
	{
		return;
	}
	bPauseOpen = true;
	Hud->Pause = FHudPause();
	Hud->Pause.bOpen = true;
	Hud->Pause.OpenAge = 0.0f;
	Hud->Pause.MoveAge = 0.0f;
	Hud->RestartHold = 0.0f;
	RestartHold = 0.0f;
	PauseFlow.VerticalDir = 0;
	// Every key that is down now counts as seen, so the press that opened the menu cannot also pick a row.
	for (const FKey& Key : PauseKeys())
	{
		PauseFlow.Prev.Add(Key, Down(Key));
	}
	UGameplayStatics::SetGamePaused(this, true);
	PauseLoops(true);
	ScoreSound(TEXT("ui_select"));
	UE_LOG(LogTotalled, Display, TEXT("Pause: opened in phase %d at %.2f s, game paused=%d"), static_cast<int32>(Phase), PhaseTime, UGameplayStatics::IsGamePaused(this) ? 1 : 0);
}

void ATotalledGameMode::ClosePause(const TCHAR* Why)
{
	if (!bPauseOpen)
	{
		return;
	}
	if (Hud->Options.bOpen)
	{
		SetOptionsOpen(false);
	}
	bPauseOpen = false;
	Hud->Pause = FHudPause();
	PauseFlow.bTestRunning = false;
	UGameplayStatics::SetGamePaused(this, false);
	PauseLoops(false);
	UE_LOG(LogTotalled, Display, TEXT("Pause: closed (%s) in phase %d at %.2f s"), Why, static_cast<int32>(Phase), PhaseTime);
}

void ATotalledGameMode::PauseLoops(bool bPause)
{
	// The engine note and the tally reel would drone on through the pause. The music plays on, quieter.
	if (EngineLoop)
	{
		EngineLoop->SetPaused(bPause);
	}
	if (RollLoop)
	{
		RollLoop->SetPaused(bPause);
	}
	if (MusicLoop)
	{
		MusicLoop->AdjustVolume(0.25f, bPause ? MusicVolumeNow * 0.5f : MusicVolumeNow);
	}
}

void ATotalledGameMode::PauseDo(EPauseRow Row)
{
	switch (Row)
	{
	case EPauseRow::Resume:
		ScoreSound(TEXT("ui_back"));
		ClosePause(TEXT("resume"));
		break;
	case EPauseRow::Restart:
		ScoreSound(TEXT("ui_select"));
		ClosePause(TEXT("restart"));
		AfterLoadingNotice(TEXT("RESTARTING..."), false, [this]() { StartAttempt(); });
		break;
	case EPauseRow::Options:
		SetOptionsOpen(true);
		break;
	case EPauseRow::MainMenu:
		ScoreSound(TEXT("ui_back"));
		ClosePause(TEXT("main menu"));
		EnterPhase(ETotalledPhase::Menu);
		break;
	default:
		break;
	}
}

void ATotalledGameMode::PauseTestKey(const FKey& Key, bool bDown)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FViewport* Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(PC->GetPlatformUserId());
	PC->InputKey(FInputKeyEventArgs(Viewport, Device, Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
}

void ATotalledGameMode::PauseTestTap(const FKey& Key)
{
	PauseTestKey(Key, true);
	PauseFlow.TestReleases.Add(TPair<FKey, int32>(Key, 6));
}

void ATotalledGameMode::TickPauseTestKeys()
{
	for (int32 Index = PauseFlow.TestReleases.Num() - 1; Index >= 0; --Index)
	{
		if (--PauseFlow.TestReleases[Index].Value <= 0)
		{
			PauseTestKey(PauseFlow.TestReleases[Index].Key, false);
			PauseFlow.TestReleases.RemoveAt(Index);
		}
	}
}

void ATotalledGameMode::TickPause(float Dt)
{
	FPauseFlow& F = PauseFlow;
	FHudPause& H = Hud->Pause;

	// Keeps the held state of every control fresh, so a button held through the pause is not a new press when it ends.
	PollInput();

	TSet<FKey> Edges;
	for (const FKey& Key : PauseKeys())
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

	// The options screen runs every frame, open or not, so its own key edges stay fresh.
	const bool bOptionsWereOpen = Hud->Options.bOpen;
	TickOptions(Dt);

	if (F.bTestRunning && F.TestStage >= 10)
	{
		// -TotalledPauseDo=keys: the buttons themselves, so the test covers reading the pad while the game is paused.
		F.TestAge += Dt;
		if (F.TestStage == 10 && F.TestAge >= F.TestFor * 0.3f)
		{
			F.TestStage = 11;
			PauseTestTap(EKeys::Gamepad_DPad_Down);
		}
		else if (F.TestStage == 11 && F.TestAge >= F.TestFor * 0.7f)
		{
			F.TestStage = 12;
			UE_LOG(LogTotalled, Display, TEXT("Pause: keys test %s, row %d after one press down (RESTART is row %d)"),
				H.Row == static_cast<int32>(EPauseRow::Restart) ? TEXT("PASS") : TEXT("FAIL"), H.Row, static_cast<int32>(EPauseRow::Restart));
			PauseTestTap(EKeys::Gamepad_FaceButton_Bottom);
		}
	}
	else if (F.bTestRunning)
	{
		// -TotalledPauseAt: stay paused for TestFor seconds, showing the row first, then do it.
		F.TestAge += Dt;
		const FString Do = F.TestDo.ToLower();
		const EPauseRow Row = Do == TEXT("restart") ? EPauseRow::Restart : Do == TEXT("menu") ? EPauseRow::MainMenu : Do == TEXT("options") ? EPauseRow::Options : EPauseRow::Resume;
		if (F.TestStage == 0 && F.TestAge >= F.TestFor * 0.3f)
		{
			F.TestStage = 1;
			H.Row = static_cast<int32>(Row);
			H.MoveAge = 0.0f;
			if (Row == EPauseRow::Options)
			{
				PauseDo(EPauseRow::Options);
			}
		}
		else if (F.TestStage == 1 && Row == EPauseRow::Options && F.TestAge >= F.TestFor * 0.7f)
		{
			F.TestStage = 2;
			SetOptionsOpen(false);
			H.Row = static_cast<int32>(EPauseRow::Resume);
		}
		else if (F.TestAge >= F.TestFor)
		{
			UE_LOG(LogTotalled, Display, TEXT("Pause: test does %s after %.1f s, still paused=%d"), *Do, F.TestAge, UGameplayStatics::IsGamePaused(this) ? 1 : 0);
			PauseDo(Row == EPauseRow::Options ? EPauseRow::Resume : Row);
		}
		return;
	}

	if (bOptionsWereOpen || Hud->Options.bOpen)
	{
		// The options own the input, and the press that closed them must not act here.
		F.VerticalDir = 0;
		return;
	}

	for (const FKey& Key : Edges)
	{
		Hud->bGamepad = Key.IsGamepadKey();
	}
	const float LY = TotalledInput::DeadZone(Axis(EKeys::Gamepad_LeftY));
	if (FMath::Abs(LY) > 0.6f)
	{
		Hud->bGamepad = true;
	}

	const int32 Rows = static_cast<int32>(EPauseRow::Count);
	const int32 Step = PauseRepeat(
		((Down(EKeys::Gamepad_DPad_Down) || Down(EKeys::Down) || Down(EKeys::S) || LY < -0.6f) ? 1 : 0)
		- ((Down(EKeys::Gamepad_DPad_Up) || Down(EKeys::Up) || Down(EKeys::W) || LY > 0.6f) ? 1 : 0),
		F.VerticalDir, F.VerticalNext, Dt);
	if (Step != 0)
	{
		H.Row = (H.Row + Step + Rows) % Rows;
		H.MoveAge = 0.0f;
		ScoreSound(TEXT("ui_move"));
	}

	// The pause menu has just opened: a moment before it takes a press, so a button mashed in the crash does not pick a row.
	if (H.OpenAge < 0.2f)
	{
		return;
	}
	if (Edge(EKeys::Gamepad_FaceButton_Right) || Edge(EKeys::Escape) || Edge(EKeys::Gamepad_Special_Right))
	{
		PauseDo(EPauseRow::Resume);
	}
	else if (Edge(EKeys::Gamepad_FaceButton_Bottom) || Edge(EKeys::Enter) || Edge(EKeys::SpaceBar))
	{
		PauseDo(static_cast<EPauseRow>(H.Row));
	}
}
