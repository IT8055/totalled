#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Voxel/VoxelBodyComponent.h"
#include "LevelActors.generated.h"

class UDynamicMeshComponent;
class ATotalledGround;

/** Makes a readable name from a model id: "shop_terrace_a" becomes "SHOP TERRACE". */
FString MakeScoreName(FName ModelName);

/**
 * A destructible building. The model is cut into full-height bays, each its own voxel body,
 * so a hit only re-meshes the part of the building it touched. Material that loses its
 * connection to the ground breaks away and falls as rigid chunks.
 */
UCLASS()
class TOTALLED_API AVoxelStructure : public AActor
{
	GENERATED_BODY()

public:
	AVoxelStructure();

	bool InitStructure(FName InModelName);

	bool IsDamaged() const { return bDamaged; }
	float GetDamageFraction() const;
	/** Cost of the damage so far, in pounds. */
	float GetDamageValue() const;
	FVector GetCentre() const;
	/** World-space box around the whole building. */
	FBox GetWorldBox() const;
	/** Ease towards a see-through level, 0 solid .. 1 invisible. Used when the building hides the action. */
	void UpdateFade(float Target, float Dt);
	/**
	 * Where the line from A to B runs inside the building's own box (turned with the building, grown by Margin),
	 * as distances from A. False if the line misses the box.
	 */
	bool LineThroughBox(const FVector& A, const FVector& B, double Margin, double& OutEnter, double& OutExit) const;
	/** True if the point stands on the building's footprint, grown by Margin. */
	bool OverFootprint(const FVector& Point, double Margin) const;
	/** True if the point is inside the building's own box, grown by Margin. */
	bool HoldsPoint(const FVector& Point, double Margin) const;

	FName ModelName;
	FString DisplayName;
	float BaseValue = 100000.0f;

private:
	void HandleBayDamaged(UVoxelBodyComponent* Body, const FVoxDamageEvent& Event);

	UPROPERTY()
	TArray<TObjectPtr<UVoxelBodyComponent>> Bays;

	int32 InitialSolid = 0;
	FVector HalfSize = FVector::ZeroVector;
	bool bDamaged = false;
	float Fade = 0.0f;
	float FadeScale = 1.0f;
	float FadeApplied = 0.0f;
	/** A building that stops blocking the view stays see-through for a moment, so a sight line grazing its edge does not make it flicker. */
	float FadeHold = 0.0f;
	float FadeHeld = 0.0f;
};

/** Street furniture: a free voxel body that starts asleep and scores when knocked about. */
UCLASS()
class TOTALLED_API AVoxelProp : public AActor
{
	GENERATED_BODY()

public:
	AVoxelProp();

	bool InitProp(FName InModelName, const FColor* Tint);

	bool IsDisturbed() const;
	float GetDamageValue() const;

	UPROPERTY()
	TObjectPtr<UVoxelBodyComponent> Body;

	FName ModelName;
	FString DisplayName;
	float BaseValue = 500.0f;

private:
	void HandleDamaged(UVoxelBodyComponent* InBody, const FVoxDamageEvent& Event);
	void Explode();

	FTransform StartTransform;
	FTimerHandle FuseTimer;
	int32 FuelLost = 0;
	bool bExploded = false;
};

/** Something moving that pedestrians should get out of the way of. */
struct FPedThreat
{
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	float Radius = 150.0f;
};

/**
 * A pedestrian. Purely visual (no collision): walks a route, runs from trouble, and dives
 * clear of anything heading its way, so nobody is ever hit.
 */
UCLASS()
class TOTALLED_API AVoxelPed : public AActor
{
	GENERATED_BODY()

public:
	AVoxelPed();

	virtual void Tick(float DeltaSeconds) override;

	/** BaseName is for example "ped_03"; poses are BaseName + "_stand", "_walk_a", "_walk_b", "_dive". */
	bool InitPed(const FString& BaseName, const TArray<FVector2D>& InRoute, float InStartDist, float InSpeed, bool bReverse, int32 InSeed);

	/** The crash has started somewhere: run away from it after a short, per-person delay. */
	void Alarm(const FVector& Where);

	bool WasScared() const { return bScared; }
	bool HasDived() const { return bDived; }

	/** Replay support: which pose is showing, and showing one without running the walk logic. */
	int32 GetPoseIndex() const { return CurrentPose; }
	void ShowPoseForReplay(int32 Index) { SetPose(Index); }

	/** Shared with every pedestrian by the level each frame. */
	const TArray<FPedThreat>* Threats = nullptr;
	TWeakObjectPtr<ATotalledGround> Ground;

private:
	enum class EState : uint8 { Walk, Flee, Dive, Down, Cower };

	void SetPose(int32 Index);
	void CheckThreats();
	void StartDive(const FVector& Away);
	void FaceDirection(const FVector2D& Dir, float Dt);

	UPROPERTY()
	TArray<TObjectPtr<UDynamicMeshComponent>> Poses;

	TArray<float> PoseHalfHeight;
	TArray<FVector2D> Route;
	TArray<float> RouteCum;
	float RouteLen = 0.0f;
	float RouteDist = 0.0f;
	float RouteDir = 1.0f;
	float WalkSpeed = 140.0f;

	EState State = EState::Walk;
	float StateTime = 0.0f;
	float AnimTime = 0.0f;
	float ThreatTimer = 0.0f;
	float AlarmDelay = -1.0f;
	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D FleeFrom = FVector2D::ZeroVector;
	FVector2D DiveFrom = FVector2D::ZeroVector;
	FVector2D DiveTo = FVector2D::ZeroVector;
	float Yaw = 0.0f;
	int32 CurrentPose = -1;
	int32 Seed = 0;
	bool bScared = false;
	bool bDived = false;
};
