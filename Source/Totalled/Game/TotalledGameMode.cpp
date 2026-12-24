#include "Game/TotalledGameMode.h"
#include "Game/TotalledEnvironment.h"
#include "Game/TotalledGameInstance.h"
#include "Game/TotalledGarage.h"
#include "Game/TotalledGround.h"
#include "Game/TotalledLevelList.h"
#include "Game/TotalledAudio.h"
#include "Game/TotalledBackdrop.h"
#include "Game/TotalledRamp.h"
#include "Game/TotalledReplay.h"
#include "Game/TotalledSettings.h"
#include "UI/STotalledHud.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

namespace
{
	const float IntroTime = 3.0f;
	const float CmsToMph = 0.0223694f;

	// The menu's vehicle studio stands far above the level, and only the picker's own camera can see it.
	const FVector ShowcaseOrigin(0.0, 0.0, 150000.0);
	// Twice the size the picture is drawn at on a 1080p screen.
	const int32 ShowcasePixelsX = 884;
	const int32 ShowcasePixelsY = 460;
	const float ShowcaseFov = 30.0f;
	const float ShowcaseElevation = 12.0f;
	// The back wall stands this far behind the turntable (cm).
	const float ShowcaseWallX = 1200.0f;

	float DeadZone(float V)
	{
		// The options screen's STICK DEAD ZONE; 0.18 unless the player changed it.
		return TotalledInput::DeadZone(V);
	}
}

ATotalledGameMode::ATotalledGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// Keep ticking at full rate while the world is in slow motion.
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = nullptr;
}

namespace
{
	/** -TotalledAutoSwerve=<s>: the unattended driver turns hard across the road at this level time, for a crash far from the pack. */
	float GAutoSwerveAt = -1.0f;
	/** -TotalledRetryLate=<s>: with -TotalledHoldRestart, the unattended driver sets off this much later on the second attempt. */
	float GRetryLate = 0.0f;
	bool bTestRetry = false;
	/** -TotalledCam=back,up,ahead,lookz: try a chase camera without rebuilding. */
	float GCamTry[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	bool bCamTry = false;
	/** -TotalledCamLog: report how well the pile-up camera keeps the player's wreck in the picture. */
	bool bCamLog = false;
	/** -TotalledWreckSeek: with -TotalledAuto, the unattended wreck steers at the nearest uncollected wreck token. */
	bool bWreckSeek = false;
	bool bAutoLaneLogged = false;
}

void ATotalledGameMode::StartPlay()
{
	Super::StartPlay();

	FParse::Value(FCommandLine::Get(), TEXT("TotalledAutoSwerve="), GAutoSwerveAt);
	FParse::Value(FCommandLine::Get(), TEXT("TotalledRetryLate="), GRetryLate);
	bCamLog = FParse::Param(FCommandLine::Get(), TEXT("TotalledCamLog"));
	bWreckSeek = FParse::Param(FCommandLine::Get(), TEXT("TotalledWreckSeek"));
	FString CamTry;
	if (FParse::Value(FCommandLine::Get(), TEXT("TotalledCam="), CamTry, false))
	{
		TArray<FString> Parts;
		CamTry.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() == 4)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				GCamTry[i] = FCString::Atof(*Parts[i]);
			}
			bCamTry = true;
		}
	}

	FString StartLevel;
	FParse::Value(FCommandLine::Get(), TEXT("TotalledLevel="), StartLevel);
	bAuto = FParse::Param(FCommandLine::Get(), TEXT("TotalledAuto"));
	FParse::Value(FCommandLine::Get(), TEXT("TotalledAutoLane="), AutoLaneId);
	FParse::Value(FCommandLine::Get(), TEXT("TotalledOverview="), OverviewHeightM);
	FParse::Value(FCommandLine::Get(), TEXT("TotalledOverviewX="), OverviewAtM.X);
	FParse::Value(FCommandLine::Get(), TEXT("TotalledOverviewY="), OverviewAtM.Y);
	bIdle = FParse::Param(FCommandLine::Get(), TEXT("TotalledIdle"));
	bAuto = bAuto || bIdle;
	FParse::Value(FCommandLine::Get(), TEXT("TotalledShots="), ShotDir);
	FParse::Value(FCommandLine::Get(), TEXT("TotalledShotEvery="), ShotEvery);
	FParse::Value(FCommandLine::Get(), TEXT("TotalledShotCount="), ShotCount);

	UWorld* World = GetWorld();
	Environment = World->SpawnActor<ATotalledEnvironment>(ATotalledEnvironment::StaticClass(), FTransform::Identity);
	Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(CamPos));
	Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		PC->SetViewTarget(Camera);
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}

	Hud = MakeShared<FTotalledHudState>();
	Scoring = MakeShared<FTotalledScoring>();
	Scoring->Init(World, Hud);
	Scoring->PopupCallback = [this](const FVector& At, const FString& Label, int32 Amount, int32 Tier)
	{
		AddPopup(At, Label, Amount, Tier);
		Flash = FMath::Max(Flash, 0.25f);
		Rumble(0.7f, 0.25f);
	};
	if (GEngine && GEngine->GameViewport)
	{
		SAssignNew(HudWidget, STotalledHud);
		HudWidget->SetState(Hud);
		GEngine->GameViewport->AddViewportWidgetContent(HudWidget.ToSharedRef(), 10);
	}

	Replay = NewObject<UTotalledReplay>(this);
	Replay->Init(this);

	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
	{
		VW->OnAnyDamage.AddUObject(this, &ATotalledGameMode::HandleAnyDamage);
		VW->OnExplosion.AddUObject(this, &ATotalledGameMode::HandleExplosion);
	}

	// Which levels exist on disk.
	const UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());

	// Vehicle choice: the last one used if it is still open, and the test hooks.
	{
		FString Forced;
		FString MenuPick;
		FParse::Value(FCommandLine::Get(), TEXT("TotalledVehicle="), Forced);
		FParse::Value(FCommandLine::Get(), TEXT("TotalledMenuVehicle="), MenuPick);
		FParse::Value(FCommandLine::Get(), TEXT("TotalledMenuConfirm="), TestMenuConfirmAt);
		FParse::Value(FCommandLine::Get(), TEXT("TotalledMenuStep="), TestMenuStepAt);
		FParse::Value(FCommandLine::Get(), TEXT("TotalledHoldRestart="), TestRestartAt);
		FParse::Value(FCommandLine::Get(), TEXT("TotalledPauseAt="), PauseFlow.TestAt);
		FParse::Value(FCommandLine::Get(), TEXT("TotalledPauseFor="), PauseFlow.TestFor);
		FParse::Value(FCommandLine::Get(), TEXT("TotalledPauseDo="), PauseFlow.TestDo);
		auto Resolve = [](const FString& Text) -> FName
		{
			for (const FGarageVehicle& V : TotalledGarage::All())
			{
				if (V.Id == FName(*Text) || V.Model == FName(*Text))
				{
					return V.Id;
				}
			}
			return NAME_None;
		};
		ForcedVehicle = Forced.IsEmpty() ? FName(NAME_None) : Resolve(Forced);
		if (!Forced.IsEmpty() && ForcedVehicle.IsNone())
		{
			UE_LOG(LogTotalled, Warning, TEXT("-TotalledVehicle=%s is not in the roster"), *Forced);
		}
		MenuVehicle = TotalledGarage::Starter().Id;
		if (GI && !GI->Garage.Selected.IsNone() && GI->Garage.IsUnlocked(GI->Garage.Selected))
		{
			MenuVehicle = GI->Garage.Selected;
		}
		if (!ForcedVehicle.IsNone())
		{
			MenuVehicle = ForcedVehicle;
		}
		if (!MenuPick.IsEmpty() && !Resolve(MenuPick).IsNone())
		{
			MenuVehicle = Resolve(MenuPick);
		}
	}
	for (const FString& Id : TotalledLevels::All())
	{
		if (!TotalledLevels::IsInstalled(Id))
		{
			// A listed level whose file is not there yet (a later download, say) is simply left out.
			UE_LOG(LogTotalled, Display, TEXT("Level %s is not installed, left out of the menu"), *Id);
			continue;
		}
		FString Error;
		TSharedPtr<FLevelDef> Def = FLevelDef::Load(Id, Error);
		if (!Def.IsValid())
		{
			UE_LOG(LogTotalled, Warning, TEXT("Level %s not available: %s"), *Id, *Error);
			continue;
		}
		FHudMenuLevel Info;
		Info.Name = Def->Name;
		Info.Subtitle = Def->Subtitle;
		Info.Best = GI ? GI->GetBestScore(Id) : 0;
		Info.BestMedal = MedalFor(*Def, Info.Best);
		Info.Bronze = Def->Bronze;
		Info.Silver = Def->Silver;
		Info.Gold = Def->Gold;
		Info.Platinum = Def->Platinum;
		LevelIds.Add(Id);
		MenuInfo.Add(Info);
	}
	// -TotalledLevel=<id> can also start a level file that is not on the menu yet, so a new level can be tried out.
	if (!StartLevel.IsEmpty() && !LevelIds.Contains(StartLevel))
	{
		FString Error;
		if (TSharedPtr<FLevelDef> Def = FLevelDef::Load(StartLevel, Error))
		{
			FHudMenuLevel Info;
			Info.Name = Def->Name;
			Info.Subtitle = Def->Subtitle;
			Info.Best = GI ? GI->GetBestScore(StartLevel) : 0;
			Info.BestMedal = MedalFor(*Def, Info.Best);
			Info.Bronze = Def->Bronze;
			Info.Silver = Def->Silver;
			Info.Gold = Def->Gold;
			Info.Platinum = Def->Platinum;
			LevelIds.Add(StartLevel);
			MenuInfo.Add(Info);
		}
	}
	if (LevelIds.Num() == 0)
	{
		UE_LOG(LogTotalled, Error, TEXT("No levels found in %s"), *(UVoxelLibrary::GetDataDir() / TEXT("Levels")));
		return;
	}
	ScoresStartup();

	// -TotalledMenuLevel=<id> opens the menu on that level (for screenshots); -TotalledLevel=<id> starts it straight away.
	FString MenuLevel;
	FParse::Value(FCommandLine::Get(), TEXT("TotalledMenuLevel="), MenuLevel);
	const int32 StartIndex = FMath::Max(0, LevelIds.IndexOfByKey(StartLevel.IsEmpty() ? MenuLevel : StartLevel));
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		// The saved soundtrack and sound set go on before the first note plays.
		Audio->SetStyles(FTotalledSettings::Get().MusicStyle, FTotalledSettings::Get().SoundStyle);
		Audio->OnStylesChanged.AddUObject(this, &ATotalledGameMode::OnAudioStylesChanged);
	}
	if (StartLevel.IsEmpty() && !bAuto)
	{
		// The window has shown nothing yet, and building the first level takes seconds: put the start-up card up first.
		// The saved window mode goes on now, so the window does not change shape after the wait.
		if (FTotalledSettings::Get().bFromFile)
		{
			TotalledSettingsApply::Display(FTotalledSettings::Get());
		}
		AfterLoadingNotice(TEXT("LOADING..."), true, [this, StartIndex]()
		{
			LoadLevel(StartIndex);
			EnterPhase(ETotalledPhase::Menu);
			StartOptions();
		});
		return;
	}
	LoadLevel(StartIndex);
	StartAttempt();
	StartOptions();
}

void ATotalledGameMode::AfterLoadingNotice(const FString& Text, bool bFullScreen, TFunction<void()> Work)
{
	if (bAuto || PendingWork || !Hud.IsValid())
	{
		// Nobody to tell in an unattended run, and only one piece of work waits at a time.
		Work();
		return;
	}
	Hud->Loading = bFullScreen ? 2 : 1;
	Hud->LoadingText = Text;
	PendingWork = MoveTemp(Work);
	PendingWorkFrames = 2;
	PendingWorkAge = 0.0f;
}

void ATotalledGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Replay)
	{
		Replay->Shutdown();
	}
	if (HudWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
	}
	HudWidget.Reset();
	Super::EndPlay(EndPlayReason);
}

FString ATotalledGameMode::MedalFor(const FLevelDef& Def, int64 Score)
{
	if (Score >= Def.Platinum)
	{
		return TEXT("PLATINUM");
	}
	if (Score >= Def.Gold)
	{
		return TEXT("GOLD");
	}
	if (Score >= Def.Silver)
	{
		return TEXT("SILVER");
	}
	if (Score >= Def.Bronze)
	{
		return TEXT("BRONZE");
	}
	return FString();
}

bool ATotalledGameMode::LoadLevel(int32 Index)
{
	if (!LevelIds.IsValidIndex(Index))
	{
		return false;
	}
	if (Level)
	{
		Level->Teardown();
		Level->Destroy();
		Level = nullptr;
	}
	LevelIndex = Index;
	Level = GetWorld()->SpawnActor<ATotalledLevel>(ATotalledLevel::StaticClass(), FTransform::Identity);
	Level->SetPlayerVehicle(ActiveVehicle());
	FString Error;
	if (!Level->BuildLevel(LevelIds[Index], Error))
	{
		UE_LOG(LogTotalled, Error, TEXT("Level %s failed to build: %s"), *LevelIds[Index], *Error);
		Level->Destroy();
		Level = nullptr;
		return false;
	}
	Level->OnPlayerTotalled.AddUObject(this, &ATotalledGameMode::HandlePlayerTotalled);
	Level->OnVehicleInvolved.AddUObject(this, &ATotalledGameMode::HandleVehicleInvolved);
	Scoring->SetLevel(Level);

	const FLevelDef& Def = Level->GetDef();
	if (Environment)
	{
		Environment->Configure(Def.SunPitch, Def.SunYaw, Def.SunColor, Def.SunIntensity, Def.SkyIntensity, Def.FogColor);
	}
	if (UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance()))
	{
		GI->CurrentLevelId = LevelIds[Index];
	}
	Hud->LevelName = Def.Name;
	Hud->LevelSubtitle = Def.Subtitle;
	Hud->Hint = Def.Hint;
	SmoothCentre = FVector(Def.Focus.X, Def.Focus.Y, 0.0);
	return true;
}

