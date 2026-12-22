#pragma once

#include "CoreMinimal.h"
#include "Voxel/VoxelTypes.h"

/**
 * Geometry for the backdrop (see TotalledBackdropDef.h): flat-shaded blocks with vertex colours, drawn with the voxel
 * material (vertex colour is the albedo, UV0 carries roughness and metallic). All units cm.
 */

/** Roughness and metallic of a surface, as the voxel material reads them from UV0. */
namespace BdFinish
{
	const FVector2f Matt(0.92f, 0.0f);
	const FVector2f Paint(0.7f, 0.0f);
	const FVector2f Glass(0.14f, 0.45f);
	const FVector2f Metal(0.42f, 0.65f);
	const FVector2f Water(0.16f, 0.0f);
	const FVector2f Leaf(0.95f, 0.0f);
}

/** A building's local frame: origin on the ground at the footprint centre, turned by a yaw. */
struct FBdFrame
{
	FVector3d Origin = FVector3d::ZeroVector;
	double C = 1.0;
	double S = 0.0;

	FBdFrame() = default;
	FBdFrame(const FVector2D& Pos, double Z, double YawDeg)
		: Origin(Pos.X, Pos.Y, Z), C(FMath::Cos(FMath::DegreesToRadians(YawDeg))), S(FMath::Sin(FMath::DegreesToRadians(YawDeg)))
	{
	}
	FVector3d P(double U, double V, double Z) const { return Origin + FVector3d(U * C - V * S, U * S + V * C, Z); }
	FVector3f N(double U, double V, double Z) const { return FVector3f((float)(U * C - V * S), (float)(U * S + V * C), (float)Z); }
};

/** One look for a building, drawn from a palette. */
struct FBdLook
{
	FColor Wall = FColor(190, 186, 176);
	FColor Wall2 = FColor(170, 166, 158);
	FColor Roof = FColor(90, 92, 96);
	FColor Glass = FColor(70, 92, 112);
	FColor Trim = FColor(225, 222, 214);
	FColor Accent = FColor(200, 60, 50);
};

struct FBdPalette
{
	TArray<FColor> Walls;
	TArray<FColor> Roofs;
	TArray<FColor> Glass;
	TArray<FColor> Trims;
	TArray<FColor> Accents;
};

namespace TotalledBackdropLook
{
	/** A named palette (city, towers, brick, seaside, industrial, rural, docks, stone); unknown names give city. */
	const FBdPalette& Palette(FName Name);
	/** Pick a look. Walls overrides the palette's wall colours when not empty. */
	FBdLook Pick(const FBdPalette& Pal, const TArray<FColor>& Walls, FRandomStream& R);
	/** Shade a colour by a factor, clamped. */
	FColor Shade(const FColor& C, float K);
	/** Ground surface colours: "paving", "asphalt", ... Index 0 is "none". Returns 0 for an unknown name. */
	uint8 SurfaceId(FName Name);
	FColor SurfaceColor(uint8 Id);
	FVector2f SurfaceFinish(uint8 Id);
	int32 NumSurfaces();
}

/** How a facade's windows are drawn. */
enum class EBdWindows : uint8
{
	Grid,     // punched windows: wall bands between floors and piers between bays
	Ribbon,   // long strips of glass, solid bands between floors
	Curtain,  // all glass with thin floor lines
	Balcony,  // bright balcony bands at every floor
};

/** A triangle soup with vertex colours, in the frame of the component it ends up in. */
class FBdMesh
{
public:
	FVoxMeshData Data;
	/** Subtracted from every position (the owning component's location). */
	FVector3d Offset = FVector3d::ZeroVector;

	int32 NumTris() const { return Data.Indices.Num() / 3; }

	/** A flat quad. The corners may run either way round: they are ordered to face along N. */
	void Quad(const FVector3d& A, const FVector3d& B, const FVector3d& C, const FVector3d& D, const FVector3f& N, const FColor& Col, const FVector2f& RM);
	void Tri(const FVector3d& A, const FVector3d& B, const FVector3d& C, const FVector3f& N, const FColor& Col, const FVector2f& RM);

