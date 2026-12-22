#include "Game/TotalledBackdropMesh.h"

namespace
{
	FColor C3(uint8 R, uint8 G, uint8 B)
	{
		return FColor(R, G, B, 0);
	}

	struct FBdSurfaceInfo
	{
		const TCHAR* Name;
		FColor Color;
		FVector2f Finish;
	};

	const FBdSurfaceInfo GSurfaces[] =
	{
		{ TEXT("none"),       C3(0, 0, 0),       BdFinish::Matt },
		{ TEXT("paving"),     C3(156, 155, 150), BdFinish::Matt },
		{ TEXT("asphalt"),    C3(58, 60, 65),    BdFinish::Matt },
		{ TEXT("tarmac"),     C3(80, 82, 86),    BdFinish::Matt },
		{ TEXT("car_park"),   C3(66, 68, 72),    BdFinish::Matt },
		{ TEXT("concrete"),   C3(176, 174, 166), BdFinish::Matt },
		{ TEXT("gravel"),     C3(168, 160, 146), BdFinish::Matt },
		{ TEXT("grass"),      C3(92, 158, 74),   BdFinish::Leaf },
		{ TEXT("lawn"),       C3(108, 170, 80),  BdFinish::Leaf },
		{ TEXT("garden"),     C3(84, 146, 66),   BdFinish::Leaf },
		{ TEXT("pasture"),    C3(100, 160, 70),  BdFinish::Leaf },
		{ TEXT("field"),      C3(120, 170, 74),  BdFinish::Leaf },
		{ TEXT("field_dark"), C3(86, 134, 60),   BdFinish::Leaf },
		{ TEXT("wheat"),      C3(184, 174, 110), BdFinish::Leaf },
		{ TEXT("barley"),     C3(150, 160, 94),  BdFinish::Leaf },
		{ TEXT("ploughed"),   C3(122, 94, 68),   BdFinish::Matt },
		{ TEXT("rapeseed"),   C3(204, 200, 84),  BdFinish::Leaf },
		{ TEXT("dirt"),       C3(134, 110, 84),  BdFinish::Matt },
		{ TEXT("sand"),       C3(232, 210, 156), BdFinish::Matt },
		{ TEXT("shingle"),    C3(168, 158, 140), BdFinish::Matt },
		{ TEXT("water"),      C3(58, 146, 206),  BdFinish::Water },
		{ TEXT("stone"),      C3(150, 144, 132), BdFinish::Matt },
	};

	FBdPalette MakePalette(std::initializer_list<FColor> Walls, std::initializer_list<FColor> Roofs, std::initializer_list<FColor> Glass,
		std::initializer_list<FColor> Trims, std::initializer_list<FColor> Accents)
	{
		FBdPalette P;
		P.Walls = Walls;
		P.Roofs = Roofs;
		P.Glass = Glass;
		P.Trims = Trims;
		P.Accents = Accents;
		return P;
	}

	const FColor& PickFrom(const TArray<FColor>& List, FRandomStream& R, const FColor& Fallback)
	{
		return List.Num() > 0 ? List[R.RandRange(0, List.Num() - 1)] : Fallback;
	}

	FVector3d Lerp3(const FVector3d& A, const FVector3d& B, double T)
	{
		return A + (B - A) * T;
	}
}

// ---------------------------------------------------------------------------------------------
// Looks

const FBdPalette& TotalledBackdropLook::Palette(FName Name)
{
	static const FBdPalette City = MakePalette(
		{ C3(198, 190, 172), C3(172, 170, 164), C3(150, 84, 66), C3(124, 74, 60), C3(220, 216, 206), C3(206, 182, 142), C3(118, 128, 140), C3(184, 160, 130), C3(96, 98, 104) },
		{ C3(92, 94, 98), C3(78, 80, 84), C3(110, 110, 112) },
		{ C3(70, 96, 122), C3(58, 78, 96), C3(92, 124, 146), C3(66, 88, 84) },
		{ C3(226, 224, 216), C3(200, 198, 190), C3(70, 72, 78) },
		{ C3(200, 52, 48), C3(30, 110, 180), C3(240, 180, 40), C3(40, 140, 90), C3(130, 60, 150), C3(230, 110, 40), C3(20, 40, 70) });
	static const FBdPalette Towers = MakePalette(
		{ C3(200, 204, 208), C3(150, 160, 170), C3(60, 64, 72), C3(226, 224, 218), C3(120, 136, 150), C3(176, 170, 160) },
		{ C3(84, 86, 90), C3(120, 122, 126) },
		{ C3(64, 104, 140), C3(80, 130, 150), C3(48, 70, 92), C3(110, 140, 160), C3(60, 110, 110) },
		{ C3(230, 230, 228), C3(40, 44, 50) },
		{ C3(220, 60, 50), C3(240, 190, 40), C3(40, 120, 200) });
	static const FBdPalette Brick = MakePalette(
		{ C3(152, 80, 62), C3(134, 72, 56), C3(166, 102, 76), C3(120, 86, 70), C3(176, 120, 90), C3(140, 92, 72) },
		{ C3(72, 76, 86), C3(96, 92, 92), C3(150, 82, 62), C3(64, 66, 74) },
		{ C3(60, 72, 86), C3(74, 88, 100) },
		{ C3(230, 226, 214), C3(212, 206, 190) },
		{ C3(30, 60, 110), C3(150, 30, 40), C3(30, 90, 60), C3(20, 20, 24), C3(220, 190, 60) });
	static const FBdPalette Seaside = MakePalette(
		{ C3(240, 216, 176), C3(228, 172, 172), C3(162, 200, 228), C3(212, 226, 162), C3(250, 250, 244), C3(170, 216, 190), C3(244, 190, 134), C3(202, 186, 230), C3(242, 226, 150) },
		{ C3(84, 88, 98), C3(150, 86, 66), C3(108, 112, 120) },
		{ C3(64, 96, 120), C3(80, 116, 140) },
		{ C3(252, 252, 250), C3(236, 232, 220) },
		{ C3(30, 120, 190), C3(220, 60, 60), C3(250, 180, 30), C3(40, 160, 140), C3(230, 100, 160) });
	static const FBdPalette Industrial = MakePalette(
		{ C3(184, 190, 194), C3(152, 166, 176), C3(206, 204, 198), C3(122, 140, 156), C3(110, 128, 112), C3(170, 176, 170) },
		{ C3(170, 174, 176), C3(140, 146, 150), C3(196, 198, 198) },
		{ C3(74, 96, 116), C3(90, 110, 126) },
		{ C3(60, 62, 66), C3(220, 220, 216) },
		{ C3(36, 90, 160), C3(200, 60, 50), C3(240, 168, 40), C3(40, 130, 80), C3(110, 60, 140), C3(20, 40, 70) });
	static const FBdPalette Rural = MakePalette(
		{ C3(228, 222, 206), C3(214, 200, 176), C3(170, 96, 70), C3(190, 176, 150), C3(240, 236, 226) },
		{ C3(70, 74, 82), C3(150, 84, 62), C3(120, 112, 100) },
		{ C3(60, 72, 86) },
		{ C3(240, 238, 230), C3(60, 60, 60) },
		{ C3(150, 40, 40), C3(40, 80, 60), C3(30, 50, 90) });
	static const FBdPalette Docks = MakePalette(
		{ C3(130, 78, 60), C3(110, 70, 58), C3(150, 96, 70), C3(96, 92, 90), C3(168, 160, 150) },
		{ C3(70, 72, 78), C3(96, 98, 104) },
		{ C3(58, 70, 82) },
		{ C3(210, 204, 190), C3(50, 50, 54) },
		{ C3(200, 60, 40), C3(30, 90, 150), C3(230, 170, 40) });
	static const FBdPalette Stone = MakePalette(
		{ C3(196, 186, 160), C3(176, 168, 150), C3(210, 200, 176), C3(160, 150, 134) },
		{ C3(80, 84, 92), C3(100, 100, 104) },
		{ C3(56, 66, 80) },
		{ C3(226, 220, 200) },
		{ C3(150, 40, 40), C3(40, 60, 110) });

	const FString S = Name.ToString();
	if (S == TEXT("towers")) { return Towers; }
	if (S == TEXT("brick")) { return Brick; }
	if (S == TEXT("seaside")) { return Seaside; }
	if (S == TEXT("industrial")) { return Industrial; }
	if (S == TEXT("rural")) { return Rural; }
	if (S == TEXT("docks")) { return Docks; }
	if (S == TEXT("stone")) { return Stone; }
	return City;
}

FColor TotalledBackdropLook::Shade(const FColor& C, float K)
{
	return FColor((uint8)FMath::Clamp(C.R * K, 0.0f, 255.0f), (uint8)FMath::Clamp(C.G * K, 0.0f, 255.0f), (uint8)FMath::Clamp(C.B * K, 0.0f, 255.0f), 0);
}

FBdLook TotalledBackdropLook::Pick(const FBdPalette& Pal, const TArray<FColor>& Walls, FRandomStream& R)
{
	FBdLook L;
	const TArray<FColor>& W = Walls.Num() > 0 ? Walls : Pal.Walls;
	L.Wall = Shade(PickFrom(W, R, L.Wall), R.FRandRange(0.94f, 1.05f));
	L.Wall2 = Shade(PickFrom(W, R, L.Wall), R.FRandRange(0.8f, 0.95f));
	L.Roof = Shade(PickFrom(Pal.Roofs, R, L.Roof), R.FRandRange(0.92f, 1.06f));
	L.Glass = PickFrom(Pal.Glass, R, L.Glass);
	L.Trim = PickFrom(Pal.Trims, R, L.Trim);
	L.Accent = PickFrom(Pal.Accents, R, L.Accent);
	L.Wall.A = L.Wall2.A = L.Roof.A = L.Glass.A = L.Trim.A = L.Accent.A = 0;
	return L;
}

uint8 TotalledBackdropLook::SurfaceId(FName Name)
{
	if (Name.IsNone())
	{
		return 0;
	}
	for (int32 i = 1; i < UE_ARRAY_COUNT(GSurfaces); ++i)
	{
		if (Name == GSurfaces[i].Name)
		{
			return (uint8)i;
		}
	}
	return 0;
}

FColor TotalledBackdropLook::SurfaceColor(uint8 Id)
{
	return GSurfaces[FMath::Min<int32>(Id, UE_ARRAY_COUNT(GSurfaces) - 1)].Color;
}

FVector2f TotalledBackdropLook::SurfaceFinish(uint8 Id)
{
	return GSurfaces[FMath::Min<int32>(Id, UE_ARRAY_COUNT(GSurfaces) - 1)].Finish;
}

int32 TotalledBackdropLook::NumSurfaces()
{
	return UE_ARRAY_COUNT(GSurfaces);
}

// ---------------------------------------------------------------------------------------------
// Primitives