void ATotalledGameMode::StartAttempt()
{
	if (!Level)
	{
		return;
	}
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		// Loaded now so the detonation does not wait on it: a small car's blast is the first thing to use this sound.
		Audio->Find(TEXT("explosion_big"));
		Audio->Find(TEXT("detonation"));
	}
	// A locked vehicle can never get this far: the menu refuses it, and ActiveVehicle falls back to the coupe.
	const FName Active = ActiveVehicle();
	const bool bVehicleChanged = Level->GetPlayerVehicleId() != Active;
	Level->SetPlayerVehicle(Active);
	DestroyShowcase();
	if (bVehicleChanged || Level->GetLevelTime() > 0.05f)
	{
		Level->ResetLevel();
	}
	PeakSpeed = 0.0f;
	Hud->Garage.Noun = Level->GetPlayerNoun();
	Hud->Garage.UnlockedName.Reset();
	SetDilation(1.0f);
	Dilation = 1.0f;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
	StopLoop(EngineLoop, 0.05f);
	StopLoop(RollLoop, 0.05f);

	bDetonated = false;
	bDetonateAnnounced = false;
	AutoLane.Reset();
	PileupGameTime = 0.0f;
	SettledFor = 0.0f;
	LiveTarget = 0;
	LiveShown = 0.0;
	PopupShown.Reset();
	PopupWorld.Reset();
	Hud->Popups.Reset();
	Hud->TallyLines.Reset();
	Hud->Medal.Reset();
	Hud->bNewBest = false;
	Hud->bShowResultPrompts = false;
	Hud->ReelState = 0;
	Hud->FocusLabel.Reset();
	Hud->LiveTotal = 0;
	Hud->TallyTotal = 0;
	Hud->bDetonated = false;
	Hud->bDetonateReady = false;
	Hud->VehiclesInvolved = 0;
	Scoring->BeginAttempt();
	if (!RampJumps.IsValid())
	{
		RampJumps = MakeShared<FTotalledRampJumps>();
	}
	RampJumps->Reset(this, Hud, LevelIds.IsValidIndex(LevelIndex) ? LevelIds[LevelIndex] : FString(), Active, Level->GetPlayer());
	LastCountdown = -1;
	Shake = 0.0f;
	Flash = 0.0f;
	if (const AVoxelVehicle* Player = Level->GetPlayer())
	{
		ChaseYaw = Player->GetActorRotation().Yaw;
	}
	EnterPhase(ETotalledPhase::Intro);
}

void ATotalledGameMode::EnterPhase(ETotalledPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.0f;
	Hud->Phase = NewPhase;
	Hud->PhaseTime = 0.0f;

	switch (NewPhase)
	{
	case ETotalledPhase::Menu:
		SetDilation(1.0f);
		StopLoop(EngineLoop);
		StopLoop(RollLoop);
		PlayMusic(TEXT("music_menu_loop"), 0.55f);
		Hud->MenuLevels = MenuInfo;
		Hud->MenuIndex = LevelIndex;
		RefreshGarageMenu();
		// The turntable and its camera only run while the menu is up: StartAttempt takes them down again.
		SpawnShowcase();
		break;
	case ETotalledPhase::Intro:
		PlayMusic(TEXT("music_run_loop"), 0.5f);
		break;
	case ETotalledPhase::Run:
		RunTimeLeft = Level->GetDef().RunTime;
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			EngineLoop = Audio->StartLoop2D(TEXT("engine_loop"), 0.45f, 1.0f);
		}
		break;
	case ETotalledPhase::Pileup:
		StopLoop(EngineLoop, 0.15f);
		break;
	case ETotalledPhase::Tally:
		SetDilation(1.0f);
		PlayMusic(TEXT("music_tally_loop"), 0.55f);
		BuildTally();
		break;
	case ETotalledPhase::Results:
		break;
	case ETotalledPhase::Failed:
		SetDilation(1.0f);
		StopLoop(EngineLoop);
		PlayMusic(NAME_None, 0.0f);
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("fail"));
		}
		Hud->bShowResultPrompts = true;
		Hud->bHasNextLevel = false;
		break;
	}

	if (Replay)
	{
		Replay->OnPhaseChanged(NewPhase);
	}
}

// ---------------------------------------------------------------------------------------------
// Input

bool ATotalledGameMode::Down(const FKey& Key) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	return PC && PC->IsInputKeyDown(Key);
}

bool ATotalledGameMode::Pressed(const FKey& Key)
{
	const bool bNow = Down(Key);
	bool& bWas = PrevDown.FindOrAdd(Key);
	const bool bEdge = bNow && !bWas;
	bWas = bNow;
	return bEdge;
}

float ATotalledGameMode::Axis(const FKey& Key) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	return PC ? PC->GetInputAnalogKeyState(Key) : 0.0f;
}

