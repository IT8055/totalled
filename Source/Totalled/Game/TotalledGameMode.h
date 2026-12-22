#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "InputCoreTypes.h"
#include "Game/TotalledHudState.h"
#include "Game/TotalledInput.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledScoring.h"
#include "Game/TotalledScoreFlow.h"
#include "Game/TotalledGameMenuHud.h"
#include "Game/TotalledHighScores.h"
#include "TotalledGameMode.generated.h"

class ATotalledEnvironment;
class ACameraActor;
class UAudioComponent;
class STotalledHud;
class UVoxelBodyComponent;
struct FVoxDamageEvent;
class UTotalledReplay;

/**
 * Runs one attempt from start to finish: countdown, the drive, the pile-up in slow motion,
 * the damage tally and the results. Also owns the camera, input and the HUD state.
 */
UCLASS()
class TOTALLED_API ATotalledGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATotalledGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** The action replay records each attempt and, while open, drives the camera, input and HUD. */
	friend class UTotalledReplay;

	struct FTallyStep
	{
		/** 0 look at one item, 1 group line, 2 bonus line, 3 spin the reel, 4 stop the reel. */
		int32 Kind = 0;
		FString Label;
		int32 Count = 1;
		int32 Amount = 0;
		FVector Location = FVector::ZeroVector;
		float Radius = 400.0f;
		float Duration = 1.0f;
		int32 Tier = 0;
		/** Scoring bonus lines: their own jingle, colour family and first-time badge. */
		FName Sound;
		float Pitch = 1.0f;
		float Volume = 1.0f;
		EBonusStyle Style = EBonusStyle::None;
		bool bFirst = false;
	};

	// Flow
	bool LoadLevel(int32 Index);
	void EnterPhase(ETotalledPhase NewPhase);
	void StartAttempt();
	void TickMenu(float Dt);
	void TickIntro(float Dt);
	void TickRun(float Dt);
	void TickPileup(float Dt);
	void TickTally(float Dt);
	void TickResults(float Dt);
	void BuildTally();
	void FireTallyStep(const FTallyStep& Step);
	void FinishTally();

	// Input
	bool Down(const FKey& Key) const;
	bool Pressed(const FKey& Key);
	float Axis(const FKey& Key) const;
	void PollInput();

	// Camera
	void TickCamera(float Dt);
	void SetCameraGoal(const FVector& Pos, const FVector& LookAt, float Fov, float Speed);
	FVector ClearOfBuildings(const FVector& Target, const FVector& Wanted) const;
	FVector CrashCentre(float& OutSpread) const;

	// Events
	void HandlePlayerTotalled(AVoxelVehicle* Vehicle);
	void HandleVehicleInvolved(AVoxelVehicle* Vehicle);
	void HandleAnyDamage(UVoxelBodyComponent* Body, const FVoxDamageEvent& Event);
	void HandleExplosion(const FVector& Location, float Radius, AActor* Source);

	// Helpers
	void UpdateLiveScore(float Dt);
	void AddPopup(const FVector& World, const FString& Label, int32 Amount, int32 Tier);
	void UpdateHud(float Dt);
	void SetDilation(float Dilation);
	void Rumble(float Strength, float Duration);
	void StopLoop(TObjectPtr<UAudioComponent>& Loop, float Fade = 0.3f);
	void PlayMusic(FName Name, float Volume);
	static FString MedalFor(const FLevelDef& Def, int64 Score);
	void TickAutoShots(float Dt);

	// High scores (Game/TotalledGameMode_Scores.cpp)
	/** Seeds the tables, reads the test flags, runs -TotalledScoreTest. */
	void ScoresStartup();
	/** Every level the menu lists, with its current medal targets and stored best: what start-up seeds the tables from, and what a reset reseeds them from. */
	void HighScoreLevels(TArray<FHighScoreLevel>& Out) const;

	/**
	 * Building or resetting a level freezes the frame it runs in. The work is put off for two frames so the HUD can say
	 * LOADING first: bFullScreen for the start-up card, otherwise a notice over the frame that is about to freeze.
	 * Unattended runs do the work at once, so their timing is unchanged.
	 */
	void AfterLoadingNotice(const FString& Text, bool bFullScreen, TFunction<void()> Work);
	TFunction<void()> PendingWork;
	int32 PendingWorkFrames = 0;
	float PendingWorkAge = 0.0f;
	/** Clears every high score table to house scores only (keeps best scores, medals, unlocks) and saves the file. Returns how many levels were seeded. */
	int32 ResetHighScores(bool bForceWrite = false);
	/** Results: asks for initials when the score earns a place. Returns true once the normal prompts may show. */
	bool TickHighScoreFlow(float Dt);
	/** Menu: the tables view. Returns true while it is open (or was this frame), when the menu must ignore its input. */
	bool TickScoresMenu(float Dt);
	void TickScoreEntry(float Dt);
	void TickScoreInject(float Dt);
	void FinishScoreEntry(const FString& Initials);
	void FillScoreRows(int32 LevelIdx, int32 Highlight, bool bSession);
	/** Empties every level's session board, stamps the start time and saves. Leaves the all-time tables alone. Returns how many levels were listed. */
	int32 StartNewSession();
	bool ScorePressed(const FKey& Key);
	void PrimeScoreKeys();
	bool RepeatStep(FScoreFlow::FRepeat& State, int32 Dir, float Dt);
	void ScoreSound(const TCHAR* Name);

	// Game menu overlay on the main menu (Game/TotalledGameMode_GameMenu.cpp)
	/** Opens, drives and closes the overlay. Returns true while it owns the input (or did this frame). */
	bool TickGameMenu(float Dt);
	void ExitToDesktop();
	/** -TotalledGameMenuTest: runs after the rest of the frame in every phase. */
	void TickGameMenuTestSteps();
	void BuildGameMenuTest();
	void GameMenuTestCheck(const FString& Name, bool bOk);
	FGameMenuFlow GameMenuFlow;

	// Pause menu of an attempt (Game/TotalledGameMode_Pause.cpp)
	void OpenPause();
	void ClosePause(const TCHAR* Why);
	/** The only thing that runs while paused: the pause menu, and the options screen opened from it. */
	void TickPause(float Dt);
	void PauseDo(EPauseRow Row);
	/** The 2D loops count as interface sounds, which the engine plays on through a pause, so they are held by hand. */
	void PauseLoops(bool bPause);
	/** Test only: a button pressed as the player would, and let go a few frames later. */
	void PauseTestTap(const FKey& Key);
	void PauseTestKey(const FKey& Key, bool bDown);
	void TickPauseTestKeys();
	bool bPauseOpen = false;
	FPauseFlow PauseFlow;

	// RESTART has to be held, so a slip of the thumb cannot throw a run away.
	float RestartHold = 0.0f;
	bool bRestartLatched = false;
	/** -TotalledHoldRestart=<s>: holds RESTART from that far into the drive (to test it). */
	float TestRestartAt = -1.0f;

	/** The soundtrack or sound set changed: the loops playing now start again from the new one. */
	void OnAudioStylesChanged();
	float MusicVolumeNow = 0.5f;

	// Saved replays on the main menu (Game/TotalledGameMode_Replays.cpp)
	/** Opens, drives and closes the REPLAYS screen. Returns true while it owns the input (or did this frame). */
	bool TickReplaysMenu(float Dt);
	/** Reads the Replays folder into the list. Keeps the cursor on KeepPath if it is still there. */
	void RefreshReplaysList(const FString& KeepPath);
	void OpenReplaysMenu();
	void CloseReplaysMenu(const TCHAR* Why);
	/** Called by the replay viewer when a saved replay closes: back to the menu with the list open on it. */
	void ReturnToReplaysMenu(const FString& Path);
	void TickReplaysWatch();
	void ReplaysMessage(const FString& Text, bool bBad);
	FReplaysFlow ReplaysFlow;

	// Vehicle choice (see TotalledGarage.h)
	/** Fill the menu picker from the roster and the saved unlocks. */
	void RefreshGarageMenu();
	/** True if the player may start with this vehicle (unlocked, or forced by a test flag). */
	bool VehicleOpen(FName Id) const;
	/** The vehicle the next attempt uses: the forced one, else the selected one if open, else the coupe. */
	FName ActiveVehicle() const;
	void SelectVehicle(int32 Step);
	void SpawnShowcase();
	void DestroyShowcase();
	void TickShowcase(float Dt);
	/** The studio the menu model stands in, its camera and the picture that camera fills. Built once. */
	void BuildShowcaseStage();

	// Options screen and settings (TotalledGameMode_Options.cpp)
	struct FOptionsRuntime;
	/** Applies the saved settings once the world and window exist, fills the button names and reads the options test flags. */
	void StartOptions();
	/** Every frame after PollInput: opens and drives the options screen on the menu, and holds back the menu's own input while it is open. */
	void TickOptions(float Dt);
	void SetOptionsOpen(bool bOpen);
	void BuildOptionsRows();
	void MoveOptionsCursor(int32 RowStep, int32 ColumnStep);
	void ChangeOptionValue(int32 Step);
	void PressOptionRow();
	void SetOptionsPage(int32 Page);
	void TickOptionsListen(float Dt);
	void TickOptionsConfirm(float Dt);
	void TickOptionsNewSession();
	void OptionsToast(const FString& Text, bool bWarn);
	/** Button names for every prompt in the HUD, and the speed unit. */
	void RefreshInputLabels();
	/** -TotalledOptionsTest: drives the screen with simulated key presses and logs PASS / FAIL lines. */
	void TickOptionsTest(float Dt);
	TSharedPtr<FOptionsRuntime> Opt;
	/** Which rebindable actions are held this frame and which were pressed this frame (see TotalledInput.h). */
	FTotalledActionEdges ActionEdges;

	UPROPERTY()
	TObjectPtr<ATotalledEnvironment> Environment;

	/** The slowly turning model on the menu. It stands in a little studio far above the level and is filmed into ShowcaseTarget. */
	UPROPERTY()
	TObjectPtr<AVoxelVehicle> Showcase;

	UPROPERTY()
	TObjectPtr<AActor> ShowcaseStage;

	UPROPERTY()
	TObjectPtr<class USceneCaptureComponent2D> ShowcaseCapture;

	UPROPERTY()
	TObjectPtr<class UTextureRenderTarget2D> ShowcaseTarget;

	/** Half size of the model on show and the centre of its box relative to the actor, measured facing along X. */
	FVector ShowcaseExtent = FVector(250.0, 100.0, 70.0);
	FVector ShowcaseCentre = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;

	UPROPERTY()
	TObjectPtr<ATotalledLevel> Level;

	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicLoop;

	UPROPERTY()
	TObjectPtr<UAudioComponent> EngineLoop;

	UPROPERTY()
	TObjectPtr<UAudioComponent> RollLoop;

	UPROPERTY()
	TObjectPtr<UTotalledReplay> Replay;

	TSharedPtr<FTotalledHudState> Hud;
	TSharedPtr<STotalledHud> HudWidget;
	/** Near misses, wrong side, pickups, jackpot, sets, chains, skill shots. */
	TSharedPtr<FTotalledScoring> Scoring;
	/** Ramp jump call-outs and the AIR TIME total, see TotalledRamp.h. */
	TSharedPtr<class FTotalledRampJumps> RampJumps;
	FName MusicName;

	// Levels on offer
	TArray<FString> LevelIds;
	TArray<FHudMenuLevel> MenuInfo;
	int32 LevelIndex = 0;

	/** High score screens, see TotalledScoreFlow.h. */
	FScoreFlow ScoreFlow;

	// Vehicle choice
	/** The vehicle picked on the menu (an id in the roster). */
	FName MenuVehicle = TEXT("coupe");
	/** -TotalledVehicle=<id>: forces a vehicle, ignoring locks and never saved. */
	FName ForcedVehicle;
	/** -TotalledMenuVehicle=<id> and -TotalledMenuConfirm=<s>: test hooks that pick a vehicle on the menu and press start. */
	float TestMenuConfirmAt = -1.0f;
	/** -TotalledMenuStep=<seconds>: the menu steps one level to the right at that time (to test the level switch). */
	float TestMenuStepAt = -1.0f;
	float ShowcaseYaw = 200.0f;
	/** Fastest the player's vehicle has gone this attempt, cm/s. */
	float PeakSpeed = 0.0f;

	ETotalledPhase Phase = ETotalledPhase::Menu;
	float PhaseTime = 0.0f;
	float RealDt = 0.016f;
	float Dilation = 1.0f;
	float DilationGoal = 1.0f;

	// Input state
	TMap<FKey, bool> PrevDown;
	struct FInputState
	{
		float Steer = 0.0f;
		float Throttle = 0.0f;
		float Brake = 0.0f;
		bool bHandbrake = false;
		bool bBoost = false;
		FVector2D Move = FVector2D::ZeroVector;
		FVector2D Look = FVector2D::ZeroVector;
		bool bConfirm = false;
		bool bBack = false;
		bool bNext = false;
		bool bRestart = false;
		bool bLeft = false;
		bool bRight = false;
		bool bVehPrev = false;
		bool bVehNext = false;
	} In;
	bool bStickLatched = false;

	// Run
	float RunTimeLeft = 0.0f;
	int32 LastCountdown = -1;

	// Pileup
	float PileupGameTime = 0.0f;
	float SettledFor = 0.0f;
	float ImpactSlowTime = 0.0f;
	bool bDetonated = false;
	bool bDetonateAnnounced = false;
	float ScoreScanTimer = 0.0f;
	int64 LiveTarget = 0;
	double LiveShown = 0.0;
	TMap<TWeakObjectPtr<AActor>, int32> PopupShown;
	/** World anchor for each entry of Hud->Popups. */
	TArray<FVector> PopupWorld;
	int32 Multiplier = 1;
	int64 FinalScore = 0;
	float Flash = 0.0f;
	int32 PopupCombo = 0;
	float PopupComboAge = 0.0f;

	// Tally
	TArray<FTallyStep> TallySteps;
	int32 TallyStep = 0;
	float TallyStepTime = 0.0f;
	bool bTallyStepFired = false;
	int64 TallyTarget = 0;
	double TallyShown = 0.0;
	float TickSoundTimer = 0.0f;
	double ScoreShown = 0.0;
	bool bMedalGiven = false;

	// Camera
	FVector CamPos = FVector(0.0, -3000.0, 2000.0);
	FVector CamLook = FVector::ZeroVector;
	float CamFov = 75.0f;
	FVector GoalPos = FVector(0.0, -3000.0, 2000.0);
	FVector GoalLook = FVector::ZeroVector;
	float GoalFov = 75.0f;
	float GoalSpeed = 4.0f;
	float OrbitAngle = 0.0f;
	float ChaseYaw = 0.0f;
	FVector SmoothCentre = FVector::ZeroVector;
	float SmoothSpread = 1500.0f;
	/** 0..1: how much the pile-up camera is going with the player's wreck instead of framing the whole pile-up. */
	float WreckFollow = 0.0f;
	FVector FocusPos = FVector::ZeroVector;
	float FocusRadius = 600.0f;
	float Shake = 0.0f;
	FVector CrashPoint = FVector::ZeroVector;

	// Automation: -TotalledLevel=<id> -TotalledAuto -TotalledShots=<dir> -TotalledShotEvery=<s> -TotalledShotCount=<n>
	bool bAuto = false;
	/** -TotalledIdle: the player's car never leaves the start line, to watch the scripted traffic on its own. */
	bool bIdle = false;
	/** -TotalledOverview=<metres>: fixed high camera for inspecting a level. */
	float OverviewHeightM = 0.0f;
	/** -TotalledOverviewX= / -TotalledOverviewY=: offset of that camera from the level focus, in metres. */
	FVector2D OverviewAtM = FVector2D::ZeroVector;
	/** Lane the unattended test driver follows. */
	TSharedPtr<FRailPath> AutoLane;
	FString AutoLaneId;
	/** Furthest the test driver strayed from its line, for checking the handling. */
	float AutoDevMax = 0.0f;
	/** Seconds since the tally camera was given a new thing to look at. */
	float FocusChangeAge = 10.0f;
	float AutoS = 0.0f;
	FString ShotDir;
	float ShotEvery = 0.5f;
	int32 ShotCount = 8;
	int32 ShotsTaken = 0;
	float ShotTimer = 0.0f;
	float QuitTimer = -1.0f;
	float FpsAccum = 0.0f;
	int32 FpsFrames = 0;
	float WorstFrame = 0.0f;
};
