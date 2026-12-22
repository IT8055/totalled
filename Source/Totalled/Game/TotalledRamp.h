#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/TotalledHudState.h"
#include "TotalledRamp.generated.h"

class UDynamicMeshComponent;
class AVoxelVehicle;
struct FLevelRamp;

/**
 * A jump ramp ("ramps" in the level file). The collision is an invisible smooth wedge, solid and fixed, tagged
 * "Ground" and "Ramp"; the dressing is a display-only voxel model that follows the same profile (see
 * Tools/voxel_props/models/ramps.py). The actor sits at the toe, facing up the ramp.
 */
UCLASS()
class TOTALLED_API ATotalledRamp : public AActor
{
	GENERATED_BODY()

public:
	ATotalledRamp();

	/** Where to spawn the ramp: on the toe, facing up the ramp. GroundZ is the road height at the toe, cm. */
	static FTransform GetSpawnTransform(const FLevelRamp& Def, float GroundZ);
	/** Build the wedge and the dressing. Spawn at GetSpawnTransform first: the ramp is static and cannot move. */
	void InitRamp(const FLevelRamp& Def);

	/** Surface height above the toe at a distance along the ramp, cm (the profile the voxel model follows). */
	static float ProfileZ(float Along, float Length, float Height, float Toe);

private:
	UPROPERTY()
	TObjectPtr<UDynamicMeshComponent> Collision;

	UPROPERTY()
	TObjectPtr<UDynamicMeshComponent> Visual;
};

/**
 * Watches the player's vehicle for ramp jumps: a call-out with the distance, a sound, one log line per jump,
 * and the AIR TIME total for the results. Owned by the game mode.
 */
class TOTALLED_API FTotalledRampJumps
{
public:
	void Reset(const UObject* InWorldContext, const TSharedPtr<FTotalledHudState>& InHud, const FString& InLevelId,
		FName InVehicleId, const AVoxelVehicle* Player);
	void Tick(const AVoxelVehicle* Player, ETotalledPhase Phase);

	/** Jumps that earned a bonus this attempt, and what they are worth. */
	int32 GetJumpCount() const { return Jumps; }
	int32 GetBonusTotal() const { return (int32)FMath::Min<int64>(Bonus, MAX_int32); }

	/** Bonus for one jump, pounds. Zero for a hop too small to count. */
	static int32 JumpBonus(float DistanceM, float AirSeconds);

private:
	TWeakObjectPtr<const UObject> WorldContext;
	TWeakPtr<FTotalledHudState> Hud;
	FString LevelId;
	FName VehicleId;
	TWeakObjectPtr<const AVoxelVehicle> Seen;
	int32 SeenTakeoffs = 0;
	int32 SeenDone = 0;
	int32 Jumps = 0;
	int64 Bonus = 0;
};
