#include "Game/TotalledReplay.h"
#include "Game/TotalledReplayHud.h"
#include "Game/TotalledGameMode.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledAudio.h"
#include "Game/TotalledSettings.h"
#include "Game/VoxelVehicle.h"
#include "Game/LevelActors.h"
#include "Voxel/VoxelBodyComponent.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "Algo/BinarySearch.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UObjectIterator.h"

using namespace UE::Geometry;

namespace ReplayRec
{
	/** Body, pedestrian and camera samples per second of game time. Slow motion therefore gets finer detail for free. */
	constexpr float SampleInterval = 1.0f / 60.0f;
	/** Approach footage kept before the crash. */
	constexpr float PreRoll = 7.0f;
	/** What is left of the approach if the memory cap is reached before the crash. */
	constexpr float PreRollTight = 2.5f;
	/** Game seconds recorded after the pile-up ends (wrecks settle, fires burn). */
	constexpr float TallyTail = 3.0f;
	constexpr int64 MemoryCap = 300ll * 1024 * 1024;
	/** Live world time scale while the replay is open: effectively frozen. */
	constexpr float FreezeDilation = 0.0001f;
	constexpr float Never = TNumericLimits<float>::Max();

	const FTransform HiddenXf(FQuat::Identity, FVector(0.0, 0.0, -1000.0), FVector(0.001));

	/** Keyed tracks only store changes. Before a change after a still spell, a copy of the old key at the previous sample keeps interpolation from smearing the move across the whole spell. */
	template <typename TKey, typename TSame>
	void AddKey(TArray<TKey>& Keys, float PrevSampleT, const TKey& New, TSame&& Same)
	{
		if (Keys.Num() > 0)
		{
			TKey& Last = Keys.Last();
			if (Same(Last, New))
			{
				return;
			}
			if (Last.T >= New.T - 1.0e-5f)
			{
				const float T = Last.T;
				Last = New;
				Last.T = T;
				return;
			}
			if (PrevSampleT > Last.T + 1.0e-5f && PrevSampleT < New.T - 1.0e-5f)
			{
				TKey Hold = Last;
				Hold.T = PrevSampleT;
				Keys.Add(Hold);
			}
		}
		Keys.Add(New);
	}

	/** Index of the last key at or before T, or INDEX_NONE. Keys are sorted by T. */
	template <typename TKey>
	int32 KeyAt(const TArray<TKey>& Keys, float T)
	{
		return Algo::UpperBoundBy(Keys, T, [](const TKey& K) { return K.T; }) - 1;
	}

	template <typename TKey, typename TAlloc>
	int32 KeyAtAlloc(const TArray<TKey, TAlloc>& Keys, float T)
	{
		int32 Lo = 0;
		int32 Hi = Keys.Num();
		while (Lo < Hi)
		{
			const int32 Mid = (Lo + Hi) / 2;
			if (Keys[Mid].T <= T)
			{
				Lo = Mid + 1;
			}
			else
			{
				Hi = Mid;
			}
		}
		return Lo - 1;
	}

	FQuat4f SpinBy(const FVector3f& AngVel, float Dt, const FQuat4f& Rot)
	{
		const float Speed = AngVel.Size();
		if (Speed <= KINDA_SMALL_NUMBER || Dt <= 0.0f)
		{
			return Rot;
		}
		return (FQuat4f(AngVel / Speed, Speed * Dt) * Rot).GetNormalized();
	}

	void SetupDisplayMesh(UDynamicMeshComponent* M)
	{
		M->bDeferCollisionUpdates = true;
		M->SetMobility(EComponentMobility::Movable);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetGenerateOverlapEvents(false);
		M->SetCanEverAffectNavigation(false);
		M->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
		M->SetVertexColorSpaceTransformMode(EDynamicMeshVertexColorTransformMode::NoTransform);
		M->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
		M->SetEnableRaytracing(false);
	}

	template <typename T>
	int64 Bytes(const T& Array)
	{
		return (int64)Array.GetAllocatedSize();
	}
}

// ---------------------------------------------------------------------------------------------
// Stage

ATotalledReplayStage::ATotalledReplayStage()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeISM = [this, Root](const TCHAR* Name, bool bShadows)
	{
		UInstancedStaticMeshComponent* ISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetupAttachment(Root);
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetGenerateOverlapEvents(false);
		ISM->SetCanEverAffectNavigation(false);
		ISM->SetCastShadow(bShadows);
		ISM->bDisableCollision = true;
		ISM->NumCustomDataFloats = 4;
		ISM->SetMobility(EComponentMobility::Movable);
		ISM->bUseAsOccluder = false;
		return ISM;
	};
	CrumbISM = MakeISM(TEXT("ReplayCrumbs"), true);
	FxISM = MakeISM(TEXT("ReplayFx"), false);
}

// ---------------------------------------------------------------------------------------------
// Life cycle

void UTotalledReplay::Init(ATotalledGameMode* InMode)
{
	Mode = InMode;
	HudState = MakeShared<FTotalledReplayHud>();
	if (Mode && Mode->Hud.IsValid())
	{
		Mode->Hud->Replay = HudState;
	}
	bTest = FParse::Param(FCommandLine::Get(), TEXT("TotalledReplayTest"));
	// Saved replay tests (TotalledReplayFileTest.cpp).
	FileTestMode = FParse::Param(FCommandLine::Get(), TEXT("TotalledReplaySaveTest")) ? 1
		: (FParse::Param(FCommandLine::Get(), TEXT("TotalledReplayLoadTest")) ? 2 : (FParse::Param(FCommandLine::Get(), TEXT("TotalledReplayListTest")) ? 3 : 0));
	FParse::Value(FCommandLine::Get(), TEXT("TotalledReplayShots="), FileTestShotDir);
	CrumbSlots.SetNum(AVoxelDebris::MaxCrumbs);
	OpenCrumb.Init(INDEX_NONE, AVoxelDebris::MaxCrumbs);
	FxSlots.SetNum(AVoxelDebris::MaxFx);
	OpenFx.Init(INDEX_NONE, AVoxelDebris::MaxFx);
}

void UTotalledReplay::Shutdown()
{
	// A replay being written is finished first, so quitting never leaves half a file behind.
	WaitForSave();
	if (bOpen)
	{
		CloseReplay();
	}
	DiscardRecording();
}

void UTotalledReplay::OnPhaseChanged(ETotalledPhase NewPhase)
{
	switch (NewPhase)
	{
	case ETotalledPhase::Run:
		DiscardRecording();
		BeginRecording();
		break;
	case ETotalledPhase::Pileup:
		if (RecState == ERecState::Recording)
		{
			CrashT = RecNow();
		}
		break;
	case ETotalledPhase::Tally:
		if (RecState == ERecState::Recording)
		{
			TallyT = RecNow();
		}
		break;
	case ETotalledPhase::Results:
		if (RecState == ERecState::Recording)
		{
			StopRecording(TEXT("results"));
		}
		break;
	case ETotalledPhase::Replay:
		break;
	default:
		// Menu, intro, failed: whatever was recorded is no longer wanted.
		if (bOpen)
		{
			CloseReplay();
		}
		DiscardRecording();
		break;
	}
}

float UTotalledReplay::RecNow() const
{
	const UWorld* World = Mode ? Mode->GetWorld() : nullptr;
	return World ? (float)(World->GetTimeSeconds() - WorldT0) : 0.0f;
}

