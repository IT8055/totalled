// Ramp jumps for the driven vehicle: ride up a ramp cleanly, fly level, land on the wheels.
// Only active while a wheel is on a ramp, in the air after one, or settling after the landing, so flat road
// handling is untouched.

#include "Game/VoxelVehicle.h"
#include "Game/TotalledRampJump.h"
#include "Voxel/VoxelBodyComponent.h"
#include "Totalled.h"
#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"

namespace
{
	const FName RampJumpGroundTag(TEXT("Ground"));
	const FName RampJumpRampTag(TEXT("Ramp"));

	/** How hard the body may meet the road or a ramp while jumping before it counts as a crash, cm/s. */
	const float JumpGroundImpactLimit = 1400.0f;
	/** Normal ground impacts below this are ignored (the value VoxelVehicle used before ramps). */
	const float NormalGroundImpactLimit = 320.0f;
	/** Time after touch-down before the jump is scored and the normal rules return. */
	const float LandingGrace = 0.6f;
	/** Fastest the body may still be moving into the surface it lands on, cm/s. The springs take the rest. */
	const float LandingSinkSpeed = 250.0f;
	/** Pitch and roll follow the ramp surface this quickly, 1/s. */
	const float RampAlignRate = 12.0f;
	/** On the ramp, the heading is lined up with the ramp's at this rate, 1/s, when it is within the limit, degrees. */
	const float RampGuideRate = 8.0f;
	const float RampGuideMaxOff = 15.0f;
	/** Off the ramp for less than this before a wheel is back on it is a bounce, not a jump, seconds. */
	const float RampBounceTime = 0.15f;
	/** In the air: how far the nose follows the flight path, and the limit, degrees. */
	const float AirPitchFollow = 0.5f;
	const float AirPitchLimit = 12.0f;
	const float AirAlignRate = 3.0f;
	const float AirBlendRate = 4.0f;

	constexpr float CmsToMphJump = 0.0223694f;
}

void AVoxelVehicle::RampWheelHit(const FHitResult& Hit, float Comp)
{
	if (Hit.ImpactNormal.Z < 0.5)
	{
		return;
	}
	++RampJump.TouchWheels;
	RampJump.TouchNormalSum += Hit.ImpactNormal;
	const AActor* HitActor = Hit.GetActor();
	if (HitActor && HitActor->ActorHasTag(RampJumpRampTag))
	{
		++RampJump.RampWheels;
		RampJump.RampNormalSum += Hit.ImpactNormal;
		RampJump.RampActor = HitActor;
	}
}

bool AVoxelVehicle::RampAllowsDownforce() const
{
	return RampJump.Phase == FRampJumpState::EPhase::None || RampJump.Phase == FRampJumpState::EPhase::Landing;
}

float AVoxelVehicle::RampGroundImpactLimit() const
{
	return RampJump.IsActive() ? JumpGroundImpactLimit : NormalGroundImpactLimit;
}

