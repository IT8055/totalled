#include "Game/TotalledReplay.h"
#include "Game/TotalledReplayHud.h"
#include "Game/TotalledGameMode.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledGround.h"
#include "Game/TotalledBackdrop.h"
#include "Game/TotalledAudio.h"
#include "Game/TotalledSettings.h"
#include "Game/LevelActors.h"
#include "Voxel/VoxelBodyComponent.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "Algo/BinarySearch.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

namespace ReplayView
{
	const float Speeds[] = { 0.1f, 0.25f, 0.5f, 1.0f, 2.0f };
	constexpr int32 NumSpeeds = UE_ARRAY_COUNT(Speeds);
	const TCHAR* CameraNames[] = { TEXT("LIVE CAM"), TEXT("ORBIT"), TEXT("CHASE"), TEXT("TRACKSIDE"), TEXT("TOP DOWN"), TEXT("IMPACT CAM"), TEXT("DRONE") };
	/** One step when paused: a frame at 30 fps of game time. */
	constexpr float StepSeconds = 1.0f / 30.0f;
	constexpr float FreezeDilation = 0.0001f;

	float DeadZone(float V)
	{
		// The options screen's STICK DEAD ZONE; 0.18 unless the player changed it.
		return TotalledInput::DeadZone(V);
	}

	bool SightBlocked(const ATotalledLevel* Level, const FVector& A, const FVector& B)
	{
		for (const AVoxelStructure* S : Level->GetStructures())
		{
			if (IsValid(S) && FMath::LineBoxIntersection(S->GetWorldBox(), A, B, B - A))
			{
				return true;
			}
		}
		const ATotalledBackdrop* Backdrop = Level->GetBackdrop();
		return Backdrop && Backdrop->LineBlocked(A, B);
	}

	bool InsideStructure(const ATotalledLevel* Level, const FVector& P, float Margin)
	{
		for (const AVoxelStructure* S : Level->GetStructures())
		{
			if (IsValid(S) && S->GetWorldBox().ExpandBy(Margin).IsInside(P))
			{
				return true;
			}
		}
		const ATotalledBackdrop* Backdrop = Level->GetBackdrop();
		return Backdrop && Backdrop->IsInside(P, Margin);
	}

	template <typename TKey>
	int32 KeyAt(const TArray<TKey>& Keys, float T)
	{
		return Algo::UpperBoundBy(Keys, T, [](const TKey& K) { return K.T; }) - 1;
	}
}

// ---------------------------------------------------------------------------------------------
// Frame

void UTotalledReplay::TickViewer(float RealDt)
{
	const double Start = FPlatformTime::Seconds();
	// The game mode sets its own dilation each frame before this runs; keep the live world frozen.
	UGameplayStatics::SetGlobalTimeDilation(Mode, ReplayView::FreezeDilation);

	OpenAge += RealDt;
	CleanAge += RealDt;
	SpeedAge += RealDt;
	CameraAge += RealDt;

	PollViewerInput(RealDt);
	if (!bOpen)
	{
		return;
	}

	PrevPlayT = PlayT;
	if (Rate != 0.0f)
	{
		PlayT = FMath::Clamp(PlayT + Rate * RealDt, StartT, EndT);
	}
	if (PlayT >= EndT - 1.0e-4f && bPlaying && Rate > 0.0f)
	{
		bPlaying = false;
	}
	PlaySoundsBetween(PrevPlayT, PlayT, Rate);

	ApplyTime(PlayT, false);
	RunMeshQueue(bCatchUp ? 0.008 : 0.004);
	UpdateHotSpot(RealDt, false);
	TickCameras(RealDt);
	FillHud();

	const double Cost = FPlatformTime::Seconds() - Start;
	ViewSeconds += Cost;
	ViewWorstFrame = OpenAge > 0.5f ? FMath::Max(ViewWorstFrame, Cost) : ViewWorstFrame;
	++ViewFrames;
}

bool UTotalledReplay::RDown(const FKey& Key) const
{
	return Mode && Mode->Down(Key);
}

bool UTotalledReplay::RPressed(const FKey& Key)
{
	const bool bNow = RDown(Key);
	bool& bWas = PrevDown.FindOrAdd(Key);
	const bool bEdge = bNow && !bWas;
	bWas = bNow;
	return bEdge;
}

void UTotalledReplay::PollViewerInput(float RealDt)
{
	using namespace ReplayView;
	UTotalledAudio* Audio = UTotalledAudio::Get(Mode);
	// Every transport control is a rebindable action (TotalledInput.h). Defaults: B / Esc, A / Space, X / R, Y / H, RB / C, LB / Z, the D-pad / arrows.
	const FTotalledBindings& Bind = FTotalledSettings::Get().Bindings;
	const APlayerController* ViewPC = Mode->GetWorld()->GetFirstPlayerController();
	ViewerEdges.Update(Bind.HeldBits(ViewPC));
	auto Act = [this](ETotalledAction A) { return ViewerEdges.Pressed(A); };
	auto Hold = [this](ETotalledAction A) { return ViewerEdges.Held(A); };
	// The fixed free camera and camera number keys step aside for any key a replay action has been bound to.
	auto Free = [&Bind](const FKey& K)
	{
		return !Bind.IsTaken(K, K.IsGamepadKey(), TotalledInput::EGroup::Replay, TotalledInput::UseReplay);
	};

	// Leave: B or Escape.
	if (Act(ETotalledAction::ReplayExit))
	{
		CloseReplay();
		return;
	}

	// Play / pause: A, Space or Enter. At the end it starts again from the top.
	if (Act(ETotalledAction::ReplayPlay))
	{
		if (!bPlaying && PlayT >= EndT - 1.0e-3f)
		{
			Seek(StartT);
			bPlaying = true;
		}
		else
		{
			bPlaying = !bPlaying;
		}
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_move"), 0.6f);
		}
	}

	// Restart: X or R.
	if (Act(ETotalledAction::ReplayRestart))
	{
		Seek(StartT);
		bPlaying = true;
		if (Audio)
		{
			Audio->Play2D(TEXT("whoosh_pass"), 0.5f);
		}
	}

	// Clean screen: Y or H.
	if (Act(ETotalledAction::ReplayHideHud))
	{
		bClean = !bClean;
		CleanAge = 0.0f;
	}

	// Save: View or P. A replay already on disk is never written twice.
	if (Act(ETotalledAction::ReplaySave))
	{
		RequestSave();
		if (Audio)
		{
			Audio->Play2D(TEXT("ui_select"), 0.6f);
		}
	}

	// Cameras: bumpers cycle, C or Tab cycles (with Shift it goes back), 1..7 pick one.
	const int32 NumCams = (int32)EReplayCam::Count;
	int32 CamStep = 0;
	if (Act(ETotalledAction::ReplayNextCamera))
	{
		const bool bShift = (Free(EKeys::LeftShift) && RDown(EKeys::LeftShift)) || (Free(EKeys::RightShift) && RDown(EKeys::RightShift));
		CamStep = bShift ? -1 : 1;
	}
	if (Act(ETotalledAction::ReplayPrevCamera))
	{
		CamStep = -1;
	}
	if (CamStep != 0)
	{
		SetCamera((EReplayCam)(((int32)Cam + CamStep + NumCams) % NumCams));
	}
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven };
	for (int32 i = 0; i < NumCams && i < UE_ARRAY_COUNT(Digits); ++i)
	{
		if (RPressed(Digits[i]) && Free(Digits[i]) && (int32)Cam != i)
		{
			SetCamera((EReplayCam)i);
		}
	}

	// Speed: d-pad or arrow keys up and down.
	if (Act(ETotalledAction::ReplayFaster))
	{
		SetSpeedIndex(SpeedIndex + 1);
	}
	if (Act(ETotalledAction::ReplaySlower))
	{
		SetSpeedIndex(SpeedIndex - 1);
	}

	// Rewind and fast forward: hold left or right. Paused, a tap steps one frame and a hold scrubs.
	const bool bTapBack = Act(ETotalledAction::ReplayRewind);
	const bool bTapFwd = Act(ETotalledAction::ReplayForward);
	const bool bBack = Hold(ETotalledAction::ReplayRewind) || (bTest && TestRewind > 0.0f);
	const bool bFwd = Hold(ETotalledAction::ReplayForward);
	HoldTime = (bBack || bFwd) ? HoldTime + RealDt : 0.0f;
	if (!bPlaying && bTapBack)
	{
		Seek(PlayT - StepSeconds);
	}
	if (!bPlaying && bTapFwd)
	{
		Seek(PlayT + StepSeconds);
	}

	const float Speed = Speeds[SpeedIndex];
	if (bBack && (bPlaying || HoldTime > 0.3f))
	{
		Rate = -FMath::Max(Speed, bPlaying ? 0.25f : 0.5f);
	}
	else if (bFwd && (bPlaying || HoldTime > 0.3f))
	{
		Rate = bPlaying ? FMath::Min(Speed * 3.0f, 4.0f) : 0.5f;
	}
	else
	{
		Rate = bPlaying ? Speed : 0.0f;
	}

	// Camera controls.
	const float LX = DeadZone(Mode->Axis(EKeys::Gamepad_LeftX));
	const float LY = DeadZone(Mode->Axis(EKeys::Gamepad_LeftY));
	const float RX = DeadZone(Mode->Axis(EKeys::Gamepad_RightX));
	const float RY = DeadZone(Mode->Axis(EKeys::Gamepad_RightY));
	const float LT = Free(EKeys::Gamepad_LeftTriggerAxis) ? Mode->Axis(EKeys::Gamepad_LeftTriggerAxis) : 0.0f;
	const float RT = Free(EKeys::Gamepad_RightTriggerAxis) ? Mode->Axis(EKeys::Gamepad_RightTriggerAxis) : 0.0f;
	auto Key = [this, &Free](const FKey& K) { return Free(K) && RDown(K) ? 1.0f : 0.0f; };
	MoveIn = FVector2D(FMath::Clamp(LX + Key(EKeys::D) - Key(EKeys::A), -1.0f, 1.0f), FMath::Clamp(LY + Key(EKeys::W) - Key(EKeys::S), -1.0f, 1.0f));
	LookIn = FVector2D(RX + Key(EKeys::L) - Key(EKeys::J), RY + Key(EKeys::I) - Key(EKeys::K));
	if (APlayerController* PC = Mode->GetWorld()->GetFirstPlayerController())
	{
		float MX = 0.0f;
		float MY = 0.0f;
		PC->GetInputMouseDelta(MX, MY);
		// Mouse counts as a rate so it shares the stick code: about 0.15 degrees per count.
		const float Scale = 0.15f / (100.0f * FMath::Max(RealDt, 0.001f));
		LookIn += FVector2D(MX, MY) * Scale;
	}
	if (FTotalledSettings::Get().bInvertReplayLookY)
	{
		LookIn.Y = -LookIn.Y;
	}
	RiseIn = FMath::Clamp(RT - LT + Key(EKeys::E) - Key(EKeys::Q), -1.0f, 1.0f);
	bBoostIn = Key(EKeys::Gamepad_LeftThumbstick) > 0.0f || Key(EKeys::LeftShift) > 0.0f || Key(EKeys::RightShift) > 0.0f;
	if (bTest)
	{
		MoveIn = TestMove;
		LookIn = TestLook;
	}
}

