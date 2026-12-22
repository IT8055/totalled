#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "Voxel/VoxelTypes.h"
#include "Voxel/VoxelDebris.h"
#include "Game/TotalledHudState.h"
#include "Game/TotalledInput.h"
#include "TotalledReplay.generated.h"

class ATotalledGameMode;
class AVoxelPed;
class FVoxelModel;
class UDynamicMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UVoxelBodyComponent;
struct FTotalledReplayHud;
struct FVoxDamageEvent;
struct FReplayWriter;
struct FReplayFileData;
struct FReplayShownPickup;
struct FReplaySaveJob;
class ATotalledPickup;

/**
 * Everything drawn while the replay is open: one display mesh per recorded body that changed,
 * wheels, and two instanced pools for crumbs and effect cubes. Spawned on open, destroyed on close,
 * so nothing of it can leak into the next attempt.
 */
UCLASS()
class TOTALLED_API ATotalledReplayStage : public AActor
{
	GENERATED_BODY()

public:
	ATotalledReplayStage();

	UPROPERTY()
	TArray<TObjectPtr<UDynamicMeshComponent>> Meshes;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CrumbISM;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FxISM;
};

// ---------------------------------------------------------------------------------------------
// Recorded data. Times are seconds of game time since the recording began.

struct FReplayXfKey
{
	float T = 0.0f;
	FVector3f Pos = FVector3f::ZeroVector;
	FQuat4f Rot = FQuat4f::Identity;
};

struct FReplayVisKey
{
	float T = 0.0f;
	bool bVisible = true;
};

/** One voxel that changed: enough to apply the change and to take it back. */
struct FReplayCellEdit
{
	int32 Index = 0;
	uint8 Old = 0;
	uint8 New = 0;
};

/** All the voxels of one body that changed in one mesh rebuild. */
struct FReplayEditBatch
{
	float T = 0.0f;
	int32 First = 0;
	int32 Num = 0;
};

struct FReplayWheelKey
{
	float T = 0.0f;
	float Spin = 0.0f;
	float Steer = 0.0f;
	float RelZ = 0.0f;
	bool bVisible = true;
};

struct FReplayWheel
{
	TSharedPtr<const FVoxelModel> Model;
	TWeakObjectPtr<UDynamicMeshComponent> Live;
	FVector3f BaseRel = FVector3f::ZeroVector;
	/** A passenger rather than a wheel (the rider of a two wheeler): it rides along without spinning or steering. */
	bool bFixed = false;
	TArray<FReplayWheelKey> Keys;
	float LastSampleT = -1.0f;
	/** Index into the stage meshes while the replay is open. */
	int32 Puppet = INDEX_NONE;
};

enum class EReplayBodyKind : uint8
{
	Other,
	Vehicle,
	Player,
	Prop,
	Bay,
	Chunk
};

struct FReplayBody
{
	TWeakObjectPtr<UVoxelBodyComponent> Live;
	TWeakObjectPtr<AActor> Owner;
	EReplayBodyKind Kind = EReplayBodyKind::Other;
	TWeakObjectPtr<UMaterialInterface> Material;
	TSharedPtr<const FVoxPaletteLUT> LUT;
	FVector3f PivotVox = FVector3f::ZeroVector;
	/** Rough size, for framing. */
	float Radius = 200.0f;
	/** The grid as of the latest recorded change. Playback works backwards from here. */
	FVoxelGrid Shadow;
	float SpawnT = 0.0f;
	float RemoveT = TNumericLimits<float>::Max();
	bool bWatchFade = false;
	TArray<FReplayXfKey> Xf;
	TArray<FReplayVisKey> Vis;
	TArray<FReplayCellEdit> Edits;
	TArray<FReplayEditBatch> Batches;
	TArray<FReplayWheel> Wheels;
	/** Time of the last sample that looked at this body (for hold keys). */
	float LastSampleT = -1.0f;