void UTotalledReplay::TickFrame(float RealDt)
{
	CSV_SCOPED_TIMING_STAT(Totalled, ReplayTick);
	if (!Mode)
	{
		return;
	}

	if (RecState == ERecState::Recording)
	{
		const double Start = FPlatformTime::Seconds();
		UWorld* World = Mode->GetWorld();
		// The game mode ticks before physics, so what it sees is the end of the previous frame.
		const float SampleT = (float)(World->GetTimeSeconds() - World->GetDeltaSeconds() - WorldT0);
		if (SampleT >= NextSampleT)
		{
			SampleAll(SampleT);
			LastSampleT = SampleT;
			NextSampleT = SampleT + ReplayRec::SampleInterval * 0.98f;
		}

		const float Now = RecNow();
		if (CrashT < 0.0f && Now >= NextTrimT)
		{
			// Before the crash only the last few seconds of the approach are worth keeping.
			NextTrimT = Now + 0.5f;
			if (Now - ReplayRec::PreRoll > StartT + 0.5f)
			{
				TrimBefore(Now - ReplayRec::PreRoll);
			}
		}
		if (Now >= NextMemCheckT)
		{
			NextMemCheckT = Now + 0.5f;
			int64 Mem = MemoryBytes();
			if (Mem > ReplayRec::MemoryCap && CrashT < 0.0f)
			{
				TrimBefore(FMath::Max(StartT, Now - ReplayRec::PreRollTight));
				Mem = MemoryBytes();
			}
			PeakBytes = FMath::Max(PeakBytes, Mem);
			if (Mem > ReplayRec::MemoryCap)
			{
				bCapped = true;
				UE_LOG(LogTotalled, Warning, TEXT("Replay: memory cap of %lld MB reached, recording stops here."), ReplayRec::MemoryCap / (1024 * 1024));
				StopRecording(TEXT("memory cap"));
			}
		}
		if (RecState == ERecState::Recording && TallyT >= 0.0f && Now - TallyT >= ReplayRec::TallyTail)
		{
			StopRecording(TEXT("pile-up over"));
		}

		RecFrameAccum += FPlatformTime::Seconds() - Start;
		RecSeconds += RecFrameAccum;
		RecWorstFrame = FMath::Max(RecWorstFrame, RecFrameAccum);
		RecFrameAccum = 0.0;
		++RecFrames;

		if (bTest)
		{
			TickTestLiveShots(SampleT);
		}
	}

	TickSave();
	if (bOpen)
	{
		TickViewer(RealDt);
		if (bOpen && bFromFile)
		{
			TickFileOverrides();
		}
	}
	else if (RecState == ERecState::Ready && Mode->Phase == ETotalledPhase::Results && Mode->Hud->bShowResultPrompts)
	{
		// Results screen: X on a pad, R on a keyboard.
		const bool bPad = RPressed(EKeys::Gamepad_FaceButton_Left);
		const bool bKey = RPressed(EKeys::R);
		if (bPad || bKey)
		{
			OpenReplay();
		}
	}

	if (bTest)
	{
		TickTest(RealDt);
	}
	if (FileTestMode != 0)
	{
		TickFileTest(RealDt);
	}
}

// ---------------------------------------------------------------------------------------------
// Recording

void UTotalledReplay::BeginRecording()
{
	UWorld* World = Mode ? Mode->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	WorldT0 = World->GetTimeSeconds();
	StartT = 0.0f;
	EndT = 0.0f;
	CrashT = -1.0f;
	TallyT = -1.0f;
	LastSampleT = -1.0f;
	NextSampleT = 0.0f;
	NextTrimT = 1.0f;
	NextMemCheckT = 0.5f;
	WorldGravityZ = World->GetGravityZ();
	bCapped = false;
	PeakBytes = 0;
	TotalEdits = 0;
	RecSeconds = 0.0;
	RecWorstFrame = 0.0;
	RecFrameAccum = 0.0;
	RecFrames = 0;
	LiveShotsTaken = 0;
	TestWaitFrames = 0;
	RecordingId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	bSaved = false;
	SavedPath.Reset();
	RecState = ERecState::Recording;

	const double Start = FPlatformTime::Seconds();
	for (TObjectIterator<UVoxelBodyComponent> It; It; ++It)
	{
		UVoxelBodyComponent* Body = *It;
		if (IsValid(Body) && !Body->IsTemplate() && Body->GetWorld() == World && Body->IsRegistered() && !Body->IsBeingDestroyed())
		{
			RegisterBody(Body, 0.0f);
		}
	}
	for (TActorIterator<AVoxelPed> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			FReplayPed& Ped = Peds.AddDefaulted_GetRef();
			Ped.Live = *It;
		}
	}

	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(World))
	{
		MeshHandle = VW->OnBodyMeshRefreshed.AddUObject(this, &UTotalledReplay::HandleMeshRefreshed);
		DamageHandle = VW->OnAnyDamage.AddUObject(this, &UTotalledReplay::HandleDamage);
		BlastHandle = VW->OnExplosion.AddUObject(this, &UTotalledReplay::HandleExplosion);
		if (AVoxelDebris* Debris = VW->GetDebris())
		{
			Debris->Observer = this;
			ObservedDebris = Debris;
		}
	}
	if (UTotalledAudio* Audio = UTotalledAudio::Get(World))
	{
		SoundHandle = Audio->OnWorldSound.AddUObject(this, &UTotalledReplay::HandleSound);
	}

	SampleAll(0.0f);
	LastSampleT = 0.0f;
	NextSampleT = ReplayRec::SampleInterval * 0.98f;
	RecSeconds += FPlatformTime::Seconds() - Start;
	UE_LOG(LogTotalled, Display, TEXT("Replay: recording started with %d bodies, %d pedestrians, %.1f MB baseline (%.2f ms)"),
		Bodies.Num(), Peds.Num(), MemoryBytes() / (1024.0 * 1024.0), (FPlatformTime::Seconds() - Start) * 1000.0);
}

void UTotalledReplay::UnbindHooks()
{
	UWorld* World = Mode ? Mode->GetWorld() : nullptr;
	if (UVoxelWorldSubsystem* VW = World ? UVoxelWorldSubsystem::Get(World) : nullptr)
	{
		VW->OnBodyMeshRefreshed.Remove(MeshHandle);
		VW->OnAnyDamage.Remove(DamageHandle);
		VW->OnExplosion.Remove(BlastHandle);
	}
	if (UTotalledAudio* Audio = World ? UTotalledAudio::Get(World) : nullptr)
	{
		Audio->OnWorldSound.Remove(SoundHandle);
	}
	if (AVoxelDebris* Debris = ObservedDebris.Get())
	{
		if (Debris->Observer == this)
		{
			Debris->Observer = nullptr;
		}
	}
	ObservedDebris.Reset();
	MeshHandle.Reset();
	DamageHandle.Reset();
	BlastHandle.Reset();
	SoundHandle.Reset();
}

void UTotalledReplay::StopRecording(const TCHAR* Why)
{
	if (RecState != ERecState::Recording)
	{
		return;
	}
	if (TestWaitFrames > 0)
	{
		EndTestHold();
	}
	UnbindHooks();
	EndT = FMath::Max(LastSampleT, StartT + 0.1f);
	RecState = ERecState::Ready;
	PeakBytes = FMath::Max(PeakBytes, MemoryBytes());
	HudState->bAvailable = true;
	UE_LOG(LogTotalled, Display, TEXT("Replay: recording stopped (%s)."), Why);
	LogSummary(TEXT("Replay recorded:"));
}

void UTotalledReplay::DiscardRecording()
{
	if (TestWaitFrames > 0)
	{
		EndTestHold();
	}
	UnbindHooks();
	RecState = ERecState::Idle;
	Bodies.Reset();
	BodyIndex.Reset();
	Peds.Reset();
	CamKeys.Reset();
	Impacts.Reset();
	Blasts.Reset();
	Sounds.Reset();
	Crumbs.Reset();
	Fxs.Reset();
	for (TArray<int32>& L : CrumbSlots)
	{
		L.Reset();
	}
	for (TArray<int32>& L : FxSlots)
	{
		L.Reset();
	}
	for (int32& I : OpenCrumb)
	{
		I = INDEX_NONE;
	}
	for (int32& I : OpenFx)
	{
		I = INDEX_NONE;
	}
	TotalEdits = 0;
	RecordingId.Reset();
	bSaved = false;
	SavedPath.Reset();
	if (HudState.IsValid())
	{
		HudState->bAvailable = false;
	}
}