void AVoxelVehicle::TickRampJump(float Dt)
{
	FRampJumpState& J = RampJump;
	const FVector Loc = Body->GetComponentLocation();
	FVector Vel = Body->GetPhysicsLinearVelocity();
	J.PhaseTime += Dt;

	if (J.RampWheels > 0)
	{
		if (J.Phase == FRampJumpState::EPhase::Air && J.PhaseTime < RampBounceTime)
		{
			// A bounce on the deck (a long wheelbase meeting the toe), not a jump: carry on up the ramp.
			J.Phase = FRampJumpState::EPhase::OnRamp;
			J.PhaseTime = 0.0f;
		}
		else if (J.Phase == FRampJumpState::EPhase::Air)
		{
			// Came down on a ramp again (too slow to clear it): that was the jump.
			J.AirSeconds = J.PhaseTime;
			J.LandPos = Loc;
			J.Phase = FRampJumpState::EPhase::Landing;
			EndRampJump(true);
		}
		if (J.Phase != FRampJumpState::EPhase::OnRamp)
		{
			J.Phase = FRampJumpState::EPhase::OnRamp;
			J.PhaseTime = 0.0f;
			J.RampStartZ = (float)Loc.Z;
			if (const AActor* Ramp = J.RampActor.Get())
			{
				// How square the driver hit it: distance off the centre line and angle off the ramp's heading.
				const FVector Local = Ramp->GetActorTransform().InverseTransformPosition(Loc);
				const float YawOff = FRotator::NormalizeAxis((float)(GetActorRotation().Yaw - Ramp->GetActorRotation().Yaw));
				UE_LOG(LogTotalled, Display, TEXT("RAMP ENTER %s speed_mph=%.0f offset_cm=%.0f yaw_off=%.1f"), *ModelName.ToString(),
					Vel.Size() * CmsToMphJump, Local.Y, YawOff);
			}
		}
		J.SinceRamp = 0.0f;
		// The ramp is smooth: never carve the car on it.
		Body->IgnoreDamageFromTag = RampJumpGroundTag;

		const FVector N = J.RampNormalSum.GetSafeNormal();
		if (N.IsNearlyZero())
		{
			return;
		}
		// Ride the surface: turn the velocity along the ramp instead of letting the toe stop the car dead.
		const float Speed = (float)Vel.Size();
		const float IntoSurface = (float)FVector::DotProduct(Vel, N);
		if (IntoSurface < 0.0f && Speed > 100.0f)
		{
			Vel = (Vel - N * IntoSurface).GetSafeNormal() * Speed;
		}
		// The deck's rails and ruts line up a car that came on nearly square, so the flight goes where the ramp
		// points. A car that hits it at a real angle keeps its own line.
		const FVector AngVel = Body->GetPhysicsAngularVelocityInRadians();
		FVector Spin = N * FVector::DotProduct(AngVel, N);
		if (const AActor* Ramp = J.RampActor.Get())
		{
			const float RampYaw = (float)Ramp->GetActorRotation().Yaw;
			const float Guide = 1.0f - FMath::Exp(-Dt * RampGuideRate);
			const float VelOff = FRotator::NormalizeAxis(RampYaw - FMath::RadiansToDegrees(FMath::Atan2((float)Vel.Y, (float)Vel.X)));
			if (FMath::Abs(VelOff) < RampGuideMaxOff && Speed > 100.0f)
			{
				Vel = FRotator(0.0f, VelOff * Guide, 0.0f).RotateVector(Vel);
			}
			const float BodyOff = FRotator::NormalizeAxis(RampYaw - (float)GetActorRotation().Yaw);
			if (FMath::Abs(BodyOff) < RampGuideMaxOff)
			{
				Spin = N * (FMath::DegreesToRadians(BodyOff) * RampGuideRate);
			}
		}
		if (Speed > 100.0f)
		{
			Body->SetPhysicsLinearVelocity(Vel);
		}
		// Pitch and roll follow the ramp.
		const FVector Up = Body->GetUpVector();
		FVector Axis = FVector::UpVector;
		double Angle = 0.0;
		FQuat::FindBetweenNormals(Up, N).ToAxisAndAngle(Axis, Angle);
		Body->SetPhysicsAngularVelocityInRadians(Spin + Axis * (Angle * RampAlignRate));
		return;
	}

	switch (J.Phase)
	{
	case FRampJumpState::EPhase::OnRamp:
		J.SinceRamp += Dt;
		if (GroundedWheels == 0 && J.TouchWheels == 0)
		{
			J.Phase = FRampJumpState::EPhase::Air;
			J.PhaseTime = 0.0f;
			J.TakeoffPos = Loc;
			J.TakeoffSpeed = (float)Vel.Size();
			J.PeakZ = (float)Loc.Z;
			++J.Takeoffs;
		}
		else if (J.SinceRamp > 0.25f)
		{
			// Rolled off the side or the back of the ramp onto the road: no jump.
			J.Phase = FRampJumpState::EPhase::None;
			Body->IgnoreDamageFromTag = NAME_None;
		}
		break;

	case FRampJumpState::EPhase::Air:
	{
		J.PeakZ = FMath::Max(J.PeakZ, (float)Loc.Z);
		MaxAirHeight = FMath::Max(MaxAirHeight, (float)Loc.Z);
		if (J.TouchWheels > 0 && J.PhaseTime > 0.08f)
		{
			// Touch-down: the wheels' rays reach the ground a moment before the body does. Take most of the fall out
			// of the body here so the springs can hold the rest, and settle the tumble.
			J.AirSeconds = J.PhaseTime;
			J.LandPos = Loc;
			J.Phase = FRampJumpState::EPhase::Landing;
			J.PhaseTime = 0.0f;
			const FVector N = J.TouchNormalSum.GetSafeNormal();
			const float Into = (float)FVector::DotProduct(Vel, N);
			if (Into < -LandingSinkSpeed)
			{
				Vel -= N * (Into + LandingSinkSpeed);
				Body->SetPhysicsLinearVelocity(Vel);
			}
			const FVector AngVel = Body->GetPhysicsAngularVelocityInRadians();
			const FVector Spin = N * FVector::DotProduct(AngVel, N);
			Body->SetPhysicsAngularVelocityInRadians(Spin + (AngVel - Spin) * 0.3f);
			break;
		}
		if (J.PhaseTime > 10.0f)
		{
			// Fell off the world or stuck on something: give up on it.
			EndRampJump(false);
			break;
		}
		// Fly level: the nose follows the flight path a little, the wings stay flat, the yaw is left alone.
		const FQuat Q = Body->GetComponentQuat();
		const FRotator Rot = Q.Rotator();
		const float Climb = FMath::RadiansToDegrees(FMath::Atan2((float)Vel.Z, (float)FVector(Vel.X, Vel.Y, 0.0).Size()));
		const float WantPitch = FMath::Clamp(Climb * AirPitchFollow, -AirPitchLimit, AirPitchLimit);
		const FQuat Target = FRotator(WantPitch, Rot.Yaw, 0.0f).Quaternion();
		FQuat Delta = Target * Q.Inverse();
		Delta.EnforceShortestArcWith(FQuat::Identity);
		FVector Axis = FVector::UpVector;
		double Angle = 0.0;
		Delta.ToAxisAndAngle(Axis, Angle);
		const FVector AngVel = Body->GetPhysicsAngularVelocityInRadians();
		const FVector Yaw = FVector::UpVector * AngVel.Z;
		const FVector Want = Yaw + Axis * (Angle * AirAlignRate);
		const float Blend = 1.0f - FMath::Exp(-Dt * AirBlendRate);
		Body->SetPhysicsAngularVelocityInRadians(FMath::Lerp(AngVel, Want, (double)Blend));
		break;
	}

	case FRampJumpState::EPhase::Landing:
		if (J.PhaseTime >= LandingGrace)
		{
			int32 Attached = 0;
			for (const FWheel& W : Wheels)
			{
				Attached += W.bAttached ? 1 : 0;
			}
			const bool bUpright = Body->GetUpVector().Z > 0.7;
			EndRampJump(Health > 0.0f && bUpright && GroundedWheels * 2 >= FMath::Max(Attached, 2));
		}
		break;

	default:
		break;
	}
}