void FBdMesh::Quad(const FVector3d& A, const FVector3d& B, const FVector3d& C, const FVector3d& D, const FVector3f& N, const FColor& Col, const FVector2f& RM)
{
	FVector3d P1 = B;
	FVector3d P3 = D;
	if (FVector3d::DotProduct(FVector3d::CrossProduct(B - A, C - A), FVector3d(N)) < 0.0)
	{
		Swap(P1, P3);
	}
	// Alpha is the material's emissive amount: backdrop surfaces never glow.
	const FColor Flat(Col.R, Col.G, Col.B, 0);
	const int32 Base = Data.Positions.Num();
	Data.Positions.Add(FVector3f(A - Offset));
	Data.Positions.Add(FVector3f(P1 - Offset));
	Data.Positions.Add(FVector3f(C - Offset));
	Data.Positions.Add(FVector3f(P3 - Offset));
	for (int32 i = 0; i < 4; ++i)
	{
		Data.Normals.Add(N);
		Data.Colors.Add(Flat);
		Data.UVs.Add(RM);
	}
	// Unreal front faces wind the opposite way to the right-hand rule (as in TotalledGround.cpp).
	Data.Indices.Add(Base);
	Data.Indices.Add(Base + 2);
	Data.Indices.Add(Base + 1);
	Data.Indices.Add(Base);
	Data.Indices.Add(Base + 3);
	Data.Indices.Add(Base + 2);
}

void FBdMesh::Tri(const FVector3d& A, const FVector3d& B, const FVector3d& C, const FVector3f& N, const FColor& Col, const FVector2f& RM)
{
	FVector3d P1 = B;
	FVector3d P2 = C;
	if (FVector3d::DotProduct(FVector3d::CrossProduct(B - A, C - A), FVector3d(N)) < 0.0)
	{
		Swap(P1, P2);
	}
	const FColor Flat(Col.R, Col.G, Col.B, 0);
	const int32 Base = Data.Positions.Num();
	Data.Positions.Add(FVector3f(A - Offset));
	Data.Positions.Add(FVector3f(P1 - Offset));
	Data.Positions.Add(FVector3f(P2 - Offset));
	for (int32 i = 0; i < 3; ++i)
	{
		Data.Normals.Add(N);
		Data.Colors.Add(Flat);
		Data.UVs.Add(RM);
	}
	Data.Indices.Add(Base);
	Data.Indices.Add(Base + 2);
	Data.Indices.Add(Base + 1);
}

void FBdMesh::Box(const FBdFrame& F, double U0, double V0, double Z0, double U1, double V1, double Z1, const FColor& Side, const FColor& Top,
	const FVector2f& RM, int32 Faces)
{
	if (U1 <= U0 || V1 <= V0 || Z1 <= Z0)
	{
		return;
	}
	if (Faces & FPU)
	{
		Quad(F.P(U1, V0, Z0), F.P(U1, V1, Z0), F.P(U1, V1, Z1), F.P(U1, V0, Z1), F.N(1, 0, 0), Side, RM);
	}
	if (Faces & FMU)
	{
		Quad(F.P(U0, V0, Z0), F.P(U0, V1, Z0), F.P(U0, V1, Z1), F.P(U0, V0, Z1), F.N(-1, 0, 0), Side, RM);
	}
	if (Faces & FPV)
	{
		Quad(F.P(U0, V1, Z0), F.P(U1, V1, Z0), F.P(U1, V1, Z1), F.P(U0, V1, Z1), F.N(0, 1, 0), Side, RM);
	}
	if (Faces & FMV)
	{
		Quad(F.P(U0, V0, Z0), F.P(U1, V0, Z0), F.P(U1, V0, Z1), F.P(U0, V0, Z1), F.N(0, -1, 0), Side, RM);
	}
	if (Faces & FTop)
	{
		Quad(F.P(U0, V0, Z1), F.P(U1, V0, Z1), F.P(U1, V1, Z1), F.P(U0, V1, Z1), F.N(0, 0, 1), Top, RM);
	}
	if (Faces & FBottom)
	{
		Quad(F.P(U0, V0, Z0), F.P(U1, V0, Z0), F.P(U1, V1, Z0), F.P(U0, V1, Z0), F.N(0, 0, -1), Side, RM);
	}
}

void FBdMesh::FaceRect(const FBdFrame& F, int32 Face, double Plane, double A0, double A1, double Z0, double Z1, double Out, const FColor& Col, const FVector2f& RM)
{
	if (A1 <= A0 || Z1 <= Z0)
	{
		return;
	}
	switch (Face)
	{
	case 0:
		Quad(F.P(Plane + Out, A0, Z0), F.P(Plane + Out, A1, Z0), F.P(Plane + Out, A1, Z1), F.P(Plane + Out, A0, Z1), F.N(1, 0, 0), Col, RM);
		break;
	case 1:
		Quad(F.P(Plane - Out, A0, Z0), F.P(Plane - Out, A1, Z0), F.P(Plane - Out, A1, Z1), F.P(Plane - Out, A0, Z1), F.N(-1, 0, 0), Col, RM);
		break;
	case 2:
		Quad(F.P(A0, Plane + Out, Z0), F.P(A1, Plane + Out, Z0), F.P(A1, Plane + Out, Z1), F.P(A0, Plane + Out, Z1), F.N(0, 1, 0), Col, RM);
		break;
	default:
		Quad(F.P(A0, Plane - Out, Z0), F.P(A1, Plane - Out, Z0), F.P(A1, Plane - Out, Z1), F.P(A0, Plane - Out, Z1), F.N(0, -1, 0), Col, RM);
		break;
	}
}

void FBdMesh::Windows(const FBdFrame& F, int32 Face, double Plane, double A0, double A1, double Z0, double Z1, double FloorH, double BayW,
	const FColor& Glass, const FColor& Wall, EBdWindows Mode)
{
	if (A1 - A0 < 120.0 || Z1 - Z0 < 160.0)
	{
		return;
	}
	// Glass sits just off the wall; the wall pattern is laid over it, floor bands outermost.
	FaceRect(F, Face, Plane, A0, A1, Z0, Z1, 3.0, Glass, BdFinish::Glass);
	const int32 Floors = FMath::Max(1, FMath::RoundToInt32((Z1 - Z0) / FloorH));
	const double FH = (Z1 - Z0) / Floors;
	double BandH = FH * 0.42;
	double PierW = BayW * 0.36;
	switch (Mode)
	{
	case EBdWindows::Ribbon: BandH = FH * 0.46; PierW = 0.0; break;
	case EBdWindows::Curtain: BandH = FMath::Max(16.0, FH * 0.1); PierW = 14.0; break;
	case EBdWindows::Balcony: BandH = FH * 0.3; PierW = BayW * 0.2; break;
	default: break;
	}
	const FVector2f BandFinish = Mode == EBdWindows::Curtain ? BdFinish::Metal : BdFinish::Matt;
	for (int32 k = 0; k < Floors; ++k)
	{
		const double Z = Z0 + k * FH;
		FaceRect(F, Face, Plane, A0, A1, Z, Z + BandH, Mode == EBdWindows::Balcony ? 9.0 : 7.0, Wall, BandFinish);
	}
	FaceRect(F, Face, Plane, A0, A1, Z1 - FMath::Min(FH * 0.12, 40.0), Z1, 7.0, Wall, BandFinish);
	if (PierW > 0.0)
	{
		const int32 Bays = FMath::Max(1, FMath::RoundToInt32((A1 - A0) / BayW));
		const double BW = (A1 - A0) / Bays;
		for (int32 b = 0; b <= Bays; ++b)
		{
			const double A = A0 + b * BW;
			FaceRect(F, Face, Plane, FMath::Max(A0, A - PierW * 0.5), FMath::Min(A1, A + PierW * 0.5), Z0, Z1, 5.0, Wall, BandFinish);
		}
	}
}

void FBdMesh::GableRoof(const FBdFrame& F, double U0, double V0, double U1, double V1, double ZEave, double ZRidge, bool bRidgeAlongU,
	const FColor& Roof, const FColor& Wall, double Overhang)
{
	// Work in (along ridge, across ridge) and map back to (U, V).
	auto P = [&](double A, double B, double Z) { return bRidgeAlongU ? F.P(A, B, Z) : F.P(B, A, Z); };
	auto N = [&](double A, double B, double Z) { return bRidgeAlongU ? F.N(A, B, Z) : F.N(B, A, Z); };
	const double A0 = bRidgeAlongU ? U0 : V0;
	const double A1 = bRidgeAlongU ? U1 : V1;
	const double B0 = bRidgeAlongU ? V0 : U0;
	const double B1 = bRidgeAlongU ? V1 : U1;
	const double Half = (B1 - B0) * 0.5;
	const double Mid = (B0 + B1) * 0.5;
	const double Rise = ZRidge - ZEave;
	const double Drop = Overhang * Rise / FMath::Max(Half, 1.0);
	const double Len = FMath::Sqrt(Rise * Rise + Half * Half);
	Quad(P(A0 - Overhang, B0 - Overhang, ZEave - Drop), P(A1 + Overhang, B0 - Overhang, ZEave - Drop), P(A1 + Overhang, Mid, ZRidge), P(A0 - Overhang, Mid, ZRidge),
		N(0.0, -Rise / Len, Half / Len), Roof, BdFinish::Matt);
	Quad(P(A0 - Overhang, B1 + Overhang, ZEave - Drop), P(A1 + Overhang, B1 + Overhang, ZEave - Drop), P(A1 + Overhang, Mid, ZRidge), P(A0 - Overhang, Mid, ZRidge),
		N(0.0, Rise / Len, Half / Len), Roof, BdFinish::Matt);
	Tri(P(A0, B0, ZEave), P(A0, B1, ZEave), P(A0, Mid, ZRidge), N(-1.0, 0.0, 0.0), Wall, BdFinish::Matt);
	Tri(P(A1, B0, ZEave), P(A1, B1, ZEave), P(A1, Mid, ZRidge), N(1.0, 0.0, 0.0), Wall, BdFinish::Matt);
}

void FBdMesh::HipRoof(const FBdFrame& F, double U0, double V0, double U1, double V1, double ZEave, double ZRidge, const FColor& Roof, double Overhang)
{
	const bool bAlongU = (U1 - U0) >= (V1 - V0);
	auto P = [&](double A, double B, double Z) { return bAlongU ? F.P(A, B, Z) : F.P(B, A, Z); };
	const double A0 = (bAlongU ? U0 : V0) - Overhang;
	const double A1 = (bAlongU ? U1 : V1) + Overhang;
	const double B0 = (bAlongU ? V0 : U0) - Overhang;
	const double B1 = (bAlongU ? V1 : U1) + Overhang;
	const double Half = (B1 - B0) * 0.5;
	const double Mid = (B0 + B1) * 0.5;
	const double RidgeA0 = FMath::Min(A0 + Half, (A0 + A1) * 0.5);
	const double RidgeA1 = FMath::Max(A1 - Half, (A0 + A1) * 0.5);
	const double Ze = ZEave - Overhang * (ZRidge - ZEave) / FMath::Max(Half - Overhang, 1.0);
	auto Up = [](const FVector3d& A, const FVector3d& B, const FVector3d& C)
	{
		FVector3d Nn = FVector3d::CrossProduct(B - A, C - A).GetSafeNormal();
		return FVector3f(Nn.Z < 0.0 ? -Nn : Nn);
	};
	const FVector3d E00 = P(A0, B0, Ze), E10 = P(A1, B0, Ze), E11 = P(A1, B1, Ze), E01 = P(A0, B1, Ze);
	const FVector3d R0 = P(RidgeA0, Mid, ZRidge), R1 = P(RidgeA1, Mid, ZRidge);
	Quad(E00, E10, R1, R0, Up(E00, E10, R1), Roof, BdFinish::Matt);
	Quad(E01, E11, R1, R0, Up(E01, E11, R1), Roof, BdFinish::Matt);
	Tri(E00, E01, R0, Up(E00, E01, R0), Roof, BdFinish::Matt);
	Tri(E10, E11, R1, Up(E10, E11, R1), Roof, BdFinish::Matt);
}