void UTotalledReplay::SetSpeedIndex(int32 Index)
{
	const int32 Clamped = FMath::Clamp(Index, 0, ReplayView::NumSpeeds - 1);
	if (Clamped != SpeedIndex)
	{
		SpeedIndex = Clamped;
		SpeedAge = 0.0f;
		if (UTotalledAudio* Audio = UTotalledAudio::Get(Mode))
		{
			Audio->Play2D(TEXT("ui_move"), 0.6f, 0.8f + 0.1f * SpeedIndex);
		}
	}
}

void UTotalledReplay::Seek(float T)
{
	PlayT = FMath::Clamp(T, StartT, EndT);
	PrevPlayT = PlayT;
	if (Stage)
	{
		ApplyTime(PlayT, true);
	}
	UpdateHotSpot(0.0f, true);
	ImpactTarget = INDEX_NONE;
	// A big jump re-meshes a lot; let the queue have more time for a few frames.
	bCatchUp = true;
}

void UTotalledReplay::SetCamera(EReplayCam NewCam)
{
	const bool bChanged = NewCam != Cam;
	Cam = NewCam;
	CameraAge = 0.0f;
	bCamSnap = true;

	const FVector ToView = ViewPos - HotSpot;
	switch (Cam)
	{
	case EReplayCam::Orbit:
		OrbitYaw = FMath::RadiansToDegrees(FMath::Atan2(ToView.Y, ToView.X));
		OrbitDist = FMath::Clamp((float)ToView.Size(), 1100.0f, 5500.0f);
		OrbitPitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToView.Z / FMath::Max(ToView.Size(), 1.0), -1.0, 1.0))), 12.0f, 70.0f);
		break;
	case EReplayCam::Chase:
		ChaseOffset = 0.0f;
		break;
	case EReplayCam::Trackside:
		TrackTimer = 100.0f;
		break;
	case EReplayCam::TopDown:
		TopYaw = FMath::RadiansToDegrees(FMath::Atan2(-ToView.Y, -ToView.X));
		TopZoom = 1.0f;
		break;
	case EReplayCam::Impact:
		ImpactTarget = INDEX_NONE;
		ImpactYaw = FMath::RadiansToDegrees(FMath::Atan2(ToView.Y, ToView.X));
		break;
	case EReplayCam::Drone:
	{
		DronePos = ViewPos;
		const FRotator R = (ViewLook - ViewPos).Rotation();
		DroneYaw = R.Yaw;
		DronePitch = FMath::Clamp(R.Pitch, -85.0f, 85.0f);
		break;
	}
	default:
		break;
	}

	if (bChanged && OpenAge > 0.05f)
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(Mode))
		{
			Audio->Play2D(TEXT("ui_move"), 0.7f);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Where the action is

FVector UTotalledReplay::RawHotAt(float T, float& OutSpread, bool& bOutImpacts) const
{
	bOutImpacts = false;
	const int32 Hi = Algo::UpperBoundBy(Impacts, T, [](const FReplayImpact& E) { return E.T; });
	FVector Sum = FVector::ZeroVector;
	double Weight = 0.0;
	for (int32 i = Hi - 1; i >= 0; --i)
	{
		const FReplayImpact& E = Impacts[i];
		const float Age = T - E.T;
		if (Age > 1.6f)
		{
			break;
		}
		const double W = (E.Carved + 8.0) * (1.0 - Age / 1.6 * 0.75);
		Sum += FVector(E.Pos) * W;
		Weight += W;
	}
	for (const FReplayBlast& B : Blasts)
	{
		if (B.T <= T && T - B.T < 1.2f)
		{
			Sum += FVector(B.Pos) * 600.0;
			Weight += 600.0;
		}
	}
	if (Weight <= 0.0 && Hi > 0)
	{
		// Quiet after the crash: the area of the last few hits.
		for (int32 i = Hi - 1; i >= FMath::Max(0, Hi - 12); --i)
		{
			Sum += FVector(Impacts[i].Pos);
			Weight += 1.0;
		}
	}
	if (Weight > 0.0)
	{
		const FVector Raw = Sum / Weight;
		float Spread = 0.0f;
		for (int32 i = Hi - 1; i >= 0 && T - Impacts[i].T <= 3.0f; --i)
		{
			Spread = FMath::Max(Spread, (float)FVector::Dist2D(FVector(Impacts[i].Pos), Raw));
		}
		OutSpread = FMath::Clamp(Spread + 300.0f, 600.0f, 3500.0f);
		bOutImpacts = true;
		return Raw;
	}
	// The approach: follow the player's car.
	const int32 Player = PlayerBody();
	FVector Pos;
	if (Player != INDEX_NONE && BodyPosAt(Player, T, Pos))
	{
		OutSpread = 700.0f;
		return Pos;
	}
	OutSpread = HotSpread;
	return HotSpot;
}

void UTotalledReplay::UpdateHotSpot(float RealDt, bool bSnap)
{
	float Spread = 0.0f;
	bool bImpacts = false;
	const FVector Raw = RawHotAt(PlayT, Spread, bImpacts);
	float PrevSpread = 0.0f;
	bool bPrevImpacts = false;
	const FVector Before = RawHotAt(PlayT - 0.25f, PrevSpread, bPrevImpacts);
	HotVel = (Raw - Before) / 0.25f;
	if (bSnap || RealDt <= 0.0f)
	{
		HotSpot = Raw;
		HotSpread = Spread;
		return;
	}
	HotSpot = FMath::VInterpTo(HotSpot, Raw, RealDt, bImpacts ? 2.5f : 14.0f);
	HotSpread = FMath::FInterpTo(HotSpread, Spread, RealDt, 1.5f);
}

void UTotalledReplay::AddFadeTargets(TArray<FVector, TInlineAllocator<48>>& Targets) const
{
	if (!bOpen)
	{
		return;
	}
	Targets.Add(HotSpot);
	for (const FReplayBody& B : Bodies)
	{
		if (Targets.Num() >= 40)
		{
			break;
		}
		if ((B.Kind == EReplayBodyKind::Vehicle || B.Kind == EReplayBodyKind::Player) && B.bShown)
		{
			FVector Pos;
			FQuat Rot;
			if (BodyXfAt(B, PlayT, Pos, Rot) && FVector::DistSquared2D(Pos, ViewLook) < FMath::Square(4500.0))
			{
				Targets.Add(Pos + FVector(0.0, 0.0, 80.0));
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Cameras

void UTotalledReplay::TickCameras(float Dt)
{
	const bool bSnap = bCamSnap;
	bCamSnap = false;
	const ATotalledLevel* Level = Mode->Level;
	FVector Pos = ViewPos;
	FVector Look = ViewLook;
	float Fov = ViewFov;
	const bool bAuto = LookIn.IsNearlyZero() && MoveIn.IsNearlyZero() && FMath::Abs(RiseIn) < 0.05f;

	EReplayCam Use = Cam;
	if (Use == EReplayCam::Live && CamKeys.Num() == 0)
	{
		Use = EReplayCam::Orbit;
	}
	// Free directions get a look point where the view meets the road, not just ahead of the lens: the game
	// camera fades the buildings between the lens and that point.
	auto LookAlong = [this](const FVector& From, const FVector& Dir)
	{
		double Dist = FMath::Clamp(FVector::Dist(From, HotSpot), 1000.0, 8000.0);
		if (Dir.Z < -0.05)
		{
			Dist = FMath::Clamp((From.Z - 60.0) / -Dir.Z, 300.0, 12000.0);
		}
		return From + Dir * Dist;
	};
	const int32 Player = PlayerBody();
	if (Use == EReplayCam::Chase && (Player == INDEX_NONE || !BodyAliveAt(Bodies[Player], PlayT)))
	{
		Use = EReplayCam::Orbit;
	}

	switch (Use)
	{
	case EReplayCam::Live:
	{
		// Exactly what the player saw, shake and all.
		const int32 I = FMath::Max(0, ReplayView::KeyAt(CamKeys, PlayT));
		const FReplayCamKey& A = CamKeys[I];
		FVector3f P = A.Pos;
		FQuat4f R = A.Rot;
		float F = A.Fov;
		if (I + 1 < CamKeys.Num() && PlayT > A.T)
		{
			const FReplayCamKey& C = CamKeys[I + 1];
			const float Alpha = FMath::Clamp((PlayT - A.T) / FMath::Max(C.T - A.T, 1.0e-5f), 0.0f, 1.0f);
			P = FMath::Lerp(A.Pos, C.Pos, Alpha);
			R = FQuat4f::Slerp(A.Rot, C.Rot, Alpha);
			F = FMath::Lerp(A.Fov, C.Fov, Alpha);
		}
		Pos = FVector(P);
		Look = LookAlong(Pos, FQuat(R).GetForwardVector());
		Fov = F;
		break;
	}
	case EReplayCam::Orbit:
	{
		OrbitYaw += (LookIn.X * 90.0f + MoveIn.X * 70.0f + (bAuto ? 5.0f : 0.0f)) * Dt;
		OrbitPitch = FMath::Clamp(OrbitPitch + LookIn.Y * 55.0f * Dt, 4.0f, 85.0f);
		OrbitDist = FMath::Clamp(OrbitDist * FMath::Exp(-(RiseIn + MoveIn.Y) * 1.3f * Dt), 450.0f, 9000.0f);
		const FVector Centre = HotSpot + FVector(0.0, 0.0, 110.0);
		const float Yaw = FMath::DegreesToRadians(OrbitYaw);
		const float Pitch = FMath::DegreesToRadians(OrbitPitch);
		const FVector Want = Centre + FVector(FMath::Cos(Pitch) * FMath::Cos(Yaw), FMath::Cos(Pitch) * FMath::Sin(Yaw), FMath::Sin(Pitch)) * OrbitDist;
		Pos = bSnap ? Want : FMath::VInterpTo(Pos, Want, Dt, 8.0f);
		Look = Centre;
		Fov = 60.0f;
		break;
	}
	case EReplayCam::Chase:
	{
		FVector Car;
		FQuat Rot;
		BodyXfAt(Bodies[Player], PlayT, Car, Rot);
		FVector Ahead;
		FVector Behind;
		FQuat Unused;
		BodyXfAt(Bodies[Player], PlayT + 0.05f, Ahead, Unused);
		BodyXfAt(Bodies[Player], PlayT - 0.05f, Behind, Unused);
		const FVector Vel = (Ahead - Behind) / 0.1f;
		float WantYaw = Rot.Rotator().Yaw;
		if (Vel.SizeSquared2D() > FMath::Square(400.0))
		{
			WantYaw = FMath::RadiansToDegrees(FMath::Atan2(Vel.Y, Vel.X));
		}
		if (bSnap)
		{
			ChaseYaw = WantYaw;
		}
		else
		{
			ChaseYaw += FMath::FindDeltaAngleDegrees(ChaseYaw, WantYaw) * FMath::Min(1.0f, Dt * 4.0f);
		}
		ChaseOffset = FMath::Clamp(ChaseOffset + LookIn.X * 120.0f * Dt, -180.0f, 180.0f);
		if (FMath::Abs(LookIn.X) < 0.05f)
		{
			ChaseOffset *= FMath::Exp(-Dt * 1.2f);
		}
		const float YawRad = FMath::DegreesToRadians(ChaseYaw + ChaseOffset);
		const FVector Dir(FMath::Cos(YawRad), FMath::Sin(YawRad), 0.0);
		Pos = Car - Dir * 720.0 + FVector(0.0, 0.0, 260.0);
		Look = Car + Dir * 320.0 + FVector(0.0, 0.0, 90.0);
		Fov = 72.0f;
		break;
	}
	case EReplayCam::Trackside:
	{
		// A long lens at the kerb, cutting to a new spot when the action gets away from it.
		TrackTimer += Dt;
		TrackCheck -= Dt;
		const FVector Target = HotSpot + FVector(0.0, 0.0, 80.0);
		const float Dist = (float)FVector::Dist(TrackPos, Target);
		// Traffic, wrecks, big loose pieces and trees get in the way as well as buildings. Gather the ones near the action
		// at a given moment once, then test camera spots against that short list.
		struct FBlocker
		{
			FVector Mid;
			float Radius;
			bool bVehicle;
		};
		auto GatherBlockers = [this, &Target](float T, TArray<FBlocker, TInlineAllocator<64>>& Out)
		{
			for (const FReplayBody& B : Bodies)
			{
				const bool bVehicle = B.Kind == EReplayBodyKind::Vehicle || B.Kind == EReplayBodyKind::Player;
				if (!bVehicle && !((B.Kind == EReplayBodyKind::Chunk || B.Kind == EReplayBodyKind::Prop) && B.Radius > 150.0f))
				{
					continue;
				}
				FVector At;
				FQuat Rot;
				if (!BodyAliveAt(B, T) || !BodyXfAt(B, T, At, Rot))
				{
					continue;
				}
				// The middle of its box, not its pivot: a loose piece has its pivot at one corner.
				const FVector Mid = At + Rot.RotateVector((FVector(B.Shadow.Dim) * 0.5 - FVector(B.PivotVox)) * Vox::Size);
				if (FVector::DistSquared2D(Mid, Target) < FMath::Square(4200.0))
				{
					Out.Add({ Mid, B.Radius, bVehicle });
				}
			}
		};
		// Margin is how much clear air the lens wants round it. bLensOnly asks only whether something is that close to the
		// lens; otherwise anything on the line to the action counts too, unless it is part of the action itself.
		auto InTheWay = [&Target](const TArray<FBlocker, TInlineAllocator<64>>& List, const FVector& From, float Margin, bool bLensOnly)
		{
			for (const FBlocker& B : List)
			{
				if (FVector::Dist(B.Mid, From) < B.Radius + (B.bVehicle ? Margin : Margin * 0.6f))
				{
					return true;
				}
				if (!bLensOnly && FVector::Dist(B.Mid, Target) > B.Radius + 500.0
					&& FMath::PointDistToSegment(B.Mid, From, Target) < B.Radius * (B.bVehicle ? 0.9f : 0.6f))
				{
					return true;
				}
			}
			return false;
		};
		// Every shot is held for a moment before anything but a swallowed lens can end it, so the cutting never turns frantic.
		const bool bSettled = TrackTimer > 1.2f;
		// Too far, or so near that one lorry fills the frame: either way, time for a new spot.
		bool bCut = bSnap || TrackTimer > 4.5f || (bSettled && (Dist > 4800.0f || Dist < 1300.0f));
		if (!bCut && TrackCheck <= 0.0f && Level)
		{
			TrackCheck = 0.3f;
			TArray<FBlocker, TInlineAllocator<64>> Now;
			GatherBlockers(PlayT, Now);
			bCut = InTheWay(Now, TrackPos, 0.0f, true)
				|| (bSettled && (ReplayView::SightBlocked(Level, TrackPos, Target) || InTheWay(Now, TrackPos, 200.0f, true)));
			// Something passing in front of the lens is part of the shot; something that stays there is not.
			TrackBlockedChecks = !bCut && InTheWay(Now, TrackPos, 200.0f, false) ? TrackBlockedChecks + 1 : 0;
			bCut = bCut || (bSettled && TrackBlockedChecks >= 2);
		}
		if (bCut && Level)
		{
			FRandomStream Rng(TrackCuts * 7919 + 17);
			const FVector PrevDir = (TrackPos - Target).GetSafeNormal2D();
			const FVector Heading = HotVel.SizeSquared2D() > FMath::Square(200.0) ? HotVel.GetSafeNormal2D() : FVector::ZeroVector;
			const FVector2D Half = Level->GetDef().GroundSize * 0.5 - FVector2D(400.0, 400.0);
			float BestScore = -1.0e9f;
			FVector Best = Target + FVector(-1600.0, -1200.0, 900.0);
			// The recording knows where everything is going, so spots something is about to end up in can be avoided too.
			TArray<FBlocker, TInlineAllocator<64>> Now;
			TArray<FBlocker, TInlineAllocator<64>> Soon;
			TArray<FBlocker, TInlineAllocator<64>> Later;
			GatherBlockers(PlayT, Now);
			GatherBlockers(PlayT + 1.5f, Soon);
			GatherBlockers(PlayT + 3.0f, Later);
			for (int32 i = 0; i < 28; ++i)
			{
				const float Ang = FMath::DegreesToRadians(i * (360.0f / 28.0f) + Rng.FRandRange(-6.0f, 6.0f));
				const float R = Rng.FRandRange(1800.0f, 3000.0f);
				const FVector2D XY(Target.X + FMath::Cos(Ang) * R, Target.Y + FMath::Sin(Ang) * R);
				if (FMath::Abs(XY.X) > Half.X || FMath::Abs(XY.Y) > Half.Y)
				{
					continue;
				}
				const float GroundZ = Level->GetGround() ? Level->GetGround()->GetHeightAt(XY) : 0.0f;
				// Between head height and the top of a bus, so the lens sees over the cars in front of it.
				const FVector Cand(XY.X, XY.Y, GroundZ + Rng.FRandRange(170.0f, 400.0f));
				if (ReplayView::InsideStructure(Level, Cand, 80.0f) || ReplayView::SightBlocked(Level, Cand, Target))
				{
					continue;
				}
				if (InTheWay(Now, Cand, 600.0f, false) || InTheWay(Soon, Cand, 400.0f, true) || InTheWay(Later, Cand, 400.0f, true))
				{
					continue;
				}
				const FVector Dir = (Cand - Target).GetSafeNormal2D();
				float Score = Rng.FRand() * 0.3f - FMath::Abs(R - 2300.0f) / 2300.0f * 0.3f;
				// Ahead of the action, so it comes towards the lens; and a clear change of angle from the last shot.
				Score += (float)FVector::DotProduct(Dir, Heading) * 0.7f;
				if (!PrevDir.IsNearlyZero())
				{
					Score += (1.0f - (float)FVector::DotProduct(Dir, PrevDir)) * 0.45f;
				}
				if (Score > BestScore)
				{
					BestScore = Score;
					Best = Cand;
				}
			}
			TrackPos = Best;
			TrackLook = Target;
			TrackTimer = 0.0f;
			TrackCheck = 0.3f;
			TrackBlockedChecks = 0;
			++TrackCuts;
		}
		// Aim a little ahead of a moving subject: a smoothed aim trails it by a fifth of a second of real time, which at speed is
		// out of frame. Rate is the playback speed, signed, so slow motion and rewind lead by the right amount.
		const FVector Lead = Target + HotVel * (0.2f * Rate);
		TrackLook = bCut ? Lead : FMath::VInterpTo(TrackLook, Lead, Dt, 5.0f);
		const float D = FMath::Max(300.0f, (float)FVector::Dist(TrackPos, TrackLook));
		const float WantFov = FMath::Clamp(FMath::RadiansToDegrees(2.0f * FMath::Atan((HotSpread * 0.8f + 300.0f) / D)), 12.0f, 46.0f);
		TrackFov = bCut ? WantFov : FMath::FInterpTo(TrackFov, WantFov, Dt, 1.5f);
		Pos = TrackPos;
		Look = TrackLook;
		Fov = TrackFov;
		break;
	}
	case EReplayCam::TopDown:
	{
		TopYaw += (LookIn.X + MoveIn.X) * 60.0f * Dt;
		TopZoom = FMath::Clamp(TopZoom * FMath::Exp(-(RiseIn + MoveIn.Y) * 1.2f * Dt), 0.35f, 3.0f);
		const float H = FMath::Clamp(HotSpread * 2.0f + 2600.0f, 2600.0f, 7000.0f) * TopZoom;
		const float Yaw = FMath::DegreesToRadians(TopYaw);
		const FVector Back(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0);
		const FVector Want = HotSpot - Back * (H * 0.12f) + FVector(0.0, 0.0, H);
		Pos = bSnap ? Want : FMath::VInterpTo(Pos, Want, Dt, 4.0f);
		Look = bSnap ? HotSpot : FMath::VInterpTo(Look, HotSpot, Dt, 6.0f);
		Fov = 55.0f;
		break;
	}
	case EReplayCam::Impact:
	{
		// The vehicle hit most recently, held for a moment before moving on so the camera does not flick about.
		int32 Candidate = INDEX_NONE;
		float CandidateT = 0.0f;
		const int32 Hi = Algo::UpperBoundBy(Impacts, PlayT, [](const FReplayImpact& E) { return E.T; });
		for (int32 i = Hi - 1; i >= 0; --i)
		{
			const int32 B = Impacts[i].Body;
			if (Bodies.IsValidIndex(B) && (Bodies[B].Kind == EReplayBodyKind::Vehicle || Bodies[B].Kind == EReplayBodyKind::Player) && BodyAliveAt(Bodies[B], PlayT))
			{
				Candidate = B;
				CandidateT = Impacts[i].T;
				break;
			}
		}
		if (Candidate == INDEX_NONE)
		{
			Candidate = Player;
			CandidateT = StartT;
		}
		bool bNewTarget = false;
		if (ImpactTarget == INDEX_NONE || !Bodies.IsValidIndex(ImpactTarget) || !BodyAliveAt(Bodies[ImpactTarget], PlayT)
			|| PlayT < ImpactSince || (Candidate != ImpactTarget && PlayT - ImpactSince > 1.2f))
		{
			bNewTarget = ImpactTarget != Candidate;
			ImpactTarget = Candidate;
			ImpactSince = FMath::Min(CandidateT, PlayT);
		}
		FVector Target = HotSpot;
		float Radius = 300.0f;
		if (ImpactTarget != INDEX_NONE)
		{
			BodyPosAt(ImpactTarget, PlayT, Target);
			Radius = Bodies[ImpactTarget].Radius;
		}
		ImpactYaw += (14.0f + LookIn.X * 80.0f) * Dt;
		const float R = Radius * 2.4f + 380.0f;
		const float Yaw = FMath::DegreesToRadians(ImpactYaw);
		const FVector Want = Target + FVector(FMath::Cos(Yaw) * R, FMath::Sin(Yaw) * R, R * 0.42f + 60.0f);
		ImpactCamPos = (bSnap || (bNewTarget && CameraAge < 0.1f)) ? Want : FMath::VInterpTo(ImpactCamPos, Want, Dt, 3.5f);
		Pos = ImpactCamPos;
		Look = bSnap ? Target : FMath::VInterpTo(Look, Target + FVector(0.0, 0.0, 40.0), Dt, 6.0f);
		Fov = 62.0f;
		break;
	}
	case EReplayCam::Drone:
	{
		// Free flight in real time, so it handles the same at 0.1x as at 2x.
		DroneYaw += LookIn.X * 100.0f * Dt;
		DronePitch = FMath::Clamp(DronePitch + LookIn.Y * 80.0f * Dt, -88.0f, 88.0f);
		const FRotator R(DronePitch, DroneYaw, 0.0f);
		const FVector Fwd = R.Vector();
		const FVector Right = FRotator(0.0f, DroneYaw + 90.0f, 0.0f).Vector();
		const float Speed = bBoostIn ? 2200.0f : 550.0f;
		DronePos += (Fwd * MoveIn.Y + Right * MoveIn.X) * Speed * Dt + FVector(0.0, 0.0, RiseIn * Speed * 0.7f * Dt);
		DronePos.Z = FMath::Max(DronePos.Z, 40.0);
		Pos = DronePos;
		Look = LookAlong(DronePos, Fwd);
		Fov = 70.0f;
		break;
	}
	default:
		break;
	}

	ViewPos = Pos;
	ViewLook = Look;
	ViewFov = Fov;
	// Hand the shot to the game mode's camera, which also fades buildings that are in the way.
	Mode->CamPos = Pos;
	Mode->GoalPos = Pos;
	Mode->CamLook = Look;
	Mode->GoalLook = Look;
	Mode->CamFov = Fov;
	Mode->GoalFov = Fov;
	Mode->GoalSpeed = 0.0f;
	Mode->Shake = 0.0f;
}

// ---------------------------------------------------------------------------------------------
// Sound and HUD

void UTotalledReplay::PlaySoundsBetween(float FromT, float ToT, float InRate)
{
	if (InRate <= 0.0f || InRate > 2.5f || ToT <= FromT)
	{
		return;
	}
	UTotalledAudio* Audio = UTotalledAudio::Get(Mode);
	if (Audio)
	{
		// Pitch follows the playback speed, but not all the way, so 0.1x is a deep rumble rather than silence.
		const float Pitch = FMath::Clamp(FMath::Pow(InRate, 0.35f), 0.45f, 1.3f);
		int32 Played = 0;
		for (int32 i = Algo::UpperBoundBy(Sounds, FromT, [](const FReplaySound& S) { return S.T; }); i < Sounds.Num() && Sounds[i].T <= ToT && Played < 10; ++i)
		{
			const FReplaySound& S = Sounds[i];
			Audio->PlayReplayAt(S.Name, FVector(S.Pos), S.Volume, S.Pitch * Pitch);
			++Played;
		}
	}
	for (const FReplayBlast& B : Blasts)
	{
		if (B.T > FromT && B.T <= ToT)
		{
			const float Near = 1.0f - FMath::Clamp((float)FVector::Dist(FVector(B.Pos), ViewPos) / 9000.0f, 0.0f, 1.0f);
			Mode->Flash = FMath::Max(Mode->Flash, 0.5f * Near * FMath::Clamp(B.Radius / 1200.0f, 0.5f, 1.2f));
		}
	}
}

FString UTotalledReplay::CameraHintFor(EReplayCam InCam) const
{
	const bool bPad = Mode->Hud->bGamepad;
	switch (InCam)
	{
	case EReplayCam::Orbit:
		return bPad ? TEXT("R-STICK SWING   LT/RT ZOOM") : TEXT("A/D OR MOUSE SWING   W/S ZOOM");
	case EReplayCam::Chase:
		return bPad ? TEXT("R-STICK LOOK ROUND") : TEXT("MOUSE LOOK ROUND");
	case EReplayCam::TopDown:
		return bPad ? TEXT("R-STICK TURN   LT/RT ZOOM") : TEXT("A/D TURN   W/S ZOOM");
	case EReplayCam::Impact:
		return bPad ? TEXT("R-STICK SWING") : TEXT("MOUSE SWING");
	case EReplayCam::Drone:
		return bPad ? TEXT("L-STICK FLY   R-STICK LOOK   LT/RT DOWN/UP   L3 FAST") : TEXT("WASD FLY   MOUSE LOOK   Q/E DOWN/UP   SHIFT FAST");
	default:
		return FString();
	}
}

void UTotalledReplay::FillHud()
{
	FTotalledReplayHud& H = *HudState;
	H.bOpen = bOpen;
	H.bClean = bClean;
	H.CleanAge = CleanAge;
	H.OpenAge = OpenAge;
	H.bPlaying = bPlaying;
	H.bAtEnd = PlayT >= EndT - 1.0e-3f;
	H.bCatchingUp = bCatchUp;
	H.Speed = ReplayView::Speeds[SpeedIndex];
	H.Rate = Rate;
	H.SpeedAge = SpeedAge;
	H.Length = FMath::Max(EndT - StartT, 0.01f);
	H.Time = PlayT - StartT;
	H.Impact01 = CrashT >= StartT ? (CrashT - StartT) / H.Length : -1.0f;
	H.Blasts01.Reset();
	for (const FReplayBlast& B : Blasts)
	{
		H.Blasts01.Add((B.T - StartT) / H.Length);
	}
	H.CameraIndex = (int32)Cam;
	H.CameraCount = (int32)EReplayCam::Count;
	H.CameraName = ReplayView::CameraNames[FMath::Clamp((int32)Cam, 0, (int32)EReplayCam::Count - 1)];
	H.CameraAge = CameraAge;
	H.CameraHint = CameraHintFor(Cam);
	H.bFromFile = bFromFile;
	H.FileLevel = FileLevelName;
	H.FileScore = FileScoreText;
	H.FileDate = FileDateText;
	H.bSaving = SaveJob.IsValid();
}

// ---------------------------------------------------------------------------------------------
// -TotalledReplayTest: drives the viewer by itself, logs what it measured and saves screenshots.

void UTotalledReplay::TestShot(const FString& Name)
{
	if (Mode && !Mode->ShotDir.IsEmpty())
	{
		FScreenshotRequest::RequestScreenshot(Mode->ShotDir / (Name + TEXT(".png")), true, false);
	}
}

void UTotalledReplay::LogLiveState(const TCHAR* When) const
{
	UWorld* World = Mode->GetWorld();
	int32 HiddenBodies = 0;
	int32 LiveBodies = 0;
	int32 Frozen = 0;
	for (TObjectIterator<UVoxelBodyComponent> It; It; ++It)
	{
		const UVoxelBodyComponent* B = *It;
		if (IsValid(B) && !B->IsTemplate() && B->GetWorld() == World && B->IsRegistered())
		{
			++LiveBodies;
			HiddenBodies += B->bHiddenInGame ? 1 : 0;
		}
	}
	int32 PedsOff = 0;
	for (TActorIterator<AVoxelPed> It(World); It; ++It)
	{
		PedsOff += It->IsActorTickEnabled() ? 0 : 1;
	}
	int32 Stages = 0;
	for (TActorIterator<ATotalledReplayStage> It(World); It; ++It)
	{
		Stages += IsValid(*It) && !It->IsActorBeingDestroyed() ? 1 : 0;
	}
	const AVoxelDebris* Debris = UVoxelWorldSubsystem::Get(World) ? UVoxelWorldSubsystem::Get(World)->GetDebris() : nullptr;
	UE_LOG(LogTotalled, Display, TEXT("ReplayTest state [%s]: phase=%d bodies=%d hiddenBodies=%d stages=%d debrisHidden=%d debrisTick=%d pedsTickOff=%d dilation=%.4f open=%d recState=%d"),
		When, (int32)Mode->Phase, LiveBodies, HiddenBodies, Stages, Debris ? (Debris->IsHidden() ? 1 : 0) : -1, Debris ? (Debris->IsActorTickEnabled() ? 1 : 0) : -1,
		PedsOff, UGameplayStatics::GetGlobalTimeDilation(Mode), bOpen ? 1 : 0, (int32)RecState);
}

void UTotalledReplay::EndTestHold()
{
	TestWaitFrames = 0;
	UWorld* World = Mode ? Mode->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && Mode->Camera && TestCam.IsValid())
	{
		PC->SetViewTarget(Mode->Camera);
	}
	if (ACameraActor* Still = TestCam.Get())
	{
		Still->Destroy();
	}
	TestCam.Reset();
	TestWaitFrames = 0;
}

void UTotalledReplay::TickTestLiveShots(float SampleT)
{
	// Live reference shots, to compare with the same moments in the replay. The image written can be a few frames
	// older than the request and the game camera keeps easing in real time, so for a moment (test runs only) the
	// world is held still and the view is put on a still copy of the camera. The picture then shows exactly the
	// moment it is stamped with.
	if (Mode->Phase != ETotalledPhase::Pileup || LiveShotsTaken >= 2)
	{
		if (TestWaitFrames > 0)
		{
			EndTestHold();
		}
		return;
	}
	UWorld* World = Mode->GetWorld();
	const float Wanted = LiveShotsTaken == 0 ? 0.9f : 2.6f;
	if (TestWaitFrames == 0)
	{
		if (Mode->PileupGameTime < Wanted)
		{
			return;
		}
		TestWaitFrames = 1;
	}
	UGameplayStatics::SetGlobalTimeDilation(Mode, ReplayView::FreezeDilation);
	if (TestWaitFrames == 2)
	{
		// First frame with the world held: bodies show the end of the previous frame and the camera actor sits where
		// that frame was drawn from. Sample both and stamp the shot with that time.
		if (LastSampleT < SampleT - 1.0e-6f)
		{
			SampleAll(SampleT);
			LastSampleT = SampleT;
			NextSampleT = SampleT + 1.0f / 60.0f;
		}
		LiveShotT[LiveShotsTaken] = SampleT;
		APlayerController* PC = World->GetFirstPlayerController();
		if (PC && Mode->Camera)
		{
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			if (ACameraActor* Still = World->SpawnActor<ACameraActor>(Mode->Camera->GetActorLocation(), Mode->Camera->GetActorRotation(), Params))
			{
				UCameraComponent* From = Mode->Camera->GetCameraComponent();
				UCameraComponent* To = Still->GetCameraComponent();
				To->SetFieldOfView(From->FieldOfView);
				To->bConstrainAspectRatio = From->bConstrainAspectRatio;
				To->PostProcessSettings = From->PostProcessSettings;
				To->PostProcessBlendWeight = From->PostProcessBlendWeight;
				PC->SetViewTarget(Still);
				TestCam = Still;
			}
		}
	}
	if (TestWaitFrames == 6)
	{
		TestShot(LiveShotsTaken == 0 ? TEXT("live_pileup_a") : TEXT("live_pileup_b"));
		const APlayerController* PC = World->GetFirstPlayerController();
		UE_LOG(LogTotalled, Display, TEXT("ReplayTest: live shot %d at replay time %.3f (pile-up game time %.2f), world held still, view at %s rot %s"),
			LiveShotsTaken, LiveShotT[LiveShotsTaken], Mode->PileupGameTime,
			PC && PC->PlayerCameraManager ? *PC->PlayerCameraManager->GetCameraLocation().ToCompactString() : TEXT("none"),
			PC && PC->PlayerCameraManager ? *PC->PlayerCameraManager->GetCameraRotation().ToCompactString() : TEXT("none"));
		if (LiveShotsTaken == 0)
		{
			LogTestBodies(TEXT("live a"), true);
		}
	}
	if (++TestWaitFrames > 40)
	{
		EndTestHold();
		++LiveShotsTaken;
	}
}

void UTotalledReplay::LogTestBodies(const TCHAR* Tag, bool bLive)
{
	// Live transforms of every recorded body at the reference shot, compared later with what the replay draws.
	if (bLive)
	{
		TestLiveXf.Reset();
		for (int32 i = 0; i < Bodies.Num(); ++i)
		{
			if (const UVoxelBodyComponent* Live = Bodies[i].Live.Get())
			{
				if (Live->IsVisible() && !Live->bHiddenInGame)
				{
					TestLiveXf.Emplace(i, Live->GetComponentTransform());
				}
			}
		}
		UE_LOG(LogTotalled, Display, TEXT("ReplayTest %s: %d live transforms kept"), Tag, TestLiveXf.Num());
		return;
	}
	struct FMiss
	{
		float Score;
		int32 Body;
		float PosErr;
		float AngErr;
		float DrawErr;
		bool bShown;
	};
	TArray<FMiss> Misses;
	int32 Compared = 0;
	int32 Bad = 0;
	for (const TPair<int32, FTransform>& L : TestLiveXf)
	{
		if (!Bodies.IsValidIndex(L.Key))
		{
			continue;
		}
		const FReplayBody& B = Bodies[L.Key];
		FVector Pos;
		FQuat Rot;
		if (!BodyXfAt(B, PlayT, Pos, Rot))
		{
			continue;
		}
		++Compared;
		const float PosErr = (float)FVector::Dist(Pos, L.Value.GetLocation());
		const float AngErr = FMath::RadiansToDegrees((float)Rot.AngularDistance(L.Value.GetRotation()));
		// What is actually on screen: the stand-in, or else the live body in its final state.
		FVector Drawn = Pos;
		bool bShownNow = false;
		if (B.Puppet != INDEX_NONE && Stage && Stage->Meshes.IsValidIndex(B.Puppet))
		{
			Drawn = Stage->Meshes[B.Puppet]->GetComponentLocation();
			bShownNow = B.bShown;
		}
		else if (const UVoxelBodyComponent* Live = B.Live.Get())
		{
			Drawn = Live->GetComponentLocation();
			bShownNow = !Live->bHiddenInGame;
		}
		const float DrawErr = (float)FVector::Dist(Drawn, L.Value.GetLocation());
		const float Score = FMath::Max(PosErr, DrawErr) + AngErr * 5.0f;
		Bad += Score > 60.0f ? 1 : 0;
		Misses.Add({ Score, L.Key, PosErr, AngErr, DrawErr, bShownNow });
	}
	int32 Missing = 0;
	for (const FMiss& M : Misses)
	{
		if (!M.bShown)
		{
			const FReplayBody& B = Bodies[M.Body];
			if (Missing < 4)
			{
				UE_LOG(LogTotalled, Display, TEXT("ReplayTest %s:   not drawn: body %d kind=%d %s puppet=%d meshed=%d applied=%d empty=%d alive=%d vis=%d dim=%s"), Tag, M.Body, (int32)B.Kind,
					B.Owner.IsValid() ? *B.Owner->GetName() : TEXT("?"), B.Puppet, B.Meshed, B.Applied, B.bEmpty ? 1 : 0, BodyAliveAt(B, PlayT) ? 1 : 0, B.Vis.Num(), *B.Shadow.Dim.ToString());
			}
			++Missing;
		}
	}
	UE_LOG(LogTotalled, Display, TEXT("ReplayTest %s: %d bodies visible in the live shot are not drawn in the replay"), Tag, Missing);
	Misses.Sort([](const FMiss& A, const FMiss& C) { return A.Score > C.Score; });
	UE_LOG(LogTotalled, Display, TEXT("ReplayTest %s: compared %d bodies with the live shot, %d off by more than 60 cm or 12 degrees"), Tag, Compared, Bad);
	for (int32 i = 0; i < FMath::Min(3, Misses.Num()); ++i)
	{
		const FMiss& M = Misses[i];
		const FReplayBody& B = Bodies[M.Body];
		UE_LOG(LogTotalled, Display, TEXT("ReplayTest %s:   body %d kind=%d %s pos err %.0f ang err %.1f drawn err %.0f shown=%d puppet=%d keys=%d spawn=%.2f remove=%.2f"), Tag, M.Body, (int32)B.Kind,
			B.Owner.IsValid() ? *B.Owner->GetName() : TEXT("?"), M.PosErr, M.AngErr, M.DrawErr, M.bShown ? 1 : 0, B.Puppet, B.Xf.Num(), B.SpawnT, B.RemoveT < 1.0e6f ? B.RemoveT : -1.0f);
	}
	if (Impacts.Num() > 0)
	{
		// Live bodies still drawn near the crash: these show their end state, so they should not have moved.
		int32 Unknown = 0;
		for (TObjectIterator<UVoxelBodyComponent> It; It; ++It)
		{
			const UVoxelBodyComponent* Body = *It;
			if (!IsValid(Body) || Body->IsTemplate() || Body->GetWorld() != Mode->GetWorld() || !Body->IsRegistered() || Body->bHiddenInGame || !Body->IsVisible())
			{
				continue;
			}
			if (FVector::Dist2D(Body->GetComponentLocation(), FVector(Impacts[0].Pos)) > 1600.0)
			{
				continue;
			}
			const int32* Index = BodyIndex.Find(Body);
			if (Unknown < 4)
			{
				UE_LOG(LogTotalled, Display, TEXT("ReplayTest %s: live visible %s.%s at %s recorded=%d"), Tag, Body->GetOwner() ? *Body->GetOwner()->GetName() : TEXT("?"), *Body->GetName(),
					*Body->GetComponentLocation().ToCompactString(), Index ? *Index : -1);
			}
			++Unknown;
		}
		UE_LOG(LogTotalled, Display, TEXT("ReplayTest %s: %d live bodies visible near the crash"), Tag, Unknown);
	}
}

void UTotalledReplay::TickTest(float RealDt)
{
	TestTime += RealDt;
	auto Next = [this]()
	{
		++TestStep;
		TestMark = TestTime;
	};
	const float InStep = TestTime - TestMark;
	auto Note = [this](const FString& Line)
	{
		UE_LOG(LogTotalled, Display, TEXT("ReplayTest: %s"), *Line);
		TestNotes.Add(Line);
	};

	if (TestTime > 420.0f && TestStage < 7)
	{
		Note(TEXT("TIMEOUT, giving up"));
		TestStage = 7;
		TestStep = 0;
		TestMark = TestTime;
	}

	switch (TestStage)
	{
	case 0:
		if (TestStep == 0 && RecState == ERecState::Ready && Mode->Phase == ETotalledPhase::Results && Mode->Hud->bShowResultPrompts)
		{
			LogLiveState(TEXT("results before replay"));
			TestShot(TEXT("results_before"));
			TestStep = 1;
			TestMark = TestTime;
		}
		else if (TestStep == 1 && InStep > 1.0f)
		{
			OpenReplay();
			++TestOpens;
			TestStage = 1;
			TestStep = 0;
			TestMark = TestTime;
		}
		break;

	case 1:
	{
		static float Mark = 0.0f;
		switch (TestStep)
		{
		case 0:
			Note(FString::Printf(TEXT("opened, length %.2fs, crash at %.2fs, live shots at %.3f and %.3f"), EndT - StartT, CrashT - StartT, LiveShotT[0], LiveShotT[1]));
			SetCamera(EReplayCam::Live);
			bClean = true;
			Seek(LiveShotT[0] >= 0.0f ? LiveShotT[0] : CrashT + 0.5f);
			bPlaying = false;
			Next();
			break;
		case 1:
			if (InStep > 0.8f && !bCatchUp)
			{
				TestShot(TEXT("replay_match_a"));
				Note(FString::Printf(TEXT("match shot a at %.3f, view at %s rot %s fov %.1f, %d camera keys"), PlayT, *ViewPos.ToCompactString(), *(ViewLook - ViewPos).Rotation().ToCompactString(), ViewFov, CamKeys.Num()));
				LogTestBodies(TEXT("replay a"), false);
				Next();
			}
			break;
		case 2:
			// Nothing changes for a while after a shot: the image is written a few frames after it is asked for.
			if (InStep > 0.8f)
			{
				Seek(LiveShotT[1] >= 0.0f ? LiveShotT[1] : CrashT + 2.0f);
				Next();
			}
			break;
		case 3:
			if (InStep > 0.8f && !bCatchUp)
			{
				TestShot(TEXT("replay_match_b"));
				Note(FString::Printf(TEXT("match shot b at %.3f, view at %s fov %.1f"), PlayT, *ViewPos.ToCompactString(), ViewFov));
				Next();
			}
			break;
		case 4:
			if (InStep > 0.8f)
			{
				bClean = false;
				Seek(FMath::Max(StartT, CrashT - 0.4f));
				SetCamera(EReplayCam::Chase);
				SetSpeedIndex(2);
				bPlaying = true;
				Next();
			}
			break;
		case 5:
			if (InStep > 1.0f)
			{
				TestShot(TEXT("cam_chase"));
				Next();
			}
			break;
		case 6:
			if (InStep > 0.25f)
			{
				SetCamera(EReplayCam::Orbit);
				TestLook = FVector2D(0.8f, 0.25f);
				Next();
			}
			break;
		case 7:
			if (InStep > 1.0f)
			{
				TestLook = FVector2D::ZeroVector;
				TestShot(TEXT("cam_orbit"));
				Next();
			}
			break;
		case 8:
			if (InStep > 0.25f)
			{
				SetCamera(EReplayCam::Trackside);
				Next();
			}
			break;
		case 9:
			if (InStep > 1.2f)
			{
				TestShot(TEXT("cam_trackside"));
				Next();
			}
			break;
		case 10:
			if (InStep > 0.25f)
			{
				SetCamera(EReplayCam::TopDown);
				Next();
			}
			break;
		case 11:
			if (InStep > 1.0f)
			{
				TestShot(TEXT("cam_topdown"));
				Next();
			}
			break;
		case 12:
			if (InStep > 0.25f)
			{
				SetCamera(EReplayCam::Impact);
				Next();
			}
			break;
		case 13:
			if (InStep > 1.2f)
			{
				TestShot(TEXT("cam_impact"));
				Next();
			}
			break;
		case 14:
			if (InStep > 0.25f)
			{
				SetCamera(EReplayCam::Drone);
				TestMove = FVector2D(0.0f, 0.7f);
				TestLook = FVector2D(0.3f, -0.1f);
				Next();
			}
			break;
		case 15:
			if (InStep > 1.0f)
			{
				TestMove = FVector2D::ZeroVector;
				TestLook = FVector2D::ZeroVector;
				TestShot(TEXT("cam_drone"));
				Next();
			}
			break;
		case 16:
			if (InStep > 0.25f)
			{
				SetCamera(EReplayCam::Trackside);
				Seek(StartT + 0.5f);
				SetSpeedIndex(0);
				bPlaying = true;
				Mark = PlayT;
				Next();
			}
			break;
		case 17:
			if (InStep >= 1.0f)
			{
				Note(FString::Printf(TEXT("speed 0.1x moved the playhead %.3fs in %.2fs real"), PlayT - Mark, InStep));
				SetSpeedIndex(4);
				Mark = PlayT;
				Next();
			}
			break;
		case 18:
			if (InStep >= 1.0f)
			{
				Note(FString::Printf(TEXT("speed 2x moved the playhead %.3fs in %.2fs real"), PlayT - Mark, InStep));
				bPlaying = false;
				Mark = PlayT;
				Next();
			}
			break;
		case 19:
			if (InStep >= 0.5f)
			{
				Note(FString::Printf(TEXT("paused: playhead moved %.3fs in %.2fs real"), PlayT - Mark, InStep));
				SetSpeedIndex(3);
				bPlaying = true;
				TestRewind = 1.0f;
				Mark = PlayT;
				Next();
			}
			break;
		case 20:
			if (InStep >= 1.0f)
			{
				TestRewind = 0.0f;
				Note(FString::Printf(TEXT("rewind held at 1x: playhead moved %.3fs in %.2fs real"), PlayT - Mark, InStep));
				TestShot(TEXT("rewind"));
				Next();
			}
			break;
		case 21:
			if (InStep > 0.25f)
			{
				// Same path as the restart button.
				Seek(StartT);
				bPlaying = true;
				Note(FString::Printf(TEXT("restart: playhead at %.3f (start %.3f)"), PlayT, StartT));
				Next();
			}
			break;
		case 22:
			if (InStep > 0.5f)
			{
				bClean = true;
				CleanAge = 0.0f;
				SetCamera(EReplayCam::Orbit);
				Seek(CrashT + 1.0f);
				SetSpeedIndex(1);
				Next();
			}
			break;
		case 23:
			if (InStep > 2.6f)
			{
				TestShot(TEXT("clean_screen"));
				Next();
			}
			break;
		case 24:
			if (InStep > 0.25f)
			{
				bClean = false;
				Next();
			}
			break;
		case 25:
			if (InStep > 0.25f)
			{
				TestShot(TEXT("overlay"));
				SetCamera(EReplayCam::Trackside);
				SetSpeedIndex(4);
				Seek(FMath::Max(StartT, CrashT - 0.5f));
				bPlaying = true;
				Next();
			}
			break;
		case 26:
			if (PlayT >= EndT - 1.0e-3f || InStep > 40.0f)
			{
				Note(FString::Printf(TEXT("played to the end: playhead %.3f of %.3f, playing=%d, trackside cuts=%d"), PlayT, EndT, bPlaying ? 1 : 0, TrackCuts));
				TestShot(TEXT("end"));
				Next();
			}
			break;
		case 27:
			// The lead-in a moment before the crash from the chase camera (a ramp jump, if there was one).
			if (InStep > 0.3f)
			{
				SetCamera(EReplayCam::Chase);
				Seek(FMath::Max(StartT, CrashT - 1.5f));
				bPlaying = false;
				Next();
			}
			break;
		case 28:
			if (InStep > 1.0f && !bCatchUp)
			{
				TestShot(TEXT("lead_in"));
				Note(FString::Printf(TEXT("lead-in shot at %.3f"), PlayT));
				Next();
			}
			break;
		case 29:
			if (InStep > 0.8f)
			{
				CloseReplay();
				TestStage = 2;
				TestStep = 0;
				TestMark = TestTime;
			}
			break;
		}
		break;
	}

	case 2:
		if (InStep > 1.2f && TestStep == 0)
		{
			LogLiveState(TEXT("results after first close"));
			TestShot(TEXT("results_after_close"));
			TestStep = 1;
			TestMark = TestTime;
		}
		else if (TestStep == 1 && InStep > 0.4f)
		{
			OpenReplay();
			++TestOpens;
			SetCamera(EReplayCam::Impact);
			Seek(CrashT + 0.2f);
			SetSpeedIndex(2);
			TestStage = 3;
			TestStep = 0;
			TestMark = TestTime;
		}
		break;

	case 3:
		if (TestStep == 0 && InStep > 1.5f)
		{
			TestShot(TEXT("second_open"));
			TestStep = 1;
			TestMark = TestTime;
		}
		else if (TestStep == 1 && InStep > 0.3f)
		{
			CloseReplay();
			TestStage = 4;
			TestStep = 0;
			TestMark = TestTime;
		}
		break;

	case 4:
		if (InStep > 0.8f)
		{
			LogLiveState(TEXT("results after second close"));
			Note(TEXT("retrying the level"));
			Mode->StartAttempt();
			TestStage = 5;
			TestStep = 0;
			TestMark = TestTime;
		}
		break;

	case 5:
		if (TestStep == 0 && Mode->Phase == ETotalledPhase::Run && InStep > 0.5f)
		{
			LogLiveState(TEXT("second attempt running"));
			TestShot(TEXT("retry_run"));
			TestStep = 1;
		}
		if (RecState == ERecState::Ready && Mode->Phase == ETotalledPhase::Results && Mode->Hud->bShowResultPrompts)
		{
			LogLiveState(TEXT("second attempt results"));
			TestShot(TEXT("retry_results"));
			TestStage = 6;
			TestStep = 0;
			TestMark = TestTime;
		}
		break;

	case 6:
		if (TestStep == 0 && InStep > 0.5f)
		{
			OpenReplay();
			++TestOpens;
			SetCamera(EReplayCam::Live);
			Seek(CrashT + 0.6f);
			SetSpeedIndex(2);
			TestStep = 1;
			TestMark = TestTime;
		}
		else if (TestStep == 1 && InStep > 1.2f)
		{
			TestShot(TEXT("third_open"));
			TestStep = 2;
			TestMark = TestTime;
		}
		else if (TestStep == 2 && InStep > 0.3f)
		{
			CloseReplay();
			TestStage = 7;
			TestStep = 0;
			TestMark = TestTime;
		}
		break;

	case 7:
		if (InStep > 0.8f && TestStep == 0)
		{
			LogLiveState(TEXT("final"));
			UE_LOG(LogTotalled, Display, TEXT("ReplayTest done. Opens=%d Notes=%d"), TestOpens, TestNotes.Num());
			TestStep = 1;
			FPlatformMisc::RequestExit(false);
		}
		break;

	default:
		break;
	}
}
