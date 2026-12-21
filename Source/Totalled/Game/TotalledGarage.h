#pragma once

#include "CoreMinimal.h"

/**
 * How one player vehicle drives. Every figure is data: the defaults are the coupe's, so a vehicle that
 * leaves a field alone drives exactly like the coupe did before there was a choice.
 */
struct FPlayerTune
{
	/** Top speed without and with boost, cm/s. */
	float TopSpeed = 5400.0f;
	float BoostTopSpeed = 6700.0f;
	/** Engine acceleration without and with boost, cm/s2. */
	float EngineAccel = 1150.0f;
	float BoostAccel = 2000.0f;
	/** Seconds of boost a full tank lasts, and how quickly it refills (tank per second). */
	float BoostSeconds = 3.2f;
	float BoostRefill = 0.06f;
	/** Cornering acceleration full stick asks for at any speed, cm/s2. */
	float MaxCornering = 2800.0f;
	/** How hard the yaw help pulls the car round to what the front wheels ask for (rad/s2 per rad/s). */
	float YawGain = 9.0f;
	/** How quickly the front wheels follow the stick. */
	float SteerRate = 16.0f;
	/** Multiplies the health lost in a knock. Below 1 is tougher. */
	float DamageScale = 1.0f;
	/** If above zero, a knock hurts by its impulse over this mass instead of over the vehicle's own mass (the coupe's weight). */
	float HitMassRef = 0.0f;
	/** Multiplies the size of the earned detonation. */
	float BlastScale = 1.0f;
	/** Centre of mass lowered by this much (cm), and the height at which tyre forces act (cm above the road). */
	float ComDrop = 18.0f;
	float GripHeight = 24.0f;
	/** Downforce: extra push onto the road per speed squared, as a fraction of weight. */
	float Downforce = 0.00006f;

	// Chase camera: distance behind, height above, how far ahead it looks, and the height it looks at.
	float CamBack = 620.0f;
	float CamUp = 250.0f;
	float CamAhead = 380.0f;
	float CamLookZ = 95.0f;

	/** Two wheels in line: invisible outriggers hold it up, a roll stabiliser leans it into turns. */
	bool bBike = false;
	/** Lateral half spread and fore-aft half spread of the outriggers (cm), and their radius. */
	float OutriggerY = 28.0f;
	float OutriggerX = 85.0f;
	float OutriggerRadius = 18.0f;
	/** How far the frame rides above the road (cm). */
	float OutriggerClearance = 6.0f;
	/** Rider model drawn on the vehicle, if any, and where its box sits on the vehicle's grid (voxels). */
	FName RiderModel;
	FVector RiderOffsetVox = FVector::ZeroVector;
};

/** One entry of the roster. */
struct FGarageVehicle
{
	FName Id;
	/** Shown on the select screen, for example "DOUBLE-DECKER BUS". */
	FString Name;
	/** What the HUD calls it: "YOUR BUS", "BUS HEALTH". */
	FString Noun;
	FString Blurb;
	FName Model;
	/** The level whose medal opens it. None with an empty medal is the starter, None with a medal means that medal on every level. */
	FName UnlockLevel;
	/** "", "GOLD" or "PLATINUM". */
	FString UnlockMedal;
	FPlayerTune Tune;
};

/** The four select screen bars, 0..1. */
struct FGarageStats
{
	float Speed = 0.0f;
	float Handling = 0.0f;
	float Smash = 0.0f;
	float Tough = 0.0f;
};

namespace TotalledGarage
{
	const TArray<FGarageVehicle>& All();
	const FGarageVehicle* Find(FName Id);
	/** The coupe. */
	const FGarageVehicle& Starter();

	/** 0 none, 1 bronze, 2 silver, 3 gold, 4 platinum. */
	int32 MedalRank(const FString& Medal);
	FString MedalName(int32 Rank);

	FGarageStats Stats(const FGarageVehicle& Vehicle, float MassKg);
	/** "PLATINUM ON PIER HEAD". LevelName is looked up from the level id. */
	FString RequirementText(const FGarageVehicle& Vehicle);
	FString LevelDisplayName(FName LevelId);
}

/**
 * What the player has unlocked. Unlocks are stored, never worked out again from scores, so changing a
 * medal target later cannot lock anything. Lives in the game instance beside the best scores.
 */
struct FGarageSave
{
	TSet<FName> Unlocked;
	/** Best medal rank ever earned per level id. */
	TMap<FString, int32> BestMedal;
	FName Selected;
	/** True when the file existed (or has just been created by the one-off migration). */
	bool bHasFile = false;

	/** Load the file. If there is none, work the unlocks out once from the saved best scores. */
	void Load(const TMap<FString, int32>& BestScores);
	void Save() const;

	bool IsUnlocked(FName Id) const;
	/** Record a medal. Returns the vehicles it opened, in roster order. */
	TArray<FName> AwardMedal(const FString& LevelId, int32 MedalRank);

	/** The first locked vehicle worth showing as "next", preferring one on this level. */
	const FGarageVehicle* NextTarget(const FString& LevelId) const;

	static FString GetPath();
	/** Unattended runs never write, and nor does anything started with -TotalledNoSave. -TotalledAllowSave lets a test run write the garage file only. */
	static bool IsSaveAllowed();

	/** -TotalledUnlockAll: everything open for the session, nothing written. */
	static bool UnlockAllFlag();
};
