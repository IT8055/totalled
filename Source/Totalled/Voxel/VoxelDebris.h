#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VoxelDebris.generated.h"

class UInstancedStaticMeshComponent;
class USceneComponent;

/** A burning or smoking spot attached to a component. */
struct FVoxEmitter
{
	TWeakObjectPtr<USceneComponent> Attach;
	FVector LocalOffset = FVector::ZeroVector;
	float Remaining = 0.0f;
	float FireRate = 0.0f;
	float SmokeRate = 0.0f;
	float Accum = 0.0f;
	float SizeCm = 60.0f;
};

/** State of one loose crumb at a moment where its motion changed (spawn, bounce, rest, shrink, gone). */
struct FVoxCrumbKey
{
	FVector3f Pos = FVector3f::ZeroVector;
	FVector3f Vel = FVector3f::ZeroVector;
	FQuat4f Rot = FQuat4f::Identity;
	FVector3f AngVel = FVector3f::ZeroVector;
	float Size = 15.0f;
	/** 0 gone, 1 flying, 2 resting, 3 shrinking away. */
	uint8 State = 1;
};

/** Everything needed to redraw one effect cube (fire, smoke, sparks, dust) over its whole life. */
struct FVoxFxSpawn
{
	FVector3f Pos = FVector3f::ZeroVector;
	FVector3f Vel = FVector3f::ZeroVector;
	FQuat4f Rot = FQuat4f::Identity;
	FVector3f AngVel = FVector3f::ZeroVector;
	float Size0 = 0.0f;
	float Size1 = 0.0f;
	float Life = 1.0f;
	float Gravity = 0.0f;
	float Drag = 0.0f;
	FLinearColor Color0 = FLinearColor::White;
	FLinearColor Color1 = FLinearColor::White;
	float Emissive0 = 0.0f;
	float Emissive1 = 0.0f;
};

/** Watches loose debris for the replay recorder. Slots are indices into the crumb and effect pools. */
class IVoxelDebrisObserver
{
public:
	virtual ~IVoxelDebrisObserver() = default;
	virtual void OnCrumbSpawned(int32 Slot, const FVoxCrumbKey& Key, const FLinearColor& Color, float Emissive) = 0;
	virtual void OnCrumbChanged(int32 Slot, const FVoxCrumbKey& Key) = 0;
	virtual void OnFxSpawned(int32 Slot, const FVoxFxSpawn& Spawn) = 0;
	virtual void OnDebrisCleared() = 0;
};

/**
 * Cheap voxel debris and effects: thousands of loose cubes drawn with two instanced meshes.
 * Crumbs bounce off the world using a budget of line traces; effect cubes (fire, smoke, sparks) have no collision.
 * This keeps small debris out of the rigid body solver, which is reserved for chunks big enough to matter.
 */
UCLASS()
class TOTALLED_API AVoxelDebris : public AActor
{
	GENERATED_BODY()

public:
	AVoxelDebris();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** A loose voxel that falls, bounces and comes to rest. */
	void SpawnCrumb(const FVector& Pos, const FVector& Vel, const FColor& Color, float Emissive = 0.0f, float SizeCm = 15.0f);

	/** Share of the usual sparks, fire and smoke to spawn (0.5 to 1). The voxel world lowers it when frames run long. */
	float DetailScale = 1.0f;
	int32 ScaledCount(int32 Count) const { return FMath::Max(1, FMath::RoundToInt32(Count * DetailScale)); }

	/** Fireball, flash cubes, smoke column and sparks. */
	void SpawnExplosion(const FVector& Pos, float RadiusCm);
	// A ring of dust racing out along the ground to RadiusCm, so the reach of a big blast can be seen.
	void SpawnShockwave(const FVector& Pos, float RadiusCm);
	void SpawnSparks(const FVector& Pos, const FVector& Dir, int32 Count, float Speed = 900.0f);
	void SpawnSmokePuff(const FVector& Pos, int32 Count, float SizeCm = 40.0f, const FColor& Color = FColor(70, 70, 74));
	void SpawnDust(const FVector& Pos, int32 Count, const FColor& Color);
	void SpawnFire(const FVector& Pos, int32 Count, float SizeCm = 30.0f);

	/** Keep a component burning and smoking for a while. */
	void AddEmitter(USceneComponent* Attach, const FVector& LocalOffset, float Duration, float FireRate, float SmokeRate, float SizeCm = 60.0f);

	void ClearAll();

	int32 GetNumActiveCrumbs() const { return ActiveCrumbs.Num(); }
	int32 GetNumActiveFx() const { return ActiveFx.Num(); }

	static constexpr int32 MaxCrumbs = 5000;
	static constexpr int32 MaxFx = 3000;

	/** Optional watcher (the replay recorder). Not owned. */
	IVoxelDebrisObserver* Observer = nullptr;

private:
	struct FCrumb
	{
		FVector3f Pos;
		FVector3f Vel;
		FQuat4f Rot;
		FVector3f AngVel;
		float Size;
		float Age;
		float RestTime;
		uint8 State; // 0 free, 1 flying, 2 resting, 3 shrinking
		bool bOnDynamic;
	};

	struct FFxCube
	{
		FVector3f Pos;
		FVector3f Vel;
		FQuat4f Rot;
		FVector3f AngVel;
		float Size0;
		float Size1;
		float Age;
		float Life;
		float Gravity;
		float Drag;
		FLinearColor Color0;
		FLinearColor Color1;
		float Emissive0;
		float Emissive1;
		bool bActive;
	};

	void SpawnFxCube(const FVector& Pos, const FVector& Vel, float Size0, float Size1, float Life,
		const FLinearColor& Color0, const FLinearColor& Color1, float Emissive0, float Emissive1, float Gravity, float Drag);

	void TickCrumbs(float Dt);
	void TickFx(float Dt);
	void TickEmitters(float Dt);

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CrumbISM;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FxISM;

	TArray<FCrumb> Crumbs;
	TArray<int32> ActiveCrumbs;
	int32 CrumbCursor = 0;

	TArray<FFxCube> Fx;
	TArray<int32> ActiveFx;
	int32 FxCursor = 0;

	TArray<FVoxEmitter> Emitters;
	uint32 FrameCounter = 0;
	FRandomStream Rng;
};