int32 UTotalledReplay::RegisterBody(UVoxelBodyComponent* Body, float T)
{
	const int32 Index = Bodies.AddDefaulted();
	FReplayBody& B = Bodies[Index];
	B.Live = Body;
	B.Owner = Body->GetOwner();
	B.Material = Body->GetMaterial(0);
	B.LUT = Body->LUT;
	B.PivotVox = FVector3f(Body->PivotVox);
	B.Shadow = Body->Grid;
	B.SpawnT = T;
	B.Radius = FMath::Max(120.0f, FVector(Body->Grid.Dim).Size() * Vox::Size * 0.5f);

	AActor* Owner = Body->GetOwner();
	if (AVoxelVehicle* Vehicle = Cast<AVoxelVehicle>(Owner))
	{
		if (Vehicle->Body == Body)
		{
			B.Kind = Vehicle->bIsPlayer ? EReplayBodyKind::Player : EReplayBodyKind::Vehicle;
			for (int32 i = 0; i < Vehicle->GetNumWheelVisuals(); ++i)
			{
				UDynamicMeshComponent* Visual = Vehicle->GetWheelVisual(i);
				if (!Visual)
				{
					continue;
				}
				FReplayWheel& W = B.Wheels.AddDefaulted_GetRef();
				W.Live = Visual;
				W.Model = Vehicle->GetWheelModel(i);
				W.BaseRel = FVector3f(Visual->GetRelativeLocation());
			}
			// The rider of a two wheeler rides along like a wheel that never turns, until the crash throws them off.
			if (UDynamicMeshComponent* Rider = Vehicle->GetRiderVisual())
			{
				FReplayWheel& W = B.Wheels.AddDefaulted_GetRef();
				W.Live = Rider;
				W.Model = Vehicle->GetRiderModel();
				W.BaseRel = FVector3f(Rider->GetRelativeLocation());
				W.bFixed = true;
			}
		}
	}
	else if (Cast<AVoxelProp>(Owner))
	{
		B.Kind = EReplayBodyKind::Prop;
	}
	else if (Cast<AVoxelStructure>(Owner))
	{
		B.Kind = EReplayBodyKind::Bay;
		B.bWatchFade = true;
	}
	else if (Cast<AVoxelChunk>(Owner))
	{
		B.Kind = EReplayBodyKind::Chunk;
	}
	BodyIndex.Add(Body, Index);
	SampleBody(B, T);
	return Index;
}

void UTotalledReplay::SampleBody(FReplayBody& B, float T)
{
	if (B.RemoveT < ReplayRec::Never)
	{
		return;
	}
	UVoxelBodyComponent* Body = B.Live.Get();
	if (!Body || Body->IsBeingDestroyed() || !Body->IsRegistered())
	{
		B.RemoveT = FMath::Max(T, B.SpawnT);
		return;
	}

	const FTransform& X = Body->GetComponentTransform();
	FReplayXfKey Key;
	Key.T = T;
	Key.Pos = FVector3f(X.GetLocation());
	Key.Rot = FQuat4f(X.GetRotation());
	ReplayRec::AddKey(B.Xf, B.LastSampleT, Key, [](const FReplayXfKey& A, const FReplayXfKey& N)
	{
		return (A.Pos - N.Pos).SizeSquared() < 0.01f && FMath::Abs(A.Rot | N.Rot) > 0.9999999f;
	});

	const bool bVisible = Body->GetVisibleFlag();
	if (B.Vis.Num() == 0 || B.Vis.Last().bVisible != bVisible)
	{
		B.Vis.Add({ T, bVisible });
	}

	if (B.Wheels.Num() > 0)
	{
		const AVoxelVehicle* Vehicle = Cast<AVoxelVehicle>(B.Owner.Get());
		for (int32 i = 0; i < B.Wheels.Num(); ++i)
		{
			FReplayWheel& W = B.Wheels[i];
			const UDynamicMeshComponent* Visual = W.Live.Get();
			if (!Visual || !Vehicle)
			{
				// Its component is gone (a thrown rider becomes a body of their own): it leaves the picture here.
				if (W.Keys.Num() > 0 && W.Keys.Last().bVisible)
				{
					FReplayWheelKey Gone = W.Keys.Last();
					Gone.T = T;
					Gone.bVisible = false;
					W.Keys.Add(Gone);
					W.LastSampleT = T;
				}
				continue;
			}
			FReplayWheelKey WK;
			WK.T = T;
			WK.Spin = W.bFixed ? 0.0f : (float)Vehicle->GetWheelSpinTotal(i);
			WK.Steer = (float)Visual->GetRelativeRotation().Yaw;
			WK.RelZ = (float)Visual->GetRelativeLocation().Z;
			WK.bVisible = Visual->GetVisibleFlag();
			ReplayRec::AddKey(W.Keys, W.LastSampleT, WK, [](const FReplayWheelKey& A, const FReplayWheelKey& N)
			{
				return FMath::Abs(A.Spin - N.Spin) < 0.5f && FMath::Abs(A.Steer - N.Steer) < 0.1f && FMath::Abs(A.RelZ - N.RelZ) < 0.1f && A.bVisible == N.bVisible;
			});
			W.LastSampleT = T;
		}
	}
	B.LastSampleT = T;
}

void UTotalledReplay::SampleAll(float T)
{
	for (FReplayBody& B : Bodies)
	{
		const bool bWasAlive = B.RemoveT == ReplayRec::Never;
		SampleBody(B, T);
		if (bWasAlive && B.RemoveT < ReplayRec::Never)
		{
			// Gone: forget the pointer so a new body at the same address is not mistaken for it.
			for (auto It = BodyIndex.CreateIterator(); It; ++It)
			{
				if (&Bodies[It.Value()] == &B)
				{
					It.RemoveCurrent();
					break;
				}
			}
		}
	}

	for (FReplayPed& P : Peds)
	{
		const AVoxelPed* Ped = P.Live.Get();
		if (!Ped)
		{
			continue;
		}
		FReplayPedKey Key;
		Key.T = T;
		Key.Pos = FVector3f(Ped->GetActorLocation());
		Key.Yaw = (float)Ped->GetActorRotation().Yaw;
		Key.Pose = Ped->GetPoseIndex();
		ReplayRec::AddKey(P.Keys, P.LastSampleT, Key, [](const FReplayPedKey& A, const FReplayPedKey& N)
		{
			return (A.Pos - N.Pos).SizeSquared() < 0.25f && FMath::Abs(A.Yaw - N.Yaw) < 0.2f && A.Pose == N.Pose;
		});
		P.LastSampleT = T;
	}

	if (Mode->Camera)
	{
		// The camera as the player saw it on the previous frame, shake included.
		FReplayCamKey Key;
		Key.T = T;
		Key.Pos = FVector3f(Mode->Camera->GetActorLocation());
		Key.Rot = FQuat4f(Mode->Camera->GetActorQuat());
		Key.Fov = Mode->Camera->GetCameraComponent()->FieldOfView;
		if (CamKeys.Num() > 0 && CamKeys.Last().T >= T - 1.0e-5f)
		{
			CamKeys.Last() = Key;
		}
		else
		{
			CamKeys.Add(Key);
		}
	}
}

void UTotalledReplay::HandleMeshRefreshed(UVoxelBodyComponent* Body)
{
	if (RecState != ERecState::Recording || !Body || Body->GetWorld() != Mode->GetWorld())
	{
		return;
	}
	const double Start = FPlatformTime::Seconds();
	const float T = RecNow();
	const int32* Found = BodyIndex.Find(Body);
	if (!Found || Bodies[*Found].Live.Get() != Body)
	{
		// A new body (a broken-off chunk, a detached wheel, arriving traffic): its first mesh is its starting state.
		RegisterBody(Body, T);
	}
	else
	{
		FReplayBody& B = Bodies[*Found];
		if (B.Shadow.Dim != Body->Grid.Dim || B.Shadow.Cells.Num() != Body->Grid.Cells.Num())
		{
			UE_LOG(LogTotalled, Warning, TEXT("Replay: grid of %s changed size, damage before now will not replay."), *GetNameSafe(Body));
			B.Shadow = Body->Grid;
			B.Edits.Reset();
			B.Batches.Reset();
		}
		else
		{
			uint8* Old = B.Shadow.Cells.GetData();
			const uint8* New = Body->Grid.Cells.GetData();
			const int32 Num = B.Shadow.Cells.Num();
			const int32 First = B.Edits.Num();
			for (int32 i = 0; i < Num; i += 64)
			{
				const int32 Len = FMath::Min(64, Num - i);
				if (FMemory::Memcmp(Old + i, New + i, Len) == 0)
				{
					continue;
				}
				for (int32 j = i; j < i + Len; ++j)
				{
					if (Old[j] != New[j])
					{
						B.Edits.Add({ j, Old[j], New[j] });
						Old[j] = New[j];
					}
				}
			}
			const int32 Added = B.Edits.Num() - First;
			if (Added > 0)
			{
				TotalEdits += Added;
				if (B.Batches.Num() > 0 && B.Batches.Last().T >= T - 1.0e-5f && B.Batches.Last().First + B.Batches.Last().Num == First)
				{
					B.Batches.Last().Num += Added;
				}
				else
				{
					B.Batches.Add({ T, First, Added });
				}
			}
		}
	}
	RecFrameAccum += FPlatformTime::Seconds() - Start;
}

