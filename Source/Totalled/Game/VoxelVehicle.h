#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Game/RailPath.h"
#include "Game/TotalledGarage.h"
#include "Game/TotalledRampJump.h"
#include "Voxel/VoxelBodyComponent.h"
#include "VoxelVehicle.generated.h"

class UDynamicMeshComponent;
class UAudioComponent;
class AVoxelVehicle;

enum class EVehicleMode : uint8
{
	/** Resting where it was placed, a normal rigid body. */
	Parked,
	/** Scripted traffic following a lane at a scripted speed. Still a dynamic body, so impacts are physical. */
	Rail,
	/** Driven by the player on raycast suspension. */
	Driven,
	/** Crashed: a free rigid body. */
	Wreck
};

struct FVehicleInput
{
	float Throttle = 0.0f;
	float Brake = 0.0f;
	float Steer = 0.0f;
	bool bHandbrake = false;
	bool bBoost = false;
	/** Camera-relative push applied to the wreck after the crash. */
	FVector WreckPush = FVector::ZeroVector;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FVehicleEvent, AVoxelVehicle*);

UCLASS()
class TOTALLED_API AVoxelVehicle : public APawn
{
	GENERATED_BODY()

public:
	AVoxelVehicle();

	virtual void Tick(float DeltaSeconds) override;

	/** Build the vehicle from a library model. Returns false if the model is missing. */
	bool InitVehicle(FName ModelName, const FColor* Tint);

	void StartParked();
	/** InInitialSpeed below zero means start at cruise speed. */
	void StartRail(const TSharedPtr<const FRailPath>& InPath, float InS, float InSpeed, float InInitialSpeed = -1.0f);
	/** Trailers: stay a fixed distance behind the leader while it is on its lane, and crash when it crashes. */
	void FollowLeader(AVoxelVehicle* InLeader, float InOffset);
	/** Hold the player's car still until the countdown ends. */
	void HoldAtStart();
	float GetRailS() const { return RailS; }
	float GetHalfWidth() const { return HalfWidth; }
	FVector GetHitchWorld() const;
	void StartDriven(float InitialSpeed);
	/** Player vehicles: how this one drives (call after InitVehicle, before StartDriven), and what the HUD calls it. */
	void ApplyPlayerTune(const FPlayerTune& InTune, const FString& InNoun);
	const FPlayerTune& GetTune() const { return DriveTune; }
	void BecomeWreck();
	/** Player only, while driven: a boost pad kick. Lifts the speed towards 115% of this car's boost top speed and holds that limit for a moment. */
	void ApplyBoostPad();

	/** Start burning; the vehicle explodes when the fuse runs out. */
	void Ignite(float Fuse);
	// FireballScale sizes the fire, smoke and flash apart from the blast itself: a bigger show without a bigger reach.
	void ExplodeNow(float RadiusScale = 1.0f, float FireballScale = 1.0f);

	EVehicleMode GetMode() const { return Mode; }
	bool IsInvolved() const { return bInvolved; }
	bool HasExploded() const { return bExploded; }
	bool IsOnFire() const { return bOnFire; }
	FName GetModelName() const { return ModelName; }
	FName GetCategory() const { return Category; }
	const FString& GetDisplayName() const { return DisplayName; }
	float GetBaseValue() const { return BaseValue; }
	/** Cost of the damage so far, in pounds. */
	float GetDamageValue() const;
	float GetForwardSpeed() const;
	float GetHealth01() const { return FMath::Clamp(Health / 100.0f, 0.0f, 1.0f); }
	float GetBoost01() const { return FMath::Clamp(BoostFuel, 0.0f, 1.0f); }
	bool IsBoosting() const { return bBoosting; }
	float GetHalfLength() const { return HalfLength; }
	float GetRailSpeed() const { return RailSpeed; }
	bool IsGrounded() const { return GroundedWheels > 0; }
	float GetMaxAirHeight() const { return MaxAirHeight; }
	/** Ramp jumps (VoxelVehicleJump.cpp): take-offs so far, jumps finished so far, and the last finished one. */
	int32 GetRampTakeoffs() const { return RampJump.Takeoffs; }
	int32 GetRampJumpsDone() const { return RampJump.Completed; }
	const FRampJumpRecord& GetLastRampJump() const { return RampJump.Last; }

	/** Replay support: wheel visuals, their unwrapped spin in degrees, and the model each one shows. */
	int32 GetNumWheelVisuals() const { return WheelVisuals.Num(); }
	UDynamicMeshComponent* GetWheelVisual(int32 Index) const;
	double GetWheelSpinTotal(int32 Index) const { return Wheels.IsValidIndex(Index) ? Wheels[Index].SpinTotal : 0.0; }
	TSharedPtr<const FVoxelModel> GetWheelModel(int32 Index) const;
	/** Replay support: the rider sitting on a two wheeler until the crash throws them off, and the model they are drawn with. */
	UDynamicMeshComponent* GetRiderVisual() const { return RiderVisual; }
	TSharedPtr<const FVoxelModel> GetRiderModel() const { return RiderModelData; }

