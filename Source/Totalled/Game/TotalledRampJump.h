#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;

/** One jump off a ramp by a driven vehicle, filled in once the landing has settled or the vehicle was wrecked. */
struct FRampJumpRecord
{
	float TakeoffMph = 0.0f;
	float AirSeconds = 0.0f;
	/** Ground distance from take-off to touch-down, metres. */
	float DistanceM = 0.0f;
	/** Highest the body got above where it started up the ramp, metres. */
	float PeakM = 0.0f;
	/** Came down on its wheels (it may still have hit something straight after). */
	bool bLanded = false;
	/** Upright, on its wheels and not wrecked once the landing had settled. */
	bool bDriveable = false;
};

/**
 * Driven-mode state for riding up a ramp, flying off it and landing. Lives in AVoxelVehicle; the logic is in
 * VoxelVehicleJump.cpp. Ramps are actors tagged "Ramp" (see ATotalledRamp).
 */
struct FRampJumpState
{
	enum class EPhase : uint8
	{
		None,
		/** At least one wheel is on a ramp. */
		OnRamp,
		/** Left a ramp with no wheel on anything. */
		Air,
		/** Just landed: a short grace while the suspension settles. */
		Landing
	};

	EPhase Phase = EPhase::None;
	float PhaseTime = 0.0f;
	float SinceRamp = 0.0f;

	// Wheel trace results for this tick.
	int32 RampWheels = 0;
	int32 TouchWheels = 0;
	FVector RampNormalSum = FVector::ZeroVector;
	FVector TouchNormalSum = FVector::ZeroVector;
	/** The ramp a wheel last touched. */
	TWeakObjectPtr<const AActor> RampActor;

	// The jump in progress.
	float RampStartZ = 0.0f;
	FVector TakeoffPos = FVector::ZeroVector;
	float TakeoffSpeed = 0.0f;
	float PeakZ = 0.0f;
	float AirSeconds = 0.0f;
	FVector LandPos = FVector::ZeroVector;

	// Totals for the life of the vehicle.
	int32 Takeoffs = 0;
	int32 Completed = 0;
	FRampJumpRecord Last;

	void BeginTick()
	{
		RampWheels = 0;
		TouchWheels = 0;
		RampNormalSum = FVector::ZeroVector;
		TouchNormalSum = FVector::ZeroVector;
	}

	bool IsActive() const { return Phase != EPhase::None; }
	bool IsAirborne() const { return Phase == EPhase::Air; }
};