void ATotalledGameMode::PollInput()
{
	const float LX = DeadZone(Axis(EKeys::Gamepad_LeftX));
	const float LY = DeadZone(Axis(EKeys::Gamepad_LeftY));
	const float RX = DeadZone(Axis(EKeys::Gamepad_RightX));
	const float RY = DeadZone(Axis(EKeys::Gamepad_RightY));
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FTotalledBindings& Bind = FTotalledSettings::Get().Bindings;
	using TotalledInput::EDevice;

	// The driving controls come from the bindings (see TotalledInput.h). A trigger stays analogue, a button is 0 or 1.
	const uint32 PadHeld = Bind.HeldBits(PC, EDevice::Pad);
	const uint32 KeyHeld = Bind.HeldBits(PC, EDevice::Keyboard);
	const uint32 PadFresh = PadHeld & ~ActionEdges.Prev;
	const uint32 KeyFresh = KeyHeld & ~ActionEdges.Prev;
	ActionEdges.Update(PadHeld | KeyHeld);

	const float RT = Bind.Value(PC, ETotalledAction::Accelerate, EDevice::Pad);
	const float LT = Bind.Value(PC, ETotalledAction::Brake, EDevice::Pad);
	const float KeyX = Bind.Value(PC, ETotalledAction::SteerRight, EDevice::Keyboard) - Bind.Value(PC, ETotalledAction::SteerLeft, EDevice::Keyboard);
	const float KeyY = Bind.Value(PC, ETotalledAction::Accelerate, EDevice::Keyboard) - Bind.Value(PC, ETotalledAction::Brake, EDevice::Keyboard);

	In.Steer = FMath::Clamp(TotalledInput::SteerCurve(LX) + KeyX, -1.0f, 1.0f);
	In.Throttle = FMath::Clamp(RT + FMath::Max(KeyY, 0.0f), 0.0f, 1.0f);
	In.Brake = FMath::Clamp(LT + FMath::Max(-KeyY, 0.0f), 0.0f, 1.0f);
	In.bHandbrake = ActionEdges.Held(ETotalledAction::Handbrake);
	In.bBoost = ActionEdges.Held(ETotalledAction::Boost);
	In.Move = FVector2D(FMath::Clamp(LX + KeyX, -1.0f, 1.0f), FMath::Clamp(LY + KeyY, -1.0f, 1.0f));
	// Q and E swing the pile-up and results cameras unless a rebinding has claimed them.
	auto FreeKey = [&Bind, this](const FKey& Key)
	{
		return !Bind.IsTaken(Key, false, TotalledInput::EGroup::Driving, TotalledInput::UsePileup | TotalledInput::UseTally) && Down(Key) ? 1.0f : 0.0f;
	};
	In.Look = FVector2D(RX + FreeKey(EKeys::E) - FreeKey(EKeys::Q), RY);

	// Menu navigation is fixed so it can never be rebound away: A / Enter / Space confirm, B / Escape go back.
	const bool bPadConfirm = Pressed(EKeys::Gamepad_FaceButton_Bottom);
	const bool bKeyConfirm = Pressed(EKeys::Enter) | Pressed(EKeys::SpaceBar);
	const bool bPadBack = Pressed(EKeys::Gamepad_FaceButton_Right);
	const bool bKeyBack = Pressed(EKeys::Escape);
	const bool bAttempt = Phase == ETotalledPhase::Intro || Phase == ETotalledPhase::Run || Phase == ETotalledPhase::Pileup;
	// In the pile-up confirm is DETONATE, and during an attempt back is QUIT TO MENU: both rebindable.
	In.bConfirm = Phase == ETotalledPhase::Pileup ? ActionEdges.Pressed(ETotalledAction::Detonate) : (bPadConfirm || bKeyConfirm);
	In.bBack = bAttempt ? ActionEdges.Pressed(ETotalledAction::Quit) : (bPadBack || bKeyBack);
	In.bNext = Pressed(EKeys::Gamepad_FaceButton_Top) | Pressed(EKeys::N);
	In.bRestart = ActionEdges.Pressed(ETotalledAction::Restart);

	// A stick flick counts as one menu step.
	bool bFlickLeft = false;
	bool bFlickRight = false;
	if (FMath::Abs(LX) > 0.6f)
	{
		if (!bStickLatched)
		{
			bStickLatched = true;
			bFlickLeft = LX < 0.0f;
			bFlickRight = LX > 0.0f;
		}
	}
	else if (FMath::Abs(LX) < 0.3f)
	{
		bStickLatched = false;
	}
	In.bLeft = Pressed(EKeys::Gamepad_DPad_Left) | Pressed(EKeys::Left) | Pressed(EKeys::A) | bFlickLeft;
	In.bRight = Pressed(EKeys::Gamepad_DPad_Right) | Pressed(EKeys::Right) | Pressed(EKeys::D) | bFlickRight;
	// Vehicle picker: D-pad up and down, the shoulder buttons, up and down arrows, W and S, Q and E.
	In.bVehPrev = Pressed(EKeys::Gamepad_DPad_Up) | Pressed(EKeys::Gamepad_LeftShoulder) | Pressed(EKeys::Up) | Pressed(EKeys::W) | Pressed(EKeys::Q);
	In.bVehNext = Pressed(EKeys::Gamepad_DPad_Down) | Pressed(EKeys::Gamepad_RightShoulder) | Pressed(EKeys::Down) | Pressed(EKeys::S) | Pressed(EKeys::E);

	// Show prompts for whichever device was touched last.
	if (bPadConfirm || bPadBack || PadFresh != 0 || FMath::Abs(LX) + FMath::Abs(LY) + RT + LT > 0.3f || Down(EKeys::Gamepad_DPad_Left) || Down(EKeys::Gamepad_DPad_Right))
	{
		Hud->bGamepad = true;
	}
	else if (bKeyConfirm || bKeyBack || KeyFresh != 0 || KeyX != 0.0f || KeyY != 0.0f)
	{
		Hud->bGamepad = false;
	}

	if (bAuto)
	{
		// Unattended test drive: flat out along the lane the car starts in.
		const bool bSetOff = !bTestRetry || Phase != ETotalledPhase::Run || PhaseTime >= GRetryLate;
		In.Throttle = bSetOff ? 1.0f : 0.0f;
		In.Steer = 0.0f;
		In.bBoost = bSetOff;
		In.bConfirm = (Phase == ETotalledPhase::Pileup);
		if (bWreckSeek && Scoring.IsValid() && Scoring->WreckTokensLeft() > 0 && PileupGameTime < 12.0f)
		{
			// Hold the detonation back until the wreck has had its chance at the tokens.
			In.bConfirm = false;
		}
		const AVoxelVehicle* Player = Level ? Level->GetPlayer() : nullptr;
		if (Player && Phase == ETotalledPhase::Run)
		{
			const FVector Pos = Player->GetActorLocation();
			// -TotalledPosLog: where the unattended driver is twice a second, in level metres, for timing traffic against it.
			static const bool bPosLog = FParse::Param(FCommandLine::Get(), TEXT("TotalledPosLog"));
			static float NextPosLog = 0.0f;
			if (bPosLog && Level->GetLevelTime() >= NextPosLog)
			{
				NextPosLog = Level->GetLevelTime() + 0.5f;
				const FVector2D Local = (FVector2D(Pos.X, Pos.Y) - Level->GetDef().Focus) / 100.0;
				UE_LOG(LogTotalled, Display, TEXT("POSLOG t=%.2f x=%.1f y=%.1f mph=%.0f"), Level->GetLevelTime(), Local.X, Local.Y, Player->GetForwardSpeed() * CmsToMph);
			}
			if (!AutoLane.IsValid())
			{
				double Best = TNumericLimits<double>::Max();
				// Lanes marked "auto_only" (such as ramp_line) can only be asked for by name.
				TArray<TSharedPtr<FRailPath>> AutoCandidates = Level->GetDef().Lanes;
				if (!AutoLaneId.IsEmpty())
				{
					AutoCandidates.Append(Level->GetDef().AutoLanes);
				}
				for (const TSharedPtr<FRailPath>& Lane : AutoCandidates)
				{
					// -TotalledAutoLane=<id> picks the line to drive, otherwise the lane the car starts in.
					if (!AutoLaneId.IsEmpty() && Lane->Id != FName(*AutoLaneId))
					{
						continue;
					}
					for (float S = 0.0f; S <= Lane->Length; S += 200.0f)
					{
						const double D = FVector::DistSquared2D(Lane->Eval(S), Pos);
						if (D < Best)
						{
							Best = D;
							AutoLane = Lane;
							AutoS = S;
						}
					}
				}
			}
			if (AutoLane.IsValid() && !bAutoLaneLogged)
			{
				bAutoLaneLogged = true;
				UE_LOG(LogTotalled, Display, TEXT("Auto driver follows lane %s"), *AutoLane->Id.ToString());
			}
			if (AutoLane.IsValid())
			{
				// Pure pursuit: find where we are on the lane, aim at a point further along it.
				double Best = TNumericLimits<double>::Max();
				float BestS = AutoS;
				for (float S = FMath::Max(0.0f, AutoS - 400.0f); S <= FMath::Min(AutoLane->Length, AutoS + 3000.0f); S += 100.0f)
				{
					const double D = FVector::DistSquared2D(AutoLane->Eval(S), Pos);
					if (D < Best)
					{
						Best = D;
						BestS = S;
					}
				}
				AutoS = BestS;
				AutoDevMax = FMath::Max(AutoDevMax, (float)FMath::Sqrt(Best));
				const float Ahead = 900.0f + FMath::Abs(Player->GetForwardSpeed()) * 0.35f;
				const FVector Aim = AutoLane->Eval(AutoS + Ahead);
				FVector Local = Player->GetActorTransform().InverseTransformPosition(Aim);
				if ((Player->GetHalfWidth() > 105.0f || AutoLane->Id == FName(TEXT("pad_line"))) && FVector2D::Distance(FVector2D(Player->GetActorLocation().X, Player->GetActorLocation().Y), Level->GetDef().Focus) > 4500.0f)
				{
					const FTransform PlayerXf = Player->GetActorTransform();
					const float Range = 2600.0f;
					float Shift = 0.0f;
					for (const AVoxelVehicle* Other : Level->GetVehicles())
					{
						if (!IsValid(Other) || Other == Player || Other->bIsPlayer || Other->GetMode() == EVehicleMode::Wreck) continue;
						const FVector OL = PlayerXf.InverseTransformPosition(Other->Body->Bounds.Origin);
						const float OtherAhead = (float)OL.X - Player->GetHalfLength() - Other->GetHalfLength();
						const float Need = Player->GetHalfWidth() + Other->GetHalfWidth() + 110.0f;
						if (OtherAhead < -150.0f || OtherAhead > Range || FMath::Abs((float)OL.Y) > Need) continue;
						const float Push = (OL.Y >= 0.0 ? -1.0f : 1.0f) * (Need - FMath::Abs((float)OL.Y)) * (1.0f - FMath::Clamp(OtherAhead / Range, 0.0f, 1.0f) * 0.6f);
						if (FMath::Abs(Push) > FMath::Abs(Shift)) Shift = Push;
					}
					Local.Y += Shift * 2.0f;
				}
				// Pure pursuit: the cornering needed to arc onto the aim point, as a share of what full stick gives at this speed.
				const double Reach2 = FMath::Max(Local.SizeSquared2D(), 1.0);
				const double Speed = FMath::Max(FMath::Abs(Player->GetForwardSpeed()), 600.0f);
				In.Steer = FMath::Clamp((float)(Speed * Speed * 2.0 * Local.Y / (Reach2 * Player->GetTune().MaxCornering)), -1.0f, 1.0f);
			}
			if (GAutoSwerveAt >= 0.0f && Level->GetLevelTime() >= GAutoSwerveAt)
			{
				In.Steer = 1.0f;
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Tick

void ATotalledGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RealDt = FMath::Clamp((float)FApp::GetDeltaTime(), 0.0001f, 0.1f);
	TickPauseTestKeys();
	if (bPauseOpen)
	{
		// Paused: the attempt stands still and no phase clock runs. Only the pause menu and its options are alive.
		TickPause(RealDt);
		TickAutoShots(RealDt);
		return;
	}
	PhaseTime += RealDt;

	if (PendingWork)
	{
		// The LOADING notice has had its frames on screen: now do the work it announced.
		// -TotalledLoadingHold=<seconds> keeps every notice up for that long first, so a screenshot can catch it.
		static float Hold = -1.0f;
		if (Hold < 0.0f)
		{
			Hold = 0.0f;
			FParse::Value(FCommandLine::Get(), TEXT("TotalledLoadingHold="), Hold);
		}
		PendingWorkAge += RealDt;
		if (PendingWorkAge < Hold)
		{
			TickAutoShots(RealDt);
		}
		else if (--PendingWorkFrames <= 0)
		{
			TFunction<void()> Work = MoveTemp(PendingWork);
			PendingWork = nullptr;
			Work();
			Hud->Loading = 0;
			Hud->LoadingText.Reset();
		}
		return;
	}

	if (!Level)
	{
		TickAutoShots(RealDt);
		return;
	}
	PollInput();
	TickOptions(RealDt);

	Dilation = FMath::FInterpTo(Dilation, DilationGoal, RealDt, 7.0f);
	UGameplayStatics::SetGlobalTimeDilation(this, FMath::Max(Dilation, 0.05f));

	switch (Phase)
	{
	case ETotalledPhase::Menu:
		TickMenu(RealDt);
		break;
	case ETotalledPhase::Intro:
		TickIntro(RealDt);
		break;
	case ETotalledPhase::Run:
		TickRun(DeltaSeconds);
		break;
	case ETotalledPhase::Pileup:
		TickPileup(DeltaSeconds);
		break;
	case ETotalledPhase::Tally:
		TickTally(RealDt);
		break;
	case ETotalledPhase::Results:
	case ETotalledPhase::Failed:
		TickResults(RealDt);
		break;
	}

	// Leaving an attempt early.
	if (Phase == ETotalledPhase::Run || Phase == ETotalledPhase::Pileup || Phase == ETotalledPhase::Intro || Phase == ETotalledPhase::Tally)
	{
		// RESTART is held, not tapped. The latch makes it one restart per hold, however long the button stays down.
		const float HoldSeconds = 0.7f;
		const bool bTestHold = TestRestartAt >= 0.0f && Phase == ETotalledPhase::Run && PhaseTime >= TestRestartAt;
		const bool bHeld = ActionEdges.Held(ETotalledAction::Restart) || bTestHold;
		// PAUSE is the old QUIT TO MENU button: it stops the attempt and offers the choices instead of throwing the run away.
		const bool bPausePressed = Phase == ETotalledPhase::Tally ? ActionEdges.Pressed(ETotalledAction::Quit) : In.bBack;
		const bool bTestPause = PauseFlow.TestAt >= 0.0f && Phase == ETotalledPhase::Run && PhaseTime >= PauseFlow.TestAt;
		if (!bHeld)
		{
			RestartHold = 0.0f;
			bRestartLatched = false;
		}
		else if (!bRestartLatched)
		{
			RestartHold += RealDt;
			if (RestartHold >= HoldSeconds)
			{
				RestartHold = 0.0f;
				bRestartLatched = true;
				bTestRetry = TestRestartAt >= 0.0f;
				TestRestartAt = -1.0f;
				UE_LOG(LogTotalled, Display, TEXT("Restart: held for %.1f s in phase %d, restarting the attempt"), HoldSeconds, static_cast<int32>(Phase));
				AfterLoadingNotice(TEXT("RESTARTING..."), false, [this]() { StartAttempt(); });
			}
		}
		Hud->RestartHold = RestartHold / HoldSeconds;
		if (!PendingWork && !bRestartLatched && (bPausePressed || bTestPause))
		{
			if (bTestPause)
			{
				PauseFlow.TestAt = -1.0f;
				PauseFlow.bTestRunning = true;
				PauseFlow.TestAge = 0.0f;
				PauseFlow.TestStage = 0;
				if (PauseFlow.TestDo.Equals(TEXT("keys"), ESearchCase::IgnoreCase))
				{
					// The real way in: the PAUSE button, seen by the next frame.
					PauseFlow.TestStage = 10;
					PauseTestTap(EKeys::Gamepad_Special_Right);
				}
			}
			if (bPausePressed || PauseFlow.TestStage != 10)
			{
				OpenPause();
			}
		}
	}
	else
	{
		RestartHold = 0.0f;
		Hud->RestartHold = 0.0f;
		if (!ActionEdges.Held(ETotalledAction::Restart))
		{
			bRestartLatched = false;
		}
	}

	Scoring->Tick(DeltaSeconds, RealDt, Phase);
	if (RampJumps.IsValid())
	{
		RampJumps->Tick(Level->GetPlayer(), Phase);
	}
	if (Replay)
	{
		Replay->TickFrame(RealDt);
	}

	TickCamera(RealDt);
	Hud->Garage.MoveAge += RealDt;
	Hud->Garage.DenyAge += RealDt;
	TickShowcase(RealDt);
	UpdateHud(RealDt);
	TickAutoShots(RealDt);
	TickGameMenuTestSteps();
}

void ATotalledGameMode::TickMenu(float Dt)
{
	if (TickGameMenu(Dt))
	{
		// The game menu owns the input: the menu underneath must not start, quit or move, and the tables must not open under it.
		PrimeScoreKeys();
		In.bConfirm = In.bBack = In.bLeft = In.bRight = In.bVehPrev = In.bVehNext = In.bNext = false;
		TestMenuConfirmAt = -1.0f;
	}
	else if (Hud->Options.bOpen)
	{
		// The options screen owns the input: a button pressed there (X while rebinding, say) must not open the high scores under it.
		PrimeScoreKeys();
	}
	else if (TickReplaysMenu(Dt))
	{
		// The REPLAYS screen owns the input (Game/TotalledGameMode_Replays.cpp).
		PrimeScoreKeys();
		In.bConfirm = In.bBack = In.bLeft = In.bRight = In.bVehPrev = In.bVehNext = In.bNext = false;
		TestMenuConfirmAt = -1.0f;
		if (Phase != ETotalledPhase::Menu)
		{
			// A saved replay has just been opened.
			return;
		}
	}
	else if (TickScoresMenu(Dt))
	{
		// The high score view owns the input: the menu must not start, quit or change vehicle under it.
		In.bConfirm = In.bBack = In.bLeft = In.bRight = In.bVehPrev = In.bVehNext = false;
		TestMenuConfirmAt = -1.0f;
	}
	if (TestMenuStepAt >= 0.0f && PhaseTime >= TestMenuStepAt)
	{
		TestMenuStepAt = -1.0f;
		In.bRight = true;
	}
	{
		// -TotalledStyleCycleTest: steps through the soundtracks and sound sets on the menu, the way the options rows do.
		static const bool bStyleTest = FParse::Param(FCommandLine::Get(), TEXT("TotalledStyleCycleTest"));
		static int32 Stage = 0;
		const int32 Music[] = {1, 2, 2, 0};
		const int32 Sounds[] = {0, 1, 2, 0};
		if (bStyleTest && Stage < 4 && PhaseTime >= 2.0f + Stage * 2.0f)
		{
			FTotalledSettings& S = FTotalledSettings::Get();
			S.MusicStyle = Music[Stage];
			S.SoundStyle = Sounds[Stage];
			TotalledSettingsApply::World(S, GetWorld());
			const UTotalledAudio* Audio = UTotalledAudio::Get(this);
			UE_LOG(LogTotalled, Display, TEXT("StyleCycleTest: stage %d asked music=%d sounds=%d, audio has music=%d sounds=%d, menu music %s"), Stage, S.MusicStyle, S.SoundStyle,
				Audio ? Audio->GetMusicStyle() : -1, Audio ? Audio->GetSoundStyle() : -1, MusicLoop && MusicLoop->IsPlaying() ? TEXT("playing") : TEXT("NOT playing"));
			ScoreSound(TEXT("tally_item_big"));
			++Stage;
		}
	}
	const int32 Step = (In.bRight ? 1 : 0) - (In.bLeft ? 1 : 0);
	if (Step != 0 && LevelIds.Num() > 1)
	{
		const int32 Next = (LevelIndex + Step + LevelIds.Num()) % LevelIds.Num();
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_move"));
		}
		const FString Name = MenuInfo.IsValidIndex(Next) ? MenuInfo[Next].Name : FString();
		AfterLoadingNotice(Name.IsEmpty() ? FString(TEXT("LOADING...")) : FString::Printf(TEXT("LOADING %s"), *Name), false, [this, Next, Step]()
		{
			LoadLevel(Next);
			// The preview takes the new level's sunlight and player colour.
			SpawnShowcase();
			Hud->MenuIndex = LevelIndex;
			Hud->MenuMoveAge = 0.0f;
			Hud->MenuMoveStep = Step;
		});
		if (PendingWork)
		{
			// Nothing else on the menu happens until the new level is in: a start pressed in the same frame would start the old one.
			return;
		}
	}
	const int32 VehicleStep = (In.bVehNext ? 1 : 0) - (In.bVehPrev ? 1 : 0);
	if (VehicleStep != 0)
	{
		SelectVehicle(VehicleStep);
	}
	if (TestMenuConfirmAt >= 0.0f && PhaseTime >= TestMenuConfirmAt)
	{
		TestMenuConfirmAt = -1.0f;
		In.bConfirm = true;
	}
	if (In.bConfirm)
	{
		UTotalledAudio* Audio = UTotalledAudio::Get(this);
		if (!VehicleOpen(MenuVehicle))
		{
			// A locked vehicle cannot be started: say so and stay on the menu.
			Hud->Garage.DenyAge = 0.0f;
			UE_LOG(LogTotalled, Display, TEXT("Start refused: %s is locked"), *MenuVehicle.ToString());
			if (Audio)
			{
				Audio->Play2D(TEXT("ui_back"));
			}
			Rumble(0.4f, 0.15f);
			return;
		}
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_select"));
		}
		AfterLoadingNotice(TEXT("GET READY..."), false, [this]() { StartAttempt(); });
		return;
	}
	// B and ESC open the game menu (TickGameMenu) instead of quitting.
	// The street behind the menu is the live level; loop it before its script runs dry.
	if (Level->GetLevelTime() > 40.0f)
	{
		Level->ResetLevel();
	}

	OrbitAngle += 7.0f * Dt;
	const FLevelDef& Def = Level->GetDef();
	const FVector Focus(Def.Focus.X, Def.Focus.Y, 150.0);
	const float Rad = FMath::DegreesToRadians(OrbitAngle);
	SetCameraGoal(Focus + FVector(FMath::Cos(Rad) * 3400.0, FMath::Sin(Rad) * 3400.0, 1700.0), Focus, 62.0f, 2.0f);
}

void ATotalledGameMode::TickIntro(float Dt)
{
	const int32 Count = FMath::Clamp(3 - FMath::FloorToInt32(PhaseTime), 1, 3);
	if (Count != LastCountdown)
	{
		LastCountdown = Count;
		Hud->Countdown = Count;
		Hud->CountdownAge = 0.0f;
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("countdown_beep"));
		}
	}
	if (PhaseTime >= IntroTime)
	{
		Hud->Countdown = 0;
		Hud->CountdownAge = 0.0f;
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("countdown_go"));
		}
		if (!bIdle)
		{
			Level->ReleasePlayer();
		}
		EnterPhase(ETotalledPhase::Run);
	}
}