	UPROPERTY()
	TObjectPtr<UVoxelBodyComponent> Body;

	FVehicleInput Input;
	bool bIsPlayer = false;
	/** Seeds the small per-vehicle differences in reaction time and fuse length. */
	int32 TrafficIndex = 0;
	/** Clock used for traffic signals, advanced by the game mode. */
	float SignalTime = 0.0f;
	/** How far ahead a driver notices trouble, and how long they take to react. */
	float SightDistance = 2200.0f;
	float ReactionTime = 0.9f;

	/** First time this vehicle is damaged or knocked off its lane. */
	FVehicleEvent OnInvolved;
	/** Player only: health reached zero. */
	FVehicleEvent OnTotalled;
	FVehicleEvent OnExploded;
	FVehicleEvent OnRailFinished;

private:
	struct FWheel
	{
		FVector LocalPos = FVector::ZeroVector;
		float Radius = 30.0f;
		bool bSteer = false;
		bool bDrive = false;
		bool bAttached = true;
		/** An invisible outrigger that holds a two wheeler up: no model, no collision, never comes off. */
		bool bVirtual = false;
		float Spin = 0.0f;
		/** Spin without the wrap at 360, for the replay. */
		double SpinTotal = 0.0;
		float Compression = 0.0f;
		FIntVector MountCell = FIntVector::ZeroValue;
	};

	void TickRail(float Dt);
	void TickDriven(float Dt);
	void TickWreck(float Dt);
	void UpdateObstacle();
	void UpdateWheelVisuals(float Dt, float ForwardSpeed);
	void RebuildWheelSpheres(bool bInclude);
	void MarkInvolved();
	void DetachWheel(int32 Index);
	void CheckWheelMounts();
	void DetachRider();

	// Ramp jumps, in VoxelVehicleJump.cpp.
	void RampWheelHit(const FHitResult& Hit, float Comp);
	bool RampAllowsDownforce() const;
	float RampGroundImpactLimit() const;
	void TickRampJump(float Dt);
	void EndRampJump(bool bDriveable);

	void HandleBodyImpact(UVoxelBodyComponent* InBody, AActor* Other, UPrimitiveComponent* OtherComp, const FVector& Point, float Impulse);
	void HandleBodyDamaged(UVoxelBodyComponent* InBody, const FVoxDamageEvent& Event);

	UPROPERTY()
	TArray<TObjectPtr<UDynamicMeshComponent>> WheelVisuals;

	UPROPERTY()
	TObjectPtr<UDynamicMeshComponent> RiderVisual;

	TArray<FWheel> Wheels;
	FPlayerTune DriveTune;
	TSharedPtr<const FVoxelModel> RiderModelData;
	FVector RiderLocal = FVector::ZeroVector;
	TSharedPtr<const FVoxelModel> Model;
	TSharedPtr<const FRailPath> Path;

	EVehicleMode Mode = EVehicleMode::Parked;
	FName ModelName;
	FName Category;
	FString DisplayName;
	float BaseValue = 10000.0f;
	float HalfLength = 200.0f;
	float HalfWidth = 90.0f;
	float BodyHeight = 140.0f;
	float MassKg = 1200.0f;

	// Rail state
	float RailS = 0.0f;
	float RailSpeed = 0.0f;
	float CruiseSpeed = 1300.0f;
	float ObstacleDist = 1.0e9f;
	float ObstacleSpeed = 0.0f;
	bool bObstacleIsHazard = false;
	float HazardSeenFor = 0.0f;
	float ObstacleTimer = 0.0f;
	bool bPanicBraking = false;
	bool bHonked = false;
	TWeakObjectPtr<UAudioComponent> SkidAudio;
	TWeakObjectPtr<AVoxelVehicle> Leader;
	float LeaderOffset = 0.0f;
	bool bHasLeader = false;

	// Driven state
	float SteerAngle = 0.0f;
	float Health = 100.0f;
	/** The last knock that counted: when, and how hard (cm/s), so one scrape is not counted again every frame. */
	float LastKnockTime = -10.0f;
	float LastKnockDv = 0.0f;
	/** Velocity just before that knock began, and at the last step, for how much speed the whole knock takes off. */
	float KnockStartTime = -10.0f;
	FVector KnockStartVel = FVector::ZeroVector;
	FVector LastVel = FVector::ZeroVector;
	void CountKnock(float HitDv);
	/** The vehicle still on its lane that the car has just run into, if any, even with wreckage in between. */
	AVoxelVehicle* FindRunInto() const;
	float BoostFuel = 1.0f;
	bool bBoosting = false;
	int32 GroundedWheels = 0;
	float MaxAirHeight = 0.0f;
	/** Boost pad: seconds of raised speed limit left, seconds of easing back after it, and the limit itself (cm/s). */
	float PadHold = 0.0f;
	float PadEase = 0.0f;
	float PadLimit = 0.0f;
	FRampJumpState RampJump;

	// Damage state
	bool bInvolved = false;
	bool bOnFire = false;
	bool bExploded = false;
	float FuseRemaining = -1.0f;
	int32 FuelLost = 0;
	bool bPendingWheelCheck = false;
};