	// Playback state, valid while the replay is open.
	bool bDirty = false;
	bool bLiveHidden = false;
	int32 Puppet = INDEX_NONE;
	FVoxelGrid Grid;
	int32 Applied = 0;
	int32 Meshed = INDEX_NONE;
	bool bEmpty = false;
	bool bShown = false;
	float FadeShown = -1.0f;
	/** Saved replays: Live is a body of the freshly built level that looks exactly like this one at the start. */
	bool bFileMatch = false;
};

struct FReplayPedKey
{
	float T = 0.0f;
	FVector3f Pos = FVector3f::ZeroVector;
	float Yaw = 0.0f;
	int32 Pose = 0;
};

struct FReplayPed
{
	TWeakObjectPtr<AVoxelPed> Live;
	TArray<FReplayPedKey> Keys;
	float LastSampleT = -1.0f;
	// Restored on close.
	FTransform SavedXf;
	int32 SavedPose = 0;
	bool bSavedTick = true;
	bool bDriven = false;
};

struct FReplayCamKey
{
	float T = 0.0f;
	FVector3f Pos = FVector3f::ZeroVector;
	FQuat4f Rot = FQuat4f::Identity;
	float Fov = 70.0f;
};

struct FReplayImpact
{
	float T = 0.0f;
	FVector3f Pos = FVector3f::ZeroVector;
	int32 Carved = 0;
	int32 Body = INDEX_NONE;
};

struct FReplayBlast
{
	float T = 0.0f;
	FVector3f Pos = FVector3f::ZeroVector;
	float Radius = 0.0f;
};

struct FReplaySound
{
	float T = 0.0f;
	FName Name;
	FVector3f Pos = FVector3f::ZeroVector;
	float Volume = 1.0f;
	float Pitch = 1.0f;
};

struct FReplayCrumbKey
{
	float T = 0.0f;
	FVoxCrumbKey K;
};

struct FReplayCrumb
{
	float T0 = 0.0f;
	float T1 = TNumericLimits<float>::Max();
	FLinearColor Color = FLinearColor::White;
	float Emissive = 0.0f;
	TArray<FReplayCrumbKey, TInlineAllocator<4>> Keys;
};

struct FReplayFx
{
	float T0 = 0.0f;
	float T1 = TNumericLimits<float>::Max();
	FVoxFxSpawn S;
};

enum class EReplayCam : uint8
{
	Live,
	Orbit,
	Chase,
	Trackside,
	TopDown,
	Impact,
	Drone,
	Count
};

/**
 * ACTION REPLAY. Records each attempt from a few seconds before the crash to the end of the pile-up
 * (body transforms, voxel edits as reversible deltas, crumbs and effects as keyed trajectories,
 * pedestrians, sounds and the live camera), then plays it back from the results screen with
 * slow motion, rewind, scrubbing and a set of film cameras.
 *
 * Physics is not deterministic, so nothing is simulated again. During playback the live world is
 * frozen (time dilation at its floor) and every body that changed is drawn by a display-only
 * stand-in, so closing the replay only has to unhide what was hidden.
 */
UCLASS()
class TOTALLED_API UTotalledReplay : public UObject, public IVoxelDebrisObserver
{
	GENERATED_BODY()

public:
	void Init(ATotalledGameMode* InMode);
	void Shutdown();

	/** Called by the game mode after every phase change. */
	void OnPhaseChanged(ETotalledPhase NewPhase);
	/** Called once per frame by the game mode, after the phase logic and before its camera. */
	void TickFrame(float RealDt);
	/** Points the building fade has to keep in view while a replay camera is in use. */
	void AddFadeTargets(TArray<FVector, TInlineAllocator<48>>& Targets) const;

	bool IsOpen() const { return bOpen; }

	// Saved replays (TotalledReplaySave.cpp)
	/**
	 * REPLAYS screen: loads a saved replay, rebuilds its level and opens the viewer on it. False with a reason for the player if it cannot
	 * be shown; then OutListState says how the list should mark it from now on (0 as it was, 1 old version, 2 unreadable).
	 */
	bool OpenFromFile(const FString& Path, FString& OutProblem, int32* OutListState = nullptr);
	/** True while the viewer shows a saved replay rather than the attempt just played. */
	bool IsFromFile() const { return bOpen && bFromFile; }
	/** True while a saved replay is being written. */
	bool IsSaving() const;