void UTotalledReplay::HandleDamage(UVoxelBodyComponent* Body, const FVoxDamageEvent& Event)
{
	if (RecState != ERecState::Recording)
	{
		return;
	}
	FReplayImpact Impact;
	Impact.T = RecNow();
	Impact.Pos = FVector3f(Event.WorldPoint);
	Impact.Carved = FMath::Max(Event.Carved, Event.Removed / 4);
	const int32* Found = Body ? BodyIndex.Find(Body) : nullptr;
	Impact.Body = (Found && Bodies[*Found].Live.Get() == Body) ? *Found : INDEX_NONE;
	Impacts.Add(Impact);
}

void UTotalledReplay::HandleExplosion(const FVector& Location, float Radius, AActor* Source)
{
	if (RecState == ERecState::Recording)
	{
		Blasts.Add({ RecNow(), FVector3f(Location), Radius });
	}
}

void UTotalledReplay::HandleSound(FName Name, const FVector& Location, float Volume, float Pitch)
{
	if (RecState == ERecState::Recording)
	{
		Sounds.Add({ RecNow(), Name, FVector3f(Location), Volume, Pitch });
	}
}

void UTotalledReplay::OnCrumbSpawned(int32 Slot, const FVoxCrumbKey& Key, const FLinearColor& Color, float Emissive)
{
	if (RecState != ERecState::Recording || !CrumbSlots.IsValidIndex(Slot))
	{
		return;
	}
	const double Start = FPlatformTime::Seconds();
	const float T = RecNow();
	if (OpenCrumb[Slot] != INDEX_NONE)
	{
		Crumbs[OpenCrumb[Slot]].T1 = T;
	}
	const int32 Index = Crumbs.AddDefaulted();
	FReplayCrumb& C = Crumbs[Index];
	C.T0 = T;
	C.Color = Color;
	C.Emissive = Emissive;
	C.Keys.Add({ T, Key });
	CrumbSlots[Slot].Add(Index);
	OpenCrumb[Slot] = Index;
	RecFrameAccum += FPlatformTime::Seconds() - Start;
}

void UTotalledReplay::OnCrumbChanged(int32 Slot, const FVoxCrumbKey& Key)
{
	if (RecState != ERecState::Recording || !OpenCrumb.IsValidIndex(Slot) || OpenCrumb[Slot] == INDEX_NONE)
	{
		return;
	}
	const float T = RecNow();
	FReplayCrumb& C = Crumbs[OpenCrumb[Slot]];
	if (Key.State == 0)
	{
		C.T1 = T;
		OpenCrumb[Slot] = INDEX_NONE;
		return;
	}
	if (C.Keys.Num() > 0 && C.Keys.Last().T >= T - 1.0e-5f)
	{
		C.Keys.Last().K = Key;
	}
	else
	{
		C.Keys.Add({ T, Key });
	}
}

void UTotalledReplay::OnFxSpawned(int32 Slot, const FVoxFxSpawn& Spawn)
{
	if (RecState != ERecState::Recording || !FxSlots.IsValidIndex(Slot))
	{
		return;
	}
	const float T = RecNow();
	if (OpenFx[Slot] != INDEX_NONE)
	{
		FReplayFx& Prev = Fxs[OpenFx[Slot]];
		Prev.T1 = FMath::Min(Prev.T1, T);
	}
	const int32 Index = Fxs.AddDefaulted();
	Fxs[Index].T0 = T;
	Fxs[Index].T1 = T + Spawn.Life;
	Fxs[Index].S = Spawn;
	FxSlots[Slot].Add(Index);
	OpenFx[Slot] = Index;
}

void UTotalledReplay::OnDebrisCleared()
{
	if (RecState != ERecState::Recording)
	{
		return;
	}
	const float T = RecNow();
	for (int32 Slot = 0; Slot < OpenCrumb.Num(); ++Slot)
	{
		if (OpenCrumb[Slot] != INDEX_NONE)
		{
			Crumbs[OpenCrumb[Slot]].T1 = T;
			OpenCrumb[Slot] = INDEX_NONE;
		}
	}
	for (int32 Slot = 0; Slot < OpenFx.Num(); ++Slot)
	{
		if (OpenFx[Slot] != INDEX_NONE)
		{
			Fxs[OpenFx[Slot]].T1 = FMath::Min(Fxs[OpenFx[Slot]].T1, T);
			OpenFx[Slot] = INDEX_NONE;
		}
	}
}

void UTotalledReplay::TrimBefore(float NewStart)
{
	if (NewStart <= StartT)
	{
		return;
	}

	// Keyed tracks: replace everything up to NewStart with one key holding the value at NewStart.
	auto TrimXf = [NewStart](TArray<FReplayXfKey>& Keys)
	{
		const int32 I = ReplayRec::KeyAt(Keys, NewStart);
		if (I < 0)
		{
			return;
		}
		FReplayXfKey At = Keys[I];
		if (Keys.IsValidIndex(I + 1))
		{
			const FReplayXfKey& B = Keys[I + 1];
			const float A = (NewStart - At.T) / FMath::Max(B.T - At.T, 1.0e-5f);
			At.Pos = FMath::Lerp(At.Pos, B.Pos, A);
			At.Rot = FQuat4f::Slerp(At.Rot, B.Rot, A);
		}
		At.T = NewStart;
		Keys.RemoveAt(0, I + 1, EAllowShrinking::No);
		Keys.Insert(At, 0);
	};
	auto TrimStep = [NewStart](auto& Keys)
	{
		const int32 I = ReplayRec::KeyAt(Keys, NewStart);
		if (I < 0)
		{
			return;
		}
		auto At = Keys[I];
		At.T = NewStart;
		Keys.RemoveAt(0, I + 1, EAllowShrinking::No);
		Keys.Insert(At, 0);
	};

	// Bodies that were gone before the new start are dropped entirely.
	TArray<int32> Remap;
	Remap.Init(INDEX_NONE, Bodies.Num());
	TArray<FReplayBody> Kept;
	Kept.Reserve(Bodies.Num());
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		FReplayBody& B = Bodies[i];
		if (B.RemoveT <= NewStart)
		{
			continue;
		}
		TrimXf(B.Xf);
		TrimStep(B.Vis);
		for (FReplayWheel& W : B.Wheels)
		{
			TrimStep(W.Keys);
		}
		// Edits before the new start are already part of the shadow grid and are never undone again.
		int32 DropBatches = 0;
		while (DropBatches < B.Batches.Num() && B.Batches[DropBatches].T <= NewStart)
		{
			++DropBatches;
		}
		if (DropBatches > 0)
		{
			const int32 DropEdits = DropBatches < B.Batches.Num() ? B.Batches[DropBatches].First : B.Edits.Num();
			B.Batches.RemoveAt(0, DropBatches, EAllowShrinking::No);
			B.Edits.RemoveAt(0, DropEdits, EAllowShrinking::No);
			for (FReplayEditBatch& Batch : B.Batches)
			{
				Batch.First -= DropEdits;
			}
			TotalEdits -= DropEdits;
		}
		B.SpawnT = FMath::Max(B.SpawnT, NewStart);
		Remap[i] = Kept.Num();
		Kept.Add(MoveTemp(B));
	}
	Bodies = MoveTemp(Kept);
	for (auto It = BodyIndex.CreateIterator(); It; ++It)
	{
		const int32 NewIndex = Remap.IsValidIndex(It.Value()) ? Remap[It.Value()] : INDEX_NONE;
		if (NewIndex == INDEX_NONE)
		{
			It.RemoveCurrent();
		}
		else
		{
			It.Value() = NewIndex;
		}
	}

	for (FReplayPed& P : Peds)
	{
		TrimStep(P.Keys);
	}
	{
		const int32 I = ReplayRec::KeyAt(CamKeys, NewStart);
		if (I > 0)
		{
			CamKeys.RemoveAt(0, I, EAllowShrinking::No);
		}
	}
	Impacts.RemoveAll([NewStart](const FReplayImpact& E) { return E.T < NewStart; });
	for (FReplayImpact& E : Impacts)
	{
		E.Body = Remap.IsValidIndex(E.Body) ? Remap[E.Body] : INDEX_NONE;
	}
	Blasts.RemoveAll([NewStart](const FReplayBlast& E) { return E.T < NewStart; });
	Sounds.RemoveAll([NewStart](const FReplaySound& E) { return E.T < NewStart; });

	// Debris that had finished before the new start.
	{
		TArray<int32> CrumbRemap;
		CrumbRemap.Init(INDEX_NONE, Crumbs.Num());
		TArray<FReplayCrumb> KeptCrumbs;
		for (int32 i = 0; i < Crumbs.Num(); ++i)
		{
			if (Crumbs[i].T1 > NewStart)
			{
				CrumbRemap[i] = KeptCrumbs.Num();
				KeptCrumbs.Add(MoveTemp(Crumbs[i]));
			}
		}
		Crumbs = MoveTemp(KeptCrumbs);
		for (int32 Slot = 0; Slot < CrumbSlots.Num(); ++Slot)
		{
			TArray<int32>& L = CrumbSlots[Slot];
			int32 Out = 0;
			for (int32 Rec : L)
			{
				if (CrumbRemap[Rec] != INDEX_NONE)
				{
					L[Out++] = CrumbRemap[Rec];
				}
			}
			L.SetNum(Out, EAllowShrinking::No);
			if (OpenCrumb[Slot] != INDEX_NONE)
			{
				OpenCrumb[Slot] = CrumbRemap[OpenCrumb[Slot]];
			}
		}
	}
	{
		TArray<int32> FxRemap;
		FxRemap.Init(INDEX_NONE, Fxs.Num());
		TArray<FReplayFx> KeptFx;
		for (int32 i = 0; i < Fxs.Num(); ++i)
		{
			if (Fxs[i].T1 > NewStart)
			{
				FxRemap[i] = KeptFx.Num();
				KeptFx.Add(Fxs[i]);
			}
		}
		Fxs = MoveTemp(KeptFx);
		for (int32 Slot = 0; Slot < FxSlots.Num(); ++Slot)
		{
			TArray<int32>& L = FxSlots[Slot];
			int32 Out = 0;
			for (int32 Rec : L)
			{
				if (FxRemap[Rec] != INDEX_NONE)
				{
					L[Out++] = FxRemap[Rec];
				}
			}
			L.SetNum(Out, EAllowShrinking::No);
			if (OpenFx[Slot] != INDEX_NONE)
			{
				OpenFx[Slot] = FxRemap[OpenFx[Slot]];
			}
		}
	}

	StartT = NewStart;
}