void FBdMesh::Prism(const FVector3d& Base, double R0, double R1, double Height, int32 Sides, const FColor& Side, const FColor& Top,
	const FVector2f& RM, double AngleDeg, bool bCap)
{
	Sides = FMath::Clamp(Sides, 3, 32);
	const FVector3d TopC = Base + FVector3d(0.0, 0.0, Height);
	for (int32 i = 0; i < Sides; ++i)
	{
		const double Ang0 = FMath::DegreesToRadians(AngleDeg + 360.0 * i / Sides);
		const double Ang1 = FMath::DegreesToRadians(AngleDeg + 360.0 * (i + 1) / Sides);
		const double AngM = (Ang0 + Ang1) * 0.5;
		const FVector3d D0(FMath::Cos(Ang0), FMath::Sin(Ang0), 0.0);
		const FVector3d D1(FMath::Cos(Ang1), FMath::Sin(Ang1), 0.0);
		const FVector3f Nrm = FVector3f(FVector3d(FMath::Cos(AngM) * Height, FMath::Sin(AngM) * Height, R0 - R1).GetSafeNormal());
		if (R1 < 1.0)
		{
			Tri(Base + D0 * R0, Base + D1 * R0, TopC, Nrm, Side, RM);
		}
		else
		{
			Quad(Base + D0 * R0, Base + D1 * R0, TopC + D1 * R1, TopC + D0 * R1, Nrm, Side, RM);
			if (bCap)
			{
				Tri(TopC, TopC + D0 * R1, TopC + D1 * R1, FVector3f::UpVector, Top, RM);
			}
		}
	}
}

void FBdMesh::OrientedBox(const FVector3d& Centre, const FVector3d& AX, const FVector3d& AY, const FVector3d& AZ, const FVector3d& Half,
	const FColor& Col, const FVector2f& RM)
{
	const FVector3d X = AX * Half.X;
	const FVector3d Y = AY * Half.Y;
	const FVector3d Z = AZ * Half.Z;
	auto Face = [&](const FVector3d& N, const FVector3d& U, const FVector3d& V)
	{
		const FVector3d C = Centre + N;
		Quad(C - U - V, C + U - V, C + U + V, C - U + V, FVector3f(N.GetSafeNormal()), Col, RM);
	};
	Face(X, Y, Z);
	Face(-X, Y, Z);
	Face(Y, X, Z);
	Face(-Y, X, Z);
	Face(Z, X, Y);
	Face(-Z, X, Y);
}

void FBdMesh::Bar(const FVector3d& A, const FVector3d& B, double Width, double Thick, const FColor& Col, const FVector2f& RM)
{
	const FVector3d D = B - A;
	const double Len = D.Size();
	if (Len < 1.0)
	{
		return;
	}
	const FVector3d AX = D / Len;
	const FVector3d Ref = FMath::Abs(AX.Z) < 0.9 ? FVector3d(0.0, 0.0, 1.0) : FVector3d(0.0, 1.0, 0.0);
	const FVector3d AY = FVector3d::CrossProduct(Ref, AX).GetSafeNormal();
	const FVector3d AZ = FVector3d::CrossProduct(AX, AY);
	OrientedBox((A + B) * 0.5, AX, AY, AZ, FVector3d(Len * 0.5, Width * 0.5, Thick * 0.5), Col, RM);
}

// ---------------------------------------------------------------------------------------------
// Recipes

namespace
{
	using namespace TotalledBackdropLook;

	/** A flat roof behind a low parapet: rim, the parapet's inner faces and the roof deck. */
	void Parapet(FBdMesh& M, const FBdFrame& F, double HU, double HV, double H, double Par, const FColor& Wall, const FColor& Roof)
	{
		const double T = FMath::Min(35.0, FMath::Min(HU, HV) * 0.2);
		const double Top = H + Par;
		const FVector3f Up = FVector3f::UpVector;
		M.Quad(F.P(-HU, -HV, Top), F.P(HU, -HV, Top), F.P(HU, -HV + T, Top), F.P(-HU, -HV + T, Top), Up, Wall, BdFinish::Matt);
		M.Quad(F.P(-HU, HV - T, Top), F.P(HU, HV - T, Top), F.P(HU, HV, Top), F.P(-HU, HV, Top), Up, Wall, BdFinish::Matt);
		M.Quad(F.P(-HU, -HV + T, Top), F.P(-HU + T, -HV + T, Top), F.P(-HU + T, HV - T, Top), F.P(-HU, HV - T, Top), Up, Wall, BdFinish::Matt);
		M.Quad(F.P(HU - T, -HV + T, Top), F.P(HU, -HV + T, Top), F.P(HU, HV - T, Top), F.P(HU - T, HV - T, Top), Up, Wall, BdFinish::Matt);
		const FColor Inner = Shade(Wall, 0.85f);
		M.FaceRect(F, 3, HV - T, -HU + T, HU - T, H, Top, 0.0, Inner, BdFinish::Matt);
		M.FaceRect(F, 2, -HV + T, -HU + T, HU - T, H, Top, 0.0, Inner, BdFinish::Matt);
		M.FaceRect(F, 1, HU - T, -HV + T, HV - T, H, Top, 0.0, Inner, BdFinish::Matt);
		M.FaceRect(F, 0, -HU + T, -HV + T, HV - T, H, Top, 0.0, Inner, BdFinish::Matt);
		M.Quad(F.P(-HU + T, -HV + T, H), F.P(HU - T, -HV + T, H), F.P(HU - T, HV - T, H), F.P(-HU + T, HV - T, H), Up, Roof, BdFinish::Matt);
	}

	/** Lift rooms, plant and tanks on a flat roof. */
	void RoofPlant(FBdMesh& M, const FBdFrame& F, double HU, double HV, double H, const FBdLook& L, FRandomStream& R, int32 Count)
	{
		const FColor Plant(150, 152, 150, 0);
		for (int32 i = 0; i < Count; ++i)
		{
			const double W = R.FRandRange(180.0, i == 0 ? 420.0 : 300.0);
			const double D = R.FRandRange(150.0, i == 0 ? 420.0 : 260.0);
			const double Hh = i == 0 ? R.FRandRange(260.0, 380.0) : R.FRandRange(90.0, 180.0);
			if (HU < W * 0.5 + 120.0 || HV < D * 0.5 + 120.0)
			{
				continue;
			}
			const double U = R.FRandRange(-HU + W * 0.5 + 100.0, HU - W * 0.5 - 100.0);
			const double V = R.FRandRange(-HV + D * 0.5 + 100.0, HV - D * 0.5 - 100.0);
			const FColor C = i == 0 ? L.Wall2 : Plant;
			M.Box(F, U - W * 0.5, V - D * 0.5, H - 5.0, U + W * 0.5, V + D * 0.5, H + Hh, C, Shade(C, 1.08f), i == 0 ? BdFinish::Matt : BdFinish::Metal);
		}
	}

	/** The four faces of a box as (face, plane, half width along it). */
	void FaceInfo(int32 Face, double HU, double HV, double& Plane, double& HalfAlong)
	{
		Plane = Face == 0 ? HU : Face == 1 ? -HU : Face == 2 ? HV : -HV;
		HalfAlong = Face < 2 ? HV : HU;
	}
}

void TotalledBackdropRecipes::Office(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R, EBdWindows Mode, bool bShops)
{
	const double HU = S.HU;
	const double HV = S.HV;
	const double H = S.Height;
	const FBdLook& L = S.Look;
	const bool bFlat = S.Detail >= 2;
	const double Par = bFlat ? 0.0 : 90.0;
	M.Box(F, -HU, -HV, S.Z0, HU, HV, H + Par, L.Wall, L.Roof, BdFinish::Matt, bFlat ? FBdMesh::FNoBottom : FBdMesh::FSides);
	if (!bFlat)
	{
		Parapet(M, F, HU, HV, H, Par, L.Wall, L.Roof);
	}
	const double Base = FMath::Max(S.Z0, 0.0);
	const double WZ0 = Base + (bShops ? 520.0 : 140.0);
	const double WZ1 = H - 60.0;
	const double FloorH = Mode == EBdWindows::Grid ? 330.0 : 370.0;
	const double BayW = R.FRandRange(260.0, 380.0);
	const FColor Band = (Mode == EBdWindows::Ribbon || Mode == EBdWindows::Curtain) ? L.Wall2 : (Mode == EBdWindows::Balcony ? L.Trim : L.Wall);
	for (int32 Face = 0; Face < 4; ++Face)
	{
		double Plane, Half;
		FaceInfo(Face, HU, HV, Plane, Half);
		if (S.Detail >= 2)
		{
			// Far away: just the strips of glass.
			const int32 Floors = FMath::Max(1, FMath::RoundToInt32((WZ1 - WZ0) / (FloorH * 2.5)));
			const double FH = (WZ1 - WZ0) / Floors;
			for (int32 k = 0; k < Floors; ++k)
			{
				M.FaceRect(F, Face, Plane, -Half + 80.0, Half - 80.0, WZ0 + k * FH, WZ0 + k * FH + FH * 0.55, 3.0, L.Glass, BdFinish::Glass);
			}
			continue;
		}
		M.Windows(F, Face, Plane, -Half + 70.0, Half - 70.0, WZ0, WZ1, FloorH, BayW, L.Glass, Band, Mode);
	}
	if (bShops)
	{
		// Shop fronts and their fascia signs along the front.
		M.FaceRect(F, 2, HV, -HU + 40.0, HU - 40.0, Base + 40.0, Base + 330.0, 3.0, Shade(L.Glass, 0.75f), BdFinish::Glass);
		double A = -HU + 30.0;
		const FBdPalette& Signs = TotalledBackdropLook::Palette(TEXT("city"));
		while (A < HU - 200.0)
		{
			const double W = FMath::Min(R.FRandRange(450.0, 900.0), HU - 30.0 - A);
			const FColor Sign = Shade(Signs.Accents[R.RandRange(0, Signs.Accents.Num() - 1)], 1.0f);
			if (S.Detail == 0)
			{
				M.Box(F, A + 20.0, HV, Base + 345.0, A + W - 20.0, HV + 28.0, Base + 440.0, Sign, Sign, BdFinish::Paint);
				M.FaceRect(F, 2, HV + 28.0, A + W * 0.25, A + W * 0.75, Base + 375.0, Base + 410.0, 2.0, FColor(245, 245, 240, 0), BdFinish::Paint);
			}
			else
			{
				M.FaceRect(F, 2, HV, A + 20.0, A + W - 20.0, Base + 345.0, Base + 440.0, 4.0, Sign, BdFinish::Paint);
			}
			A += W;
		}
	}
	else if (S.Detail == 0)
	{
		M.FaceRect(F, 2, HV, -150.0, 150.0, Base, Base + 300.0, 6.0, Shade(L.Glass, 0.6f), BdFinish::Glass);
	}
	if (!bFlat)
	{
		RoofPlant(M, F, HU, HV, H, L, R, S.Detail == 0 ? R.RandRange(1, 3) : 1);
	}
}