	// IVoxelDebrisObserver
	virtual void OnCrumbSpawned(int32 Slot, const FVoxCrumbKey& Key, const FLinearColor& Color, float Emissive) override;
	virtual void OnCrumbChanged(int32 Slot, const FVoxCrumbKey& Key) override;
	virtual void OnFxSpawned(int32 Slot, const FVoxFxSpawn& Spawn) override;
	virtual void OnDebrisCleared() override;

private:
	enum class ERecState : uint8 { Idle, Recording, Ready };

	// Recording (TotalledReplay.cpp)
	void BeginRecording();
	void StopRecording(const TCHAR* Why);
	void DiscardRecording();
	void UnbindHooks();
	float RecNow() const;
	int32 RegisterBody(UVoxelBodyComponent* Body, float T);
	void SampleAll(float T);
	void SampleBody(FReplayBody& B, float T);
	void HandleMeshRefreshed(UVoxelBodyComponent* Body);
	void HandleDamage(UVoxelBodyComponent* Body, const FVoxDamageEvent& Event);
	void HandleExplosion(const FVector& Location, float Radius, AActor* Source);
	void HandleSound(FName Name, const FVector& Location, float Volume, float Pitch);
	void TrimBefore(float NewStart);
	int64 MemoryBytes() const;
	void LogSummary(const TCHAR* Prefix) const;

	// Playback (TotalledReplay.cpp)
	void OpenReplay();
	void CloseReplay();
	void BuildStage();
	void ApplyTime(float T, bool bForceAll);
	void ApplyBodies(float T);
	void ApplyDebris(float T);
	void ApplyPeds(float T);
	void RunMeshQueue(double BudgetSeconds);
	void BuildPuppetMesh(FReplayBody& B);
	bool BodyXfAt(const FReplayBody& B, float T, FVector& OutPos, FQuat& OutRot) const;
	bool BodyAliveAt(const FReplayBody& B, float T) const;
	int32 BatchesAt(const FReplayBody& B, float T) const;

	// Viewer (TotalledReplayView.cpp)
	void TickViewer(float RealDt);
	void PollViewerInput(float RealDt);
	bool RDown(const FKey& Key) const;
	bool RPressed(const FKey& Key);
	void SetCamera(EReplayCam Cam);
	void SetSpeedIndex(int32 Index);
	void Seek(float T);
	FVector RawHotAt(float T, float& OutSpread, bool& bOutImpacts) const;
	void UpdateHotSpot(float RealDt, bool bSnap);
	void TickCameras(float RealDt);
	void PlaySoundsBetween(float FromT, float ToT, float Rate);
	void FillHud();
	FString CameraHintFor(EReplayCam Cam) const;
	void TickTest(float RealDt);
	void TestShot(const FString& Name);
	void LogLiveState(const TCHAR* When) const;
	void LogTestBodies(const TCHAR* Tag, bool bLive);
	void TickTestLiveShots(float SampleT);
	void EndTestHold();
	int32 PlayerBody() const;
	bool BodyPosAt(int32 Body, float T, FVector& OutPos) const;

	// Saving and saved replays (TotalledReplayFile.cpp, TotalledReplaySave.cpp, TotalledReplayFileTest.cpp)
	void WritePayload(FReplayWriter& W, const TArray<FReplayShownPickup>& ShownPickups) const;
	void RequestSave();
	void TickSave();
	/** Blocks until a save in flight is on disk (quitting). */
	void WaitForSave();
	void SetSaveMessage(const FString& Text, bool bBad);
	void AdoptFile(FReplayFileData& Data);
	void MatchFileBodies();
	void MatchFilePeds(const TArray<uint32>& Prints);
	void HideFilePickups(const TArray<FReplayShownPickup>& Shown);
	void TickFileOverrides();
	void EndFileMode();
	/** Checksums of what the replay holds and what is drawn at time T, for comparing a saved replay with its source. */
	FString ChecksumAt(float T, bool bDrawn, TArray<FString>* OutRows = nullptr) const;
	void TickFileTest(float RealDt);
	void FileTestShot(const FString& Name);
	void FileTestPress(const FKey& Key, bool bDown);
	void FileTestCheck(const FString& Name, bool bOk);
	void BuildFileTest();
	int32 FileTestCountFiles() const;