int64 UTotalledReplay::MemoryBytes() const
{
	using ReplayRec::Bytes;
	int64 Total = Bytes(Bodies) + Bytes(Peds) + Bytes(CamKeys) + Bytes(Impacts) + Bytes(Blasts) + Bytes(Sounds)
		+ Bytes(Crumbs) + Bytes(CrumbSlots) + Bytes(Fxs) + Bytes(FxSlots) + Bytes(BodyIndex) + Bytes(OpenCrumb) + Bytes(OpenFx);
	for (const FReplayBody& B : Bodies)
	{
		Total += Bytes(B.Shadow.Cells) + Bytes(B.Xf) + Bytes(B.Vis) + Bytes(B.Edits) + Bytes(B.Batches) + Bytes(B.Wheels) + Bytes(B.Grid.Cells);
		for (const FReplayWheel& W : B.Wheels)
		{
			Total += Bytes(W.Keys);
		}
	}
	for (const FReplayPed& P : Peds)
	{
		Total += Bytes(P.Keys);
	}
	for (const FReplayCrumb& C : Crumbs)
	{
		Total += Bytes(C.Keys);
	}
	for (const TArray<int32>& L : CrumbSlots)
	{
		Total += Bytes(L);
	}
	for (const TArray<int32>& L : FxSlots)
	{
		Total += Bytes(L);
	}
	return Total;
}

void UTotalledReplay::LogSummary(const TCHAR* Prefix) const
{
	int32 Moving = 0;
	int32 Edited = 0;
	int32 Spawned = 0;
	int32 XfKeys = 0;
	for (const FReplayBody& B : Bodies)
	{
		Moving += B.Xf.Num() > 1 ? 1 : 0;
		Edited += B.Batches.Num() > 0 ? 1 : 0;
		Spawned += B.SpawnT > StartT + 0.001f ? 1 : 0;
		XfKeys += B.Xf.Num();
	}
	const double AvgMs = RecFrames > 0 ? RecSeconds * 1000.0 / RecFrames : 0.0;
	UE_LOG(LogTotalled, Display, TEXT("%s %.2fs (from %.2f to %.2f, crash at %.2f) bodies=%d moving=%d edited=%d spawned=%d xfkeys=%d edits=%d crumbs=%d fx=%d peds=%d sounds=%d impacts=%d blasts=%d memory=%.1fMB peak=%.1fMB cost avg=%.3fms worst=%.3fms over %d frames%s"),
		Prefix, EndT - StartT, StartT, EndT, CrashT, Bodies.Num(), Moving, Edited, Spawned, XfKeys, TotalEdits, Crumbs.Num(), Fxs.Num(), Peds.Num(), Sounds.Num(), Impacts.Num(), Blasts.Num(),
		MemoryBytes() / (1024.0 * 1024.0), PeakBytes / (1024.0 * 1024.0), AvgMs, RecWorstFrame * 1000.0, RecFrames, bCapped ? TEXT(" CAPPED") : TEXT(""));
}

// ---------------------------------------------------------------------------------------------
// Playback

void UTotalledReplay::OpenReplay()
{
	if (RecState != ERecState::Ready || bOpen || !Mode || !Mode->Level)
	{
		return;
	}
	UWorld* World = Mode->GetWorld();
	const double Start = FPlatformTime::Seconds();
	bOpen = true;

	// Freeze the live world: it carries on at a ten-thousandth of real time, so nothing drifts while hidden.
	UGameplayStatics::SetGlobalTimeDilation(Mode, ReplayRec::FreezeDilation);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Stage = World->SpawnActor<ATotalledReplayStage>(ATotalledReplayStage::StaticClass(), FTransform::Identity, Params);
	BuildStage();

	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(World))
	{
		if (AVoxelDebris* Debris = VW->GetDebris())
		{
			HiddenDebris = Debris;
			bDebrisTickWas = Debris->IsActorTickEnabled();
			Debris->SetActorHiddenInGame(true);
			Debris->SetActorTickEnabled(false);
		}
	}
	for (FReplayPed& P : Peds)
	{
		if (AVoxelPed* Ped = P.Live.Get())
		{
			P.SavedXf = Ped->GetActorTransform();
			P.SavedPose = Ped->GetPoseIndex();
			P.bSavedTick = Ped->IsActorTickEnabled();
			Ped->SetActorTickEnabled(false);
			P.bDriven = true;
		}
	}

	SavedMusic = Mode->MusicName;
	Mode->PlayMusic(TEXT("music_run_loop"), 0.38f);
	if (UTotalledAudio* Audio = UTotalledAudio::Get(Mode))
	{
		Audio->Play2D(TEXT("ui_select"));
	}

	// Keys already held (the one that opened the viewer) must not count as presses on the first frame.
	PrevDown.Reset();
	for (const FKey& Key : { EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top,
		EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
		EKeys::SpaceBar, EKeys::Enter, EKeys::Escape, EKeys::R, EKeys::H, EKeys::C, EKeys::Tab, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right,
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven })
	{
		PrevDown.Add(Key, RDown(Key));
	}
	ViewerEdges.Prime(FTotalledSettings::Get().Bindings.HeldBits(Mode->GetWorld()->GetFirstPlayerController()));

	PlayT = StartT;
	PrevPlayT = StartT;
	SpeedIndex = 3;
	bPlaying = true;
	Rate = 0.0f;
	bClean = false;
	CleanAge = 10.0f;
	OpenAge = 0.0f;
	SpeedAge = 10.0f;
	HoldTime = 0.0f;
	ViewSeconds = 0.0;
	ViewWorstFrame = 0.0;
	ViewFrames = 0;
	MeshSecondsTotal = 0.0;
	MeshBuilds = 0;
	ImpactTarget = INDEX_NONE;
	TrackCuts = 0;
	ViewPos = Mode->CamPos;
	ViewLook = Mode->CamLook;
	ViewFov = Mode->CamFov;
	Mode->Shake = 0.0f;
	Mode->Flash = 0.0f;

	Mode->EnterPhase(ETotalledPhase::Replay);
	UpdateHotSpot(0.0f, true);
	SetCamera(EReplayCam::Trackside);
	ApplyTime(PlayT, true);
	RunMeshQueue(0.3);

	int32 Puppets = 0;
	int32 Hidden = 0;
	for (const FReplayBody& B : Bodies)
	{
		Puppets += B.Puppet != INDEX_NONE ? 1 : 0;
		Hidden += B.bLiveHidden ? 1 : 0;
	}
	UE_LOG(LogTotalled, Display, TEXT("Replay: opened in %.1f ms. %d stand-ins (%d meshed), %d live bodies hidden (%d of them newer than the recording), %.2fs to play"),
		(FPlatformTime::Seconds() - Start) * 1000.0, Puppets, MeshBuilds, Hidden + ExtraHidden.Num(), ExtraHidden.Num(), EndT - StartT);
}

