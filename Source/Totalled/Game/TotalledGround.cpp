#include "Game/TotalledGround.h"
#include "Game/LevelDef.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelTypes.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"

using namespace UE::Geometry;

namespace
{
	enum EGroundType : uint8
	{
		GT_Road,
		GT_Pavement,
		GT_Grass,
		GT_Island,
		GT_Median,
		GT_Plaza,
		GT_Sand,
		GT_Water,
		GT_Shoulder,
		GT_Dirt,
		GT_Count
	};

	struct FGroundTypeInfo
	{
		const TCHAR* Name;
		FColor Color;
		uint8 Roughness;
		bool bRaised;
		uint8 Noise;
	};

	const FGroundTypeInfo GTypes[GT_Count] =
	{
		{ TEXT("road"),      FColor(54, 56, 61),    218, false, 5 },
		{ TEXT("pavement"),  FColor(158, 157, 152), 225, true,  4 },
		{ TEXT("grass"),     FColor(92, 158, 74),   240, false, 10 },
		{ TEXT("island"),    FColor(96, 164, 78),   240, true,  10 },
		{ TEXT("median"),    FColor(146, 146, 142), 225, true,  4 },
		{ TEXT("plaza"),     FColor(190, 170, 146), 215, true,  5 },
		{ TEXT("sand"),      FColor(232, 210, 156), 240, false, 7 },
		{ TEXT("water"),     FColor(58, 146, 206),  40,  false, 6 },
		{ TEXT("shoulder"),  FColor(70, 72, 76),    220, false, 5 },
		{ TEXT("dirt"),      FColor(134, 110, 84),  240, false, 8 },
	};

	uint8 TypeFromName(FName Name)
	{
		for (int32 i = 0; i < GT_Count; ++i)
		{
			if (Name == GTypes[i].Name)
			{
				return (uint8)i;
			}
		}
		return GT_Road;
	}

	FORCEINLINE uint32 Hash2(int32 X, int32 Y)
	{
		uint32 Hv = (uint32)X * 374761393u + (uint32)Y * 668265263u;
		Hv = (Hv ^ (Hv >> 13)) * 1274126177u;
		return Hv ^ (Hv >> 16);
	}

	FORCEINLINE bool IsCarriageway(uint8 T)
	{
		return T == GT_Road || T == GT_Shoulder;
	}

	struct FPainter
	{
		int32 W = 0;
		int32 H = 0;
		FVector2D Origin = FVector2D::ZeroVector; // world position of cell (0,0) min corner
		TArray<uint8>& Types;
		TArray<FColor>& Marks; // A = 0 means no marking

		FPainter(TArray<uint8>& InTypes, TArray<FColor>& InMarks) : Types(InTypes), Marks(InMarks) {}

		FORCEINLINE int32 ToI(double X) const { return FMath::FloorToInt32((X - Origin.X) * Vox::InvSize); }
		FORCEINLINE int32 ToJ(double Y) const { return FMath::FloorToInt32((Y - Origin.Y) * Vox::InvSize); }
		FORCEINLINE FVector2D CellCentre(int32 I, int32 J) const
		{
			return FVector2D(Origin.X + (I + 0.5) * Vox::Size, Origin.Y + (J + 0.5) * Vox::Size);
		}

		template <typename FuncType>
		void ForCells(const FBox2D& Box, FuncType Func)
		{
			const int32 I0 = FMath::Clamp(ToI(Box.Min.X), 0, W - 1);
			const int32 I1 = FMath::Clamp(ToI(Box.Max.X), 0, W - 1);
			const int32 J0 = FMath::Clamp(ToJ(Box.Min.Y), 0, H - 1);
			const int32 J1 = FMath::Clamp(ToJ(Box.Max.Y), 0, H - 1);
			for (int32 J = J0; J <= J1; ++J)
			{
				for (int32 I = I0; I <= I1; ++I)
				{
					Func(I, J, I + J * W);
				}
			}
		}