	UPROPERTY()
	TObjectPtr<ATotalledGameMode> Mode;

	UPROPERTY()
	TObjectPtr<ATotalledReplayStage> Stage;

	TSharedPtr<FTotalledReplayHud> HudState;

	// ---------------------------------------------------------------- recording
	ERecState RecState = ERecState::Idle;
	double WorldT0 = 0.0;
	float StartT = 0.0f;
	float EndT = 0.0f;
	float CrashT = -1.0f;
	float TallyT = -1.0f;
	float LastSampleT = -1.0f;
	float NextSampleT = 0.0f;
	float NextTrimT = 0.0f;
	float NextMemCheckT = 0.0f;
	float WorldGravityZ = -980.0f;
	bool bCapped = false;
	int64 PeakBytes = 0;

	TArray<FReplayBody> Bodies;
	TMap<const UVoxelBodyComponent*, int32> BodyIndex;
	TArray<FReplayPed> Peds;
	TArray<FReplayCamKey> CamKeys;
	TArray<FReplayImpact> Impacts;
	TArray<FReplayBlast> Blasts;
	TArray<FReplaySound> Sounds;
	TArray<FReplayCrumb> Crumbs;
	TArray<TArray<int32>> CrumbSlots;
	TArray<int32> OpenCrumb;
	TArray<FReplayFx> Fxs;
	TArray<TArray<int32>> FxSlots;
	TArray<int32> OpenFx;
	int32 TotalEdits = 0;

	FDelegateHandle MeshHandle;
	FDelegateHandle DamageHandle;
	FDelegateHandle BlastHandle;
	FDelegateHandle SoundHandle;
	TWeakObjectPtr<AVoxelDebris> ObservedDebris;

	// Cost of recording, measured on the game thread.
	double RecSeconds = 0.0;
	double RecWorstFrame = 0.0;
	double RecFrameAccum = 0.0;
	int32 RecFrames = 0;

	// ---------------------------------------------------------------- playback
	bool bOpen = false;
	float PlayT = 0.0f;
	float PrevPlayT = 0.0f;
	int32 SpeedIndex = 3;
	bool bPlaying = true;
	float Rate = 0.0f;
	bool bClean = false;
	float CleanAge = 10.0f;
	float OpenAge = 0.0f;
	float SpeedAge = 10.0f;
	float CameraAge = 10.0f;
	float HoldTime = 0.0f;
	bool bCatchUp = false;
	TArray<int32> CrumbShown;
	TArray<int32> FxShown;
	TArray<uint8> CrumbStatic;
	TWeakObjectPtr<AVoxelDebris> HiddenDebris;
	/** Live bodies that appeared after the recording stopped, hidden while the replay is open. */
	TArray<TWeakObjectPtr<UVoxelBodyComponent>> ExtraHidden;
	bool bDebrisTickWas = true;
	FName SavedMusic;
	double ViewSeconds = 0.0;
	double ViewWorstFrame = 0.0;
	int32 ViewFrames = 0;
	double MeshSecondsTotal = 0.0;
	int32 MeshBuilds = 0;

	// Viewer input, own edge detection so nothing is shared with the game mode's.
	TMap<FKey, bool> PrevDown;
	/** The rebindable replay actions (TotalledInput.h), with their own edges. */
	FTotalledActionEdges ViewerEdges;
	FVector2D MoveIn = FVector2D::ZeroVector;
	FVector2D LookIn = FVector2D::ZeroVector;
	float RiseIn = 0.0f;
	float ZoomIn = 0.0f;
	bool bBoostIn = false;