void TotalledBackdropRecipes::Tower(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const bool bPodium = S.Height > 4000.0 && R.FRand() < 0.65 && S.HU > 1200.0 && S.HV > 1200.0;
	if (!bPodium)
	{
		Office(M, F, S, R, R.FRand() < 0.75 ? EBdWindows::Curtain : EBdWindows::Ribbon, false);
	}
	else
	{
		FBdSpec Pod = S;
		Pod.Height = FMath::Min(R.FRandRange(900.0, 1500.0), S.Height * 0.3);
		Office(M, F, Pod, R, EBdWindows::Ribbon, S.Detail == 0);
		FBdSpec Up = S;
		Up.HU = S.HU * R.FRandRange(0.6f, 0.8f);
		Up.HV = S.HV * R.FRandRange(0.6f, 0.8f);
		Up.Z0 = Pod.Height - 20.0;
		Office(M, F, Up, R, EBdWindows::Curtain, false);
	}
	// A crown or a mast on the tallest.
	if (S.Detail < 2 && S.Height > 6000.0)
	{
		const double CU = S.HU * (bPodium ? 0.45 : 0.6);
		const double CV = S.HV * (bPodium ? 0.45 : 0.6);
		const double Top = S.Height + 90.0;
		M.Box(F, -CU, -CV, Top - 10.0, CU, CV, Top + R.FRandRange(300.0, 700.0), S.Look.Wall2, S.Look.Roof, BdFinish::Metal);
		if (R.FRand() < 0.5)
		{
			M.Prism(F.P(0.0, 0.0, Top), 60.0, 15.0, R.FRandRange(900.0, 2000.0), 4, FColor(200, 200, 204, 0), FColor(200, 40, 40, 0), BdFinish::Metal, 45.0);
		}
	}
}

void TotalledBackdropRecipes::Flats(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	Office(M, F, S, R, R.FRand() < 0.55 ? EBdWindows::Balcony : EBdWindows::Grid, S.Detail == 0 && R.FRand() < 0.3);
}

void TotalledBackdropRecipes::Hotel(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	Office(M, F, S, R, EBdWindows::Balcony, false);
	if (S.Detail >= 2)
	{
		return;
	}
	const FBdLook& L = S.Look;
	const double Base = FMath::Max(S.Z0, 0.0);
	// Entrance canopy and a name board on the roof (colour blocks only).
	M.Box(F, -S.HU * 0.25, S.HV, Base + 300.0, S.HU * 0.25, S.HV + 260.0, Base + 345.0, L.Accent, L.Accent, BdFinish::Paint);
	const double SignW = FMath::Min(S.HU * 0.7, 1400.0);
	const double Top = S.Height + 90.0;
	M.Box(F, -SignW, S.HV - 90.0, Top, SignW, S.HV - 50.0, Top + 280.0, L.Accent, L.Accent, BdFinish::Paint);
	M.FaceRect(F, 2, S.HV - 50.0, -SignW * 0.8, SignW * 0.8, Top + 70.0, Top + 210.0, 2.0, L.Trim, BdFinish::Paint);
}

void TotalledBackdropRecipes::Terrace(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R, int32 Storeys, double HouseW, bool bGuestHouse,
	const FBdPalette& Pal, const TArray<FColor>& Walls)
{
	const double HU = S.HU;
	const double HV = S.HV;
	const FBdLook& L = S.Look;
	const int32 N = FMath::Max(1, FMath::RoundToInt32(2.0 * HU / HouseW));
	const double W = 2.0 * HU / N;
	const double FloorH = bGuestHouse ? 300.0 : 275.0;
	const double Base = FMath::Max(S.Z0, 0.0);
	const double Eave = Base + Storeys * FloorH + 40.0;
	const double Ridge = Eave + HV * (bGuestHouse ? 0.62 : 0.72);
	M.Box(F, -HU, -HV, S.Z0, HU, HV, Eave, L.Wall, L.Roof, BdFinish::Matt, FBdMesh::FSides);
	M.GableRoof(F, -HU, -HV, HU, HV, Eave, Ridge, true, L.Roof, L.Wall, 30.0);
	const bool bPainted = bGuestHouse || Walls.Num() > 0 || R.FRand() < 0.2;
	for (int32 i = 0; i < N; ++i)
	{
		const double A0 = -HU + i * W;
		const double A1 = A0 + W;
		FRandomStream HR(R.RandHelper(1 << 30));
		const FBdLook HL = Pick(Pal, Walls, HR);
		if (bPainted)
		{
			M.FaceRect(F, 2, HV, A0 + 2.0, A1 - 2.0, Base, Eave, 1.5, HL.Wall, BdFinish::Paint);
		}
		if (S.Detail >= 2)
		{
			continue;
		}
		// Door, a ground floor window and two windows on every floor above; one at the back.
		M.FaceRect(F, 2, HV, A0 + W * 0.1, A0 + W * 0.1 + 100.0, Base, Base + 215.0, 4.0, HL.Accent, BdFinish::Paint);
		if (bGuestHouse && W > 520.0)
		{
			// A bay window rising through the lower floors.
			const double BayTop = Base + FloorH * 2.0 + 20.0;
			M.Box(F, A0 + W * 0.42, HV, Base, A1 - W * 0.12, HV + 75.0, BayTop, HL.Trim, HL.Trim, BdFinish::Paint);
			for (int32 k = 0; k < 2; ++k)
			{
				M.FaceRect(F, 2, HV + 75.0, A0 + W * 0.47, A1 - W * 0.17, Base + k * FloorH + 70.0, Base + k * FloorH + 230.0, 2.0, L.Glass, BdFinish::Glass);
			}
		}
		else
		{
			M.FaceRect(F, 2, HV, A0 + W * 0.45, A1 - W * 0.12, Base + 75.0, Base + 215.0, 4.0, L.Glass, BdFinish::Glass);
		}
		for (int32 k = (bGuestHouse && W > 520.0) ? 2 : 1; k < Storeys; ++k)
		{
			const double Z = Base + k * FloorH + 70.0;
			M.FaceRect(F, 2, HV, A0 + W * 0.14, A0 + W * 0.42, Z, Z + 150.0, 4.0, L.Glass, BdFinish::Glass);
			M.FaceRect(F, 2, HV, A0 + W * 0.58, A1 - W * 0.14, Z, Z + 150.0, 4.0, L.Glass, BdFinish::Glass);
		}
		for (int32 k = 0; k < Storeys; ++k)
		{
			const double Z = Base + k * FloorH + 80.0;
			M.FaceRect(F, 3, -HV, A0 + W * 0.3, A1 - W * 0.3, Z, Z + 135.0, 4.0, L.Glass, BdFinish::Glass);
		}
		if (i % 2 == 1 || N == 1)
		{
			// Chimney stack on the party wall.
			const double Cu = N == 1 ? 0.0 : A0;
			M.Box(F, Cu - 45.0, -40.0, Ridge - 90.0, Cu + 45.0, 40.0, Ridge + 120.0, L.Wall2, Shade(L.Wall2, 0.8f), BdFinish::Matt);
		}
	}
	if (bGuestHouse && S.Detail < 2)
	{
		M.FaceRect(F, 2, HV, -HU, HU, Eave - 45.0, Eave, 3.5, L.Trim, BdFinish::Paint);
	}
}

void TotalledBackdropRecipes::House(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const double HU = S.HU;
	const double HV = S.HV;
	const FBdLook& L = S.Look;
	const double Base = FMath::Max(S.Z0, 0.0);
	const double Eave = Base + (S.Height > 0.0 ? S.Height : 560.0);
	M.Box(F, -HU, -HV, S.Z0, HU, HV, Eave, L.Wall, L.Roof, BdFinish::Matt, FBdMesh::FSides);
	const double Ridge = Eave + FMath::Min(HU, HV) * 0.8;
	if (R.FRand() < 0.5)
	{
		M.GableRoof(F, -HU, -HV, HU, HV, Eave, Ridge, HU >= HV, L.Roof, L.Wall, 30.0);
	}
	else
	{
		M.HipRoof(F, -HU, -HV, HU, HV, Eave, Ridge, L.Roof, 30.0);
	}
	if (S.Detail >= 2)
	{
		return;
	}
	M.FaceRect(F, 2, HV, -60.0, 50.0, Base, Base + 215.0, 4.0, L.Accent, BdFinish::Paint);
	M.FaceRect(F, 2, HV, -HU + 80.0, -110.0, Base + 80.0, Base + 220.0, 4.0, L.Glass, BdFinish::Glass);
	M.FaceRect(F, 2, HV, 100.0, HU - 80.0, Base + 80.0, Base + 220.0, 4.0, L.Glass, BdFinish::Glass);
	M.FaceRect(F, 2, HV, -HU + 80.0, -110.0, Base + 340.0, Base + 480.0, 4.0, L.Glass, BdFinish::Glass);
	M.FaceRect(F, 2, HV, 100.0, HU - 80.0, Base + 340.0, Base + 480.0, 4.0, L.Glass, BdFinish::Glass);
	M.FaceRect(F, 3, -HV, -HU * 0.6, HU * 0.6, Base + 340.0, Base + 470.0, 4.0, L.Glass, BdFinish::Glass);
	M.Box(F, HU * 0.4 - 45.0, -45.0, Ridge - 150.0, HU * 0.4 + 45.0, 45.0, Ridge + 80.0, L.Wall2, L.Wall2, BdFinish::Matt);
}