		/** Visit every cell inside a paint shape. */
		template <typename FuncType>
		void ForShape(const FLevelPaint& P, FuncType Func)
		{
			if (P.bCircle)
			{
				const FBox2D Box(P.Centre - FVector2D(P.Radius), P.Centre + FVector2D(P.Radius));
				const double R2 = (double)P.Radius * P.Radius;
				const double Inner2 = (double)P.InnerRadius * P.InnerRadius;
				ForCells(Box, [&](int32 I, int32 J, int32 Idx)
				{
					const double D2 = FVector2D::DistSquared(CellCentre(I, J), P.Centre);
					if (D2 <= R2 && D2 >= Inner2)
					{
						Func(I, J, Idx);
					}
				});
			}
			else if (P.bStrip)
			{
				const FVector2D Dir = (P.B - P.A).GetSafeNormal();
				const FVector2D Side(-Dir.Y, Dir.X);
				const double Len = FVector2D::Distance(P.A, P.B);
				FBox2D Box(ForceInit);
				Box += P.A + Side * P.HalfWidth;
				Box += P.A - Side * P.HalfWidth;
				Box += P.B + Side * P.HalfWidth;
				Box += P.B - Side * P.HalfWidth;
				ForCells(Box, [&](int32 I, int32 J, int32 Idx)
				{
					const FVector2D Rel = CellCentre(I, J) - P.A;
					const double Along = FVector2D::DotProduct(Rel, Dir);
					const double Across = FVector2D::DotProduct(Rel, Side);
					if (Along >= 0.0 && Along <= Len && FMath::Abs(Across) <= P.HalfWidth)
					{
						Func(I, J, Idx);
					}
				});
			}
			else if (P.Rect.bIsValid)
			{
				// Shrink by a hair so a rect ending exactly on a cell edge does not spill into the next cell.
				const FBox2D Box(P.Rect.Min + FVector2D(0.5), P.Rect.Max - FVector2D(0.5));
				ForCells(Box, Func);
			}
		}

		void DrawLine(const FLevelLine& L)
		{
			const double Len = FVector2D::Distance(L.A, L.B);
			if (Len < 1.0)
			{
				return;
			}
			const FVector2D Dir = (L.B - L.A) / Len;
			const int32 Steps = FMath::CeilToInt32(Len * Vox::InvSize * 2.0);
			const int32 Period = L.DashVox + L.GapVox;
			const int32 Half = (L.WidthVox - 1) / 2;
			for (int32 s = 0; s <= Steps; ++s)
			{
				const double Dist = (double)s * Vox::Size * 0.5;
				if (Period > 0)
				{
					const int32 Phase = FMath::FloorToInt32(Dist * Vox::InvSize) % Period;
					if (Phase >= L.DashVox)
					{
						continue;
					}
				}
				const FVector2D P = L.A + Dir * Dist;
				const int32 Ci = ToI(P.X);
				const int32 Cj = ToJ(P.Y);
				for (int32 Dj = -Half; Dj <= L.WidthVox - 1 - Half; ++Dj)
				{
					for (int32 Di = -Half; Di <= L.WidthVox - 1 - Half; ++Di)
					{
						const int32 I = Ci + Di;
						const int32 J = Cj + Dj;
						if (I >= 0 && I < W && J >= 0 && J < H && IsCarriageway(Types[I + J * W]))
						{
							Marks[I + J * W] = L.Color;
						}
					}
				}
			}
		}
	};

	/** Add a quad whose corners run with the right-hand rule about the normal. */
	void AddQuad(FDynamicMesh3& Mesh, const FVector3d& P0, const FVector3d& P1, const FVector3d& P2, const FVector3d& P3,
		const FVector3f& Normal, const FVector2f& UV0, const FVector2f& UV1, const FVector2f& UV2, const FVector2f& UV3)
	{
		FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
		FDynamicMeshUVOverlay* UVs = Mesh.Attributes()->PrimaryUV();
		const int32 V0 = Mesh.AppendVertex(P0);
		const int32 V1 = Mesh.AppendVertex(P1);
		const int32 V2 = Mesh.AppendVertex(P2);
		const int32 V3 = Mesh.AppendVertex(P3);
		const int32 N0 = Normals->AppendElement(Normal);
		const int32 N1 = Normals->AppendElement(Normal);
		const int32 N2 = Normals->AppendElement(Normal);
		const int32 N3 = Normals->AppendElement(Normal);
		const int32 T0 = UVs->AppendElement(UV0);
		const int32 T1 = UVs->AppendElement(UV1);
		const int32 T2 = UVs->AppendElement(UV2);
		const int32 T3 = UVs->AppendElement(UV3);
		// Unreal front faces wind the opposite way to the right-hand rule.
		int32 Tid = Mesh.AppendTriangle(V0, V2, V1);
		if (Tid >= 0)
		{
			Normals->SetTriangle(Tid, FIndex3i(N0, N2, N1));
			UVs->SetTriangle(Tid, FIndex3i(T0, T2, T1));
		}
		Tid = Mesh.AppendTriangle(V0, V3, V2);
		if (Tid >= 0)
		{
			Normals->SetTriangle(Tid, FIndex3i(N0, N3, N2));
			UVs->SetTriangle(Tid, FIndex3i(T0, T3, T2));
		}
	}
}