void ATotalledGameMode::TickRun(float Dt)
{
	AVoxelVehicle* Player = Level->GetPlayer();
	if (!Player)
	{
		return;
	}
	Player->Input.Throttle = In.Throttle;
	Player->Input.Brake = In.Brake;
	Player->Input.Steer = In.Steer;
	Player->Input.bHandbrake = In.bHandbrake;
	Player->Input.bBoost = In.bBoost;

	if (Hud->Countdown == 0 && PhaseTime > 0.9f)
	{
		Hud->Countdown = -1;
	}

	const float Speed = FMath::Abs(Player->GetForwardSpeed());
	PeakSpeed = FMath::Max(PeakSpeed, Speed);
	if (EngineLoop)
	{
		EngineLoop->SetPitchMultiplier(0.7f + Speed / Player->GetTune().TopSpeed * 1.1f + (Player->IsBoosting() ? 0.15f : 0.0f));
		EngineLoop->SetVolumeMultiplier(0.35f + In.Throttle * 0.25f);
	}

	RunTimeLeft -= Dt;
	const FLevelDef& Def = Level->GetDef();
	const FVector Pos = Player->GetActorLocation();
	const bool bOffMap = FMath::Abs(Pos.X) > Def.GroundSize.X * 0.5 - 300.0 || FMath::Abs(Pos.Y) > Def.GroundSize.Y * 0.5 - 300.0;
	if (Phase == ETotalledPhase::Run && !bIdle && (RunTimeLeft <= 0.0f || bOffMap))
	{
		Hud->FailText = bOffMap ? TEXT("WRONG WAY!") : TEXT("NO CRASH!");
		Player->Input = FVehicleInput();
		Player->Input.Brake = 1.0f;
		EnterPhase(ETotalledPhase::Failed);
	}
}

void ATotalledGameMode::HandlePlayerTotalled(AVoxelVehicle* Vehicle)
{
	if (Phase != ETotalledPhase::Run || !Vehicle)
	{
		return;
	}
	CrashPoint = Vehicle->GetActorLocation();
	UE_LOG(LogTotalled, Display, TEXT("PLAYER TOTALLED level_t=%.2f speed=%.0f mph at (%.0f, %.0f) %.0f cm from the focus, involved=%d"),
		Level->GetLevelTime(), Vehicle->GetForwardSpeed() * CmsToMph, CrashPoint.X, CrashPoint.Y,
		FVector2D::Distance(FVector2D(CrashPoint.X, CrashPoint.Y), Level->GetDef().Focus), Level->GetVehiclesInvolved());
	SmoothCentre = CrashPoint;
	SmoothSpread = 900.0f;
	WreckFollow = 1.0f;
	ImpactSlowTime = 1.5f;
	SetDilation(0.16f);
	Flash = 0.55f;
	Shake = 1.0f;
	Rumble(1.0f, 0.6f);
	Level->Alarm(CrashPoint);
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		Audio->Play2D(TEXT("slowmo_in"));
	}
	// Start the orbit from where the chase camera already is, so the cut is not jarring.
	OrbitAngle = FMath::RadiansToDegrees(FMath::Atan2(CamPos.Y - CrashPoint.Y, CamPos.X - CrashPoint.X));
	EnterPhase(ETotalledPhase::Pileup);
}

void ATotalledGameMode::HandleVehicleInvolved(AVoxelVehicle* Vehicle)
{
	Scoring->OnVehicleInvolved(Vehicle);
	if (Phase == ETotalledPhase::Pileup && Vehicle && !Vehicle->bIsPlayer)
	{
		Rumble(0.5f, 0.2f);
	}
}

void ATotalledGameMode::TickPileup(float Dt)
{
	AVoxelVehicle* Player = Level->GetPlayer();
	const FLevelDef& Def = Level->GetDef();

	// Slow motion: deep at the moment of impact, then lighter, deeper again while steering the wreck.
	if (ImpactSlowTime > 0.0f)
	{
		ImpactSlowTime -= RealDt;
		if (ImpactSlowTime <= 0.0f)
		{
			if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
			{
				Audio->Play2D(TEXT("slowmo_out"));
			}
		}
	}
	else
	{
		// The player sets the pace: half speed by default, a trigger for deep slow motion, the other to hurry it along.
		const bool bSlow = ActionEdges.Held(ETotalledAction::SlowMotion);
		const bool bFast = bAuto || ActionEdges.Held(ETotalledAction::SpeedUp);
		SetDilation(bSlow ? 0.14f : (bFast ? 1.0f : 0.5f));
	}

	if (Player)
	{
		// Wreck steering is relative to the camera.
		FVector Fwd = CamLook - CamPos;
		Fwd.Z = 0.0;
		Fwd.Normalize();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
		Player->Input.WreckPush = (Fwd * In.Move.Y + Right * In.Move.X).GetClampedToMaxSize(1.0);

		FVector SeekTarget;
		if (bAuto && bWreckSeek && Player->Body && Scoring->NextWreckToken(Player->Body->Bounds.Origin, SeekTarget))
		{
			// Test driver: ease towards the nearest uncollected wreck token, cancelling sideways drift as it goes.
			const FVector Here = Player->Body->Bounds.Origin;
			FVector To = SeekTarget - Here;
			To.Z = 0.0;
			const double Dist = To.Size();
			const FVector Dir = To.GetSafeNormal();
			FVector Vel = Player->Body->GetPhysicsLinearVelocity();
			Vel.Z = 0.0;
			const FVector Want = Dir * FMath::Min(2200.0, Dist * 0.8);
			Player->Input.WreckPush = ((Want - Vel) / 1400.0).GetClampedToMaxSize(1.0);
		}
	}

	const int32 Involved = Level->GetVehiclesInvolved();
	const bool bReady = !bDetonated && Involved >= Scoring->DetonateAt(Def.DetonateAt);
	if (bReady && !bDetonateAnnounced)
	{
		bDetonateAnnounced = true;
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("detonate_ready"));
		}
	}
	if (bReady && In.bConfirm && Player)
	{
		bDetonated = true;
		// The big one is a show more than a bigger bomb: the blast reaches a little further than it used to, while the
		// fireball and its ring are about twice the size. A much longer reach flattens the scene at once and ends the pile-up early.
		Player->ExplodeNow(2.25f * Scoring->BlastScale(), 1.7f);
		// Longer in slow motion than it used to be, so the fireball and the ring can be watched going out.
		ImpactSlowTime = 1.6f;
		SetDilation(0.2f);
		Flash = FMath::Max(Flash, 0.8f);
		Shake = 1.8f;
		Rumble(1.0f, 1.2f);
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			if (Audio->Find(TEXT("detonation")))
			{
				// The detonation has a sound of its own, played flat and full so it lands with the flash.
				// The replay recorder hears of it too, so a replay has it where the wreck stood.
				Audio->Play2D(TEXT("detonation"), 0.9f, 1.0f);
				Audio->OnWorldSound.Broadcast(TEXT("detonation"), Player->GetActorLocation(), 0.9f, 1.0f);
				UE_LOG(LogTotalled, Display, TEXT("DETONATION sound: detonation"));
			}
			else
			{
				// Without it, a second, deeper layer under the blast's own sound.
				Audio->Play2D(TEXT("explosion_big"), 0.9f, 0.72f);
			}
		}
	}

	UpdateLiveScore(RealDt);

	PileupGameTime += Dt;
	SettledFor = Level->IsSettled() ? SettledFor + Dt : 0.0f;
	const bool bTimeUp = PileupGameTime >= Def.PileupTime;
	const bool bQuiet = PileupGameTime > 5.0f && SettledFor > 2.5f;
	if (bTimeUp || bQuiet)
	{
		if (Player)
		{
			Player->Input.WreckPush = FVector::ZeroVector;
		}
		EnterPhase(ETotalledPhase::Tally);
	}
}

void ATotalledGameMode::UpdateLiveScore(float Dt)
{
	ScoreScanTimer -= Dt;
	PopupComboAge += Dt;
	if (ScoreScanTimer <= 0.0f)
	{
		ScoreScanTimer = 0.3f;
		TArray<FScoreItem> Items;
		Level->CollectScoreItems(Items);
		int64 Total = 0;
		for (const FScoreItem& Item : Items)
		{
			Total += Item.Value;
		}
		if (Total > LiveTarget + 500)
		{
			Hud->LiveTotalPulseAge = 0.0f;
		}
		LiveTarget = FMath::Max(LiveTarget, Total);

		// Pop up what has changed the most since last time, a few at a time.
		Items.Sort([this](const FScoreItem& A, const FScoreItem& B)
		{
			return A.Value - PopupShown.FindRef(A.Actor) > B.Value - PopupShown.FindRef(B.Actor);
		});
		int32 Budget = 2;
		for (const FScoreItem& Item : Items)
		{
			const int32 Before = PopupShown.FindRef(Item.Actor);
			const int32 Delta = Item.Value - Before;
			const int32 Threshold = Item.Tier == 0 ? 1000 : (Item.Tier == 1 ? 4000 : 12000);
			if (Delta < Threshold || Budget <= 0)
			{
				continue;
			}
			--Budget;
			PopupShown.Add(Item.Actor, Item.Value);
			AddPopup(Item.Location + FVector(0, 0, 160.0), Before == 0 ? Item.Name : FString(), Delta, Item.Tier);
		}
	}
	LiveShown = FMath::Min((double)LiveTarget, LiveShown + FMath::Max(40.0, ((double)LiveTarget - LiveShown) * 7.0) * Dt);
}

void ATotalledGameMode::AddPopup(const FVector& World, const FString& Label, int32 Amount, int32 Tier)
{
	// Each popup in a quick run plays a note higher: the fruit machine climb.
	PopupCombo = PopupComboAge < 0.9f ? FMath::Min(PopupCombo + 1, 12) : 0;
	PopupComboAge = 0.0f;
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		const float Pitch = FMath::Pow(2.0f, PopupCombo / 12.0f);
		Audio->Play2D(Tier >= 2 ? TEXT("bonus_big") : (Tier == 1 ? TEXT("bonus_small") : TEXT("tally_coin")), 0.8f, Pitch);
	}

	// Scores landing close together add up in one label rather than stacking over the wrecks.
	for (int32 i = 0; i < Hud->Popups.Num(); ++i)
	{
		FHudPopup& Other = Hud->Popups[i];
		if (Other.Age < Other.Life * 0.7f && FVector::DistSquared(PopupWorld[i], World) < FMath::Square(900.0))
		{
			Other.Amount += Amount;
			if (Tier > Other.Tier || Other.Label.IsEmpty())
			{
				Other.Label = Label.IsEmpty() ? Other.Label : Label;
			}
			Other.Tier = FMath::Max(Other.Tier, Tier);
			Other.Life = FMath::Max(Other.Life, 1.1f + Other.Tier * 0.25f);
			Other.Age = FMath::Min(Other.Age, Other.Life * 0.3f);
			return;
		}
	}

	if (Hud->Popups.Num() >= 7)
	{
		Hud->Popups.RemoveAt(0);
		PopupWorld.RemoveAt(0);
	}
	FHudPopup Popup;
	Popup.Label = Label;
	Popup.Amount = Amount;
	Popup.Tier = Tier;
	Popup.Life = 1.1f + Tier * 0.25f;
	Hud->Popups.Add(Popup);
	PopupWorld.Add(World);
}

// ---------------------------------------------------------------------------------------------
// Tally