	// Cameras
	EReplayCam Cam = EReplayCam::Live;
	FVector HotSpot = FVector::ZeroVector;
	float HotSpread = 1200.0f;
	FVector HotVel = FVector::ZeroVector;
	float OrbitYaw = 0.0f;
	float OrbitPitch = 28.0f;
	float OrbitDist = 2600.0f;
	float ChaseYaw = 0.0f;
	float ChaseOffset = 0.0f;
	FVector TrackPos = FVector::ZeroVector;
	FVector TrackLook = FVector::ZeroVector;
	float TrackFov = 30.0f;
	float TrackTimer = 0.0f;
	float TrackCheck = 0.0f;
	/** Checks in a row that found a vehicle between the trackside lens and the action. */
	int32 TrackBlockedChecks = 0;
	int32 TrackCuts = 0;
	float TopYaw = 0.0f;
	float TopZoom = 1.0f;
	int32 ImpactTarget = INDEX_NONE;
	float ImpactSince = -100.0f;
	FVector ImpactCamPos = FVector::ZeroVector;
	float ImpactYaw = 0.0f;
	FVector DronePos = FVector::ZeroVector;
	float DroneYaw = 0.0f;
	float DronePitch = -10.0f;
	FVector ViewPos = FVector::ZeroVector;
	FVector ViewLook = FVector::ZeroVector;
	float ViewFov = 70.0f;
	bool bCamSnap = true;

	// ---------------------------------------------------------------- automated test (-TotalledReplayTest)
	bool bTest = false;
	int32 TestStage = 0;
	int32 TestStep = 0;
	float TestTime = 0.0f;
	float TestMark = 0.0f;
	int32 TestOpens = 0;
	/** Frames into the pause around a live reference shot, 0 when none, and the still camera used for it. */
	int32 TestWaitFrames = 0;
	TWeakObjectPtr<class ACameraActor> TestCam;
	float LiveShotT[2] = { -1.0f, -1.0f };
	int32 LiveShotsTaken = 0;
	bool bTestFailed = false;
	TArray<FString> TestNotes;
	FVector2D TestMove = FVector2D::ZeroVector;
	FVector2D TestLook = FVector2D::ZeroVector;
	float TestRewind = 0.0f;
	TArray<TPair<int32, FTransform>> TestLiveXf;

	// ---------------------------------------------------------------- saving and saved replays
	/** Unique per recording; written into the file so the same attempt is never saved twice. */
	FString RecordingId;
	/** This recording is on disk already (SavedPath). */
	bool bSaved = false;
	FString SavedPath;
	/** The file being written on a worker thread, if any. */
	TSharedPtr<FReplaySaveJob> SaveJob;
	/** Frame times while a save runs, to show it never stalls the game. */
	double SaveWorstFrame = 0.0;
	double SaveStartTime = 0.0;
	/** Showing a saved replay: the level was rebuilt for it and the menu comes back when it closes. */
	bool bFromFile = false;
	FString FileLevelName;
	FString FileScoreText;
	FString FileDateText;
	FString FilePath;
	int32 FileMatchedBodies = 0;
	int32 FileMatchedPeds = 0;
	/** Fresh pedestrians and tokens with no part in the saved replay, hidden while it shows. */
	TArray<TWeakObjectPtr<AActor>> FileHiddenActors;
	TWeakObjectPtr<ATotalledPickup> FileJackpot;
	bool bFileJackpotShown = false;
	FVector FileJackpotPos = FVector::ZeroVector;

	// -TotalledReplaySaveTest and -TotalledReplayLoadTest (TotalledReplayFileTest.cpp)
	int32 FileTestMode = 0;
	/** Steps run in order; each is called every frame with the seconds since it began until it returns true. */
	TArray<TFunction<bool(float)>> FileTestSteps;
	int32 FileTestStep = 0;
	float FileTestTime = 0.0f;
	float FileTestMark = 0.0f;
	int32 FileTestPass = 0;
	int32 FileTestFail = 0;
	FString FileTestShotDir;
	TArray<FString> FileTestLines;
	double FileTestWorstFrame = 0.0;
};