void AVoxelVehicle::EndRampJump(bool bDriveable)
{
	FRampJumpState& J = RampJump;
	if (J.Phase == FRampJumpState::EPhase::Air || J.Phase == FRampJumpState::EPhase::Landing)
	{
		const FVector Loc = Body->GetComponentLocation();
		if (J.Phase == FRampJumpState::EPhase::Air)
		{
			J.AirSeconds = J.PhaseTime;
			J.LandPos = Loc;
		}
		J.Last.TakeoffMph = J.TakeoffSpeed * CmsToMphJump;
		J.Last.AirSeconds = J.AirSeconds;
		J.Last.DistanceM = (float)FVector::Dist2D(J.TakeoffPos, J.LandPos) / 100.0f;
		J.Last.PeakM = FMath::Max(0.0f, J.PeakZ - J.RampStartZ) / 100.0f;
		J.Last.bLanded = J.Phase == FRampJumpState::EPhase::Landing;
		J.Last.bDriveable = bDriveable;
		++J.Completed;
	}
	if (J.Phase != FRampJumpState::EPhase::None && Mode == EVehicleMode::Driven)
	{
		Body->IgnoreDamageFromTag = NAME_None;
	}
	J.Phase = FRampJumpState::EPhase::None;
	J.PhaseTime = 0.0f;
}