ATotalledGround::ATotalledGround()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Static);
	Mesh->SetCollisionObjectType(ECC_WorldStatic);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetCollisionResponseToAllChannels(ECR_Block);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->bEnableComplexCollision = true;
	Mesh->CollisionType = ECollisionTraceFlag::CTF_UseComplexAsSimple;
	Mesh->bDeferCollisionUpdates = true;
	Mesh->SetCastShadow(false);
	Tags.Add(TEXT("Ground"));
}

int32 ATotalledGround::CellIndex(const FVector2D& WorldXY) const
{
	const int32 I = FMath::FloorToInt32((WorldXY.X + Extent.X * 0.5) * Vox::InvSize);
	const int32 J = FMath::FloorToInt32((WorldXY.Y + Extent.Y * 0.5) * Vox::InvSize);
	if (I < 0 || I >= W || J < 0 || J >= H)
	{
		return INDEX_NONE;
	}
	return I + J * W;
}

bool ATotalledGround::IsRaised(const FVector2D& WorldXY) const
{
	const int32 Idx = CellIndex(WorldXY);
	return Idx != INDEX_NONE && Heights[Idx] != 0;
}

float ATotalledGround::GetHeightAt(const FVector2D& WorldXY) const
{
	return IsRaised(WorldXY) ? Vox::Size : 0.0f;
}

bool ATotalledGround::IsRoad(const FVector2D& WorldXY) const
{
	const int32 Idx = CellIndex(WorldXY);
	return Idx != INDEX_NONE && IsCarriageway(Types[Idx]);
}

int32 ATotalledGround::GetTypeIndexAt(const FVector2D& WorldXY) const
{
	const int32 Idx = CellIndex(WorldXY);
	return Idx == INDEX_NONE ? INDEX_NONE : (int32)Types[Idx];
}

FName ATotalledGround::GetTypeName(int32 Index)
{
	return Index >= 0 && Index < GT_Count ? FName(GTypes[Index].Name) : NAME_None;
}