void ATotalledGameMode::BuildTally()
{
	TallySteps.Reset();
	TallyStep = 0;
	TallyStepTime = 0.0f;
	bTallyStepFired = false;
	TallyTarget = 0;
	TallyShown = 0.0;
	bMedalGiven = false;
	ScoreFlow.RestartResults();
	Hud->HighScores = FHudHighScores();
	Hud->TallyLines.Reset();
	Hud->Popups.Reset();
	PopupWorld.Reset();
	Hud->ReelState = 0;

	TArray<FScoreItem> Items;
	Level->CollectScoreItems(Items);
	Items.Sort([](const FScoreItem& A, const FScoreItem& B) { return A.Value > B.Value; });

	float Spread = 0.0f;
	const FVector Centre = CrashCentre(Spread);

	// The biggest write-offs get a close-up each; everything else is grouped.
	const int32 NumSolo = FMath::Min(5, Items.Num());
	for (int32 i = 0; i < NumSolo; ++i)
	{
		FTallyStep Step;
		Step.Kind = 0;
		Step.Label = Items[i].Name;
		Step.Amount = Items[i].Value;
		Step.Location = Items[i].Location;
		Step.Radius = Items[i].Radius;
		Step.Tier = Items[i].Tier;
		Step.Duration = i == 0 ? 2.4f : 2.0f;
		TallySteps.Add(Step);
	}
	int32 Counts[3] = { 0, 0, 0 };
	int64 Sums[3] = { 0, 0, 0 };
	for (int32 i = NumSolo; i < Items.Num(); ++i)
	{
		const int32 Group = Items[i].bVehicle ? 0 : (Items[i].Tier == 2 ? 1 : 2);
		++Counts[Group];
		Sums[Group] += Items[i].Value;
	}
	static const TCHAR* GroupNames[3] = { TEXT("OTHER VEHICLES"), TEXT("BUILDINGS"), TEXT("STREET FURNITURE") };
	for (int32 g = 0; g < 3; ++g)
	{
		if (Counts[g] > 0)
		{
			FTallyStep Step;
			Step.Kind = 1;
			Step.Label = GroupNames[g];
			Step.Count = Counts[g];
			Step.Amount = (int32)Sums[g];
			Step.Location = Centre;
			Step.Radius = FMath::Max(Spread, 1200.0f);
			Step.Duration = 0.75f;
			TallySteps.Add(Step);
		}
	}

	// Bonuses. All of them are earned, none are luck.
	auto AddBonus = [&](const TCHAR* Label, int32 Count, int32 Amount)
	{
		if (Amount > 0)
		{
			FTallyStep Step;
			Step.Kind = 2;
			Step.Label = Label;
			Step.Count = Count;
			Step.Amount = Amount;
			Step.Location = Centre;
			Step.Radius = FMath::Max(Spread, 1500.0f);
			Step.Duration = 0.7f;
			TallySteps.Add(Step);
		}
	};
	const int32 Involved = Level->GetVehiclesInvolved();
	AddBonus(TEXT("PILE-UP BONUS"), Involved, Involved >= 2 ? Involved * 4000 : 0);
	AddBonus(TEXT("EXPLOSIONS"), Level->GetExplosions(), Level->GetExplosions() * 12000);
	AddBonus(TEXT("BIG BANG"), 1, bDetonated ? 20000 : 0);
	AddBonus(TEXT("NARROW ESCAPES"), Level->GetPedsDived(), Level->GetPedsDived() * 2500);
	if (const AVoxelVehicle* Player = Level->GetPlayer())
	{
		const float AirM = Player->GetMaxAirHeight() / 100.0f;
		// Ramp jumps pay by distance and time in the air; the tumbling height still counts if that is worth more.
		const int32 RampAir = RampJumps.IsValid() ? RampJumps->GetBonusTotal() : 0;
		const int32 RampCount = RampJumps.IsValid() ? RampJumps->GetJumpCount() : 0;
		AddBonus(TEXT("AIR TIME"), FMath::Max(1, RampCount), FMath::Max(AirM > 3.5f ? FMath::RoundToInt32(AirM * 3000.0f) : 0, RampAir));
	}

	// Scoring extras: the risk bonus from the drive in, jackpot, sets, chains, blast and skill shots.
	TArray<FTotalledScoring::FTallyLine> Extra;
	Scoring->BuildTally(Involved, Level->GetDef().DetonateAt, Extra);
	for (const FTotalledScoring::FTallyLine& Line : Extra)
	{
		FTallyStep Step;
		Step.Kind = 2;
		Step.Label = Line.Label;
		Step.Count = Line.Count;
		Step.Amount = Line.Amount;
		Step.Location = Line.bHasFocus ? Line.Focus : Centre;
		Step.Radius = Line.bHasFocus ? Line.FocusRadius : FMath::Max(Spread, 1500.0f);
		Step.Duration = 0.55f;
		Step.Sound = Line.Sound;
		Step.Pitch = Line.Pitch;
		Step.Volume = Line.Volume;
		Step.Style = Line.Style;
		Step.bFirst = Line.bFirst;
		TallySteps.Add(Step);
	}

	FString MultReason;
	Multiplier = Scoring->ComputeMultiplier(Involved, MultReason);
	Hud->Multiplier = Multiplier;
	Hud->MultiplierReason = MultReason;
	UE_LOG(LogTotalled, Display, TEXT("MULTIPLIER x%d: %s (wreck tokens %d/%d, %d vehicles involved)"), Multiplier, *MultReason, Scoring->WreckTokensTaken(), Scoring->WreckTokensTotal(), Involved);

	FTallyStep Spin;
	Spin.Kind = 3;
	Spin.Location = Centre;
	Spin.Radius = FMath::Max(Spread, 1500.0f);
	Spin.Duration = 1.6f;
	TallySteps.Add(Spin);
	FTallyStep Stop = Spin;
	Stop.Kind = 4;
	Stop.Duration = 1.3f;
	TallySteps.Add(Stop);
}

void ATotalledGameMode::FireTallyStep(const FTallyStep& Step)
{
	UTotalledAudio* Audio = UTotalledAudio::Get(this);
	switch (Step.Kind)
	{
	case 0:
	case 1:
	case 2:
	{
		FHudTallyLine Line;
		Line.Label = Step.Label;
		Line.Count = Step.Count;
		Line.Amount = Step.Amount;
		Line.bBonus = (Step.Kind == 2);
		Line.Style = Step.Style;
		Line.bFirst = Step.bFirst;
		Hud->TallyLines.Add(Line);
		TallyTarget += Step.Amount;
		if (Audio && !Step.Sound.IsNone())
		{
			Audio->Play2D(Step.Sound, Step.Volume, Step.Pitch);
		}
		else if (Audio)
		{
			// Rising pitch line by line.
			const float Pitch = FMath::Pow(2.0f, FMath::Min(Hud->TallyLines.Num() - 1, 12) / 12.0f);
			Audio->Play2D(Step.Kind == 2 ? TEXT("bonus_big") : (Step.Tier >= 2 ? TEXT("tally_item_big") : TEXT("tally_item")), 1.0f, Pitch);
		}
		Rumble(0.35f, 0.12f);
		break;
	}
	case 3:
		Hud->ReelState = 1;
		Hud->ReelAge = 0.0f;
		Hud->FocusLabel.Reset();
		if (Audio)
		{
			RollLoop = Audio->StartLoop2D(TEXT("reel_spin_loop"), 0.8f, 1.0f);
		}
		break;
	case 4:
		Hud->ReelState = 2;
		Hud->ReelAge = 0.0f;
		StopLoop(RollLoop, 0.05f);
		if (Audio)
		{
			Audio->Play2D(TEXT("reel_stop"));
			Audio->Play2D(Multiplier >= 4 ? TEXT("jackpot") : TEXT("multiplier_up"), 1.0f, 1.0f + (Multiplier - 1) * 0.06f);
		}
		Flash = Multiplier >= 3 ? 0.35f : 0.15f;
		Rumble(0.8f, 0.3f);
		break;
	default:
		break;
	}
}

void ATotalledGameMode::TickTally(float Dt)
{
	if (TallySteps.IsValidIndex(TallyStep))
	{
		const FTallyStep& Step = TallySteps[TallyStep];
		if (TallyStepTime == 0.0f)
		{
			if (FVector::DistSquared(FocusPos, Step.Location) > FMath::Square(250.0))
			{
				FocusChangeAge = 0.0f;
			}
			FocusPos = Step.Location;
			FocusRadius = Step.Radius;
			if (Step.Kind == 0)
			{
				Hud->FocusLabel = Step.Label;
				Hud->FocusAmount = Step.Amount;
				Hud->FocusAge = 0.0f;
				if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
				{
					Audio->Play2D(TEXT("whoosh_pass"), 0.5f);
				}
			}
			else
			{
				Hud->FocusLabel.Reset();
			}
		}
		TallyStepTime += Dt;
		const float FireAt = Step.Kind == 0 ? 0.75f : 0.05f;
		if (!bTallyStepFired && TallyStepTime >= FireAt)
		{
			bTallyStepFired = true;
			FireTallyStep(Step);
		}
		if (TallyStepTime >= Step.Duration)
		{
			++TallyStep;
			TallyStepTime = 0.0f;
			bTallyStepFired = false;
		}
	}
	else
	{
		FinishTally();
		return;
	}

	// Roll the subtotal, ticking as it goes.
	if (TallyShown < (double)TallyTarget)
	{
		TallyShown = FMath::Min((double)TallyTarget, TallyShown + FMath::Max(300.0, ((double)TallyTarget - TallyShown) * 6.0) * Dt);
		TickSoundTimer -= Dt;
		if (TickSoundTimer <= 0.0f)
		{
			TickSoundTimer = 0.055f;
			if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
			{
				Audio->Play2D(TEXT("tally_tick"), 0.5f, 1.0f + (float)FMath::Fmod(TallyShown * 0.00001, 0.5));
			}
		}
	}
	if (In.bConfirm && PhaseTime > 1.0f)
	{
		// Impatient: skip straight to the result.
		while (TallySteps.IsValidIndex(TallyStep))
		{
			if (!bTallyStepFired)
			{
				FireTallyStep(TallySteps[TallyStep]);
			}
			bTallyStepFired = false;
			++TallyStep;
		}
		FinishTally();
	}
}

void ATotalledGameMode::FinishTally()
{
	StopLoop(RollLoop, 0.05f);
	TallyShown = (double)TallyTarget;
	FinalScore = TallyTarget * Multiplier;
	Scoring->CommitRecords();
	ScoreShown = (double)TallyTarget;
	Hud->FinalScore = FinalScore;
	Hud->FocusLabel.Reset();
	Hud->ReelState = 2;
	if (FinalScore > TallyTarget)
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			RollLoop = Audio->StartLoop2D(TEXT("coin_cascade_loop"), 0.8f, 1.0f);
		}
	}
	EnterPhase(ETotalledPhase::Results);
}

void ATotalledGameMode::TickResults(float Dt)
{
	if (Phase == ETotalledPhase::Results)
	{
		if (ScoreShown < (double)FinalScore)
		{
			const double Rate = FMath::Max(1000.0, (double)(FinalScore - TallyTarget) / 1.8);
			ScoreShown = FMath::Min((double)FinalScore, ScoreShown + Rate * Dt);
		}
		else if (!bMedalGiven)
		{
			bMedalGiven = true;
			StopLoop(RollLoop, 0.15f);
			const FLevelDef& Def = Level->GetDef();
			Hud->Medal = MedalFor(Def, FinalScore);
			Hud->MedalAge = 0.0f;
			UTotalledAudio* Audio = UTotalledAudio::Get(this);
			if (Audio)
			{
				Audio->Play2D(Hud->Medal.IsEmpty() ? FName(TEXT("ui_back")) : FName(*(TEXT("medal_") + Hud->Medal.ToLower())));
			}
			Rumble(0.9f, 0.35f);
			Flash = Hud->Medal.IsEmpty() ? 0.0f : 0.3f;

			if (UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance()))
			{
				Hud->bNewBest = GI->SubmitScore(LevelIds[LevelIndex], (int32)FMath::Min<int64>(FinalScore, MAX_int32));
				Hud->Best = GI->GetBestScore(LevelIds[LevelIndex]);
				if (MenuInfo.IsValidIndex(LevelIndex))
				{
					MenuInfo[LevelIndex].Best = (int32)Hud->Best;
					MenuInfo[LevelIndex].BestMedal = MedalFor(Def, Hud->Best);
				}
				if (Hud->bNewBest && Audio)
				{
					Audio->Play2D(TEXT("new_best"));
				}

				// Medals open vehicles. The unlock is stored the moment it is earned and is never worked out again.
				const TArray<FName> Opened = GI->Garage.AwardMedal(LevelIds[LevelIndex], TotalledGarage::MedalRank(Hud->Medal));
				Hud->Garage.UnlockedName.Reset();
				for (const FName& Id : Opened)
				{
					if (const FGarageVehicle* V = TotalledGarage::Find(Id))
					{
						Hud->Garage.UnlockedName += (Hud->Garage.UnlockedName.IsEmpty() ? TEXT("") : TEXT(" + ")) + V->Name;
						UE_LOG(LogTotalled, Display, TEXT("VEHICLE UNLOCKED %s (%s on %s)"), *Id.ToString(), *Hud->Medal, *LevelIds[LevelIndex]);
					}
				}
				if (Opened.Num() > 0 && Audio)
				{
					Audio->Play2D(TEXT("jackpot"), 0.8f, 1.0f);
				}
				Hud->Garage.NextName.Reset();
				if (const FGarageVehicle* Next = GI->Garage.NextTarget(LevelIds[LevelIndex]))
				{
					Hud->Garage.NextName = Next->Name;
					Hud->Garage.NextRequirement = TotalledGarage::RequirementText(*Next);
					Hud->Garage.NextMedal = Next->UnlockMedal;
				}
				RefreshGarageMenu();
			}
			struct FNext { const TCHAR* Name; int32 Target; };
			const FNext Ladder[4] = { { TEXT("BRONZE"), Def.Bronze }, { TEXT("SILVER"), Def.Silver }, { TEXT("GOLD"), Def.Gold }, { TEXT("PLATINUM"), Def.Platinum } };
			Hud->NextMedal.Reset();
			for (const FNext& N : Ladder)
			{
				if (FinalScore < N.Target)
				{
					Hud->NextMedal = N.Name;
					Hud->NextTarget = N.Target;
					break;
				}
			}
			Hud->bHasNextLevel = LevelIndex + 1 < LevelIds.Num();
		}
		else if (Hud->MedalAge > 0.9f && TickHighScoreFlow(Dt))
		{
			Hud->bShowResultPrompts = true;
		}
	}

	if (!Hud->bShowResultPrompts)
	{
		return;
	}
	if (In.bConfirm)
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_select"));
		}
		AfterLoadingNotice(TEXT("GET READY..."), false, [this]() { StartAttempt(); });
	}
	else if (In.bNext && Phase == ETotalledPhase::Results && LevelIndex + 1 < LevelIds.Num())
	{
		const int32 Next = LevelIndex + 1;
		const FString Name = MenuInfo.IsValidIndex(Next) ? MenuInfo[Next].Name : FString();
		AfterLoadingNotice(Name.IsEmpty() ? FString(TEXT("LOADING...")) : FString::Printf(TEXT("LOADING %s"), *Name), false, [this, Next]()
		{
			LoadLevel(Next);
			StartAttempt();
		});
	}
	else if (In.bBack)
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->Play2D(TEXT("ui_back"));
		}
		Level->ResetLevel();
		EnterPhase(ETotalledPhase::Menu);
	}
}

// ---------------------------------------------------------------------------------------------
// Events from the destruction system