void TotalledBackdropRecipes::Shed(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const double HU = S.HU;
	const double HV = S.HV;
	const double H = S.Height;
	const FBdLook& L = S.Look;
	M.Box(F, -HU, -HV, S.Z0, HU, HV, H, L.Wall, L.Roof, BdFinish::Matt);
	if (S.Detail < 2)
	{
		const FColor Rib = Shade(L.Wall, 0.86f);
		for (int32 Face = 0; Face < 4; ++Face)
		{
			double Plane, Half;
			FaceInfo(Face, HU, HV, Plane, Half);
			const double P = Plane;
			for (double A = -Half + 300.0; A < Half - 100.0; A += 500.0)
			{
				M.FaceRect(F, Face, P, A, A + 45.0, 0.0, H - 300.0, 3.0, Rib, BdFinish::Metal);
			}
			// The company colour along the top.
			M.FaceRect(F, Face, P, -Half, Half, H - 280.0, H - 60.0, 5.0, L.Accent, BdFinish::Paint);
		}
		// Loading doors along the front, with the dock at lorry height.
		const FColor Door(62, 64, 70, 0);
		for (double A = -HU + 900.0; A < HU - 2200.0; A += 420.0)
		{
			M.FaceRect(F, 2, HV, A, A + 300.0, 110.0, 470.0, 6.0, Door, BdFinish::Metal);
		}
		// Roof lights.
		const FColor Light(206, 214, 220, 0);
		for (double V = -HV + 800.0; V < HV - 600.0; V += 1400.0)
		{
			M.Quad(F.P(-HU + 400.0, V, H + 4.0), F.P(HU - 400.0, V, H + 4.0), F.P(HU - 400.0, V + 160.0, H + 4.0), F.P(-HU + 400.0, V + 160.0, H + 4.0),
				FVector3f::UpVector, Light, BdFinish::Glass);
		}
	}
	// The office at the front corner.
	const double OfficeW = FMath::Min(2000.0, HU * 0.5);
	M.Box(F, HU - OfficeW, HV - 900.0, S.Z0, HU + 12.0, HV + 12.0, 820.0, Shade(L.Trim, 1.0f), L.Roof, BdFinish::Matt);
	if (S.Detail < 2)
	{
		M.FaceRect(F, 2, HV + 12.0, HU - OfficeW + 80.0, HU - 80.0, 120.0, 330.0, 3.0, L.Glass, BdFinish::Glass);
		M.FaceRect(F, 2, HV + 12.0, HU - OfficeW + 80.0, HU - 80.0, 450.0, 700.0, 3.0, L.Glass, BdFinish::Glass);
	}
}

void TotalledBackdropRecipes::Unit(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const double HU = S.HU;
	const double HV = S.HV;
	const double H = S.Height;
	const FBdLook& L = S.Look;
	M.Box(F, -HU, -HV, S.Z0, HU, HV, H, L.Wall, L.Roof, BdFinish::Matt, FBdMesh::FSides);
	M.GableRoof(F, -HU, -HV, HU, HV, H, H + HV * 0.18, true, L.Roof, L.Wall, 25.0);
	if (S.Detail >= 2)
	{
		return;
	}
	const int32 Doors = FMath::Clamp((int32)(HU * 2.0 / 900.0), 1, 4);
	for (int32 i = 0; i < Doors; ++i)
	{
		const double A = -HU + (i + 0.5) * (2.0 * HU / Doors);
		M.FaceRect(F, 2, HV, A - 200.0, A + 200.0, 0.0, FMath::Min(450.0, H - 120.0), 5.0, Shade(L.Wall2, 0.8f), BdFinish::Metal);
	}
	M.FaceRect(F, 2, HV, -HU, HU, H - 120.0, H - 20.0, 6.0, L.Accent, BdFinish::Paint);
}

void TotalledBackdropRecipes::Barn(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const FBdLook& L = S.Look;
	M.Box(F, -S.HU, -S.HV, S.Z0, S.HU, S.HV, S.Height, L.Wall, L.Roof, BdFinish::Matt, FBdMesh::FSides);
	M.GableRoof(F, -S.HU, -S.HV, S.HU, S.HV, S.Height, S.Height + S.HV * 0.5, true, L.Roof, L.Wall, 40.0);
	if (S.Detail < 2)
	{
		M.FaceRect(F, 2, S.HV, -250.0, 250.0, 0.0, FMath::Min(450.0, S.Height - 60.0), 5.0, Shade(L.Wall, 0.6f), BdFinish::Matt);
	}
}

void TotalledBackdropRecipes::MultiStorey(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const double HU = S.HU;
	const double HV = S.HV;
	const double H = S.Height;
	const FColor Concrete(178, 176, 168, 0);
	const FColor Deck(92, 94, 98, 0);
	const FColor Dark(42, 44, 48, 0);
	M.Box(F, -HU, -HV, S.Z0, HU, HV, H + 110.0, Concrete, Deck, BdFinish::Matt, FBdMesh::FSides);
	Parapet(M, F, HU, HV, H, 110.0, Concrete, Deck);
	const int32 Levels = FMath::Max(1, FMath::FloorToInt32(H / 300.0));
	for (int32 Face = 0; Face < 4; ++Face)
	{
		double Plane, Half;
		FaceInfo(Face, HU, HV, Plane, Half);
		const double P = Plane;
		for (int32 k = 0; k < Levels; ++k)
		{
			M.FaceRect(F, Face, P, -Half + 120.0, Half - 120.0, k * 300.0 + 115.0, k * 300.0 + 280.0, 3.0, Dark, BdFinish::Matt);
		}
	}
	// Stair tower and a few cars on the top deck.
	M.Box(F, HU - 500.0, HV - 500.0, H - 10.0, HU + 10.0, HV + 10.0, H + 380.0, S.Look.Accent, Concrete, BdFinish::Paint);
	if (S.Detail == 0)
	{
		const int32 Cars = R.RandRange(3, 8);
		for (int32 i = 0; i < Cars; ++i)
		{
			const double U = R.FRandRange(-HU + 400.0, HU - 900.0);
			const double V = (i % 2 == 0 ? -1.0 : 1.0) * (HV * 0.5);
			FBdFrame CF(FVector2D(F.P(U, V, 0.0).X, F.P(U, V, 0.0).Y), F.Origin.Z + H, FMath::RadiansToDegrees(FMath::Atan2(F.S, F.C)) + 90.0);
			Car(M, CF, R);
		}
	}
}

void TotalledBackdropRecipes::Church(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const FBdLook& L = S.Look;
	const double HU = S.HU;
	const double HV = FMath::Min(S.HV, 650.0);
	const double TowerW = FMath::Min(650.0, HU * 0.4);
	const double NaveU0 = -HU + TowerW;
	const double Eave = 800.0;
	M.Box(F, NaveU0, -HV, S.Z0, HU, HV, Eave, L.Wall, L.Roof, BdFinish::Matt, FBdMesh::FSides);
	M.GableRoof(F, NaveU0, -HV, HU, HV, Eave, Eave + HV * 0.9, true, L.Roof, L.Wall, 40.0);
	const double Spire = S.Height > 0.0 ? S.Height : 4200.0;
	const double TowerH = Spire * 0.48;
	const double T = TowerW * 0.5;
	M.Box(F, -HU, -T, S.Z0, -HU + TowerW, T, TowerH, L.Wall2, L.Roof, BdFinish::Matt, FBdMesh::FNoBottom);
	const FVector3d TowerTop = F.P(-HU + T, 0.0, TowerH);
	if (R.FRand() < 0.75)
	{
		M.Prism(TowerTop, T * 1.414, 0.0, Spire - TowerH, 4, L.Roof, L.Roof, BdFinish::Matt, FMath::RadiansToDegrees(FMath::Atan2(F.S, F.C)) + 45.0);
	}
	else
	{
		// A battlemented tower top with corner pinnacles.
		for (int32 c = 0; c < 4; ++c)
		{
			const double U = -HU + (c % 2 == 0 ? 40.0 : TowerW - 40.0);
			const double V = c < 2 ? -T + 40.0 : T - 40.0;
			M.Box(F, U - 40.0, V - 40.0, TowerH - 5.0, U + 40.0, V + 40.0, TowerH + 260.0, L.Wall2, L.Wall2, BdFinish::Matt);
		}
	}
	if (S.Detail >= 2)
	{
		return;
	}
	const FColor Lead(60, 66, 80, 0);
	for (double U = NaveU0 + 250.0; U < HU - 200.0; U += 420.0)
	{
		M.FaceRect(F, 2, HV, U, U + 110.0, 220.0, 640.0, 4.0, Lead, BdFinish::Glass);
		M.FaceRect(F, 3, -HV, U, U + 110.0, 220.0, 640.0, 4.0, Lead, BdFinish::Glass);
	}
	M.FaceRect(F, 0, HU, -HV * 0.4, HV * 0.4, 300.0, Eave + HV * 0.4, 4.0, Lead, BdFinish::Glass);
	// Clock faces.
	const FColor Clock(240, 236, 220, 0);
	M.FaceRect(F, 2, T, -HU + T - 110.0, -HU + T + 110.0, TowerH - 420.0, TowerH - 200.0, 4.0, Clock, BdFinish::Paint);
	M.FaceRect(F, 3, -T, -HU + T - 110.0, -HU + T + 110.0, TowerH - 420.0, TowerH - 200.0, 4.0, Clock, BdFinish::Paint);
	M.FaceRect(F, 1, -HU, -110.0, 110.0, TowerH - 420.0, TowerH - 200.0, 4.0, Clock, BdFinish::Paint);
}

void TotalledBackdropRecipes::SkylineBlock(FBdMesh& M, const FBdFrame& F, const FBdSpec& S, FRandomStream& R)
{
	const FBdLook& L = S.Look;
	M.Box(F, -S.HU, -S.HV, S.Z0, S.HU, S.HV, S.Height, L.Wall, L.Roof, BdFinish::Matt);
	const int32 Strips = FMath::Clamp((int32)(S.Height / 700.0), 1, 8);
	for (int32 Face = 0; Face < 4; ++Face)
	{
		double Plane, Half;
		FaceInfo(Face, S.HU, S.HV, Plane, Half);
		const double P = Plane;
		for (int32 k = 0; k < Strips; ++k)
		{
			const double Z = S.Height * (k + 0.35) / (Strips + 0.3);
			M.FaceRect(F, Face, P, -Half * 0.85, Half * 0.85, Z, Z + S.Height * 0.4 / (Strips + 1), 4.0, L.Glass, BdFinish::Glass);
		}
	}
	if (R.FRand() < 0.3)
	{
		M.Box(F, -S.HU * 0.5, -S.HV * 0.5, S.Height - 10.0, S.HU * 0.5, S.HV * 0.5, S.Height + S.Height * 0.08, L.Wall2, L.Roof, BdFinish::Matt);
	}
}

void TotalledBackdropRecipes::Car(FBdMesh& M, const FBdFrame& F, FRandomStream& R)
{
	static const FColor Paints[] = { FColor(214, 48, 49, 0), FColor(9, 132, 227, 0), FColor(236, 240, 241, 0), FColor(45, 52, 54, 0), FColor(178, 190, 195, 0),
		FColor(253, 203, 110, 0), FColor(0, 184, 148, 0), FColor(99, 110, 114, 0), FColor(30, 39, 46, 0), FColor(162, 155, 254, 0) };
	const FColor Paint = Paints[R.RandRange(0, UE_ARRAY_COUNT(Paints) - 1)];
	M.Box(F, -210.0, -86.0, 22.0, 210.0, 86.0, 98.0, Paint, Paint, BdFinish::Paint);
	M.Box(F, -120.0, -78.0, 98.0, 80.0, 78.0, 148.0, FColor(46, 56, 66, 0), Paint, BdFinish::Glass);
	// Wheels, so it stands on the ground.
	const FColor Tyre(34, 34, 36, 0);
	M.Box(F, 105.0, -88.0, -5.0, 175.0, 88.0, 60.0, Tyre, Tyre, BdFinish::Matt, FBdMesh::FSides);
	M.Box(F, -175.0, -88.0, -5.0, -105.0, 88.0, 60.0, Tyre, Tyre, BdFinish::Matt, FBdMesh::FSides);
}