void UTotalledReplay::CloseReplay()
{
	if (!bOpen)
	{
		return;
	}
	bOpen = false;

	int32 Restored = 0;
	for (const TWeakObjectPtr<UVoxelBodyComponent>& Weak : ExtraHidden)
	{
		if (UVoxelBodyComponent* Live = Weak.Get())
		{
			Live->SetHiddenInGame(false, true);
			++Restored;
		}
	}
	ExtraHidden.Reset();
	for (FReplayBody& B : Bodies)
	{
		if (B.bLiveHidden)
		{
			if (UVoxelBodyComponent* Live = B.Live.Get())
			{
				Live->SetHiddenInGame(false, true);
				++Restored;
			}
			B.bLiveHidden = false;
		}
		B.Puppet = INDEX_NONE;
		B.Grid = FVoxelGrid();
		B.Applied = 0;
		B.Meshed = INDEX_NONE;
		B.bShown = false;
		B.bEmpty = false;
		B.FadeShown = -1.0f;
		for (FReplayWheel& W : B.Wheels)
		{
			W.Puppet = INDEX_NONE;
		}
	}
	if (AVoxelDebris* Debris = HiddenDebris.Get())
	{
		Debris->SetActorHiddenInGame(false);
		Debris->SetActorTickEnabled(bDebrisTickWas);
	}
	HiddenDebris.Reset();
	for (FReplayPed& P : Peds)
	{
		if (!P.bDriven)
		{
			continue;
		}
		P.bDriven = false;
		if (AVoxelPed* Ped = P.Live.Get())
		{
			Ped->SetActorTransform(P.SavedXf);
			Ped->ShowPoseForReplay(P.SavedPose);
			Ped->SetActorTickEnabled(P.bSavedTick);
		}
	}
	if (Stage)
	{
		Stage->Destroy();
		Stage = nullptr;
	}
	CrumbShown.Reset();
	FxShown.Reset();
	CrumbStatic.Reset();

	UGameplayStatics::SetGlobalTimeDilation(Mode, FMath::Max(Mode->Dilation, 0.05f));
	Mode->PlayMusic(SavedMusic.IsNone() ? FName(TEXT("music_tally_loop")) : SavedMusic, 0.55f);
	if (UTotalledAudio* Audio = UTotalledAudio::Get(Mode))
	{
		Audio->Play2D(TEXT("ui_back"));
	}
	Mode->Shake = 0.0f;
	Mode->Flash = 0.0f;
	// The results orbit eases back in from wherever the replay camera was.
	Mode->GoalSpeed = 2.2f;
	HudState->bOpen = false;
	if (bFromFile)
	{
		// A saved replay was opened from the REPLAYS screen: back to it, on the same file.
		const FString Path = FilePath;
		EndFileMode();
		if (Mode->Phase == ETotalledPhase::Replay)
		{
			Mode->ReturnToReplaysMenu(Path);
		}
	}
	else
	{
		Mode->EnterPhase(ETotalledPhase::Results);
	}

	UE_LOG(LogTotalled, Display, TEXT("Replay: closed. %d live bodies shown again. Viewer cost avg=%.2fms worst=%.2fms over %d frames, %d mesh builds (%.2f ms avg)"),
		Restored, ViewFrames > 0 ? ViewSeconds * 1000.0 / ViewFrames : 0.0, ViewWorstFrame * 1000.0, ViewFrames, MeshBuilds,
		MeshBuilds > 0 ? MeshSecondsTotal * 1000.0 / MeshBuilds : 0.0);
}

void UTotalledReplay::BuildStage()
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(Mode);
	if (!Stage || !Lib)
	{
		return;
	}

	auto SetupPool = [Lib](UInstancedStaticMeshComponent* ISM, int32 Count)
	{
		ISM->SetStaticMesh(Lib->GetCubeMesh());
		if (UMaterialInterface* Mat = Lib->GetCrumbMaterial())
		{
			ISM->SetMaterial(0, Mat);
		}
		TArray<FTransform> Xfs;
		Xfs.Init(ReplayRec::HiddenXf, Count);
		ISM->PreAllocateInstancesMemory(Count);
		ISM->AddInstances(Xfs, false, true, false);
	};
	SetupPool(Stage->CrumbISM, AVoxelDebris::MaxCrumbs);
	SetupPool(Stage->FxISM, AVoxelDebris::MaxFx);
	CrumbShown.Init(INDEX_NONE, AVoxelDebris::MaxCrumbs);
	CrumbStatic.Init(0, AVoxelDebris::MaxCrumbs);
	FxShown.Init(INDEX_NONE, AVoxelDebris::MaxFx);

	for (FReplayBody& B : Bodies)
	{
		bool bWheelsMoved = false;
		for (const FReplayWheel& W : B.Wheels)
		{
			bWheelsMoved |= W.Keys.Num() > 1;
		}
		B.bDirty = B.Xf.Num() > 1 || B.Batches.Num() > 0 || B.Vis.Num() > 1 || B.RemoveT <= EndT || B.SpawnT > StartT + 0.001f || bWheelsMoved;
		// A saved replay: only a body of the fresh level that matched exactly may be left to the live world.
		B.bDirty |= bFromFile && !B.bFileMatch;
		if (!B.bDirty && B.Xf.Num() > 0)
		{
			// Wrecks keep rolling through the tally after the recording stops: anything that changed since
			// then must be drawn by a stand-in too, or it would sit in its final place for the whole replay.
			if (const UVoxelBodyComponent* Live = B.Live.Get())
			{
				const FTransform& X = Live->GetComponentTransform();
				const FReplayXfKey& Last = B.Xf.Last();
				B.bDirty = FVector::DistSquared(X.GetLocation(), FVector(Last.Pos)) > 1.0
					|| FMath::Abs(FQuat4f(X.GetRotation()) | Last.Rot) < 0.99999f
					|| Live->GetVisibleFlag() != (B.Vis.Num() == 0 || B.Vis.Last().bVisible)
					|| Live->Grid.Cells.Num() != B.Shadow.Cells.Num()
					|| FMemory::Memcmp(Live->Grid.Cells.GetData(), B.Shadow.Cells.GetData(), B.Shadow.Cells.Num() * B.Shadow.Cells.GetTypeSize()) != 0;
			}
		}
		if (!B.bDirty || !B.LUT.IsValid())
		{
			continue;
		}

		UDynamicMeshComponent* M = NewObject<UDynamicMeshComponent>(Stage);
		ReplayRec::SetupDisplayMesh(M);
		M->SetupAttachment(Stage->GetRootComponent());
		M->RegisterComponent();
		M->SetMaterial(0, B.Material.Get() ? B.Material.Get() : Lib->GetVoxelMaterial());
		M->SetVisibility(false);
		B.Puppet = Stage->Meshes.Add(M);
		B.bShown = false;
		B.FadeShown = -1.0f;

		// The grid at the start of the recording: the latest state with every recorded edit taken back.
		B.Grid = B.Shadow;
		for (int32 b = B.Batches.Num() - 1; b >= 0; --b)
		{
			const FReplayEditBatch& Batch = B.Batches[b];
			for (int32 e = Batch.First + Batch.Num - 1; e >= Batch.First; --e)
			{
				B.Grid.Cells[B.Edits[e].Index] = B.Edits[e].Old;
			}
		}
		B.Applied = 0;
		B.Meshed = INDEX_NONE;
		B.bEmpty = false;

		for (FReplayWheel& W : B.Wheels)
		{
			if (!W.Model.IsValid())
			{
				continue;
			}
			UDynamicMeshComponent* WM = NewObject<UDynamicMeshComponent>(Stage);
			ReplayRec::SetupDisplayMesh(WM);
			WM->SetupAttachment(M);
			WM->SetRelativeLocation(FVector(W.BaseRel));
			WM->RegisterComponent();
			VoxelMesher::SetupVisual(WM, *W.Model, nullptr, Lib->GetVoxelMaterial());
			WM->SetVisibility(false);
			W.Puppet = Stage->Meshes.Add(WM);
		}

		if (UVoxelBodyComponent* Live = B.Live.Get())
		{
			if (!Live->bHiddenInGame)
			{
				Live->SetHiddenInGame(true, true);
				B.bLiveHidden = true;
			}
		}
	}

	// Pieces that broke off after the recording stopped were never part of it.
	ExtraHidden.Reset();
	UWorld* World = Mode->GetWorld();
	for (TObjectIterator<UVoxelBodyComponent> It; It; ++It)
	{
		UVoxelBodyComponent* Body = *It;
		if (IsValid(Body) && !Body->IsTemplate() && Body->GetWorld() == World && Body->IsRegistered() && !Body->bHiddenInGame && !BodyIndex.Contains(Body))
		{
			Body->SetHiddenInGame(true, true);
			ExtraHidden.Add(Body);
		}
	}
}

