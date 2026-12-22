#pragma once

#include "CoreMinimal.h"

class FJsonObject;

/*
 * THE "backdrop" SECTION OF A LEVEL FILE
 *
 * The backdrop is the scenery around a level's route: plain flat-shaded blocks (offices, flats, terraces, sheds, trees,
 * fields, a skyline) that make the route part of a bigger place. It is not voxel, not destructible and costs no work per
 * frame beyond fading the pieces that stand between the camera and the action. Everything is generated from the seeds,
 * so the same file always gives exactly the same backdrop (the replay and every attempt see the same world).
 *
 * The backdrop never builds on the gameplay: carriageway and every lane line (with margins), the level's own structures,
 * props, parked vehicles, pedestrian routes and ramp run-ups, ground of the types in "avoid_ground", and the "keep_out"
 * shapes stay clear. Ground surfaces are only laid on the level's bare base ground (or types listed in "paint_over"),
 * never over roads, pavements by the road, plazas or anything else the level painted.
 *
 * All positions are in metres in the same frame as the rest of the file ("origin_m" is added, as everywhere else).
 * Every key is optional.
 *
 * "backdrop": {
 *   "seed": 1,                       Mixed into every zone and piece seed.
 *   "road_margin_m": 7,              No building nearer than this to carriageway (road or shoulder ground).
 *   "ground_margin_m": 5,            No ground surface nearer than this to carriageway.
 *   "lane_margin_m": 7,              No building nearer than this to any lane line (traffic, test and auto lanes).
 *   "clear_m": 3,                    Gap kept around the level's structures, props, parked vehicles and walkers.
 *   "avoid_ground": ["road", ...],   Ground types never built on. Default: road, shoulder, median, island, plaza, water, sand.
 *   "paint_over": ["pavement"],      Painted ground types that backdrop surfaces may cover (away from roads). Default none.
 *   "cell_m": 1,                     Resolution of the keep-clear map (0.5 to 3).
 *
 *   "keep_out": [ SHAPE, ... ],      Extra areas left alone (a park, a beach, a view the cameras need).
 *
 *   "ground": [                      Flat surfaces laid on bare ground, clipped to what is free.
 *     { SHAPE, "type": "paving", "color": [r,g,b] }    Types: see SURFACES. "color" overrides the type's colour.
 *   ],
 *
 *   "streets": [                     Streets carried on beyond the level's roads (so a road does not just stop at the edge).
 *     { "from": [x, y], "to": [x, y], "width_m": 10, "pavement_m": 3, "dashes": true }
 *   ],                               Buildings keep off them; they are laid over zone ground and right up to the level's
 *                                    road ends.
 *
 *   "zones": [                       Areas filled procedurally in the given style.
 *     {
 *       SHAPE,
 *       "style": "city_block",       See STYLES.
 *       "height_m": [12, 30],        Height range of the buildings (trees: canopy top; skyline: block height).
 *       "density": 0.85,             Share of the plots that get a building (0..1). Woodland/trees: share of tree spots used.
 *       "palette": "city",           See PALETTES. "colors": [[r,g,b], ...] replaces the palette's wall colours.
 *       "seed": 3,
 *       "yaw": 0,                    Direction of the street grid and the building fronts, degrees (0 = streets along X).
 *       "block_m": [50, 90],         City blocks between streets (city styles), or field size (fields).
 *       "lot_m": [14, 30],           Plot frontage range.
 *       "street_m": 12,              Width of the zone's own streets; 0 for none.
 *       "spacing_m": 9,              Tree, turbine or pylon spacing.
 *       "ground": "paving",          Surface laid under the whole zone first ("none" for nothing). Default per style.
 *       "rise_m": 0, "rise_dir": [0, 1],   The zone climbs this far over its depth in that direction, in terraced steps.
 *       "collide": true              Give the buildings simple collision boxes (only where they are near the playable area).
 *     }
 *   ],
 *
 *   "pieces": [                      Single landmarks, placed as given (they still keep off roads and lane lines).
 *     { "type": "church", "pos": [x, y], "yaw": 0, "size_m": [w, d, h], "color": [r,g,b], "palette": "...", "seed": 1,
 *       "to": [x, y], "count": 5, "force": false }
 *     Types: office, tower, flats, hotel, terrace, church, shed, multistorey, turbine, pylons ("pos" to "to", "count" towers),
 *     crane, chimney, water_tower, gasholder, mast, ship, tree, big_wheel, quay_crane (legs on the quay, boom out along the
 *     yaw over the water; size_m z = leg height), silos ([w, d, h]), tank ([diameter, 0, h]), containers (one block of
 *     stacked boxes, [length, depth, height]).
 *     "force": true places it even over a keep-out or the level's own clearances (never over carriageway or lanes).
 *   ],
 *
 *   "horizon": [                     Distant rings beyond the playable ground: no collision, no shadows.
 *     { "style": "skyline", "centre": [x, y], "radius_m": 1300, "depth_m": 400, "height_m": [20, 90],
 *       "arc": [0, 360], "count": 140, "palette": "city", "seed": 1, "ground": "paving" }
 *     Styles: skyline (tall blocks), town (low roofs, a spire or two), trees (a tree line), hills (low green rises),
 *     sea (open water to the horizon). "ground" lays that surface under the whole ring and the space inside it.
 *   ]
 * }
 *
 * SHAPE is one of: "rect": [x0, y0, x1, y1] | "poly": [[x, y], [x, y], ...] | "circle": [x, y, r]
 *                  | "strip": [x0, y0, x1, y1, width]
 *
 * STYLES:  city_block (mixed offices and flats on a street grid, shops at street level), offices, flats, towers (tall,
 *          sparse, further out), terraces (rows of brick houses with back gardens), houses (detached and semi houses),
 *          guesthouses (tall painted seaside terraces), hotels (seafront hotel blocks), car_park (surface car parks with
 *          cars), sheds (distribution sheds with yards and trailers), industrial (small units, tanks, a chimney),
 *          fields (crops and pasture with hedges, the odd farm), woodland, trees (scattered), turbines, skyline (plain
 *          distant blocks, no collision), containers (a container yard: blocks of stacked boxes in rows, some under
 *          yard gantries; block_m is the block depth across the rows, lot_m its length, street_m the lanes between),
 *          tanks (a tank farm; lot_m is the tank diameter range, spacing_m the grid).
 * PALETTES: city, towers, brick, seaside, industrial, rural, docks, stone.
 * SURFACES: paving, asphalt, tarmac, car_park, concrete, gravel, grass, lawn, garden, pasture, field, field_dark, wheat,
 *           barley, ploughed, rapeseed, dirt, sand, shingle, water.
 */