void TotalledBackdropRecipes::Trailer(FBdMesh& M, const FBdFrame& F, FRandomStream& R)
{
	static const FColor Paints[] = { FColor(236, 236, 232, 0), FColor(200, 200, 196, 0), FColor(30, 90, 160, 0), FColor(190, 40, 40, 0), FColor(40, 120, 70, 0) };
	const FColor Paint = Paints[R.RandRange(0, UE_ARRAY_COUNT(Paints) - 1)];
	M.Box(F, -680.0, -126.0, 110.0, 680.0, 126.0, 400.0, Paint, Shade(Paint, 1.05f), BdFinish::Paint);
	M.Box(F, -680.0, -110.0, 20.0, 600.0, 110.0, 110.0, FColor(40, 40, 44, 0), FColor(40, 40, 44, 0), BdFinish::Matt, FBdMesh::FSides);
	// Rear wheels and the landing legs at the front.
	M.Box(F, 360.0, -120.0, -5.0, 600.0, 120.0, 100.0, FColor(34, 34, 36, 0), FColor(34, 34, 36, 0), BdFinish::Matt, FBdMesh::FSides);
	M.Box(F, -520.0, -100.0, -5.0, -480.0, 100.0, 110.0, FColor(60, 60, 64, 0), FColor(60, 60, 64, 0), BdFinish::Metal, FBdMesh::FSides);
}

void TotalledBackdropRecipes::Tree(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R, bool bConifer)
{
	static const FColor Leaves[] = { FColor(66, 120, 52, 0), FColor(80, 136, 58, 0), FColor(58, 108, 50, 0), FColor(96, 146, 64, 0), FColor(72, 128, 70, 0) };
	const FColor Trunk(96, 72, 52, 0);
	const FColor Leaf = Shade(Leaves[R.RandRange(0, UE_ARRAY_COUNT(Leaves) - 1)], bConifer ? 0.78f : R.FRandRange(0.92f, 1.08f));
	const double T = FMath::Max(16.0, Height * 0.025);
	if (bConifer)
	{
		const double W = Height * R.FRandRange(0.17f, 0.22f);
		M.Box(F, -T, -T, -10.0, T, T, Height * 0.2, Trunk, Trunk, BdFinish::Matt, FBdMesh::FSides);
		M.Box(F, -W, -W, Height * 0.15, W, W, Height * 0.5, Leaf, Shade(Leaf, 1.08f), BdFinish::Leaf);
		M.Box(F, -W * 0.68, -W * 0.68, Height * 0.48, W * 0.68, W * 0.68, Height * 0.78, Leaf, Shade(Leaf, 1.08f), BdFinish::Leaf);
		M.Box(F, -W * 0.36, -W * 0.36, Height * 0.76, W * 0.36, W * 0.36, Height, Leaf, Shade(Leaf, 1.08f), BdFinish::Leaf);
		return;
	}
	const double W = Height * R.FRandRange(0.28f, 0.38f);
	const double Bottom = Height * R.FRandRange(0.3f, 0.4f);
	M.Box(F, -T, -T, -10.0, T, T, Bottom + 20.0, Trunk, Trunk, BdFinish::Matt, FBdMesh::FSides);
	M.Box(F, -W, -W, Bottom, W, W, Height * 0.8, Leaf, Shade(Leaf, 1.08f), BdFinish::Leaf);
	const double DU = R.FRandRange(-W * 0.2f, W * 0.2f);
	const double DV = R.FRandRange(-W * 0.2f, W * 0.2f);
	M.Box(F, DU - W * 0.62, DV - W * 0.62, Height * 0.78, DU + W * 0.62, DV + W * 0.62, Height, Shade(Leaf, 1.05f), Shade(Leaf, 1.14f), BdFinish::Leaf);
}

void TotalledBackdropRecipes::Hedge(FBdMesh& M, const FBdFrame& F, double HalfLen, FRandomStream& R)
{
	const FColor Leaf = Shade(FColor(62, 112, 48, 0), R.FRandRange(0.9f, 1.1f));
	M.Box(F, -HalfLen, -60.0, -10.0, HalfLen, 60.0, R.FRandRange(140.0f, 200.0f), Leaf, Shade(Leaf, 1.1f), BdFinish::Leaf);
}

void TotalledBackdropRecipes::Turbine(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R)
{
	const FColor White(236, 238, 236, 0);
	M.Prism(F.Origin, 230.0, 140.0, Height, 8, White, White, BdFinish::Paint);
	// Nacelle along U, rotor in the V-Z plane in front of it.
	const FVector3d AX = FVector3d(F.N(1, 0, 0));
	const FVector3d AY = FVector3d(F.N(0, 1, 0));
	const FVector3d AZ(0.0, 0.0, 1.0);
	const FVector3d Hub = F.P(560.0, 0.0, Height + 170.0);
	M.OrientedBox(F.P(80.0, 0.0, Height + 170.0), AX, AY, AZ, FVector3d(450.0, 175.0, 185.0), White, BdFinish::Paint);
	M.OrientedBox(Hub, AX, AY, AZ, FVector3d(110.0, 120.0, 120.0), White, BdFinish::Paint);
	const double Blade = Height * 0.46;
	const double Phase = R.FRandRange(0.0f, 120.0f);
	for (int32 b = 0; b < 3; ++b)
	{
		const double Ang = FMath::DegreesToRadians(Phase + b * 120.0);
		const FVector3d Dir = AY * FMath::Cos(Ang) + AZ * FMath::Sin(Ang);
		M.Bar(Hub + AX * 60.0 + Dir * 100.0, Hub + AX * 60.0 + Dir * Blade, 230.0, 60.0, White, BdFinish::Paint);
	}
}

void TotalledBackdropRecipes::Pylon(FBdMesh& M, const FBdFrame& F, double Height, TArray<FVector3d>& OutWirePoints)
{
	const FColor Steel(118, 124, 122, 0);
	const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(F.S, F.C));
	M.Prism(F.Origin, 520.0, 110.0, Height, 4, Steel, Steel, BdFinish::Metal, Yaw + 45.0);
	const double Arms[3] = { 0.64, 0.79, 0.93 };
	const double Spans[3] = { 950.0, 1150.0, 820.0 };
	OutWirePoints.Reset();
	for (int32 k = 0; k < 3; ++k)
	{
		const double Z = Height * Arms[k];
		M.Box(F, -45.0, -Spans[k], Z - 40.0, 45.0, Spans[k], Z + 40.0, Steel, Steel, BdFinish::Metal);
		OutWirePoints.Add(F.P(0.0, -Spans[k] + 40.0, Z - 160.0));
		OutWirePoints.Add(F.P(0.0, Spans[k] - 40.0, Z - 160.0));
	}
	M.Prism(F.P(0.0, 0.0, Height), 110.0, 0.0, 350.0, 4, Steel, Steel, BdFinish::Metal, Yaw + 45.0);
}

void TotalledBackdropRecipes::Crane(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R)
{
	const FColor Yellow(238, 186, 36, 0);
	const FColor Concrete(170, 168, 160, 0);
	const double Jib = R.FRandRange(4000.0f, 5500.0f);
	M.Box(F, -110.0, -110.0, -10.0, 110.0, 110.0, Height, Yellow, Yellow, BdFinish::Paint);
	M.Box(F, -1500.0, -70.0, Height, Jib, 70.0, Height + 180.0, Yellow, Yellow, BdFinish::Paint);
	M.Box(F, -1500.0, -150.0, Height - 260.0, -1000.0, 150.0, Height, Concrete, Concrete, BdFinish::Matt);
	M.Box(F, 110.0, -140.0, Height - 280.0, 360.0, 140.0, Height, FColor(230, 230, 226, 0), Yellow, BdFinish::Paint);
	M.Prism(F.P(0.0, 0.0, Height + 180.0), 150.0, 20.0, 800.0, 4, Yellow, Yellow, BdFinish::Paint, FMath::RadiansToDegrees(FMath::Atan2(F.S, F.C)) + 45.0);
	const double HookU = Jib * R.FRandRange(0.4f, 0.85f);
	const double HookZ = Height * R.FRandRange(0.45f, 0.8f);
	M.Bar(F.P(HookU, 0.0, Height), F.P(HookU, 0.0, HookZ), 12.0, 12.0, FColor(40, 40, 40, 0), BdFinish::Metal);
	M.Box(F, HookU - 60.0, -60.0, HookZ - 120.0, HookU + 60.0, 60.0, HookZ, Yellow, Yellow, BdFinish::Paint);
}

void TotalledBackdropRecipes::Chimney(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R)
{
	const FColor Brick(150, 82, 62, 0);
	const FColor Red(200, 50, 46, 0);
	const FColor White(236, 234, 228, 0);
	const bool bBanded = R.FRand() < 0.5;
	M.Prism(F.Origin, 360.0, 230.0, Height, 12, bBanded ? White : Brick, Shade(Brick, 0.5f), BdFinish::Matt);
	if (bBanded)
	{
		for (int32 k = 0; k < 3; ++k)
		{
			const double Z0 = Height * (0.7 + k * 0.1);
			const double Rr = 360.0 + (230.0 - 360.0) * (Z0 / Height) + 6.0;
			M.Prism(F.Origin + FVector3d(0.0, 0.0, Z0), Rr, Rr - 4.0, Height * 0.05, 12, Red, Red, BdFinish::Paint, 0.0, false);
		}
	}
}

void TotalledBackdropRecipes::WaterTower(FBdMesh& M, const FBdFrame& F, double Height, const FColor& Col)
{
	const FColor Steel(120, 126, 130, 0);
	const double Legs = Height * 0.62;
	for (int32 c = 0; c < 4; ++c)
	{
		const double U = c % 2 == 0 ? -420.0 : 420.0;
		const double V = c < 2 ? -420.0 : 420.0;
		M.Box(F, U - 40.0, V - 40.0, -10.0, U + 40.0, V + 40.0, Legs, Steel, Steel, BdFinish::Metal);
	}
	M.Prism(F.P(0.0, 0.0, Legs), 700.0, 700.0, Height * 0.3, 12, Col, Col, BdFinish::Paint, 0.0, false);
	M.Prism(F.P(0.0, 0.0, Legs + Height * 0.3), 720.0, 0.0, Height * 0.08, 12, Steel, Steel, BdFinish::Metal);
}

