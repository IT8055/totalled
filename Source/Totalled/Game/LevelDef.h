#pragma once

#include "CoreMinimal.h"
#include "Game/RailPath.h"
#include "Game/TotalledBackdropDef.h"

/** A painted ground shape. Coordinates in cm. */
struct FLevelPaint
{
	FName Type;
	bool bCircle = false;
	FBox2D Rect = FBox2D(ForceInit);
	FVector2D Centre = FVector2D::ZeroVector;
	float Radius = 0.0f;
	/** Inner radius for rings (0 = filled disc). */
	float InnerRadius = 0.0f;
	/** For zebra crossings: true if the stripes run along X. */
	bool bAlongX = true;
	/** Oriented strip from A to B with a half width (roads at any angle). */
	bool bStrip = false;
	FVector2D A = FVector2D::ZeroVector;
	FVector2D B = FVector2D::ZeroVector;
	float HalfWidth = 0.0f;
};

/** A painted line. Coordinates in cm, width in voxels. */
struct FLevelLine
{
	FVector2D A = FVector2D::ZeroVector;
	FVector2D B = FVector2D::ZeroVector;
	FColor Color = FColor(235, 235, 230);
	int32 WidthVox = 1;
	/** Dash and gap lengths in voxels; 0 dash means solid. */
	int32 DashVox = 0;
	int32 GapVox = 0;
};

struct FLevelPlacement
{
	FName Model;
	FVector2D Pos = FVector2D::ZeroVector;
	float Yaw = 0.0f;
	bool bHasTint = false;
	FColor Tint = FColor::White;
};

/** A run of buildings placed side by side along a street. */
struct FLevelRow
{
	TArray<FName> Models;
	FVector2D Start = FVector2D::ZeroVector;
	FVector2D Dir = FVector2D(1.0, 0.0);
	float FaceYaw = 0.0f;
	float Gap = 0.0f;
};

struct FLevelMixEntry
{
	FName Model;
	float Weight = 1.0f;
};

/** One vehicle placed on a lane at the start, or spawned at the lane start at a set time. */
struct FLevelTrafficSpawn
{
	FName Lane;
	/** Spawn time in seconds. Vehicles with Time <= 0 exist from the start at position S. */
	float Time = 0.0f;
	float S = 0.0f;
	FName Model;
	bool bHasTint = false;
	FColor Tint = FColor::White;
	/** Negative means use the lane speed. */
	float Speed = -1.0f;
	/** "jackpot": true in the level file. This vehicle is the gold jackpot one. */
	bool bJackpot = false;
};

/** A floating token on the drive in ("pickups" in the level file). Type is "cash", "mult" or "charge". */
struct FLevelPickup
{
	FName Type = TEXT("cash");
	/** Centre in cm. Z is the height above the road (default 1.3 m). */
	FVector Pos = FVector::ZeroVector;
	/** Pounds for cash, multiplier steps for mult, charges for charge. 0 means the default. */
	int32 Value = 0;
};

/** A painted chevron pad ("boost_pads" in the level file): drive over it for a burst of speed. Cm and degrees. */
struct FLevelBoostPad
{
	FVector2D Pos = FVector2D::ZeroVector;
	/** Direction of travel, degrees, 0 = +X. */
	float Yaw = 0.0f;
	float Length = 1400.0f;
	float Width = 440.0f;
};

/** A big spinning token only the player's wreck can collect ("pickups" of type "wreck_mult"). Z is the height above the road. */
struct FLevelWreckToken
{
	FVector Pos = FVector::ZeroVector;
};

/** A skill shot ("bonuses" in the level file), listed on the results screen. */
struct FLevelBonus
{
	/** destroy_structure, wreck_vehicle, involve_within, hit_all, explosions, chain, near_misses, impact_mph, collect_all. */
	FName Type;
	FString Label;
	int32 Value = 0;
	FName Model;
	TArray<FName> Targets;
	float Fraction = 0.5f;
	int32 Count = 1;
	float Seconds = 0.0f;
	float Threshold = 0.0f;
};