void ATotalledGameMode::HandleAnyDamage(UVoxelBodyComponent* Body, const FVoxDamageEvent& Event)
{
	if (Event.bExplosion)
	{
		return;
	}
	UTotalledAudio* Audio = UTotalledAudio::Get(this);
	const float Near = 1.0f - FMath::Clamp((float)FVector::Dist(Event.WorldPoint, CamPos) / 6000.0f, 0.0f, 1.0f);
	if (Audio)
	{
		if (Event.Carved > 220)
		{
			Audio->PlayVariantAt(TEXT("impact_heavy"), 3, Event.WorldPoint, 1.0f);
		}
		else if (Event.Carved > 50)
		{
			Audio->PlayVariantAt(TEXT("impact_medium"), 3, Event.WorldPoint, 0.9f);
		}
		else if (Event.Carved > 6)
		{
			Audio->PlayVariantAt(TEXT("impact_small"), 3, Event.WorldPoint, 0.8f);
		}
		if (Event.Glass >= 4)
		{
			Audio->PlayVariantAt(TEXT("glass_smash"), 3, Event.WorldPoint, 0.8f);
		}
		if (Event.Removed > 120)
		{
			Audio->PlayVariantAt(TEXT("debris_rattle"), 2, Event.WorldPoint, 0.6f);
		}
	}
	Shake = FMath::Min(1.0f, Shake + FMath::Clamp(Event.Carved / 700.0f, 0.0f, 0.6f) * Near);
}

void ATotalledGameMode::HandleExplosion(const FVector& Location, float Radius, AActor* Source)
{
	Scoring->OnExplosion(Location, Radius, Source);
	const float Near = 1.0f - FMath::Clamp((float)FVector::Dist(Location, CamPos) / 9000.0f, 0.0f, 1.0f);
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		if (Radius > 1500.0f)
		{
			Audio->PlayAt(TEXT("explosion_big"), Location, 1.0f);
		}
		else
		{
			Audio->PlayVariantAt(TEXT("explosion"), 2, Location, 1.0f);
		}
	}
	Flash = FMath::Max(Flash, 0.65f * Near * FMath::Clamp(Radius / 1200.0f, 0.5f, 1.2f));
	Shake = FMath::Min(1.5f, Shake + 0.9f * Near);
	Rumble(FMath::Clamp(Near + 0.2f, 0.0f, 1.0f), 0.45f);
	if (Phase == ETotalledPhase::Pileup)
	{
		AddPopup(Location + FVector(0, 0, 250.0), TEXT("BOOM!"), 12000, 2);
	}
}

// ---------------------------------------------------------------------------------------------
// Camera

FVector ATotalledGameMode::CrashCentre(float& OutSpread) const
{
	FVector Sum = FVector::ZeroVector;
	int32 Count = 0;
	for (const AVoxelVehicle* V : Level->GetVehicles())
	{
		if (IsValid(V) && V->IsInvolved())
		{
			Sum += V->Body->Bounds.Origin;
			++Count;
		}
	}
	if (Count == 0)
	{
		OutSpread = 800.0f;
		return CrashPoint;
	}
	const FVector Centre = Sum / Count;
	float MaxDist = 0.0f;
	for (const AVoxelVehicle* V : Level->GetVehicles())
	{
		if (IsValid(V) && V->IsInvolved())
		{
			MaxDist = FMath::Max(MaxDist, (float)FVector::Dist2D(V->Body->Bounds.Origin, Centre));
		}
	}
	OutSpread = FMath::Clamp(MaxDist, 600.0f, 4200.0f);
	return Centre;
}

FVector ATotalledGameMode::ClearOfBuildings(const FVector& Target, const FVector& Wanted) const
{
	// In a street the low orbit is usually blocked: climb until there is a clear line to the target.
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TotalledCam), false);
	const FVector Flat(Wanted.X - Target.X, Wanted.Y - Target.Y, 0.0);
	const double Dist = (Wanted - Target).Size();
	const FVector FlatDir = Flat.GetSafeNormal();
	double Elevation = FMath::Atan2(Wanted.Z - Target.Z, Flat.Size());
	FVector Best = Wanted;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		Best = Target + FlatDir * (FMath::Cos(Elevation) * Dist) + FVector(0.0, 0.0, FMath::Sin(Elevation) * Dist);
		TArray<FHitResult> Hits;
		GetWorld()->LineTraceMultiByObjectType(Hits, Target + FVector(0, 0, 150.0), Best, ObjParams, Params);
		bool bBlocked = false;
		for (const FHitResult& Hit : Hits)
		{
			if (Cast<AVoxelStructure>(Hit.GetActor()))
			{
				bBlocked = true;
				break;
			}
		}
		if (!bBlocked)
		{
			break;
		}
		Elevation = FMath::Min(Elevation + FMath::DegreesToRadians(11.0), FMath::DegreesToRadians(80.0));
	}
	return Best;
}

void ATotalledGameMode::SetCameraGoal(const FVector& Pos, const FVector& LookAt, float Fov, float Speed)
{
	GoalPos = Pos;
	GoalLook = LookAt;
	GoalFov = Fov;
	GoalSpeed = Speed;
}

void ATotalledGameMode::TickCamera(float Dt)
{
	const AVoxelVehicle* Player = Level->GetPlayer();

	if ((Phase == ETotalledPhase::Intro || Phase == ETotalledPhase::Run || Phase == ETotalledPhase::Failed) && Player)
	{
		// Chase camera: sits behind the direction of travel, so slides and spins stay readable.
		const FVector Vel = Player->Body->GetPhysicsLinearVelocity();
		float WantYaw = Player->GetActorRotation().Yaw;
		if (Vel.SizeSquared2D() > FMath::Square(500.0))
		{
			WantYaw = FMath::RadiansToDegrees(FMath::Atan2(Vel.Y, Vel.X));
		}
		ChaseYaw += FMath::FindDeltaAngleDegrees(ChaseYaw, WantYaw) * FMath::Min(1.0f, Dt * 5.0f);
		const float YawRad = FMath::DegreesToRadians(ChaseYaw);
		const FVector Dir(FMath::Cos(YawRad), FMath::Sin(YawRad), 0.0);
		const FVector Car = Player->GetActorLocation();
		// Each vehicle has its own camera: a bus needs it further back and higher, a motorbike closer.
		FPlayerTune CamTune = Player->GetTune();
		if (bCamTry)
		{
			CamTune.CamBack = GCamTry[0];
			CamTune.CamUp = GCamTry[1];
			CamTune.CamAhead = GCamTry[2];
			CamTune.CamLookZ = GCamTry[3];
		}
		const float SpeedK = FMath::Clamp(Player->GetForwardSpeed() / (CamTune.BoostTopSpeed - 700.0f), 0.0f, 1.0f);
		const FVector Pos = Car - Dir * (CamTune.CamBack + SpeedK * 120.0 * CamTune.CamBack / 620.0) + FVector(0, 0, CamTune.CamUp);
		const float Fov = 74.0f + SpeedK * 14.0f + (Player->IsBoosting() ? 7.0f : 0.0f);
		// During the countdown the camera swoops in; once driving it must be locked on.
		SetCameraGoal(Pos, Car + Dir * CamTune.CamAhead + FVector(0, 0, CamTune.CamLookZ), Fov, Phase == ETotalledPhase::Intro ? 2.6f : 14.0f);
	}
	else if (Phase == ETotalledPhase::Pileup || Phase == ETotalledPhase::Results)
	{
		float Spread = 0.0f;
		FVector Centre = CrashCentre(Spread);
		if (Phase == ETotalledPhase::Pileup && Player)
		{
			// The wreck the player is steering never leaves the picture. While it is on the move the camera goes with it;
			// once it has stopped the camera eases back out to the whole pile-up, as far as it can without losing the wreck.
			const FVector Wreck = Player->Body->Bounds.Origin;
			const double Speed = Player->Body->GetPhysicsLinearVelocity().Size2D();
			const float Moving = (float)FMath::GetMappedRangeValueClamped(FVector2D(200.0, 800.0), FVector2D(0.0, 1.0), Speed);
			// Quick to pick the wreck up and slow to let it go, so one bounce does not make the camera pump in and out.
			WreckFollow = FMath::FInterpTo(WreckFollow, Moving, Dt, Moving > WreckFollow ? 5.0f : 0.9f);
			// The look point is kept on a leash from the wreck: a short one while it is travelling, a long one at rest.
			const double Leash = FMath::Lerp(2000.0, 500.0, (double)WreckFollow);
			const FVector ToPack(Centre.X - Wreck.X, Centre.Y - Wreck.Y, 0.0);
			const double Away = ToPack.Size();
			const double Held = FMath::Min(Away, Leash);
			const FVector PackDir = Away > 1.0 ? ToPack / Away : FVector::ZeroVector;
			// What the picture has to hold, measured from that look point: the wreck one way, the pile-up the other.
			const double PackReach = (Away - Held) + Spread;
			const double Wide = FMath::Max(Held + 500.0, PackReach);
			const double Tight = FMath::Max(Held + 800.0, FMath::Min(PackReach, 1800.0));
			Centre = FVector(Wreck.X + PackDir.X * Held, Wreck.Y + PackDir.Y * Held, FMath::Lerp(Centre.Z, Wreck.Z, (double)WreckFollow * 0.7));
			Spread = (float)FMath::Clamp(FMath::Lerp(Wide, Tight, (double)WreckFollow), 600.0, 4200.0);
		}
		else
		{
			WreckFollow = 0.0f;
		}
		SmoothCentre = FMath::VInterpTo(SmoothCentre, Centre, Dt, FMath::Lerp(1.6f, 5.5f, WreckFollow));
		SmoothSpread = FMath::FInterpTo(SmoothSpread, Spread, Dt, FMath::Lerp(1.2f, 2.0f, WreckFollow));
		OrbitAngle += (Phase == ETotalledPhase::Results ? 9.0f : 5.0f + In.Look.X * 70.0f) * Dt;
		const float Dist = FMath::Clamp(SmoothSpread * 1.5f + 1000.0f, 1500.0f, 5200.0f);
		const float Rad = FMath::DegreesToRadians(OrbitAngle);
		const FVector Look = SmoothCentre + FVector(0, 0, 120.0);
		const FVector Pos = Look + FVector(FMath::Cos(Rad) * Dist, FMath::Sin(Rad) * Dist, Dist * 0.5f);
		SetCameraGoal(Pos, Look, 66.0f, FMath::Lerp(2.2f, 5.0f, WreckFollow));
	}
	else if (Phase == ETotalledPhase::Tally)
	{
		OrbitAngle += 22.0f * Dt;
		const float Dist = FMath::Clamp(FocusRadius * 2.4f + 350.0f, 750.0f, 5200.0f);
		const float Rad = FMath::DegreesToRadians(OrbitAngle);
		const FVector Pos = FocusPos + FVector(FMath::Cos(Rad) * Dist, FMath::Sin(Rad) * Dist, Dist * 0.45f + 80.0f);
		// Ease away from the last wreck and settle on the next one, never a snap.
		FocusChangeAge += Dt;
		SetCameraGoal(Pos, FocusPos, 58.0f, FMath::Lerp(0.35f, 2.6f, FMath::SmoothStep(0.0f, 0.7f, FocusChangeAge)));
	}

	if (OverviewHeightM > 0.0f)
	{
		// Level inspection: a fixed high camera over the middle of the level.
		const FLevelDef& Def = Level->GetDef();
		const FVector Focus(Def.Focus.X + OverviewAtM.X * 100.0, Def.Focus.Y + OverviewAtM.Y * 100.0, 0.0);
		const double H = OverviewHeightM * 100.0;
		SetCameraGoal(Focus + FVector(-H * 0.25, -H * 0.15, H), Focus, 70.0f, 50.0f);
	}

	CamPos = FMath::VInterpTo(CamPos, GoalPos, Dt, GoalSpeed);
	CamLook = FMath::VInterpTo(CamLook, GoalLook, Dt, GoalSpeed * 1.3f);
	CamFov = FMath::FInterpTo(CamFov, GoalFov, Dt, 4.0f);
	CamPos.Z = FMath::Max(CamPos.Z, 60.0);

	Shake = FMath::Max(0.0f, Shake - Dt * 2.2f);
	const double T = FPlatformTime::Seconds();
	const FVector ShakeOffset = FVector(FMath::Sin(T * 61.0), FMath::Sin(T * 53.0 + 1.3), FMath::Sin(T * 71.0 + 2.1)) * (Shake * Shake * 26.0 * FTotalledSettings::Get().ShakeScale());

	// A building goes see-through only while its walls really stand between the camera and what the camera is looking at.
	// Anything further away than the subject, such as the far side of the street, stays solid.
	{
		const FVector Eye = CamPos;
		// The subject is what the camera is there to show. Behind the wheel that is the car, not the point ahead of it
		// that the chase camera aims at: a building the car is heading for hides nothing and must stay solid.
		const bool bChase = Player && (Phase == ETotalledPhase::Intro || Phase == ETotalledPhase::Run || Phase == ETotalledPhase::Failed);
		const FVector Subject = bChase ? FVector(Player->Body->Bounds.Origin) : CamLook;
		const FVector ViewLine = Subject - Eye;
		const double SubjectDist = ViewLine.Size();
		const FVector ViewDir = SubjectDist > 1.0 ? ViewLine / SubjectDist : FVector::ForwardVector;
		// "In front of the subject" is measured along the ground: a building counts only if the wall that blocks stands on
		// the camera's side of the subject. One on the far side of the street never does, even where the line to a wreck
		// beyond it clips its roof. Looking almost straight down there is no near and far side, so use the line itself.
		const double FlatLen = ViewLine.Size2D();
		const bool bHasSides = FlatLen > SubjectDist * 0.35;
		const FVector DepthDir = bHasSides ? FVector(ViewLine.X / FlatLen, ViewLine.Y / FlatLen, 0.0) : ViewDir;
		const double SubjectDepth = bHasSides ? FlatLen : SubjectDist;
		const TArray<TObjectPtr<AVoxelStructure>>& Structures = Level->GetStructures();

		TArray<FVector, TInlineAllocator<48>> Targets;
		Targets.Add(Subject);
		if (Phase != ETotalledPhase::Menu && !bChase)
		{
			if (Player && Phase == ETotalledPhase::Pileup)
			{
				Targets.Add(Player->Body->Bounds.Origin);
			}
			{
				// A ring on the road around the point of interest, so a roof that only clips the edge of the scene fades too.
				// Only the points on open ground, and none beyond the subject: a point inside a building across the street
				// would make that building fade although it hides nothing.
				const double LookDist2D = FVector::Dist2D(Eye, CamLook);
				for (int32 i = 0; i < 6; ++i)
				{
					const double Ang = i * (UE_DOUBLE_PI / 3.0);
					const FVector Point(CamLook.X + FMath::Cos(Ang) * 600.0, CamLook.Y + FMath::Sin(Ang) * 600.0, 120.0);
					if (FVector::Dist2D(Eye, Point) > LookDist2D + 150.0)
					{
						continue;
					}
					bool bOpenGround = true;
					for (const AVoxelStructure* S : Structures)
					{
						if (IsValid(S) && S->OverFootprint(Point, 80.0))
						{
							bOpenGround = false;
							break;
						}
					}
					if (bOpenGround)
					{
						Targets.Add(Point);
					}
				}
			}

			// Wrecks: only those near the middle of the picture. One far off to the side is not what the camera is looking at.
			TArray<FVector, TInlineAllocator<48>> Wrecks;
			if (Phase == ETotalledPhase::Replay && Replay)
			{
				Replay->AddFadeTargets(Wrecks);
			}
			if (Phase == ETotalledPhase::Pileup || Phase == ETotalledPhase::Tally)
			{
				for (AVoxelVehicle* V : Level->GetVehicles())
				{
					if (IsValid(V) && V->IsInvolved() && Wrecks.Num() < 40)
					{
						const FVector P = V->Body->Bounds.Origin;
						if (FVector::DistSquared2D(P, CamLook) < FMath::Square(4500.0))
						{
							Wrecks.Add(P);
						}
					}
				}
			}
			for (const FVector& P : Wrecks)
			{
				const FVector To = P - Eye;
				const double Dist = To.Size();
				// Within about 18 degrees of the line of sight.
				if (Dist > 1.0 && (To | ViewDir) > Dist * 0.95 && Targets.Num() < 28)
				{
					Targets.Add(P);
				}
			}
		}

		TArray<const AVoxelStructure*, TInlineAllocator<16>> Blockers;
		FCollisionObjectQueryParams ObjParams;
		ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
		const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(TotalledFade), false);
		TArray<FHitResult> Hits;
		for (const FVector& Target : Targets)
		{
			// Stop short of the target so a wall right behind the crash stays solid.
			const FVector ToTarget = Target - Eye;
			const double Len = ToTarget.Size();
			if (Len < 300.0)
			{
				continue;
			}
			const FVector End = Eye + ToTarget * ((Len - 250.0) / Len);

			// Cheap test first: does this sight line cross any building's box nearer than the subject at all?
			bool bWorthTracing = false;
			for (const AVoxelStructure* S : Structures)
			{
				double Enter = 0.0;
				double Exit = 0.0;
				if (IsValid(S) && S->LineThroughBox(Eye, End, 40.0, Enter, Exit))
				{
					bWorthTracing = true;
					break;
				}
			}
			if (!bWorthTracing)
			{
				continue;
			}
			// Then against the walls themselves, so a line through a gap, under a bridge or past a corner does not count.
			Hits.Reset();
			GetWorld()->LineTraceMultiByObjectType(Hits, Eye, End, ObjParams, TraceParams);
			for (const FHitResult& Hit : Hits)
			{
				// On the camera's side of the subject, and not the building the subject is in: that one is what is being looked at.
				const AVoxelStructure* S = Cast<AVoxelStructure>(Hit.GetActor());
				const double Depth = (Hit.ImpactPoint - Eye) | DepthDir;
				if (S && Depth < SubjectDepth - 250.0 && !S->HoldsPoint(Subject, 0.0))
				{
					Blockers.AddUnique(S);
				}
			}
		}
		for (AVoxelStructure* S : Structures)
		{
			if (IsValid(S))
			{
				S->UpdateFade(Blockers.Contains(S) ? 0.86f : 0.0f, Dt);
			}
		}
		if (ATotalledBackdrop* Backdrop = Level->GetBackdrop())
		{
			Backdrop->UpdateFade(Eye, Targets, DepthDir, SubjectDepth, Subject, Dt);
		}

		// -TotalledFadeLog: say which buildings are see-through whenever the set changes.
		static const bool bFadeLog = FParse::Param(FCommandLine::Get(), TEXT("TotalledFadeLog"));
		if (bFadeLog)
		{
			static FString LastSet;
			FString Set;
			for (const AVoxelStructure* S : Blockers)
			{
				Set += TEXT(" ") + S->ModelName.ToString();
			}
			if (Set != LastSet)
			{
				LastSet = Set;
				UE_LOG(LogTotalled, Display, TEXT("FADE phase=%d subject=%.0fm targets=%d see-through:%s"), (int32)Phase, SubjectDist / 100.0, Targets.Num(), Set.IsEmpty() ? TEXT(" none") : *Set);
			}
		}
	}

	if (Camera)
	{
		Camera->SetActorLocationAndRotation(CamPos + ShakeOffset, (CamLook - CamPos).Rotation());
		Camera->GetCameraComponent()->SetFieldOfView(CamFov);
	}
}