void TotalledBackdropRecipes::Gasholder(FBdMesh& M, const FBdFrame& F, double Radius, double Height)
{
	const FColor Tank(104, 124, 112, 0);
	const FColor Frame(90, 96, 100, 0);
	M.Prism(F.Origin, Radius, Radius, Height * 0.72, 16, Tank, Shade(Tank, 0.9f), BdFinish::Metal);
	for (int32 i = 0; i < 10; ++i)
	{
		const double Ang = FMath::DegreesToRadians(36.0 * i);
		const FVector3d P = F.Origin + FVector3d(FMath::Cos(Ang), FMath::Sin(Ang), 0.0) * (Radius + 150.0);
		M.Bar(P, P + FVector3d(0.0, 0.0, Height), 70.0, 70.0, Frame, BdFinish::Metal);
	}
	M.Prism(F.Origin + FVector3d(0.0, 0.0, Height - 60.0), Radius + 180.0, Radius + 180.0, 60.0, 16, Frame, Frame, BdFinish::Metal, 0.0, false);
	M.Prism(F.Origin + FVector3d(0.0, 0.0, Height * 0.5), Radius + 180.0, Radius + 180.0, 50.0, 16, Frame, Frame, BdFinish::Metal, 0.0, false);
}

void TotalledBackdropRecipes::Mast(FBdMesh& M, const FBdFrame& F, double Height)
{
	const FColor Red(210, 50, 44, 0);
	const FColor White(236, 236, 232, 0);
	M.Prism(F.Origin, 160.0, 50.0, Height * 0.8, 3, White, White, BdFinish::Metal);
	M.Prism(F.Origin + FVector3d(0.0, 0.0, Height * 0.8), 50.0, 20.0, Height * 0.2, 3, Red, Red, BdFinish::Paint);
}

void TotalledBackdropRecipes::Ship(FBdMesh& M, const FBdFrame& F, double Length, FRandomStream& R, const FColor* Hull)
{
	static const FColor Hulls[] = { FColor(40, 50, 70, 0), FColor(170, 40, 40, 0), FColor(30, 80, 60, 0), FColor(236, 236, 232, 0) };
	const FColor HullC = Hull ? FColor(Hull->R, Hull->G, Hull->B, 0) : Hulls[R.RandRange(0, UE_ARRAY_COUNT(Hulls) - 1)];
	const FColor White(240, 240, 236, 0);
	const FColor Deck(150, 120, 90, 0);
	const double L2 = Length * 0.5;
	const double B2 = Length / 13.0;
	const double Bow = B2 * 1.6;
	const double Top = 650.0;
	M.Box(F, -L2, -B2, -300.0, L2 - Bow, B2, Top, HullC, Deck, BdFinish::Paint);
	// The bow: a wedge closing to a point.
	const FVector3d Lb = F.P(L2 - Bow, -B2, -300.0), Lt = F.P(L2 - Bow, -B2, Top);
	const FVector3d Rb = F.P(L2 - Bow, B2, -300.0), Rt = F.P(L2 - Bow, B2, Top);
	const FVector3d Pb = F.P(L2, 0.0, -300.0), Pt = F.P(L2, 0.0, Top + 120.0);
	const double SideN = Bow / FMath::Sqrt(Bow * Bow + B2 * B2);
	const double SideA = B2 / FMath::Sqrt(Bow * Bow + B2 * B2);
	M.Quad(Lb, Pb, Pt, Lt, F.N(SideA, -SideN, 0.0), HullC, BdFinish::Paint);
	M.Quad(Rb, Pb, Pt, Rt, F.N(SideA, SideN, 0.0), HullC, BdFinish::Paint);
	M.Tri(Lt, Rt, Pt, FVector3f::UpVector, Deck, BdFinish::Matt);
	// Waterline stripe.
	const FColor Stripe(180, 40, 40, 0);
	M.FaceRect(F, 2, B2, -L2, L2 - Bow, 0.0, 110.0, 3.0, HullC == Stripe ? White : Stripe, BdFinish::Paint);
	M.FaceRect(F, 3, -B2, -L2, L2 - Bow, 0.0, 110.0, 3.0, HullC == Stripe ? White : Stripe, BdFinish::Paint);
	// Accommodation at the stern, a funnel, and a deck cargo or passenger decks.
	const double Aft0 = -L2 + Length * 0.04;
	const double Aft1 = -L2 + Length * 0.2;
	M.Box(F, Aft0, -B2 * 0.8, Top, Aft1, B2 * 0.8, Top + 900.0, White, White, BdFinish::Paint);
	M.FaceRect(F, 0, Aft1, -B2 * 0.7, B2 * 0.7, Top + 640.0, Top + 820.0, 3.0, FColor(40, 52, 66, 0), BdFinish::Glass);
	const FColor Funnel = R.FRand() < 0.5 ? FColor(220, 140, 30, 0) : FColor(30, 60, 120, 0);
	M.Prism(F.P((Aft0 + Aft1) * 0.5 - 200.0, 0.0, Top + 900.0), B2 * 0.3, B2 * 0.26, 700.0, 8, Funnel, FColor(30, 30, 30, 0), BdFinish::Paint);
	if (R.FRand() < 0.6)
	{
		static const FColor Boxes[] = { FColor(190, 50, 40, 0), FColor(30, 100, 170, 0), FColor(40, 140, 80, 0), FColor(220, 160, 40, 0), FColor(110, 110, 116, 0), FColor(230, 230, 226, 0) };
		for (double U = Aft1 + 200.0; U < L2 - Bow - 600.0; U += 640.0)
		{
			const int32 Tiers = R.RandRange(1, 3);
			for (int32 t = 0; t < Tiers; ++t)
			{
				const FColor C = Boxes[R.RandRange(0, UE_ARRAY_COUNT(Boxes) - 1)];
				M.Box(F, U, -B2 * 0.85, Top + t * 260.0, U + 600.0, B2 * 0.85, Top + (t + 1) * 260.0 - 4.0, C, Shade(C, 1.1f), BdFinish::Paint);
			}
		}
	}
	else
	{
		M.Box(F, Aft1, -B2 * 0.75, Top, L2 - Bow - 300.0, B2 * 0.75, Top + 500.0, White, White, BdFinish::Paint);
		M.FaceRect(F, 2, B2 * 0.75, Aft1 + 100.0, L2 - Bow - 400.0, Top + 180.0, Top + 360.0, 3.0, FColor(40, 52, 66, 0), BdFinish::Glass);
		M.FaceRect(F, 3, -B2 * 0.75, Aft1 + 100.0, L2 - Bow - 400.0, Top + 180.0, Top + 360.0, 3.0, FColor(40, 52, 66, 0), BdFinish::Glass);
	}
}

void TotalledBackdropRecipes::BigWheel(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R)
{
	const FColor White(240, 240, 236, 0);
	const double Rr = Height * 0.45;
	const FVector3d Centre = F.P(0.0, 0.0, Height - Rr);
	const FVector3d AU = FVector3d(F.N(1, 0, 0));
	const FVector3d AZ(0.0, 0.0, 1.0);
	const int32 Segs = 20;
	static const FColor Cabins[] = { FColor(220, 60, 60, 0), FColor(40, 120, 200, 0), FColor(250, 190, 40, 0), FColor(60, 170, 120, 0), FColor(230, 110, 170, 0) };
	for (int32 i = 0; i < Segs; ++i)
	{
		const double A0 = 2.0 * PI * i / Segs;
		const double A1 = 2.0 * PI * (i + 1) / Segs;
		const FVector3d P0 = Centre + (AU * FMath::Cos(A0) + AZ * FMath::Sin(A0)) * Rr;
		const FVector3d P1 = Centre + (AU * FMath::Cos(A1) + AZ * FMath::Sin(A1)) * Rr;
		M.Bar(P0, P1, 60.0, 60.0, White, BdFinish::Paint);
		if (i % 2 == 0)
		{
			M.Bar(Centre, P0, 30.0, 30.0, White, BdFinish::Paint);
			const FColor Cab = Cabins[(i / 2) % UE_ARRAY_COUNT(Cabins)];
			M.OrientedBox(P0 - FVector3d(0.0, 0.0, 180.0), AU, FVector3d(F.N(0, 1, 0)), AZ, FVector3d(110.0, 110.0, 110.0), Cab, BdFinish::Paint);
		}
	}
	for (int32 s = -1; s <= 1; s += 2)
	{
		const FVector3d Side = FVector3d(F.N(0, 1, 0)) * (s * 450.0);
		M.Bar(F.P(-Rr * 0.5, 0.0, 0.0) + Side, Centre, 70.0, 70.0, White, BdFinish::Paint);
		M.Bar(F.P(Rr * 0.5, 0.0, 0.0) + Side, Centre, 70.0, 70.0, White, BdFinish::Paint);
	}
}

void TotalledBackdropRecipes::Hill(FBdMesh& M, const FBdFrame& F, double HU, double HV, double Height, FRandomStream& R)
{
	static const FColor Greens[] = { FColor(98, 140, 78, 0), FColor(86, 128, 70, 0), FColor(110, 150, 84, 0), FColor(92, 132, 88, 0) };
	const FColor G = Greens[R.RandRange(0, UE_ARRAY_COUNT(Greens) - 1)];
	const int32 Steps = 3;
	for (int32 k = 0; k < Steps; ++k)
	{
		const double K = 1.0 - k * 0.3;
		const double Ou = R.FRandRange(-0.08f, 0.08f) * HU;
		const double Ov = R.FRandRange(-0.08f, 0.08f) * HV;
		M.Box(F, Ou - HU * K, Ov - HV * K, k * Height / Steps - 50.0, Ou + HU * K, Ov + HV * K, (k + 1) * Height / Steps, Shade(G, 0.9f + 0.06f * k), Shade(G, 1.0f + 0.05f * k), BdFinish::Leaf);
	}
}