bool UTotalledReplay::BodyAliveAt(const FReplayBody& B, float T) const
{
	if (T < B.SpawnT - 1.0e-4f || T >= B.RemoveT)
	{
		return false;
	}
	const int32 V = ReplayRec::KeyAt(B.Vis, T);
	return B.Vis.Num() == 0 || B.Vis[FMath::Max(V, 0)].bVisible;
}

int32 UTotalledReplay::BatchesAt(const FReplayBody& B, float T) const
{
	return Algo::UpperBoundBy(B.Batches, T, [](const FReplayEditBatch& Batch) { return Batch.T; });
}

bool UTotalledReplay::BodyXfAt(const FReplayBody& B, float T, FVector& OutPos, FQuat& OutRot) const
{
	if (B.Xf.Num() == 0)
	{
		return false;
	}
	const int32 I = ReplayRec::KeyAt(B.Xf, T);
	if (I < 0)
	{
		OutPos = FVector(B.Xf[0].Pos);
		OutRot = FQuat(B.Xf[0].Rot);
		return true;
	}
	if (I + 1 >= B.Xf.Num())
	{
		OutPos = FVector(B.Xf[I].Pos);
		OutRot = FQuat(B.Xf[I].Rot);
		return true;
	}
	const FReplayXfKey& A = B.Xf[I];
	const FReplayXfKey& C = B.Xf[I + 1];
	const float Alpha = FMath::Clamp((T - A.T) / FMath::Max(C.T - A.T, 1.0e-5f), 0.0f, 1.0f);
	OutPos = FVector(FMath::Lerp(A.Pos, C.Pos, Alpha));
	OutRot = FQuat(FQuat4f::Slerp(A.Rot, C.Rot, Alpha));
	return true;
}

bool UTotalledReplay::BodyPosAt(int32 Body, float T, FVector& OutPos) const
{
	if (!Bodies.IsValidIndex(Body))
	{
		return false;
	}
	FQuat Rot;
	if (!BodyXfAt(Bodies[Body], T, OutPos, Rot))
	{
		return false;
	}
	// Centre of the voxels rather than the pivot.
	const FReplayBody& B = Bodies[Body];
	const FVector3f Half = FVector3f(B.Shadow.Dim) * 0.5f - B.PivotVox;
	OutPos += Rot.RotateVector(FVector(Half) * Vox::Size);
	return true;
}

int32 UTotalledReplay::PlayerBody() const
{
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		if (Bodies[i].Kind == EReplayBodyKind::Player)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UTotalledReplay::ApplyTime(float T, bool bForceAll)
{
	if (!Stage)
	{
		return;
	}
	ApplyBodies(T);
	ApplyDebris(T);
	ApplyPeds(T);
}

void UTotalledReplay::ApplyBodies(float T)
{
	for (FReplayBody& B : Bodies)
	{
		if (B.Puppet == INDEX_NONE || !Stage->Meshes.IsValidIndex(B.Puppet))
		{
			continue;
		}
		UDynamicMeshComponent* M = Stage->Meshes[B.Puppet];

		const int32 Want = BatchesAt(B, T);
		while (B.Applied < Want)
		{
			const FReplayEditBatch& Batch = B.Batches[B.Applied];
			for (int32 e = Batch.First; e < Batch.First + Batch.Num; ++e)
			{
				B.Grid.Cells[B.Edits[e].Index] = B.Edits[e].New;
			}
			++B.Applied;
		}
		while (B.Applied > Want)
		{
			--B.Applied;
			const FReplayEditBatch& Batch = B.Batches[B.Applied];
			for (int32 e = Batch.First + Batch.Num - 1; e >= Batch.First; --e)
			{
				B.Grid.Cells[B.Edits[e].Index] = B.Edits[e].Old;
			}
		}

		const bool bShow = BodyAliveAt(B, T) && B.Meshed != INDEX_NONE && !B.bEmpty;
		if (bShow)
		{
			FVector Pos;
			FQuat Rot;
			if (BodyXfAt(B, T, Pos, Rot))
			{
				M->SetWorldLocationAndRotation(Pos, Rot);
			}
			for (const FReplayWheel& W : B.Wheels)
			{
				if (W.Puppet == INDEX_NONE || W.Keys.Num() == 0)
				{
					continue;
				}
				UDynamicMeshComponent* WM = Stage->Meshes[W.Puppet];
				const int32 I = FMath::Max(0, ReplayRec::KeyAt(W.Keys, T));
				const FReplayWheelKey& A = W.Keys[I];
				FReplayWheelKey K = A;
				if (I + 1 < W.Keys.Num())
				{
					const FReplayWheelKey& C = W.Keys[I + 1];
					const float Alpha = FMath::Clamp((T - A.T) / FMath::Max(C.T - A.T, 1.0e-5f), 0.0f, 1.0f);
					K.Spin = FMath::Lerp(A.Spin, C.Spin, Alpha);
					K.Steer = FMath::Lerp(A.Steer, C.Steer, Alpha);
					K.RelZ = FMath::Lerp(A.RelZ, C.RelZ, Alpha);
				}
				WM->SetRelativeLocationAndRotation(FVector(W.BaseRel.X, W.BaseRel.Y, K.RelZ), FRotator(-FMath::Fmod(K.Spin, 360.0f), K.Steer, 0.0f));
				WM->SetVisibility(K.bVisible);
			}
		}
		else
		{
			for (const FReplayWheel& W : B.Wheels)
			{
				if (W.Puppet != INDEX_NONE)
				{
					Stage->Meshes[W.Puppet]->SetVisibility(false);
				}
			}
		}
		if (bShow != B.bShown)
		{
			M->SetVisibility(bShow);
			B.bShown = bShow;
		}

		if (B.bWatchFade && bShow)
		{
			// Buildings fade in front of the camera: copy the live bay's fade onto its stand-in.
			if (const UVoxelBodyComponent* Live = B.Live.Get())
			{
				const TArray<float>& Data = Live->GetCustomPrimitiveData().Data;
				const float Fade = Data.Num() > 0 ? Data[0] : 0.0f;
				if (Fade != B.FadeShown)
				{
					M->SetCustomPrimitiveDataFloat(0, Fade);
					B.FadeShown = Fade;
				}
			}
		}
	}
}

void UTotalledReplay::RunMeshQueue(double BudgetSeconds)
{
	if (!Stage)
	{
		return;
	}
	struct FTodo
	{
		double Priority;
		int32 Body;
	};
	TArray<FTodo, TInlineAllocator<64>> Todo;
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		const FReplayBody& B = Bodies[i];
		if (B.Puppet == INDEX_NONE || B.Applied == B.Meshed || !BodyAliveAt(B, PlayT))
		{
			continue;
		}
		FVector Pos = FVector::ZeroVector;
		FQuat Rot;
		BodyXfAt(B, PlayT, Pos, Rot);
		// Never-built bodies first (they are invisible until built), then nearest to the camera.
		Todo.Add({ (B.Meshed == INDEX_NONE ? 0.0 : 1.0e9) + FVector::DistSquared(Pos, ViewPos), i });
	}
	bCatchUp = false;
	if (Todo.Num() == 0)
	{
		return;
	}
	Todo.Sort([](const FTodo& A, const FTodo& B) { return A.Priority < B.Priority; });
	const double Start = FPlatformTime::Seconds();
	int32 Done = 0;
	for (; Done < Todo.Num(); ++Done)
	{
		if (Done > 0 && FPlatformTime::Seconds() - Start > BudgetSeconds)
		{
			break;
		}
		FReplayBody& B = Bodies[Todo[Done].Body];
		BuildPuppetMesh(B);
	}
	bCatchUp = Done < Todo.Num();
	if (Done > 0)
	{
		// Show what was just built at the right place straight away.
		ApplyBodies(PlayT);
	}
}