// ---------------------------------------------------------------------------------------------
// HUD and helpers

void ATotalledGameMode::UpdateHud(float Dt)
{
	Hud->PhaseTime = PhaseTime;
	Hud->CountdownAge += Dt;
	Hud->LiveTotalPulseAge += Dt;
	Hud->FocusAge += Dt;
	Hud->ReelAge += Dt;
	Hud->MedalAge += Dt;
	Hud->MenuMoveAge += Dt;
	for (FHudTallyLine& Line : Hud->TallyLines)
	{
		Line.Age += Dt;
	}

	Flash = FMath::Max(0.0f, Flash - Dt * 2.4f);
	Hud->Flash = Flash;
	Hud->SlowMo = Phase == ETotalledPhase::Pileup ? FMath::Clamp((1.0f - Dilation) / 0.84f, 0.0f, 1.0f) : 0.0f;

	const FLevelDef& Def = Level->GetDef();
	if (const AVoxelVehicle* Player = Level->GetPlayer())
	{
		Hud->SpeedMph = FMath::Abs(Player->GetForwardSpeed()) * CmsToMph;
		Hud->Boost01 = Player->GetBoost01();
		Hud->bBoosting = Player->IsBoosting();
		Hud->Health01 = Player->GetHealth01();
	}
	Hud->RunTimeLeft = FMath::Max(RunTimeLeft, 0.0f);
	Hud->RunTimeTotal = Def.RunTime;

	Hud->LiveTotal = (int64)LiveShown;
	Hud->VehiclesInvolved = Level->GetVehiclesInvolved();
	Hud->DetonateAt = Scoring->DetonateAt(Def.DetonateAt);
	Hud->bDetonated = bDetonated;
	Hud->bDetonateReady = Phase == ETotalledPhase::Pileup && !bDetonated && Hud->VehiclesInvolved >= Hud->DetonateAt;
	Hud->PileupTimeLeft = FMath::Max(0.0f, Def.PileupTime - PileupGameTime);
	Hud->TallyTotal = (int64)TallyShown;
	Hud->DisplayScore = (int64)ScoreShown;

	// Popups rise slowly and are pinned to their place in the world.
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FVector2D ViewSize(1920.0, 1080.0);
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(ViewSize);
	}
	for (int32 i = Hud->Popups.Num() - 1; i >= 0; --i)
	{
		FHudPopup& Popup = Hud->Popups[i];
		Popup.Age += Dt;
		if (Popup.Age >= Popup.Life)
		{
			Hud->Popups.RemoveAt(i);
			PopupWorld.RemoveAt(i);
			continue;
		}
		PopupWorld[i].Z += 70.0 * Dt;
		FVector2D Screen;
		Popup.bOnScreen = PC && PC->ProjectWorldLocationToScreen(PopupWorld[i], Screen, false) && ViewSize.X > 1.0 && ViewSize.Y > 1.0;
		if (Popup.bOnScreen)
		{
			Popup.Screen01 = Screen / ViewSize;
		}
	}

	// Wreck tokens still to collect are pointed out too, pinned to the edge of the picture when they are out of shot,
	// so the player knows which way to steer.
	Hud->WreckTokenScreen01.Reset();
	if (Phase == ETotalledPhase::Pileup && PC && ViewSize.X > 1.0 && ViewSize.Y > 1.0)
	{
		TArray<FVector> Tokens;
		Scoring->UntakenWreckTokens(Tokens);
		const FRotator CamRot = (CamLook - CamPos).Rotation();
		for (const FVector& Token : Tokens)
		{
			const FVector Local = CamRot.UnrotateVector(Token - CamPos);
			FVector2D Screen;
			if (Local.X > 50.0 && PC->ProjectWorldLocationToScreen(Token, Screen, false))
			{
				Hud->WreckTokenScreen01.Add(Screen / ViewSize);
			}
			else
			{
				// Behind the camera: push it well past the edge on the side it lies, and the HUD pins it there.
				FVector2D Side(Local.Y, -Local.Z);
				if (!Side.Normalize())
				{
					Side = FVector2D(0.0, 1.0);
				}
				Hud->WreckTokenScreen01.Add(FVector2D(0.5, 0.5) + Side * 3.0);
			}
		}
	}

	// Point the player's own wreck out while they are steering it: among fifty others it is easy to lose.
	Hud->bWreckOnScreen = false;
	if (Phase == ETotalledPhase::Pileup && PC && ViewSize.X > 1.0 && ViewSize.Y > 1.0)
	{
		if (const AVoxelVehicle* Wreck = Level->GetPlayer())
		{
			const FBoxSphereBounds& Bounds = Wreck->Body->Bounds;
			FVector2D Screen;
			if (PC->ProjectWorldLocationToScreen(Bounds.Origin + FVector(0.0, 0.0, Bounds.BoxExtent.Z + 70.0), Screen, false))
			{
				Hud->WreckScreen01 = Screen / ViewSize;
				Hud->bWreckOnScreen = true;
			}
			if (bCamLog)
			{
				static double NextLog = 0.0;
				const double Now = FPlatformTime::Seconds();
				if (Now >= NextLog)
				{
					NextLog = Now + 0.5;
					const bool bInShot = Hud->bWreckOnScreen && Hud->WreckScreen01.X > 0.03 && Hud->WreckScreen01.X < 0.97 && Hud->WreckScreen01.Y > 0.03 && Hud->WreckScreen01.Y < 0.97;
					UE_LOG(LogTotalled, Display, TEXT("PILEUPCAM t=%.1f follow=%.2f speed=%.0fmph look_to_wreck=%.0fm cam_to_wreck=%.0fm screen=(%.2f, %.2f) %s"),
						PhaseTime, WreckFollow, Wreck->Body->GetPhysicsLinearVelocity().Size2D() * CmsToMph, FVector::Dist2D(CamLook, Bounds.Origin) / 100.0,
						FVector::Dist(CamPos, Bounds.Origin) / 100.0, Hud->WreckScreen01.X, Hud->WreckScreen01.Y, bInShot ? TEXT("IN SHOT") : TEXT("OUT OF SHOT"));
				}
			}
		}
	}
}

void ATotalledGameMode::SetDilation(float InDilation)
{
	DilationGoal = InDilation;
}

void ATotalledGameMode::Rumble(float Strength, float Duration)
{
	if (!FTotalledSettings::Get().bVibration)
	{
		return;
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->PlayDynamicForceFeedback(FMath::Clamp(Strength, 0.0f, 1.0f), Duration, true, true, true, true);
	}
}

void ATotalledGameMode::StopLoop(TObjectPtr<UAudioComponent>& Loop, float Fade)
{
	if (Loop)
	{
		Loop->FadeOut(Fade, 0.0f);
		Loop = nullptr;
	}
}

void ATotalledGameMode::PlayMusic(FName Name, float Volume)
{
	if (Name == MusicName && MusicLoop)
	{
		return;
	}
	StopLoop(MusicLoop, 0.6f);
	MusicName = Name;
	MusicVolumeNow = Volume;
	if (!Name.IsNone())
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			MusicLoop = Audio->StartLoop2D(Name, Volume, 1.0f);
		}
	}
}

void ATotalledGameMode::OnAudioStylesChanged()
{
	UTotalledAudio* Audio = UTotalledAudio::Get(this);
	if (!Audio)
	{
		return;
	}
	// Loops hold on to the sound they started with, so each one playing is started again from the new set.
	if (MusicLoop && !MusicName.IsNone())
	{
		const FName Name = MusicName;
		StopLoop(MusicLoop, 0.25f);
		MusicName = NAME_None;
		PlayMusic(Name, MusicVolumeNow);
	}
	if (EngineLoop)
	{
		StopLoop(EngineLoop, 0.05f);
		EngineLoop = Audio->StartLoop2D(TEXT("engine_loop"), 0.45f, 1.0f);
	}
	if (bPauseOpen)
	{
		PauseLoops(true);
	}
}

// ---------------------------------------------------------------------------------------------
// Vehicle choice

bool ATotalledGameMode::VehicleOpen(FName Id) const
{
	if (!ForcedVehicle.IsNone())
	{
		return true;
	}
	const UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance());
	return GI ? GI->Garage.IsUnlocked(Id) : (Id == TotalledGarage::Starter().Id);
}

FName ATotalledGameMode::ActiveVehicle() const
{
	if (!ForcedVehicle.IsNone())
	{
		return ForcedVehicle;
	}
	return VehicleOpen(MenuVehicle) ? MenuVehicle : TotalledGarage::Starter().Id;
}

void ATotalledGameMode::RefreshGarageMenu()
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	Hud->Garage.Vehicles.Reset();
	int32 Index = 0;
	for (const FGarageVehicle& V : TotalledGarage::All())
	{
		TSharedPtr<const FVoxelModel> Model = Lib ? Lib->FindModel(V.Model) : nullptr;
		const FGarageStats Stats = TotalledGarage::Stats(V, Model.IsValid() ? Model->MassKg : 1200.0f);
		FHudMenuVehicle Entry;
		Entry.Name = V.Name;
		Entry.Blurb = V.Blurb;
		Entry.bLocked = !VehicleOpen(V.Id);
		Entry.Requirement = Entry.bLocked ? TotalledGarage::RequirementText(V) : FString();
		Entry.RequirementMedal = V.UnlockMedal;
		Entry.Speed = Stats.Speed;
		Entry.Handling = Stats.Handling;
		Entry.Smash = Stats.Smash;
		Entry.Tough = Stats.Tough;
		Hud->Garage.Vehicles.Add(Entry);
		if (V.Id == MenuVehicle)
		{
			Hud->Garage.Index = Index;
		}
		++Index;
	}
}