	/** Faces for Box: +U, -U, +V, -V, top, bottom. */
	enum { FPU = 1, FMU = 2, FPV = 4, FMV = 8, FTop = 16, FBottom = 32, FSides = 15, FNoBottom = 31 };
	void Box(const FBdFrame& F, double U0, double V0, double Z0, double U1, double V1, double Z1, const FColor& Side, const FColor& Top,
		const FVector2f& RM, int32 Faces = FNoBottom);
	/**
	 * A rectangle on the plane of a face of a box. Face 0 is +U (plane U = Plane), 1 is -U, 2 is +V, 3 is -V.
	 * A0..A1 run along the face (V for the U faces, U for the V faces). Out lifts it off the wall.
	 */
	void FaceRect(const FBdFrame& F, int32 Face, double Plane, double A0, double A1, double Z0, double Z1, double Out, const FColor& Col, const FVector2f& RM);
	/** Windows over A0..A1 x Z0..Z1 of a face, floor by floor. */
	void Windows(const FBdFrame& F, int32 Face, double Plane, double A0, double A1, double Z0, double Z1, double FloorH, double BayW,
		const FColor& Glass, const FColor& Wall, EBdWindows Mode);
	/** A pitched roof over U0..U1 x V0..V1 with its ridge along U (or V), gables filled with the wall colour. */
	void GableRoof(const FBdFrame& F, double U0, double V0, double U1, double V1, double ZEave, double ZRidge, bool bRidgeAlongU,
		const FColor& Roof, const FColor& Wall, double Overhang);
	/** A hipped roof (a pyramid on a square). */
	void HipRoof(const FBdFrame& F, double U0, double V0, double U1, double V1, double ZEave, double ZRidge, const FColor& Roof, double Overhang);
	/** A many-sided prism standing at Base, tapering from R0 to R1; R1 = 0 makes a cone. */
	void Prism(const FVector3d& Base, double R0, double R1, double Height, int32 Sides, const FColor& Side, const FColor& Top,
		const FVector2f& RM, double AngleDeg = 0.0, bool bCap = true);
	/** A box with any orientation: centre, unit axes and half sizes. */
	void OrientedBox(const FVector3d& Centre, const FVector3d& AX, const FVector3d& AY, const FVector3d& AZ, const FVector3d& Half,
		const FColor& Col, const FVector2f& RM);
	/** A thin bar from A to B (wires, blades, spokes). */
	void Bar(const FVector3d& A, const FVector3d& B, double Width, double Thick, const FColor& Col, const FVector2f& RM);
};

/** Details shown: 0 next to the route, 1 middle distance, 2 far away. */
struct FBdSpec
{
	double HU = 1000.0;
	double HV = 1000.0;
	double Height = 1500.0;
	/** Bottom of the walls (below the ground so nothing floats). */
	double Z0 = -30.0;
	int32 Detail = 0;
	FBdLook Look;
};

/** Building recipes. The front of every building is its +V face. */
namespace TotalledBackdropRecipes
{
	void Office(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R, EBdWindows Mode, bool bShops);
	void Tower(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void Flats(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void Hotel(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	/** A row of houses along U: HU*2 long, HV*2 deep. Storeys 2..5. Pastel picks a fresh colour for every house. */
	void Terrace(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R, int32 Storeys, double HouseW, bool bGuestHouse,
		const FBdPalette& Pal, const TArray<FColor>& Walls);
	void House(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void Shed(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void Unit(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void Barn(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void MultiStorey(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void Church(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void SkylineBlock(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R);
	void Car(FBdMesh& M, const FBdFrame& F, FRandomStream& R);
	void Trailer(FBdMesh& M, const FBdFrame& F, FRandomStream& R);
	/** A tree standing at the frame origin, about Height tall. Conifer for a pointed evergreen. */
	void Tree(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R, bool bConifer);
	void Hedge(FBdMesh& M, const FBdFrame& F, double HalfLen, FRandomStream& R);
	void Turbine(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R);
	/** Returns the world positions of the wire points at the top of the pylon. */
	void Pylon(FBdMesh& M, const FBdFrame& F, double Height, TArray<FVector3d>& OutWirePoints);
	void Crane(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R);
	void Chimney(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R);
	void WaterTower(FBdMesh& M, const FBdFrame& F, double Height, const FColor& Col);
	void Gasholder(FBdMesh& M, const FBdFrame& F, double Radius, double Height);
	void Mast(FBdMesh& M, const FBdFrame& F, double Height);
	void Ship(FBdMesh& M, const FBdFrame& F, double Length, FRandomStream& R, const FColor* Hull);
	void BigWheel(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R);
	/**
	 * A block of stacked shipping containers in rows along U, HU*2 long and HV*2 deep, up to MaxTiers high (fewer
	 * boxes further away). With bGantry, a yard gantry straddles the block. Returns the height of the top.
	 */
	double Containers(FBdMesh& M, const FBdFrame& F, double HU, double HV, int32 MaxTiers, int32 Detail, bool bGantry, FRandomStream& R);
	/** A quay crane: legs on the quay, the boom reaching out along +V over the water. Height is the legs' height. */
	void QuayCrane(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R);
	/** A row (two rows if deep enough) of grain silos along U, HU*2 long and HV*2 deep, with a head house at +U. */
	void Silos(FBdMesh& M, const FBdFrame& F, double HU, double HV, double Height);
	/** A round storage tank with a shallow roof. */
	void Tank(FBdMesh& M, const FBdFrame& F, double Radius, double Height, const FColor& Col);
	/** A stepped green hill for the horizon. */
	void Hill(FBdMesh& M, const FBdFrame& F, double HU, double HV, double Height, FRandomStream& R);
}