/** An area in the level frame, in cm. */
struct FBackdropShape
{
	TArray<FVector2D> Poly;
	FVector2D Centre = FVector2D::ZeroVector;
	float Radius = 0.0f;
	bool bCircle = false;
	FBox2D Bounds = FBox2D(ForceInit);

	bool IsValid() const { return Bounds.bIsValid; }
	bool Contains(const FVector2D& P) const;
};

struct FBackdropZone
{
	FName Style;
	FBackdropShape Shape;
	/** Building height range, cm. */
	FVector2D Height = FVector2D(0.0, 0.0);
	float Density = 1.0f;
	FName Palette;
	TArray<FColor> Colors;
	int32 Seed = 1;
	float Yaw = 0.0f;
	/** Ranges in cm; zero means the style's default. */
	FVector2D Block = FVector2D::ZeroVector;
	FVector2D Lot = FVector2D::ZeroVector;
	/** Street width in cm; negative means the style's default. */
	float Street = -1.0f;
	float Spacing = 0.0f;
	/** Surface under the whole zone. NAME_None means the style's default; "none" in the file is read as "bare", nothing. */
	FName Ground;
	float Rise = 0.0f;
	FVector2D RiseDir = FVector2D(0.0, 1.0);
	bool bCollide = true;
};

struct FBackdropPiece
{
	FName Type;
	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D To = FVector2D::ZeroVector;
	bool bHasTo = false;
	float Yaw = 0.0f;
	/** Width, depth, height in cm; zero parts mean the type's default. */
	FVector Size = FVector::ZeroVector;
	bool bHasColor = false;
	FColor Color = FColor::White;
	FName Palette;
	int32 Count = 1;
	int32 Seed = 1;
	bool bForce = false;
};

struct FBackdropGround
{
	FName Type;
	FBackdropShape Shape;
	bool bHasColor = false;
	FColor Color = FColor::White;
};

/** A plain street carried on beyond the level's own roads: asphalt, pavements and a dashed centre line. */
struct FBackdropStreet
{
	FVector2D A = FVector2D::ZeroVector;
	FVector2D B = FVector2D::ZeroVector;
	float Width = 1000.0f;
	float Pavement = 300.0f;
	bool bDashes = true;
};

struct FBackdropHorizon
{
	FName Style;
	FVector2D Centre = FVector2D::ZeroVector;
	bool bHasCentre = false;
	float Radius = 130000.0f;
	float Depth = 40000.0f;
	FVector2D Height = FVector2D(2000.0, 9000.0);
	FVector2D Arc = FVector2D(0.0, 360.0);
	int32 Count = 120;
	FName Palette;
	int32 Seed = 1;
	FName Ground;
};

/** Everything a level file says about its backdrop. Distances in cm. */
struct FLevelBackdrop
{
	bool bEnabled = false;
	int32 Seed = 1;
	float RoadMargin = 700.0f;
	float GroundMargin = 500.0f;
	float LaneMargin = 700.0f;
	float Clear = 300.0f;
	float Cell = 100.0f;
	TArray<FName> AvoidGround;
	TArray<FName> PaintOver;
	TArray<FBackdropShape> KeepOut;
	TArray<FBackdropGround> Ground;
	TArray<FBackdropStreet> Streets;
	TArray<FBackdropZone> Zones;
	TArray<FBackdropPiece> Pieces;
	TArray<FBackdropHorizon> Horizons;
};

namespace TotalledBackdropDef
{
	/** Read a level file's "backdrop" object. Origin (cm) is the level's "origin_m", added to every position. */
	void Parse(const TSharedPtr<FJsonObject>& Obj, const FVector2D& Origin, FLevelBackdrop& Out);
}