struct FLevelPedGroup
{
	TArray<FVector2D> Points;
	int32 Count = 1;
	int32 Seed = 1;
	float SpeedMin = 120.0f;
	float SpeedMax = 160.0f;
};

/** A jump ramp ("ramps" in the level file), see ATotalledRamp. All in cm and degrees. */
struct FLevelRamp
{
	/** Middle of the toe, where the ramp leaves the road. */
	FVector2D Pos = FVector2D::ZeroVector;
	/** Direction up the ramp. */
	float Yaw = 0.0f;
	/** Toe to lip, along the ground. */
	float Length = 1200.0f;
	/** Lip height above the toe. */
	float Height = 150.0f;
	float Width = 300.0f;
	/** Length of the curved run-in at the toe. */
	float Toe = 300.0f;
	/** Length of the slope down behind the lip; 0 is a sheer drop. */
	float Back = 0.0f;
	/** Voxel model drawn over the wedge (may be none). */
	FName Model;
};

/** Everything needed to build and run one level. All distances in cm, speeds in cm/s. */
struct FLevelDef
{
	FString Id;
	FString Name;
	FString Subtitle;
	FString Hint;

	FVector2D GroundSize = FVector2D(30000.0, 30000.0);
	FName GroundBase = TEXT("pavement");
	/** Ground is painted in this order: Paint, RoadLines, Wipes, LatePaint, Lines. */
	TArray<FLevelPaint> Paint;
	TArray<FLevelLine> RoadLines;
	TArray<FLevelPaint> Wipes;
	TArray<FLevelPaint> LatePaint;
	TArray<FLevelLine> Lines;

	TArray<FLevelPlacement> Structures;
	TArray<FLevelRow> Rows;
	TArray<FLevelPlacement> Props;
	TArray<FLevelPlacement> Parked;
	TArray<FLevelRamp> Ramps;
	/** Lanes marked "auto_only": driven by -TotalledAutoLane=<id> and nothing else (no traffic, no scoring). */
	TArray<TSharedPtr<FRailPath>> AutoLanes;

	TArray<TSharedPtr<FRailPath>> Lanes;
	TArray<FLevelTrafficSpawn> Traffic;
	TArray<FLevelPedGroup> Peds;

	// Scoring extras. Both may be empty: the game then uses its own defaults.
	TArray<FLevelPickup> Pickups;
	TArray<FLevelBonus> Bonuses;
	TArray<FLevelBoostPad> BoostPads;
	TArray<FLevelWreckToken> WreckTokens;

	// Player
	FVector2D PlayerPos = FVector2D::ZeroVector;
	float PlayerYaw = 0.0f;
	float PlayerSpeed = 1900.0f;
	FName PlayerModel = TEXT("player_coupe");
	FColor PlayerTint = FColor(232, 44, 52);

	// Rules
	float RunTime = 25.0f;
	float PileupTime = 20.0f;
	int32 DetonateAt = 10;
	float Sight = 2200.0f;
	float Reaction = 0.9f;
	/** Point the cameras treat as the middle of the action. */
	FVector2D Focus = FVector2D::ZeroVector;

	// Medal targets in pounds
	int32 Bronze = 250000;
	int32 Silver = 600000;
	int32 Gold = 1200000;
	int32 Platinum = 2200000;

	// Lighting
	float SunPitch = -45.0f;
	float SunYaw = 30.0f;
	FLinearColor SunColor = FLinearColor(1.0f, 0.95f, 0.88f);
	float SunIntensity = 7.0f;
	float SkyIntensity = 1.15f;
	FLinearColor FogColor = FLinearColor(0.42f, 0.55f, 0.72f);

	/** Scenery around the route (the "backdrop" section; see TotalledBackdropDef.h). */
	FLevelBackdrop Backdrop;

	TSharedPtr<FRailPath> FindLane(FName LaneId) const
	{
		for (const TSharedPtr<FRailPath>& Lane : Lanes)
		{
			if (Lane->Id == LaneId)
			{
				return Lane;
			}
		}
		return nullptr;
	}

	/** Load TotalledData/Levels/<Id>.json. */
	static TSharedPtr<FLevelDef> Load(const FString& LevelId, FString& OutError);
};