void UTotalledReplay::BuildPuppetMesh(FReplayBody& B)
{
	const double Start = FPlatformTime::Seconds();
	UDynamicMeshComponent* M = Stage->Meshes[B.Puppet];
	FVoxMeshData Data;
	VoxelMesher::BuildMesh(B.Grid, FIntVector::ZeroValue, B.Grid.Dim, *B.LUT, B.PivotVox, Data);
	B.bEmpty = Data.Indices.Num() == 0;
	if (!B.bEmpty)
	{
		FDynamicMesh3 Mesh;
		VoxelMesher::ToDynamicMesh(Data, Mesh);
		M->SetMesh(MoveTemp(Mesh));
	}
	B.Meshed = B.Applied;
	MeshSecondsTotal += FPlatformTime::Seconds() - Start;
	++MeshBuilds;
}

void UTotalledReplay::ApplyDebris(float T)
{
	UInstancedStaticMeshComponent* CrumbISM = Stage->CrumbISM;
	UInstancedStaticMeshComponent* FxISM = Stage->FxISM;
	if (!CrumbISM || !FxISM || CrumbShown.Num() != CrumbSlots.Num() || FxShown.Num() != FxSlots.Num())
	{
		return;
	}
	const float G = WorldGravityZ;

	bool bCrumbsDirty = false;
	for (int32 Slot = 0; Slot < CrumbSlots.Num(); ++Slot)
	{
		const TArray<int32>& L = CrumbSlots[Slot];
		int32 Rec = INDEX_NONE;
		if (L.Num() > 0)
		{
			int32 Lo = 0;
			int32 Hi = L.Num();
			while (Lo < Hi)
			{
				const int32 Mid = (Lo + Hi) / 2;
				if (Crumbs[L[Mid]].T0 <= T)
				{
					Lo = Mid + 1;
				}
				else
				{
					Hi = Mid;
				}
			}
			if (Lo > 0 && T < Crumbs[L[Lo - 1]].T1)
			{
				Rec = L[Lo - 1];
			}
		}

		FTransform Xf;
		bool bVisible = false;
		int32 StaticKey = 0;
		if (Rec != INDEX_NONE)
		{
			const FReplayCrumb& C = Crumbs[Rec];
			const int32 KI = FMath::Max(0, ReplayRec::KeyAtAlloc(C.Keys, T));
			const FVoxCrumbKey& K = C.Keys[KI].K;
			const float Dt = FMath::Max(0.0f, T - C.Keys[KI].T);
			if (K.State == 2)
			{
				StaticKey = KI + 1;
				if (CrumbShown[Slot] == Rec && CrumbStatic[Slot] == StaticKey)
				{
					continue;
				}
				Xf = FTransform(FQuat(K.Rot), FVector(K.Pos), FVector(K.Size * 0.01f));
				bVisible = true;
			}
			else if (K.State == 3)
			{
				const float Size = K.Size - Dt * 30.0f;
				if (Size > 0.5f)
				{
					Xf = FTransform(FQuat(K.Rot), FVector(K.Pos), FVector(Size * 0.01f));
					bVisible = true;
				}
			}
			else
			{
				FVector3f Pos = K.Pos + K.Vel * Dt + FVector3f(0.0f, 0.0f, 0.5f * G * Dt * Dt);
				Pos.Z = FMath::Max(Pos.Z, K.Size * 0.5f);
				Xf = FTransform(FQuat(ReplayRec::SpinBy(K.AngVel, Dt, K.Rot)), FVector(Pos), FVector(K.Size * 0.01f));
				bVisible = true;
			}
			if (bVisible && CrumbShown[Slot] != Rec)
			{
				const float Data[4] = { C.Color.R, C.Color.G, C.Color.B, C.Emissive };
				CrumbISM->SetCustomData(Slot, MakeArrayView(Data, 4), false);
			}
		}
		if (!bVisible)
		{
			if (CrumbShown[Slot] == INDEX_NONE)
			{
				continue;
			}
			CrumbShown[Slot] = INDEX_NONE;
			CrumbStatic[Slot] = 0;
			CrumbISM->UpdateInstanceTransform(Slot, ReplayRec::HiddenXf, true, false, true);
			bCrumbsDirty = true;
			continue;
		}
		CrumbISM->UpdateInstanceTransform(Slot, Xf, true, false, true);
		CrumbShown[Slot] = Rec;
		CrumbStatic[Slot] = StaticKey;
		bCrumbsDirty = true;
	}
	if (bCrumbsDirty)
	{
		CrumbISM->MarkRenderStateDirty();
	}

	bool bFxDirty = false;
	for (int32 Slot = 0; Slot < FxSlots.Num(); ++Slot)
	{
		const TArray<int32>& L = FxSlots[Slot];
		int32 Rec = INDEX_NONE;
		if (L.Num() > 0)
		{
			int32 Lo = 0;
			int32 Hi = L.Num();
			while (Lo < Hi)
			{
				const int32 Mid = (Lo + Hi) / 2;
				if (Fxs[L[Mid]].T0 <= T)
				{
					Lo = Mid + 1;
				}
				else
				{
					Hi = Mid;
				}
			}
			if (Lo > 0 && T < Fxs[L[Lo - 1]].T1)
			{
				Rec = L[Lo - 1];
			}
		}
		if (Rec == INDEX_NONE)
		{
			if (FxShown[Slot] != INDEX_NONE)
			{
				FxShown[Slot] = INDEX_NONE;
				FxISM->UpdateInstanceTransform(Slot, ReplayRec::HiddenXf, true, false, true);
				bFxDirty = true;
			}
			continue;
		}
		const FVoxFxSpawn& S = Fxs[Rec].S;
		const float Age = FMath::Max(0.0f, T - Fxs[Rec].T0);
		const float U = FMath::Clamp(Age / FMath::Max(S.Life, 0.05f), 0.0f, 1.0f);
		// Closed form of the live integration: gravity, linear drag, a floor for falling cubes.
		const FVector3f Accel(0.0f, 0.0f, -S.Gravity);
		FVector3f Pos;
		if (S.Drag > 1.0e-3f)
		{
			const float E = FMath::Exp(-S.Drag * Age);
			const FVector3f Terminal = Accel / S.Drag;
			Pos = S.Pos + Terminal * Age + (S.Vel - Terminal) * ((1.0f - E) / S.Drag);
		}
		else
		{
			Pos = S.Pos + S.Vel * Age + Accel * (0.5f * Age * Age);
		}
		if (S.Gravity > 0.0f)
		{
			Pos.Z = FMath::Max(Pos.Z, 2.0f);
		}
		float Size = FMath::Lerp(S.Size0, S.Size1, U);
		Size *= FMath::Min(1.0f, U * 12.0f) * FMath::Min(1.0f, (1.0f - U) * 5.0f);
		FxISM->UpdateInstanceTransform(Slot, FTransform(FQuat(ReplayRec::SpinBy(S.AngVel, Age, S.Rot)), FVector(Pos), FVector(FMath::Max(Size, 0.01f) * 0.01f)), true, false, true);
		const FLinearColor Colour = FMath::Lerp(S.Color0, S.Color1, U);
		const float Data[4] = { Colour.R, Colour.G, Colour.B, FMath::Lerp(S.Emissive0, S.Emissive1, U) };
		FxISM->SetCustomData(Slot, MakeArrayView(Data, 4), false);
		FxShown[Slot] = Rec;
		bFxDirty = true;
	}
	if (bFxDirty)
	{
		FxISM->MarkRenderStateDirty();
	}
}

void UTotalledReplay::ApplyPeds(float T)
{
	for (const FReplayPed& P : Peds)
	{
		AVoxelPed* Ped = P.Live.Get();
		if (!Ped || !P.bDriven || P.Keys.Num() == 0)
		{
			continue;
		}
		const int32 I = FMath::Max(0, ReplayRec::KeyAt(P.Keys, T));
		const FReplayPedKey& A = P.Keys[I];
		FVector Pos(A.Pos);
		float Yaw = A.Yaw;
		if (I + 1 < P.Keys.Num() && T > A.T)
		{
			const FReplayPedKey& C = P.Keys[I + 1];
			const float Alpha = FMath::Clamp((T - A.T) / FMath::Max(C.T - A.T, 1.0e-5f), 0.0f, 1.0f);
			Pos = FVector(FMath::Lerp(A.Pos, C.Pos, Alpha));
			Yaw = A.Yaw + FMath::FindDeltaAngleDegrees(A.Yaw, C.Yaw) * Alpha;
		}
		Ped->SetActorLocationAndRotation(Pos, FRotator(0.0f, Yaw, 0.0f));
		Ped->ShowPoseForReplay(A.Pose);
	}
}