void ATotalledGameMode::SelectVehicle(int32 Step)
{
	const TArray<FGarageVehicle>& Roster = TotalledGarage::All();
	int32 Index = 0;
	for (int32 i = 0; i < Roster.Num(); ++i)
	{
		if (Roster[i].Id == MenuVehicle)
		{
			Index = i;
		}
	}
	Index = (Index + Step + Roster.Num()) % Roster.Num();
	MenuVehicle = Roster[Index].Id;
	Hud->Garage.Index = Index;
	Hud->Garage.MoveAge = 0.0f;
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		Audio->Play2D(TEXT("ui_move"));
	}
	if (UTotalledGameInstance* GI = Cast<UTotalledGameInstance>(GetGameInstance()))
	{
		if (ForcedVehicle.IsNone() && VehicleOpen(MenuVehicle))
		{
			GI->Garage.Selected = MenuVehicle;
			GI->Garage.Save();
		}
	}
	SpawnShowcase();
}

void ATotalledGameMode::BuildShowcaseStage()
{
	UWorld* World = GetWorld();
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!World || !Lib)
	{
		return;
	}

	if (!ShowcaseTarget)
	{
		ShowcaseTarget = NewObject<UTextureRenderTarget2D>(this);
		ShowcaseTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
		ShowcaseTarget->ClearColor = FLinearColor(0.05f, 0.04f, 0.12f, 1.0f);
		ShowcaseTarget->InitAutoFormat(ShowcasePixelsX, ShowcasePixelsY);
		ShowcaseTarget->UpdateResourceImmediate(true);
	}

	if (!IsValid(ShowcaseStage))
	{
		ShowcaseStage = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(ShowcaseOrigin));
		if (!ShowcaseStage)
		{
			return;
		}
		USceneComponent* Root = NewObject<USceneComponent>(ShowcaseStage);
		Root->SetMobility(EComponentMobility::Movable);
		ShowcaseStage->SetRootComponent(Root);
		Root->RegisterComponent();
		ShowcaseStage->SetActorLocation(ShowcaseOrigin);

		// A two tone tiled floor and a darker back wall, made of the same voxels as everything else.
		TSharedRef<FVoxPaletteLUT> LUT = MakeShared<FVoxPaletteLUT>();
		for (int32 i = 0; i < 256; ++i)
		{
			LUT->Color[i] = FColor(204, 200, 226);
			LUT->RoughMetal[i] = FVector2f(0.85f, 0.0f);
			LUT->Emissive[i] = 0;
			LUT->Mat[i] = EVoxMat::Paint;
		}
		LUT->Color[2] = FColor(184, 178, 214);
		LUT->Color[3] = FColor(108, 98, 168);

		UMaterialInterface* Material = Lib->GetVoxelMaterial();
		auto AddSlab = [this, Root, Material, &LUT](FVoxelGrid& Grid, const FVector& CornerLocal)
		{
			FVoxMeshData Data;
			VoxelMesher::BuildMesh(Grid, FIntVector::ZeroValue, Grid.Dim, *LUT, FVector3f::ZeroVector, Data);
			UE::Geometry::FDynamicMesh3 Mesh;
			VoxelMesher::ToDynamicMesh(Data, Mesh);

			UDynamicMeshComponent* Comp = NewObject<UDynamicMeshComponent>(ShowcaseStage);
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetupAttachment(Root);
			Comp->SetRelativeLocation(CornerLocal);
			Comp->bDeferCollisionUpdates = true;
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetGenerateOverlapEvents(false);
			Comp->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
			Comp->SetVertexColorSpaceTransformMode(EDynamicMeshVertexColorTransformMode::NoTransform);
			Comp->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
			Comp->SetEnableRaytracing(false);
			Comp->SetMesh(MoveTemp(Mesh));
			if (Material)
			{
				Comp->SetMaterial(0, Material);
			}
			Comp->SetVisibleInSceneCaptureOnly(true);
			Comp->RegisterComponent();
		};

		// Floor: from well behind the camera to the wall, one voxel thick, in tiles of ten voxels.
		const int32 FloorX = 400;
		const int32 FloorY = 400;
		{
			FVoxelGrid Grid;
			Grid.Init(FIntVector(FloorX, FloorY, 1));
			for (int32 Y = 0; Y < FloorY; ++Y)
			{
				for (int32 X = 0; X < FloorX; ++X)
				{
					Grid.Cells[Grid.Index(X, Y, 0)] = (((X / 10) + (Y / 10)) & 1) ? 1 : 2;
				}
			}
			AddSlab(Grid, FVector(ShowcaseWallX - FloorX * Vox::Size, -FloorY * Vox::Size * 0.5f, -Vox::Size));
		}
		// Back wall.
		{
			FVoxelGrid Grid;
			Grid.Init(FIntVector(1, FloorY, 80));
			FMemory::Memset(Grid.Cells.GetData(), 3, Grid.Cells.Num());
			AddSlab(Grid, FVector(ShowcaseWallX, -FloorY * Vox::Size * 0.5f, 0.0f));
		}
	}

	if (!ShowcaseCapture && ShowcaseStage)
	{
		ShowcaseCapture = NewObject<USceneCaptureComponent2D>(ShowcaseStage);
		ShowcaseCapture->SetupAttachment(ShowcaseStage->GetRootComponent());
		ShowcaseCapture->TextureTarget = ShowcaseTarget;
		ShowcaseCapture->ProjectionType = ECameraProjectionMode::Perspective;
		ShowcaseCapture->FOVAngle = ShowcaseFov;
		ShowcaseCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		ShowcaseCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		ShowcaseCapture->bCaptureEveryFrame = false;
		ShowcaseCapture->bCaptureOnMovement = false;
		ShowcaseCapture->bAlwaysPersistRenderingState = true;
		ShowcaseCapture->ShowFlags.SetAtmosphere(false);
		ShowcaseCapture->ShowFlags.SetFog(false);
		ShowcaseCapture->ShowFlags.SetVolumetricFog(false);
		ShowcaseCapture->ShowFlags.SetCloud(false);
		ShowcaseCapture->ShowFlags.SetMotionBlur(false);
		ShowcaseCapture->RegisterComponent();
	}

	// Face the studio so the sun comes over the camera's shoulder: the model is lit from the front and the wall's shadow falls away from it.
	if (ShowcaseStage && Environment && Environment->Sun)
	{
		const FVector Travel = Environment->Sun->GetForwardVector();
		const float SunYaw = FMath::RadiansToDegrees(FMath::Atan2((float)Travel.Y, (float)Travel.X));
		ShowcaseStage->SetActorRotation(FRotator(0.0f, SunYaw + 38.0f, 0.0f));
	}
	Hud->Garage.ShowcaseTexture = ShowcaseTarget;
}

void ATotalledGameMode::SpawnShowcase()
{
	DestroyShowcase();
	const FGarageVehicle* V = TotalledGarage::Find(MenuVehicle);
	if (!V || !Level)
	{
		return;
	}
	BuildShowcaseStage();
	if (!ShowcaseStage || !ShowcaseCapture)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVoxelVehicle* Show = GetWorld()->SpawnActor<AVoxelVehicle>(AVoxelVehicle::StaticClass(), FTransform(ShowcaseOrigin + FVector(0.0, 0.0, 2.0)), Params);
	if (!Show)
	{
		return;
	}
	// A locked vehicle is shown as a dark silhouette. The coupe wears the level's player colour, the rest their own paint.
	const FColor Dark(34, 30, 48);
	const bool bLocked = !VehicleOpen(V->Id);
	const FColor* Tint = bLocked ? &Dark : (V->UnlockMedal.IsEmpty() ? &Level->GetDef().PlayerTint : nullptr);
	if (!Show->InitVehicle(V->Model, Tint))
	{
		Show->Destroy();
		return;
	}
	Show->ApplyPlayerTune(V->Tune, V->Noun);
	Show->HoldAtStart();
	Show->Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Show->Body->SetEnableGravity(false);

	// Measure it while it still faces along X, and hide it from every camera but the studio's.
	FBox Box(ForceInit);
	TInlineComponentArray<UPrimitiveComponent*> Prims(Show);
	for (UPrimitiveComponent* Prim : Prims)
	{
		Prim->SetVisibleInSceneCaptureOnly(true);
		Prim->UpdateBounds();
		if (Prim->Bounds.SphereRadius > 1.0f)
		{
			Box += Prim->Bounds.GetBox();
		}
	}
	if (Box.IsValid)
	{
		ShowcaseExtent = Box.GetExtent();
		ShowcaseCentre = Box.GetCenter() - Show->GetActorLocation();
	}

	Showcase = Show;
	ShowcaseCapture->ShowOnlyActors.Reset();
	ShowcaseCapture->ShowOnlyActors.Add(ShowcaseStage);
	ShowcaseCapture->ShowOnlyActors.Add(Show);
	ShowcaseCapture->bCaptureEveryFrame = true;
	TickShowcase(0.0f);
}

void ATotalledGameMode::DestroyShowcase()
{
	if (IsValid(Showcase))
	{
		Showcase->Destroy();
	}
	Showcase = nullptr;
	if (ShowcaseCapture)
	{
		// Nothing to film until the menu is next on screen.
		ShowcaseCapture->bCaptureEveryFrame = false;
		ShowcaseCapture->ShowOnlyActors.Reset();
	}
}

void ATotalledGameMode::TickShowcase(float Dt)
{
	if (!IsValid(Showcase) || !ShowcaseStage || !ShowcaseCapture)
	{
		return;
	}
	ShowcaseYaw = FMath::Fmod(ShowcaseYaw + 26.0f * Dt, 360.0f);

	// The model turns on the spot, about the middle of its own box.
	const FTransform Stage = ShowcaseStage->GetActorTransform();
	const FRotator Turn(0.0f, ShowcaseYaw, 0.0f);
	const FVector Offset = Turn.RotateVector(FVector(ShowcaseCentre.X, ShowcaseCentre.Y, 0.0));
	Showcase->SetActorLocationAndRotation(Stage.TransformPosition(FVector(0.0, 0.0, 2.0) - Offset), Stage.GetRotation() * Turn.Quaternion(), false, nullptr, ETeleportType::TeleportPhysics);

	// Far enough back that the longest diagonal fits across the picture and the height fits up it.
	const float HalfH = FMath::Tan(FMath::DegreesToRadians(ShowcaseFov * 0.5f));
	const float HalfV = HalfH * (float)ShowcasePixelsY / (float)ShowcasePixelsX;
	const float ElevRad = FMath::DegreesToRadians(ShowcaseElevation);
	const float Rxy = (float)FVector2D(ShowcaseExtent.X, ShowcaseExtent.Y).Size();
	const float Tall = (float)ShowcaseExtent.Z * FMath::Cos(ElevRad) + Rxy * FMath::Sin(ElevRad);
	const float Distance = FMath::Max3(Rxy / (HalfH * 0.86f), Tall / (HalfV * 0.78f), 400.0f);
	const FVector Target(0.0, 0.0, 2.0 + ShowcaseCentre.Z);
	const FVector Eye = Target + FVector(-FMath::Cos(ElevRad), 0.0f, FMath::Sin(ElevRad)) * Distance;
	ShowcaseCapture->SetWorldLocationAndRotation(Stage.TransformPosition(Eye), Stage.TransformVectorNoScale(Target - Eye).Rotation());
}

void ATotalledGameMode::TickAutoShots(float Dt)
{
	// For frame captures (-ExecCmds="csvprofile start"): which part of an attempt each frame belongs to.
	CSV_CUSTOM_STAT(Totalled, Phase, (int32)Phase, ECsvCustomStatOp::Set);
	FpsAccum += Dt;
	++FpsFrames;
	if (PhaseTime > 1.0f)
	{
		WorstFrame = FMath::Max(WorstFrame, Dt);
	}
	if (ShotDir.IsEmpty())
	{
		return;
	}
	if (QuitTimer >= 0.0f)
	{
		QuitTimer -= Dt;
		if (QuitTimer < 0.0f)
		{
			UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
			UE_LOG(LogTotalled, Display, TEXT("AutoShots done. AvgFps=%.1f WorstFrameMs=%.1f AutoDevCm=%.0f Chunks=%d Crumbs=%d Involved=%d Score=%lld Phase=%d"),
				FpsFrames / FMath::Max(FpsAccum, 0.001f), WorstFrame * 1000.0f, AutoDevMax,
				VW ? VW->GetNumChunks() : 0, (VW && VW->GetDebris()) ? VW->GetDebris()->GetNumActiveCrumbs() : 0,
				Level ? Level->GetVehiclesInvolved() : 0, FinalScore, (int32)Phase);
				UE_LOG(LogTotalled, Display, TEXT("AutoShots vehicle=%s level=%s TopMph=%.0f"),
					*ActiveVehicle().ToString(), Level ? *LevelIds[LevelIndex] : TEXT("-"), PeakSpeed * CmsToMph);
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	ShotTimer += Dt;
	if (ShotTimer >= ShotEvery && ShotsTaken < ShotCount)
	{
		ShotTimer = 0.0f;
		const FString File = ShotDir / FString::Printf(TEXT("shot_%02d.png"), ShotsTaken);
		FScreenshotRequest::RequestScreenshot(File, true, false);
		++ShotsTaken;
		if (ShotsTaken >= ShotCount)
		{
			if (GEngine)
			{
				// Close any frame capture so the file is complete before the game exits.
				GEngine->Exec(GetWorld(), TEXT("csvprofile stop"));
			}
			QuitTimer = 1.0f;
		}
	}
}