void ATotalledGround::Build(const FLevelDef& Def)
{
	// Power-of-two texture so it can carry mips (distant road markings would shimmer otherwise).
	W = (int32)FMath::RoundUpToPowerOfTwo((uint32)FMath::CeilToInt32(Def.GroundSize.X * Vox::InvSize));
	H = (int32)FMath::RoundUpToPowerOfTwo((uint32)FMath::CeilToInt32(Def.GroundSize.Y * Vox::InvSize));
	W = FMath::Clamp(W, 64, 8192);
	H = FMath::Clamp(H, 64, 8192);
	Extent = FVector2D(W * Vox::Size, H * Vox::Size);

	const uint8 BaseType = TypeFromName(Def.GroundBase);
	Types.Init(BaseType, W * H);
	TArray<FColor> Marks;
	Marks.Init(FColor(0, 0, 0, 0), W * H);

	FPainter Painter(Types, Marks);
	Painter.W = W;
	Painter.H = H;
	Painter.Origin = -Extent * 0.5;

	for (const FLevelPaint& P : Def.Paint)
	{
		const uint8 T = TypeFromName(P.Type);
		Painter.ForShape(P, [&](int32, int32, int32 Idx) { Types[Idx] = T; });
	}
	for (const FLevelLine& L : Def.RoadLines)
	{
		Painter.DrawLine(L);
	}
	for (const FLevelPaint& P : Def.Wipes)
	{
		const uint8 T = TypeFromName(P.Type);
		Painter.ForShape(P, [&](int32, int32, int32 Idx)
		{
			if (IsCarriageway(Types[Idx]))
			{
				Types[Idx] = T;
				Marks[Idx] = FColor(0, 0, 0, 0);
			}
		});
	}
	const FColor White(236, 236, 230);
	const FColor Yellow(240, 198, 40);
	for (const FLevelPaint& P : Def.LatePaint)
	{
		if (P.Type == TEXT("zebra"))
		{
			Painter.ForShape(P, [&](int32 I, int32 J, int32 Idx)
			{
				if (IsCarriageway(Types[Idx]))
				{
					const int32 K = P.bAlongX ? J : I;
					Marks[Idx] = ((K / 4) % 2 == 0) ? White : FColor(0, 0, 0, 0);
				}
			});
		}
		else if (P.Type == TEXT("boxjunction"))
		{
			Painter.ForShape(P, [&](int32 I, int32 J, int32 Idx)
			{
				if (IsCarriageway(Types[Idx]) && ((I + J) % 14 == 0 || FMath::Abs(I - J) % 14 == 0))
				{
					Marks[Idx] = Yellow;
				}
			});
		}
		else if (P.Type == TEXT("hatch"))
		{
			Painter.ForShape(P, [&](int32 I, int32 J, int32 Idx)
			{
				if (IsCarriageway(Types[Idx]) && (I + J) % 10 < 2)
				{
					Marks[Idx] = White;
				}
			});
		}
	}
	for (const FLevelLine& L : Def.Lines)
	{
		Painter.DrawLine(L);
	}

	// Heights and final colours.
	Heights.SetNumUninitialized(W * H);
	for (int32 Idx = 0; Idx < W * H; ++Idx)
	{
		Heights[Idx] = GTypes[Types[Idx]].bRaised ? 1 : 0;
	}

	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(W * H);
	for (int32 J = 0; J < H; ++J)
	{
		for (int32 I = 0; I < W; ++I)
		{
			const int32 Idx = I + J * W;
			const uint8 T = Types[Idx];
			const FGroundTypeInfo& Info = GTypes[T];
			const uint32 Hv = Hash2(I, J);
			int32 Shade = (int32)(Hv % (Info.Noise * 2 + 1)) - Info.Noise;
			FColor C = Info.Color;
			uint8 Rough = Info.Roughness;

			if (T == GT_Pavement || T == GT_Median)
			{
				// Paving slab joints every 60 cm.
				if (I % 4 == 0 || J % 4 == 0)
				{
					Shade -= 12;
				}
			}
			else if (T == GT_Plaza)
			{
				if ((I / 6 + J / 6) % 2 == 0)
				{
					Shade -= 9;
				}
			}
			else if (T == GT_Water)
			{
				Shade += ((I + J * 3) % 23 < 2) ? 26 : 0;
			}
			else if (T == GT_Grass || T == GT_Island)
			{
				Shade += ((Hv >> 8) % 19 == 0) ? 18 : 0;
			}

			if (Heights[Idx] != 0)
			{
				// Kerb stones where a raised surface meets a lower one.
				const bool bEdge =
					(I > 0 && Heights[Idx - 1] == 0) || (I < W - 1 && Heights[Idx + 1] == 0) ||
					(J > 0 && Heights[Idx - W] == 0) || (J < H - 1 && Heights[Idx + W] == 0);
				if (bEdge)
				{
					C = FColor(196, 196, 190);
					Shade = (I + J) % 5 == 0 ? -14 : 0;
				}
			}

			const FColor Mark = Marks[Idx];
			if (Mark.A != 0)
			{
				C = Mark;
				Shade = (int32)(Hv % 9) - 6;
				Rough = 170;
			}

			// The outer texel ring stays a flat colour: the apron beyond the map samples it.
			if (I == 0 || J == 0 || I == W - 1 || J == H - 1)
			{
				C = GTypes[BaseType].Color;
				Shade = 0;
			}

			Pixels[Idx] = FColor(
				(uint8)FMath::Clamp((int32)C.R + Shade, 0, 255),
				(uint8)FMath::Clamp((int32)C.G + Shade, 0, 255),
				(uint8)FMath::Clamp((int32)C.B + Shade, 0, 255),
				Rough);
		}
	}

	// Texture with a full mip chain.
	Texture = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	Texture->SRGB = true;
	Texture->Filter = TF_Nearest;
	Texture->AddressX = TA_Clamp;
	Texture->AddressY = TA_Clamp;
	Texture->NeverStream = true;
	FTexturePlatformData* PlatformData = Texture->GetPlatformData();
	{
		FTexture2DMipMap& Mip = PlatformData->Mips[0];
		void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Data, Pixels.GetData(), (SIZE_T)W * H * 4);
		Mip.BulkData.Unlock();
	}
	{
		TArray<FColor> Prev = Pixels;
		int32 PW = W;
		int32 PH = H;
		while (PW > 1 || PH > 1)
		{
			const int32 NW = FMath::Max(1, PW / 2);
			const int32 NH = FMath::Max(1, PH / 2);
			TArray<FColor> Next;
			Next.SetNumUninitialized(NW * NH);
			for (int32 J = 0; J < NH; ++J)
			{
				for (int32 I = 0; I < NW; ++I)
				{
					const int32 I0 = FMath::Min(I * 2, PW - 1);
					const int32 I1 = FMath::Min(I * 2 + 1, PW - 1);
					const int32 J0 = FMath::Min(J * 2, PH - 1);
					const int32 J1 = FMath::Min(J * 2 + 1, PH - 1);
					const FColor& A = Prev[I0 + J0 * PW];
					const FColor& B = Prev[I1 + J0 * PW];
					const FColor& C = Prev[I0 + J1 * PW];
					const FColor& D = Prev[I1 + J1 * PW];
					Next[I + J * NW] = FColor(
						(uint8)(((int32)A.R + B.R + C.R + D.R + 2) / 4),
						(uint8)(((int32)A.G + B.G + C.G + D.G + 2) / 4),
						(uint8)(((int32)A.B + B.B + C.B + D.B + 2) / 4),
						(uint8)(((int32)A.A + B.A + C.A + D.A + 2) / 4));
				}
			}
			FTexture2DMipMap* Mip = new FTexture2DMipMap(NW, NH, 1);
			PlatformData->Mips.Add(Mip);
			Mip->BulkData.Lock(LOCK_READ_WRITE);
			void* Data = Mip->BulkData.Realloc((int64)NW * NH * 4);
			FMemory::Memcpy(Data, Next.GetData(), (SIZE_T)NW * NH * 4);
			Mip->BulkData.Unlock();
			Prev = MoveTemp(Next);
			PW = NW;
			PH = NH;
		}
	}
	Texture->UpdateResource();

	// Geometry: flat tops at two heights, with kerb faces between them.
	FDynamicMesh3 Geo;
	Geo.EnableAttributes();
	const FVector2D Org = -Extent * 0.5;
	auto UVAt = [this](int32 I, int32 J) { return FVector2f((float)I / (float)W, (float)J / (float)H); };

	{
		TArray<uint8> Done;
		Done.SetNumZeroed(W * H);
		for (int32 J = 0; J < H; ++J)
		{
			for (int32 I = 0; I < W; ++I)
			{
				if (Done[I + J * W])
				{
					continue;
				}
				const uint8 Hgt = Heights[I + J * W];
				int32 I1 = I + 1;
				while (I1 < W && !Done[I1 + J * W] && Heights[I1 + J * W] == Hgt)
				{
					++I1;
				}
				int32 J1 = J + 1;
				for (; J1 < H; ++J1)
				{
					bool bRow = true;
					for (int32 Ii = I; Ii < I1; ++Ii)
					{
						if (Done[Ii + J1 * W] || Heights[Ii + J1 * W] != Hgt)
						{
							bRow = false;
							break;
						}
					}
					if (!bRow)
					{
						break;
					}
				}
				for (int32 Jj = J; Jj < J1; ++Jj)
				{
					FMemory::Memset(&Done[I + Jj * W], 1, I1 - I);
				}
				const double Z = Hgt * Vox::Size;
				const double X0 = Org.X + I * Vox::Size;
				const double X1 = Org.X + I1 * Vox::Size;
				const double Y0 = Org.Y + J * Vox::Size;
				const double Y1 = Org.Y + J1 * Vox::Size;
				AddQuad(Geo, FVector3d(X0, Y0, Z), FVector3d(X1, Y0, Z), FVector3d(X1, Y1, Z), FVector3d(X0, Y1, Z),
					FVector3f::UpVector, UVAt(I, J), UVAt(I1, J), UVAt(I1, J1), UVAt(I, J1));
			}
		}
	}

	// Kerb faces along X boundaries (between cell I and I + 1), merged along J.
	const double KerbZ = Vox::Size;
	for (int32 I = 0; I < W - 1; ++I)
	{
		for (int32 J = 0; J < H;)
		{
			const int32 Diff = (int32)Heights[I + J * W] - (int32)Heights[I + 1 + J * W];
			if (Diff == 0)
			{
				++J;
				continue;
			}
			int32 J1 = J + 1;
			while (J1 < H && ((int32)Heights[I + J1 * W] - (int32)Heights[I + 1 + J1 * W]) == Diff)
			{
				++J1;
			}
			const double X = Org.X + (I + 1) * Vox::Size;
			const double Y0 = Org.Y + J * Vox::Size;
			const double Y1 = Org.Y + J1 * Vox::Size;
			// Sample the raised cell's own texel column for the face colour.
			const float U = ((Diff > 0 ? I : I + 1) + 0.5f) / (float)W;
			const FVector2f UVa(U, (float)J / (float)H);
			const FVector2f UVb(U, (float)J1 / (float)H);
			if (Diff > 0)
			{
				AddQuad(Geo, FVector3d(X, Y0, 0), FVector3d(X, Y1, 0), FVector3d(X, Y1, KerbZ), FVector3d(X, Y0, KerbZ),
					FVector3f(1, 0, 0), UVa, UVb, UVb, UVa);
			}
			else
			{
				AddQuad(Geo, FVector3d(X, Y0, 0), FVector3d(X, Y0, KerbZ), FVector3d(X, Y1, KerbZ), FVector3d(X, Y1, 0),
					FVector3f(-1, 0, 0), UVa, UVa, UVb, UVb);
			}
			J = J1;
		}
	}
	// Kerb faces along Y boundaries, merged along I.
	for (int32 J = 0; J < H - 1; ++J)
	{
		for (int32 I = 0; I < W;)
		{
			const int32 Diff = (int32)Heights[I + J * W] - (int32)Heights[I + (J + 1) * W];
			if (Diff == 0)
			{
				++I;
				continue;
			}
			int32 I1 = I + 1;
			while (I1 < W && ((int32)Heights[I1 + J * W] - (int32)Heights[I1 + (J + 1) * W]) == Diff)
			{
				++I1;
			}
			const double Y = Org.Y + (J + 1) * Vox::Size;
			const double X0 = Org.X + I * Vox::Size;
			const double X1 = Org.X + I1 * Vox::Size;
			const float V = ((Diff > 0 ? J : J + 1) + 0.5f) / (float)H;
			const FVector2f UVa((float)I / (float)W, V);
			const FVector2f UVb((float)I1 / (float)W, V);
			if (Diff > 0)
			{
				AddQuad(Geo, FVector3d(X0, Y, 0), FVector3d(X0, Y, KerbZ), FVector3d(X1, Y, KerbZ), FVector3d(X1, Y, 0),
					FVector3f(0, 1, 0), UVa, UVa, UVb, UVb);
			}
			else
			{
				AddQuad(Geo, FVector3d(X0, Y, 0), FVector3d(X1, Y, 0), FVector3d(X1, Y, KerbZ), FVector3d(X0, Y, KerbZ),
					FVector3f(0, -1, 0), UVa, UVb, UVb, UVa);
			}
			I = I1;
		}
	}

	// A wide apron so the world does not end at the edge of the map.
	{
		const double Far = 400000.0;
		const double Z = GTypes[BaseType].bRaised ? Vox::Size : 0.0;
		const FVector2f EdgeUV(0.5f / (float)W, 0.5f / (float)H);
		const double X0 = Org.X, X1 = -Org.X, Y0 = Org.Y, Y1 = -Org.Y;
		auto Apron = [&](double Ax0, double Ay0, double Ax1, double Ay1)
		{
			AddQuad(Geo, FVector3d(Ax0, Ay0, Z), FVector3d(Ax1, Ay0, Z), FVector3d(Ax1, Ay1, Z), FVector3d(Ax0, Ay1, Z),
				FVector3f::UpVector, EdgeUV, EdgeUV, EdgeUV, EdgeUV);
		};
		Apron(-Far, -Far, Far, Y0);
		Apron(-Far, Y1, Far, Far);
		Apron(-Far, Y0, X0, Y1);
		Apron(X1, Y0, Far, Y1);
	}

	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
	Mesh->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
	Mesh->SetEnableRaytracing(false);
	Mesh->SetMesh(MoveTemp(Geo));
	Mesh->UpdateCollision(false);

	if (UVoxelLibrary* Lib = UVoxelLibrary::Get(this))
	{
		Material = UMaterialInstanceDynamic::Create(Lib->GetGroundMaterial(), this);
		Material->SetTextureParameterValue(TEXT("GroundTex"), Texture);
		Mesh->SetMaterial(0, Material);
	}
	Mesh->SetMobility(EComponentMobility::Static);
}