double TotalledBackdropRecipes::Containers(FBdMesh& M, const FBdFrame& F, double HU, double HV, int32 MaxTiers, int32 Detail, bool bGantry, FRandomStream& R)
{
	static const FColor Boxes[] = { FColor(178, 58, 44, 0), FColor(36, 96, 160, 0), FColor(44, 128, 84, 0), FColor(222, 160, 40, 0), FColor(120, 122, 128, 0),
		FColor(226, 226, 220, 0), FColor(190, 96, 40, 0), FColor(70, 60, 120, 0), FColor(150, 40, 60, 0), FColor(30, 110, 120, 0), FColor(196, 70, 44, 0), FColor(26, 60, 110, 0) };
	auto Pick = [&]() { return Shade(Boxes[R.RandRange(0, UE_ARRAY_COUNT(Boxes) - 1)], R.FRandRange(0.88f, 1.06f)); };
	const double Bay = 1250.0;
	const double Row = 262.0;
	const double BoxW = 244.0;
	const double TierH = 259.0;
	const int32 Bays = FMath::Max(1, FMath::FloorToInt32(2.0 * HU / Bay));
	const int32 Rows = FMath::Max(1, FMath::FloorToInt32(2.0 * HV / Row));
	const double U0 = -Bays * Bay * 0.5;
	const double V0 = -Rows * Row * 0.5;
	MaxTiers = FMath::Clamp(MaxTiers, 1, 6);
	int32 Top = 1;
	for (int32 r = 0; r < Rows; ++r)
	{
		const double V = V0 + r * Row + (Row - BoxW) * 0.5;
		if (Detail >= 2)
		{
			// Far away: the whole row as one box.
			const int32 Tiers = R.RandRange(FMath::Max(1, MaxTiers - 2), MaxTiers);
			const FColor C = Pick();
			M.Box(F, U0 + 15.0, V, -10.0, -U0 - 15.0, V + BoxW, Tiers * TierH, C, Shade(C, 1.08f), BdFinish::Paint);
			Top = FMath::Max(Top, Tiers);
			continue;
		}
		int32 b = 0;
		while (b < Bays)
		{
			const int32 Run = FMath::Min(Detail == 0 ? 1 : R.RandRange(1, 3), Bays - b);
			const double UA = U0 + b * Bay + 15.0;
			const double UB = U0 + (b + Run) * Bay - 15.0;
			b += Run;
			// Now and then an empty slot or a short stack.
			const int32 Tiers = R.FRand() < 0.08f ? 0 : R.RandRange(FMath::Max(1, MaxTiers - 3), MaxTiers);
			if (Tiers == 0)
			{
				continue;
			}
			Top = FMath::Max(Top, Tiers);
			const FColor C = Pick();
			if (Detail == 0 && Tiers > 1)
			{
				// Up close the top box has its own colour.
				M.Box(F, UA, V, -10.0, UB, V + BoxW, (Tiers - 1) * TierH, C, C, BdFinish::Paint, FBdMesh::FSides);
				const FColor T = Pick();
				M.Box(F, UA, V, (Tiers - 1) * TierH + 2.0, UB, V + BoxW, Tiers * TierH, T, Shade(T, 1.08f), BdFinish::Paint);
			}
			else
			{
				M.Box(F, UA, V, -10.0, UB, V + BoxW, Tiers * TierH, C, Shade(C, 1.08f), BdFinish::Paint);
			}
		}
	}
	double Height = Top * TierH;
	if (bGantry && Detail < 2)
	{
		// A yard gantry straddling the rows, parked somewhere along the block.
		const FColor Frame = R.FRand() < 0.6f ? FColor(232, 180, 32, 0) : FColor(226, 228, 224, 0);
		const double GH = (MaxTiers + 1) * TierH + 250.0;
		const double VS = -V0 + 140.0;
		const double Uc = R.FRandRange((float)(U0 + 500.0), (float)(-U0 - 500.0));
		for (int32 s = -1; s <= 1; s += 2)
		{
			const double U = Uc + s * 330.0;
			M.Box(F, U - 35.0, -VS - 35.0, -10.0, U + 35.0, -VS + 35.0, GH, Frame, Frame, BdFinish::Paint, FBdMesh::FSides);
			M.Box(F, U - 35.0, VS - 35.0, -10.0, U + 35.0, VS + 35.0, GH, Frame, Frame, BdFinish::Paint, FBdMesh::FSides);
			M.Box(F, U - 45.0, -VS - 60.0, GH, U + 45.0, VS + 60.0, GH + 130.0, Frame, Frame, BdFinish::Paint);
		}
		M.Box(F, Uc - 330.0, -VS - 50.0, GH - 20.0, Uc + 330.0, -VS + 50.0, GH + 110.0, Frame, Frame, BdFinish::Paint, FBdMesh::FSides);
		M.Box(F, Uc - 330.0, VS - 50.0, GH - 20.0, Uc + 330.0, VS + 50.0, GH + 110.0, Frame, Frame, BdFinish::Paint, FBdMesh::FSides);
		M.Box(F, Uc - 220.0, VS - 280.0, GH - 230.0, Uc + 220.0, VS - 60.0, GH - 20.0, FColor(236, 236, 232, 0), Frame, BdFinish::Paint);
		Height = FMath::Max(Height, GH + 130.0);
	}
	return Height;
}

void TotalledBackdropRecipes::QuayCrane(FBdMesh& M, const FBdFrame& F, double Height, FRandomStream& R)
{
	static const FColor Paints[] = { FColor(36, 92, 160, 0), FColor(196, 52, 40, 0), FColor(232, 132, 30, 0), FColor(226, 228, 224, 0), FColor(232, 186, 36, 0) };
	const FColor Col = Paints[R.RandRange(0, UE_ARRAY_COUNT(Paints) - 1)];
	const FColor Dark(52, 54, 60, 0);
	const FColor White(236, 236, 232, 0);
	const double GU = 900.0;
	const double GV = 800.0;
	// Legs, with the bogies along the rails at the bottom.
	for (int32 c = 0; c < 4; ++c)
	{
		const double U = c % 2 == 0 ? -GU : GU;
		const double V = c < 2 ? -GV : GV;
		M.Box(F, U - 70.0, V - 70.0, 150.0, U + 70.0, V + 70.0, Height, Col, Col, BdFinish::Paint, FBdMesh::FSides);
	}
	for (int32 s = -1; s <= 1; s += 2)
	{
		M.Box(F, s * GU - 90.0, -GV - 260.0, -10.0, s * GU + 90.0, GV + 260.0, 150.0, Dark, Dark, BdFinish::Metal);
		// Portal beams: along V on each side and along U front and back.
		M.Box(F, s * GU - 80.0, -GV - 80.0, Height - 260.0, s * GU + 80.0, GV + 80.0, Height, Col, Col, BdFinish::Paint);
		M.Box(F, -GU - 80.0, s * GV - 70.0, Height - 240.0, GU + 80.0, s * GV + 70.0, Height - 20.0, Col, Col, BdFinish::Paint, FBdMesh::FSides);
		M.Box(F, -GU - 60.0, s * GV - 50.0, Height * 0.45, GU + 60.0, s * GV + 50.0, Height * 0.45 + 120.0, Col, Col, BdFinish::Paint, FBdMesh::FSides);
	}
	// The boom: back over the quay, out over the water.
	const double Back = -2600.0;
	const double Reach = 5400.0;
	const double BZ0 = Height + 120.0;
	const double BZ1 = Height + 420.0;
	M.Box(F, -480.0, Back, BZ0, 480.0, Reach, BZ1, Col, Col, BdFinish::Paint);
	// The A-frame over the legs and the stays to the ends of the boom.
	const double ApexZ = Height + 2700.0;
	for (int32 s = -1; s <= 1; s += 2)
	{
		const FVector3d Apex = F.P(s * 520.0, -250.0, ApexZ);
		M.Bar(F.P(s * GU, -GV, Height), Apex, 90.0, 90.0, Col, BdFinish::Paint);
		M.Bar(F.P(s * GU, GV, Height), Apex, 90.0, 90.0, Col, BdFinish::Paint);
		M.Bar(Apex, F.P(s * 420.0, Reach - 200.0, BZ1), 40.0, 40.0, Col, BdFinish::Paint);
		M.Bar(Apex, F.P(s * 420.0, Back + 200.0, BZ1), 40.0, 40.0, Col, BdFinish::Paint);
	}
	M.Box(F, -560.0, -320.0, ApexZ - 60.0, 560.0, -180.0, ApexZ + 60.0, Col, Col, BdFinish::Paint);
	// Machinery house at the back, the driver's cab and the trolley out over the water.
	M.Box(F, -520.0, Back + 60.0, BZ1, 520.0, Back + 1200.0, BZ1 + 380.0, White, Col, BdFinish::Paint);
	const double TrolleyV = R.FRandRange(1200.0f, (float)(Reach - 900.0));
	M.Box(F, -300.0, TrolleyV - 250.0, BZ0 - 220.0, 300.0, TrolleyV + 250.0, BZ0, White, White, BdFinish::Paint, FBdMesh::FSides);
	M.FaceRect(F, 2, TrolleyV + 250.0, -260.0, 260.0, BZ0 - 180.0, BZ0 - 60.0, 3.0, FColor(40, 52, 66, 0), BdFinish::Glass);
	const double HookZ = R.FRandRange(600.0f, (float)(Height * 0.7));
	M.Bar(F.P(0.0, TrolleyV, BZ0 - 220.0), F.P(0.0, TrolleyV, HookZ + 200.0), 14.0, 14.0, Dark, BdFinish::Metal);
	M.Box(F, -620.0, TrolleyV - 130.0, HookZ, 620.0, TrolleyV + 130.0, HookZ + 200.0, Dark, Col, BdFinish::Metal);
}

void TotalledBackdropRecipes::Silos(FBdMesh& M, const FBdFrame& F, double HU, double HV, double Height)
{
	const FColor Concrete(198, 194, 184, 0);
	const FColor Roof(150, 148, 142, 0);
	const double Radius = 420.0;
	const int32 Count = FMath::Max(2, FMath::FloorToInt32(2.0 * HU / (Radius * 2.0 + 20.0)));
	const int32 Lines = HV >= Radius * 2.0 ? 2 : 1;
	for (int32 l = 0; l < Lines; ++l)
	{
		const double V = Lines == 1 ? 0.0 : (l == 0 ? -Radius - 10.0 : Radius + 10.0);
		for (int32 i = 0; i < Count; ++i)
		{
			const double U = -HU + Radius + 10.0 + i * (Radius * 2.0 + 20.0);
			M.Prism(F.P(U, V, -20.0), Radius, Radius, Height + 20.0, 12, Concrete, Roof, BdFinish::Matt);
		}
	}
	// The gallery along the top and the head house at the end.
	const double D = Lines * (Radius + 10.0);
	M.Box(F, -HU, -200.0, Height, HU, 200.0, Height + 300.0, Shade(Concrete, 0.92f), Roof, BdFinish::Matt);
	M.Box(F, HU, -D, -30.0, HU + 900.0, D, Height + 1100.0, Shade(Concrete, 0.96f), Roof, BdFinish::Matt);
	M.FaceRect(F, 0, HU + 900.0, -D * 0.6, D * 0.6, Height + 600.0, Height + 900.0, 3.0, FColor(60, 70, 82, 0), BdFinish::Glass);
}

void TotalledBackdropRecipes::Tank(FBdMesh& M, const FBdFrame& F, double Radius, double Height, const FColor& Col)
{
	const int32 Sides = Radius > 900.0 ? 16 : 12;
	M.Prism(F.P(0.0, 0.0, -20.0), Radius, Radius, Height + 20.0, Sides, Col, Shade(Col, 0.92f), BdFinish::Metal, 0.0, false);
	M.Prism(F.P(0.0, 0.0, Height), Radius, Radius * 0.15, Radius * 0.1, Sides, Shade(Col, 0.94f), Shade(Col, 0.94f), BdFinish::Metal);
	// A band of colour near the top.
	M.Prism(F.P(0.0, 0.0, Height * 0.78), Radius + 4.0, Radius + 4.0, Height * 0.08, Sides, FColor(40, 96, 150, 0), FColor(40, 96, 150, 0), BdFinish::Paint, 0.0, false);
}