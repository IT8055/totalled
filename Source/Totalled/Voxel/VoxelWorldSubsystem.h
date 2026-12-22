#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/Actor.h"
#include "UObject/Interface.h"
#include "Voxel/VoxelBodyComponent.h"
#include "VoxelWorldSubsystem.generated.h"

class AVoxelDebris;

/** Implemented by actors that want to handle explosions themselves (buildings, vehicles). */
UINTERFACE()
class UVoxelExplodable : public UInterface
{
	GENERATED_BODY()
};

class IVoxelExplodable
{
	GENERATED_BODY()

public:
	/** Return true if the actor fully handled the blast (the default per-body handling is then skipped). */
	virtual bool ApplyVoxelExplosion(const FVector& Location, float RadiusCm, float Strength, AActor* Source) = 0;
};

/** A broken-off piece: just a voxel body with nothing else attached. */
UCLASS()
class TOTALLED_API AVoxelChunk : public AActor
{
	GENERATED_BODY()

public:
	AVoxelChunk();

	UPROPERTY()
	TObjectPtr<UVoxelBodyComponent> Body;

	double SpawnTime = 0.0;
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FVoxExplosionDelegate, const FVector&, float, AActor*);
DECLARE_MULTICAST_DELEGATE_OneParam(FVoxBodyMeshDelegate, UVoxelBodyComponent*);

/**
 * Per-world hub for voxel destruction: spreads damage work across frames, owns the debris
 * renderer, spawns and retires chunk bodies, and runs explosions.
 */
UCLASS()
class TOTALLED_API UVoxelWorldSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UVoxelWorldSubsystem* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	void QueueDamage(UVoxelBodyComponent* Body);
	/** A body with a background mesh build in flight: it is polled every frame until the mesh has been swapped in. */
	void QueueMeshPoll(UVoxelBodyComponent* Body);

	AVoxelDebris* GetDebris();

	/** No more chunks this frame once their count or the time they have cost is used up: the fragments fall as crumbs instead. */
	bool CanSpawnChunk() const;

	/**
	 * How much loose detail the machine can afford right now: 1 is everything, lower sheds crumbs, sparks, fire and smoke.
	 * Only things nothing can collide with are shed, so the crash itself plays out the same on a slow machine.
	 * It falls when a frame runs over FrameBudgetMs and creeps back while there is room to spare.
	 */
	float GetDetail() const { return Detail; }
	/** A budget for loose detail scaled by the current detail, never below Floor. */
	int32 ScaleBudget(int32 Full, int32 Floor) const { return FMath::Max(Floor, FMath::RoundToInt32(Full * Detail)); }

	/** Spawn a simulating chunk. GridOrigin is the world transform of the grid's (0,0,0) corner. */
	UVoxelBodyComponent* SpawnChunk(FVoxelGrid&& Grid, const TSharedPtr<const FVoxPaletteLUT>& LUT, const FTransform& GridOrigin,
		const FVector& LinearVelocity, const FVector& AngularVelocityRad, float KgPerVoxel, bool bDamageable);

	/**
	 * Blast: spawns the fireball and pushes plain rigid bodies at once. Voxel bodies in range are carved and then
	 * pushed over the next few frames, within the carve budget. Strength is a velocity change in cm/s at the centre.
	 */
	// FireballCm sizes the fire and smoke; left negative it follows the blast radius.
	void Explode(const FVector& Location, float RadiusCm, float Strength, AActor* Source, float FireballCm = -1.0f);

	/** Remove all chunks and loose debris (level restart). */
	void ClearDebris();

	int32 GetNumChunks() const { return Chunks.Num(); }

	/** Fired for damage to any voxel body in the world. */
	FVoxBodyDamagedDelegate OnAnyDamage;
	FVoxExplosionDelegate OnExplosion;
	/** Fired whenever a voxel body rebuilds its render mesh, so an observer can see what changed (the replay recorder). */
	FVoxBodyMeshDelegate OnBodyMeshRefreshed;

	int32 MaxChunks = 280;
	int32 MaxChunksPerFrame = 24;
	int32 MaxCarvesPerFrame = 8;
	double CarveBudgetSeconds = 0.004;
	/** The most time one frame's flying chunks may take to spawn (s). */
	double ChunkSpawnBudgetSeconds = 0.002;
	/**
	 * The debris detail is steered to keep the busier of the game and render threads under this (ms). 60 fps is 16.7.
	 * -TotalledFrameBudgetMs=<n> overrides it, which is also how a slower processor is rehearsed on a fast one.
	 */
	float FrameBudgetMs = 13.5f;
	float MinDetail = 0.3f;
	/** The options screen's DEBRIS DETAIL: the governor never goes above this. 1 is no cap. */
	float MaxDetail = 1.0f;

private:
	void UpdateDetail();

	float Detail = 1.0f;
	float SmoothedFrameMs = 0.0f;
	bool bBudgetRead = false;
	double ChunkSpawnSecondsThisFrame = 0.0;

	/** Blast damage waiting for its share of a frame. The centre is kept in the body's own voxel space because the body keeps moving. */
	struct FPendingCarve
	{
		TWeakObjectPtr<UVoxelBodyComponent> Body;
		FVector CentreVox = FVector::ZeroVector;
		float RadiusVox = 0.0f;
		float Burst = 0.0f;
		FVoxDamageEvent Event;
		// The shove that follows the carve (scripted traffic only starts simulating once it has been damaged).
		FVector BlastLocation = FVector::ZeroVector;
		float BlastRadiusCm = 0.0f;
		float BlastStrength = 0.0f;
		float Falloff = 0.0f;
	};

	TArray<TWeakObjectPtr<UVoxelBodyComponent>> DamageQueue;
	TArray<FPendingCarve> BlastQueue;
	TArray<TWeakObjectPtr<UVoxelBodyComponent>> MeshPolls;

	UPROPERTY()
	TObjectPtr<AVoxelDebris> Debris;

	UPROPERTY()
	TArray<TObjectPtr<AVoxelChunk>> Chunks;

	int32 ChunksThisFrame = 0;
};
