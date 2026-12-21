#pragma once

#include "CoreMinimal.h"
#include "Components/DynamicMeshComponent.h"
#include "PhysicsEngine/SphereElem.h"
#include "Voxel/VoxelTypes.h"
#include "Voxel/VoxelModel.h"
#include "VoxelBodyComponent.generated.h"

class UVoxelBodyComponent;
struct FVoxMeshJob;

/** What one damage event did to a body. */
struct FVoxDamageEvent
{
	FVector WorldPoint = FVector::ZeroVector;
	/** Voxels this body lost in total, carved plus split off. */
	int32 Removed = 0;
	/** Voxels carved away at the impact. */
	int32 Carved = 0;
	int32 Glass = 0;
	int32 Fuel = 0;
	float Impulse = 0.0f;
	TWeakObjectPtr<AActor> Other;
	bool bExplosion = false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FVoxBodyDamagedDelegate, UVoxelBodyComponent*, const FVoxDamageEvent&);
DECLARE_MULTICAST_DELEGATE_FiveParams(FVoxBodyImpactDelegate, UVoxelBodyComponent*, AActor*, UPrimitiveComponent*, const FVector&, float);

/**
 * A destructible rigid body made of voxels.
 * Rendering is a greedy mesh with baked ambient occlusion; collision is a small set of boxes.
 * Impacts carve voxels out, throw the removed material as chunks and crumbs, and split off
 * anything that is no longer connected into new bodies.
 */
UCLASS()
class TOTALLED_API UVoxelBodyComponent : public UDynamicMeshComponent
{
	GENERATED_BODY()

public:
	UVoxelBodyComponent(const FObjectInitializer& ObjectInitializer);

	/** Build from a library model. Tint may be null for the model's default colour. */
	void InitFromModel(const TSharedRef<const FVoxelModel>& Model, const FColor* Tint);

	/** Build from a loose grid (broken-off chunks). */
	void InitFromGrid(FVoxelGrid&& InGrid, const TSharedPtr<const FVoxPaletteLUT>& InLUT, const FVector& InPivotVox, float InKgPerVoxel);

	/** Rebuild the render mesh right now, on the calling thread. */
	void RefreshMesh();
	/**
	 * Rebuild the render mesh on a worker thread and swap it in when it is ready, a frame or two later.
	 * For damage: the grid, collision and scoring are already up to date, only the picture lags.
	 */
	void RequestMeshRefresh();
	/** Swap in a finished background mesh. Returns true while a rebuild is still outstanding. Called by the voxel world. */
	bool PollMeshRefresh();
	/** Rebuild collision boxes. Velocities of a simulating body are preserved. */
	void RefreshCollision();

	FVector VoxToWorld(const FVector& V) const;
	FVector WorldToVox(const FVector& W) const;
	FVector VoxToLocal(const FVector& V) const { return (V - PivotVox) * Vox::Size; }

	/** Record a collision impulse. Damage is applied later by the voxel world, within a per-frame budget. */
	void AddImpact(const FVector& WorldPoint, float Impulse, AActor* Other);

	/** Apply the accumulated impacts. Returns true if voxels were removed. */
	bool ProcessPendingDamage();

	/**
	 * Remove voxels within RadiusVox of a world point.
	 * BurstSpeed throws fragments outwards from the centre.
	 */
	bool CarveSphere(const FVector& WorldCentre, float RadiusVox, float BurstSpeed, FVoxDamageEvent& InOutEvent);

	/** Fraction of the original voxels that are gone, 0..1. */
	float GetDamageFraction() const
	{
		return InitialSolid > 0 ? 1.0f - (float)CurrentSolid / (float)InitialSolid : 0.0f;
	}
	float GetVoxelMassKg() const { return FMath::Max(1.0f, CurrentSolid * KgPerVoxel); }
	bool HasPendingDamage() const { return PendingImpulse > 0.0f; }
	float GetPendingImpulse() const { return PendingImpulse; }

	// Data
	FVoxelGrid Grid;
	TSharedPtr<const FVoxPaletteLUT> LUT;
	FVector PivotVox = FVector::ZeroVector;
	int32 InitialSolid = 0;
	int32 CurrentSolid = 0;
	float KgPerVoxel = 1.0f;

	// Tuning
	/** Impulse (kg cm/s) needed to remove one voxel. */
	float ImpulsePerVoxel = 3200.0f;
	/** Impulses below this never cause damage. */
	float MinImpulse = 140000.0f;
	/** Hits against actors carrying this tag never cause damage (scripted traffic and the road it is steered along). */
	FName IgnoreDamageFromTag;
	/** Most voxels a single impact can carve. */
	int32 MaxCarvePerHit = 900;
	int32 MaxCollisionBoxes = 20;
	bool bFillCollision = true;
	bool bDamageable = true;
	/** Small debris: no further destruction, and no collision with other small debris. */
	bool bIsDebris = false;
	/** Fixed structures: only material still joined to the bottom layer stays up, the rest falls. */
	bool bAnchored = false;
	/** Extra collision spheres in component space (wheels). */
	TArray<FKSphereElem> ExtraSpheres;

	/** Fired after voxels have been removed. */
	FVoxBodyDamagedDelegate OnDamaged;
	/** Fired for every rigid body contact above a small threshold: body, other actor, other component, point, impulse. */
	FVoxBodyImpactDelegate OnImpact;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

private:
	struct FRemovedCell
	{
		FIntVector Cell;
		uint8 Value;
	};

	void ThrowFragments(const TArray<FRemovedCell>& Removed, const FVector& WorldCentre, float BurstSpeed);
	bool SplitIslands();
	void ApplyCommonSetup();
	void NotifyGridChanged();
	void StartMeshJob();

	/** Background mesh build in flight, if any. */
	TSharedPtr<FVoxMeshJob, ESPMode::ThreadSafe> MeshJob;
	/** GridVersion goes up whenever the grid changes; the mesh on screen shows MeshVersion. */
	uint32 GridVersion = 0;
	uint32 MeshVersion = 0;
	bool bMeshPollQueued = false;

	float PendingImpulse = 0.0f;
	FVector PendingPoint = FVector::ZeroVector;
	TWeakObjectPtr<AActor> PendingOther;
	bool bQueued = false;
	int32 CarvedSinceCollision = 0;
	bool bHitBound = false;
};
