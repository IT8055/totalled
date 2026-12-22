#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/LevelDef.h"
#include "Game/LevelActors.h"
#include "Game/VoxelVehicle.h"
#include "TotalledLevel.generated.h"

class ATotalledGround;
class ATotalledBoostPads;
class ATotalledRamp;
class ATotalledBackdrop;

/** One damaged thing, as the tally sees it. */
struct FScoreItem
{
	FString Name;
	int32 Value = 0;
	FVector Location = FVector::ZeroVector;
	/** Rough size in cm, used to frame it with the camera. */
	float Radius = 300.0f;
	/** 0 street furniture, 1 cars, 2 big vehicles and buildings. */
	int32 Tier = 0;
	bool bVehicle = false;
	bool bExploded = false;
	TWeakObjectPtr<AActor> Actor;
};

/**
 * Builds a level from its definition and runs the scripted parts: traffic arriving on schedule,
 * signals, pedestrians. Everything is driven from one clock so each attempt plays out the same way
 * until the player changes it.
 */
UCLASS()
class TOTALLED_API ATotalledLevel : public AActor
{
	GENERATED_BODY()

public:
	ATotalledLevel();

	virtual void Tick(float DeltaSeconds) override;

	bool BuildLevel(const FString& LevelId, FString& OutError);
	/** Put everything back for another attempt. Only things that were touched are rebuilt. */
	void ResetLevel();
	/** Remove everything this level spawned. */
	void Teardown();
	/** End of the countdown: the player's car is let go at its starting speed. */
	void ReleasePlayer();
	/** Tell pedestrians the crash has started. */
	void Alarm(const FVector& Where);

	/** Which roster vehicle the player gets (a TotalledGarage id). Takes effect when the level next spawns its traffic. */
	void SetPlayerVehicle(FName Id) { PlayerVehicleId = Id; }
	FName GetPlayerVehicleId() const { return PlayerVehicleId; }
	const FString& GetPlayerNoun() const { return PlayerNoun; }

	const FLevelDef& GetDef() const { return *Def; }
	AVoxelVehicle* GetPlayer() const { return Player; }
	ATotalledGround* GetGround() const { return Ground; }
	ATotalledBoostPads* GetBoostPads() const { return BoostPads; }
	/** The scenery around the route; null if the level has none. */
	ATotalledBackdrop* GetBackdrop() const { return Backdrop; }
	float GetLevelTime() const { return LevelTime; }
	int32 GetVehiclesInvolved() const { return VehiclesInvolved; }
	int32 GetExplosions() const { return Explosions; }
	int32 GetPedsScared() const;
	int32 GetPedsDived() const;
	const TArray<TObjectPtr<AVoxelVehicle>>& GetVehicles() const { return Vehicles; }
	const TArray<TObjectPtr<AVoxelStructure>>& GetStructures() const { return Structures; }
	const TArray<TObjectPtr<AVoxelProp>>& GetProps() const { return Props; }
	/** The gold jackpot vehicle of this attempt. Null until it has spawned, and again once it has left the map. */
	AVoxelVehicle* GetJackpotVehicle() const { return JackpotVehicle.Get(); }
	void CollectScoreItems(TArray<FScoreItem>& Out) const;
	/** True once nothing in the pile-up is moving much any more. */
	bool IsSettled() const;

	FVehicleEvent OnVehicleInvolved;
	FVehicleEvent OnVehicleExploded;
	FVehicleEvent OnPlayerTotalled;

private:
	struct FPlaced
	{
		FName Model;
		FVector Pos = FVector::ZeroVector;
		float Yaw = 0.0f;
		bool bHasTint = false;
		FColor Tint = FColor::White;
	};
	struct FPendingSpawn
	{
		int32 Index = 0;
		float Time = 0.0f;
	};

	AVoxelVehicle* SpawnVehicle(FName Model, const FColor* Tint, const FVector& Pos, float Yaw);
	bool SpawnTraffic(const FLevelTrafficSpawn& Spawn, bool bCheckClear);
	/** A train ("freight_loco+container_wagon+..."): its units coupled end to end on one lane. TotalledLevel_Train.cpp. */
	bool SpawnTrain(const FLevelTrafficSpawn& Spawn, const TSharedPtr<FRailPath>& Lane, bool bCheckClear);
	AVoxelStructure* SpawnStructure(const FPlaced& P);
	AVoxelProp* SpawnProp(const FPlaced& P);
	void SpawnDynamic();
	void HandleInvolved(AVoxelVehicle* Vehicle);
	void HandleExploded(AVoxelVehicle* Vehicle);
	void HandleTotalled(AVoxelVehicle* Vehicle);

	TSharedPtr<FLevelDef> Def;
	FName PlayerVehicleId = TEXT("coupe");
	FString PlayerNoun = TEXT("CAR");

	UPROPERTY()
	TObjectPtr<ATotalledGround> Ground;

	UPROPERTY()
	TObjectPtr<ATotalledBoostPads> BoostPads;

	UPROPERTY()
	TObjectPtr<ATotalledBackdrop> Backdrop;

	UPROPERTY()
	TObjectPtr<AVoxelVehicle> Player;

	UPROPERTY()
	TArray<TObjectPtr<AVoxelVehicle>> Vehicles;

	UPROPERTY()
	TArray<TObjectPtr<AVoxelStructure>> Structures;

	UPROPERTY()
	TArray<TObjectPtr<AVoxelProp>> Props;

	UPROPERTY()
	TArray<TObjectPtr<AVoxelPed>> Peds;

	UPROPERTY()
	TArray<TObjectPtr<ATotalledRamp>> Ramps;

	TArray<FPlaced> StructureSpawns;
	TArray<FPlaced> PropSpawns;
	TArray<FPendingSpawn> Pending;
	TArray<FPedThreat> Threats;

	/** Index into Def->Traffic of the jackpot vehicle (-1 none), chosen once per level load. */
	int32 JackpotTraffic = -1;
	TWeakObjectPtr<AVoxelVehicle> JackpotVehicle;

	float LevelTime = 0.0f;
	int32 NextTrafficIndex = 0;
	int32 VehiclesInvolved = 0;
	int32 Explosions = 0;
};
