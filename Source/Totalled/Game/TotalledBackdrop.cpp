#include "Game/TotalledBackdrop.h"
#include "Game/TotalledBackdropDef.h"
#include "Game/TotalledBackdropMesh.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledGround.h"
#include "Game/LevelDef.h"
#include "Game/LevelActors.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelBodyComponent.h"
#include "Totalled.h"
#include "Components/DynamicMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"

using namespace UE::Geometry;
using namespace TotalledBackdropRecipes;
using TotalledBackdropLook::Shade;

namespace
{
	/** Keep-clear map bits. */
	constexpr uint8 MBuild = 1;   // no building here
	constexpr uint8 MGround = 2;  // no ground surface here
	constexpr uint8 MTaken = 4;   // a backdrop building already stands here
	constexpr uint8 MHard = 8;    // carriageway or a lane line: nothing at all, ever
	constexpr uint8 MNearRoad = 16; // close to carriageway: no zone ground (a carried-on street may still meet the road)

	enum EBdBand : int32 { BNear = 0, BMid = 1, BFar = 2, BGround = 3, BHorizon = 4 };

	/** An oriented rectangle on the ground (world cm). Its +Y side is the front of whatever stands on it. */
	struct FBdRect
	{
		FVector2D C = FVector2D::ZeroVector;
		FVector2D Half = FVector2D(100.0, 100.0);
		double Yaw = 0.0;
		double Cs = 1.0;
		double Sn = 0.0;

		FBdRect() = default;
		FBdRect(const FVector2D& InC, const FVector2D& InHalf, double InYaw)
			: C(InC), Half(InHalf), Yaw(InYaw), Cs(FMath::Cos(FMath::DegreesToRadians(InYaw))), Sn(FMath::Sin(FMath::DegreesToRadians(InYaw)))
		{
		}
		FVector2D ToWorld(double U, double V) const { return C + FVector2D(U * Cs - V * Sn, U * Sn + V * Cs); }
		FVector2D ToLocal(const FVector2D& P) const
		{
			const FVector2D D = P - C;
			return FVector2D(D.X * Cs + D.Y * Sn, -D.X * Sn + D.Y * Cs);
		}
		bool Contains(const FVector2D& P, double Grow = 0.0) const
		{
			const FVector2D L = ToLocal(P);
			return FMath::Abs(L.X) <= Half.X + Grow && FMath::Abs(L.Y) <= Half.Y + Grow;
		}
		FBox2D Bounds(double Grow = 0.0) const
		{
			const double Ex = FMath::Abs(Cs) * (Half.X + Grow) + FMath::Abs(Sn) * (Half.Y + Grow);
			const double Ey = FMath::Abs(Sn) * (Half.X + Grow) + FMath::Abs(Cs) * (Half.Y + Grow);
			return FBox2D(C - FVector2D(Ex, Ey), C + FVector2D(Ex, Ey));
		}
		FVector2D Corner(int32 i) const { return ToWorld(i & 1 ? Half.X : -Half.X, i & 2 ? Half.Y : -Half.Y); }
	};

	/** The keep-clear map, the surfaces laid so far and the distance to the nearest carriageway, on a square grid. */
	struct FBdMask
	{
		FVector2D Org = FVector2D::ZeroVector;
		double Cell = 100.0;
		double Inv = 0.01;
		int32 W = 0;
		int32 H = 0;
		TArray<uint8> Flags;
		/** Chamfer distance to carriageway in thirds of a cell, 65535 for none near. */
		TArray<uint16> Dist;
		TArray<uint8> Surf;
		TArray<uint8> Step;
		TArray<uint8> Raised;

		void Init(const FBox2D& Area, double InCell)
		{
			Cell = InCell;
			Inv = 1.0 / Cell;
			Org = Area.Min;
			W = FMath::Max(1, FMath::CeilToInt32((Area.Max.X - Area.Min.X) * Inv));
			H = FMath::Max(1, FMath::CeilToInt32((Area.Max.Y - Area.Min.Y) * Inv));
			const int32 N = W * H;
			Flags.Init(0, N);
			Dist.Init(65535, N);
			Surf.Init(0, N);
			Step.Init(0, N);
			Raised.Init(0, N);
		}
		FORCEINLINE int32 I(double X) const { return FMath::FloorToInt32((X - Org.X) * Inv); }
		FORCEINLINE int32 J(double Y) const { return FMath::FloorToInt32((Y - Org.Y) * Inv); }
		FORCEINLINE bool In(int32 Ii, int32 Jj) const { return Ii >= 0 && Jj >= 0 && Ii < W && Jj < H; }
		FORCEINLINE FVector2D Centre(int32 Ii, int32 Jj) const { return Org + FVector2D((Ii + 0.5) * Cell, (Jj + 0.5) * Cell); }
		int32 IndexAt(const FVector2D& P) const
		{
			const int32 Ii = I(P.X);
			const int32 Jj = J(P.Y);
			return In(Ii, Jj) ? Ii + Jj * W : INDEX_NONE;
		}

		/** Visit every cell whose centre lies in the box (clamped to the grid). */
		template <typename F>
		void ForBox(const FBox2D& B, F&& Fn) const
		{
			const int32 I0 = FMath::Max(0, I(B.Min.X));
			const int32 I1 = FMath::Min(W - 1, I(B.Max.X));
			const int32 J0 = FMath::Max(0, J(B.Min.Y));
			const int32 J1 = FMath::Min(H - 1, J(B.Max.Y));
			for (int32 Jj = J0; Jj <= J1; ++Jj)
			{
				for (int32 Ii = I0; Ii <= I1; ++Ii)
				{
					Fn(Ii, Jj, Ii + Jj * W);
				}
			}
		}
		void MarkRect(const FBdRect& R, double Grow, uint8 Bits)
		{
			ForBox(R.Bounds(Grow + Cell), [&](int32 Ii, int32 Jj, int32 Idx)
			{
				if (R.Contains(Centre(Ii, Jj), Grow))
				{
					Flags[Idx] |= Bits;
				}
			});
		}
		void MarkDisc(const FVector2D& P, double Radius, uint8 Bits)
		{
			const double R2 = Radius * Radius;
			ForBox(FBox2D(P - FVector2D(Radius), P + FVector2D(Radius)), [&](int32 Ii, int32 Jj, int32 Idx)
			{
				if (FVector2D::DistSquared(Centre(Ii, Jj), P) <= R2)
				{
					Flags[Idx] |= Bits;
				}
			});
		}
		void MarkLine(const FVector2D& A, const FVector2D& B, double Radius, uint8 Bits)
		{
			const double Len = FVector2D::Distance(A, B);
			const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Len / (Cell * 0.75)));
			for (int32 s = 0; s <= Steps; ++s)
			{
				MarkDisc(FMath::Lerp(A, B, (double)s / Steps), Radius, Bits);
			}
		}
		void MarkShape(const FBackdropShape& S, uint8 Bits)
		{
			ForBox(S.Bounds, [&](int32 Ii, int32 Jj, int32 Idx)
			{
				if (S.Contains(Centre(Ii, Jj)))
				{
					Flags[Idx] |= Bits;
				}
			});
		}
		/** True if no cell under the rectangle (grown by half a cell, so edges count) has any of Bits. Off the grid is free. */
		bool RectFree(const FBdRect& R, uint8 Bits) const
		{
			const double Grow = Cell * 0.5;
			bool bFree = true;
			ForBox(R.Bounds(Grow), [&](int32 Ii, int32 Jj, int32 Idx)
			{
				if (bFree && (Flags[Idx] & Bits) && R.Contains(Centre(Ii, Jj), Grow))
				{
					bFree = false;
				}
			});
			return bFree;
		}
	};

	struct FBdOutBox
	{
		FVector Centre = FVector::ZeroVector;
		FVector Half = FVector::ZeroVector;
		double Yaw = 0.0;
		bool bCollide = false;
	};

	struct FBdOutCluster
	{
		FBdMesh Mesh;
		TArray<FBdOutBox> Boxes;
		int32 Band = BNear;
		bool bFade = false;
		bool bShadow = false;
	};

	/** What a zone generator needs: its frame, its random stream, its look. */
	struct FBdZoneCtx
	{
		const FBackdropZone* Z = nullptr;
		FRandomStream R;
		FVector2D O = FVector2D::ZeroVector;
		double Yaw = 0.0;
		double Cs = 1.0;
		double Sn = 0.0;
		FVector2D LMin = FVector2D::ZeroVector;
		FVector2D LMax = FVector2D::ZeroVector;
		const FBdPalette* Pal = nullptr;
		/** Projection range along the rise direction, for terraced zones. */
		double RiseLo = 0.0;
		double RiseHi = 1.0;
		int32 Steps = 0;
		double StepH = 0.0;

		FVector2D ToWorld(const FVector2D& L) const { return O + FVector2D(L.X * Cs - L.Y * Sn, L.X * Sn + L.Y * Cs); }
		FVector2D ToLocal(const FVector2D& P) const
		{
			const FVector2D D = P - O;
			return FVector2D(D.X * Cs + D.Y * Sn, -D.X * Sn + D.Y * Cs);
		}
	};

	enum class EBdKind : uint8 { Office, Tower, Flats, Hotel, Terrace, GuestHouse, House, Shed, Unit, Barn, MultiStorey, Church, Skyline };

	double RandIn(FRandomStream& R, const FVector2D& Range)
	{
		return Range.Y > Range.X ? R.FRandRange(Range.X, Range.Y) : Range.X;
	}

	FVector2D OrDefault(const FVector2D& V, const FVector2D& Default)
	{
		return V.Y > 0.0 ? V : Default;
	}

	class FBdBuilder
	{
	public:
		FBdBuilder(const ATotalledLevel& InLevel)
			: Level(InLevel), Def(InLevel.GetDef()), Bd(InLevel.GetDef().Backdrop), Ground(InLevel.GetGround())
		{
		}

		TArray<FBdOutCluster> Clusters;
		int32 Pieces = 0;
		int32 MaskCells = 0;

		void Run()
		{
			BuildMask();
			for (int32 i = 0; i < Bd.Ground.Num(); ++i)
			{
				const FBackdropGround& G = Bd.Ground[i];
				const uint8 Id = TotalledBackdropLook::SurfaceId(G.Type);
				if (Id != 0)
				{
					LaySurface(G.Shape, Id, nullptr);
				}
			}
			for (int32 i = 0; i < Bd.Zones.Num(); ++i)
			{
				if (Bd.Zones[i].Rise > 1.0f)
				{
					RiseZones.Add(MakeCtx(Bd.Zones[i], i));
				}
			}
			for (int32 i = 0; i < Bd.Pieces.Num(); ++i)
			{
				PlacePiece(Bd.Pieces[i], i);
			}
			for (int32 i = 0; i < Bd.Zones.Num(); ++i)
			{
				FillZone(Bd.Zones[i], i);
			}
			LayStreets();
			for (int32 i = 0; i < Bd.Horizons.Num(); ++i)
			{
				BuildHorizon(Bd.Horizons[i], i);
			}
			EmitSurfaces();
			EmitDashes();
		}

	private:
		const ATotalledLevel& Level;
		const FLevelDef& Def;
		const FLevelBackdrop& Bd;
		const ATotalledGround* Ground = nullptr;
		FBdMask Mask;
		/** Height of the level's bare base ground, and its half size (the ground mesh is centred on the origin). */
		double BaseZ = 0.0;
		FVector2D GroundHalf = FVector2D::ZeroVector;
		TMap<int64, int32> ClusterIndex;
		/** The rising zones, so landmarks standing in one sit on its terraces. */
		TArray<FBdZoneCtx> RiseZones;
		/** Street centre line dashes, emitted once the surfaces are final. */
		struct FDash { FVector2D A; FVector2D B; };
		TArray<FDash> Dashes;

		// -----------------------------------------------------------------------------------------
		// Keep-clear map

		void BuildMask()
		{
			GroundHalf = Ground ? Ground->GetExtent() * 0.5 : Def.GroundSize * 0.5;
			FBox2D Area(-GroundHalf, GroundHalf);
			for (const FBackdropZone& Z : Bd.Zones)
			{
				Area += Z.Shape.Bounds;
			}
			for (const FBackdropGround& G : Bd.Ground)
			{
				Area += G.Shape.Bounds;
			}
			for (const FBackdropStreet& S : Bd.Streets)
			{
				Area += S.A;
				Area += S.B;
			}
			for (const FBackdropPiece& P : Bd.Pieces)
			{
				Area += P.Pos;
				if (P.bHasTo)
				{
					Area += P.To;
				}
			}
			Area = Area.ExpandBy(2000.0);
			// Never more than 2.5 km either way from the focus, and never more than about six million cells.
			const FVector2D Lim(250000.0, 250000.0);
			Area.Min = FVector2D::Max(Area.Min, Def.Focus - Lim);
			Area.Max = FVector2D::Min(Area.Max, Def.Focus + Lim);
			double Cell = Bd.Cell;
			const FVector2D Size = Area.GetSize();
			while ((Size.X / Cell) * (Size.Y / Cell) > 6.0e6)
			{
				Cell *= 1.25;
			}
			Mask.Init(Area, Cell);
			MaskCells = Mask.W * Mask.H;

			// Ground types, from the level's own painted ground.
			int32 BaseType = INDEX_NONE;
			TArray<bool> Avoid, PaintOk, Carriage;
			for (int32 T = 0; T < 32; ++T)
			{
				const FName Name = ATotalledGround::GetTypeName(T);
				if (Name.IsNone())
				{
					break;
				}
				Avoid.Add(Bd.AvoidGround.Contains(Name));
				PaintOk.Add(Bd.PaintOver.Contains(Name));
				Carriage.Add(Name == TEXT("road") || Name == TEXT("shoulder"));
				if (Name == Def.GroundBase)
				{
					BaseType = T;
				}
			}
			BaseZ = Ground ? Ground->GetHeightAt(FVector2D(GroundHalf.X - 1.0, GroundHalf.Y - 1.0)) : 0.0;
			const uint8 BaseRaised = BaseZ > 1.0 ? 1 : 0;
			TArray<int32> Seeds;
			for (int32 Jj = 0; Jj < Mask.H; ++Jj)
			{
				for (int32 Ii = 0; Ii < Mask.W; ++Ii)
				{
					const int32 Idx = Ii + Jj * Mask.W;
					const FVector2D P = Mask.Centre(Ii, Jj);
					const int32 T = Ground ? Ground->GetTypeIndexAt(P) : INDEX_NONE;
					if (T == INDEX_NONE)
					{
						Mask.Raised[Idx] = BaseRaised;
						continue;
					}
					Mask.Raised[Idx] = Ground->IsRaised(P) ? 1 : 0;
					// The level's base ground is never carriageway or avoided, even when it is hardstanding (a dock yard on "shoulder").
					if (Carriage.IsValidIndex(T) && Carriage[T] && T != BaseType)
					{
						Mask.Dist[Idx] = 0;
						Seeds.Add(Idx);
					}
					if (Avoid.IsValidIndex(T) && Avoid[T] && T != BaseType)
					{
						Mask.Flags[Idx] |= MBuild | MGround;
					}
					if (T != BaseType && !(PaintOk.IsValidIndex(T) && PaintOk[T]))
					{
						Mask.Flags[Idx] |= MGround;
					}
				}
			}
			// Chamfer distance (3 straight, 4 diagonal) from the carriageway.
			{
				const int32 W = Mask.W;
				const int32 H = Mask.H;
				TArray<uint16>& D = Mask.Dist;
				auto Relax = [&](int32 Idx, int32 Other, int32 Cost)
				{
					const int32 V = (int32)D[Other] + Cost;
					if (V < D[Idx])
					{
						D[Idx] = (uint16)FMath::Min(V, 65535);
					}
				};
				for (int32 Jj = 0; Jj < H; ++Jj)
				{
					for (int32 Ii = 0; Ii < W; ++Ii)
					{
						const int32 Idx = Ii + Jj * W;
						if (Ii > 0) { Relax(Idx, Idx - 1, 3); }
						if (Jj > 0)
						{
							Relax(Idx, Idx - W, 3);
							if (Ii > 0) { Relax(Idx, Idx - W - 1, 4); }
							if (Ii < W - 1) { Relax(Idx, Idx - W + 1, 4); }
						}
					}
				}
				for (int32 Jj = H - 1; Jj >= 0; --Jj)
				{
					for (int32 Ii = W - 1; Ii >= 0; --Ii)
					{
						const int32 Idx = Ii + Jj * W;
						if (Ii < W - 1) { Relax(Idx, Idx + 1, 3); }
						if (Jj < H - 1)
						{
							Relax(Idx, Idx + W, 3);
							if (Ii < W - 1) { Relax(Idx, Idx + W + 1, 4); }
							if (Ii > 0) { Relax(Idx, Idx + W - 1, 4); }
						}
					}
				}
			}
			const double RoadCells3 = Bd.RoadMargin * Mask.Inv * 3.0;
			const double GroundCells3 = Bd.GroundMargin * Mask.Inv * 3.0;
			for (int32 Idx = 0; Idx < Mask.W * Mask.H; ++Idx)
			{
				if (Mask.Dist[Idx] < RoadCells3)
				{
					Mask.Flags[Idx] |= MBuild | MHard;
				}
				if (Mask.Dist[Idx] < GroundCells3)
				{
					Mask.Flags[Idx] |= MNearRoad;
				}
			}

			// Everything the level placed.
			for (const AVoxelStructure* S : Level.GetStructures())
			{
				if (!IsValid(S))
				{
					continue;
				}
				const FBox B = S->GetWorldBox();
				ForStructure(S, B);
			}
			for (const AVoxelProp* P : Level.GetProps())
			{
				if (IsValid(P) && P->Body)
				{
					const FBox B = P->Body->Bounds.GetBox();
					const FBdRect R(FVector2D(B.GetCenter()), FVector2D(B.GetExtent()), 0.0);
					Mask.MarkRect(R, Bd.Clear * 0.5, MBuild);
					Mask.MarkRect(R, 40.0, MGround);
				}
			}
			for (const FLevelPlacement& P : Def.Parked)
			{
				Mask.MarkDisc(P.Pos, 350.0 + Bd.Clear, MBuild);
				Mask.MarkDisc(P.Pos, 330.0, MGround);
			}
			auto MarkLane = [&](const FRailPath& Lane)
			{
				for (int32 i = 1; i < Lane.Points.Num(); ++i)
				{
					const FVector2D A(Lane.Points[i - 1]);
					const FVector2D B(Lane.Points[i]);
					Mask.MarkLine(A, B, Bd.LaneMargin, MBuild | MHard);
					Mask.MarkLine(A, B, 300.0, MGround);
				}
			};
			for (const TSharedPtr<FRailPath>& Lane : Def.Lanes)
			{
				if (Lane.IsValid())
				{
					MarkLane(*Lane);
				}
			}
			for (const TSharedPtr<FRailPath>& Lane : Def.AutoLanes)
			{
				if (Lane.IsValid())
				{
					MarkLane(*Lane);
				}
			}
			for (const FLevelPedGroup& G : Def.Peds)
			{
				for (int32 i = 1; i < G.Points.Num(); ++i)
				{
					Mask.MarkLine(G.Points[i - 1], G.Points[i], 150.0 + Bd.Clear, MBuild);
					Mask.MarkLine(G.Points[i - 1], G.Points[i], 200.0, MGround);
				}
			}
			for (const FLevelRamp& R : Def.Ramps)
			{
				// The run-up, the ramp and the flight path beyond it.
				const double Ahead = R.Length + R.Back + 6000.0;
				const double Behind = 5000.0;
				const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(R.Yaw)), FMath::Sin(FMath::DegreesToRadians(R.Yaw)));
				const FVector2D Mid = R.Pos + Dir * ((Ahead - Behind) * 0.5);
				Mask.MarkRect(FBdRect(Mid, FVector2D((Ahead + Behind) * 0.5, R.Width * 0.5 + 800.0), R.Yaw), 0.0, MBuild | MHard);
				Mask.MarkRect(FBdRect(R.Pos + Dir * ((R.Length + R.Back) * 0.5), FVector2D((R.Length + R.Back) * 0.5 + 200.0, R.Width * 0.5 + 200.0), R.Yaw), 0.0, MGround);
			}
			for (const FLevelBoostPad& P : Def.BoostPads)
			{
				Mask.MarkRect(FBdRect(P.Pos, FVector2D(P.Length * 0.5, P.Width * 0.5), P.Yaw), 300.0, MBuild | MGround);
			}
			Mask.MarkDisc(Def.PlayerPos, 1500.0, MBuild | MHard);
			for (const FBackdropShape& S : Bd.KeepOut)
			{
				Mask.MarkShape(S, MBuild | MGround);
			}
			for (const FBackdropStreet& S : Bd.Streets)
			{
				Mask.MarkLine(S.A, S.B, S.Width * 0.5 + S.Pavement + 150.0, MBuild);
			}
		}

		void ForStructure(const AVoxelStructure* S, const FBox& B)
		{
			// The building's own turned footprint, grown by the clearance.
			Mask.ForBox(FBox2D(FVector2D(B.Min) - FVector2D(Bd.Clear + Mask.Cell), FVector2D(B.Max) + FVector2D(Bd.Clear + Mask.Cell)), [&](int32 Ii, int32 Jj, int32 Idx)
			{
				const FVector2D C = Mask.Centre(Ii, Jj);
				const FVector P(C.X, C.Y, B.Min.Z + 10.0);
				if (S->OverFootprint(P, Bd.Clear))
				{
					Mask.Flags[Idx] |= MBuild;
				}
				if (S->OverFootprint(P, 60.0))
				{
					Mask.Flags[Idx] |= MGround;
				}
			});
		}

		double RoadDist(const FVector2D& P) const
		{
			const int32 Idx = Mask.IndexAt(P);
			return Idx == INDEX_NONE ? 1.0e9 : Mask.Dist[Idx] * Mask.Cell / 3.0;
		}

		bool OnGroundStrip(const FVector2D& P, double Grow) const
		{
			return FMath::Abs(P.X) <= GroundHalf.X + Grow && FMath::Abs(P.Y) <= GroundHalf.Y + Grow;
		}

		// -----------------------------------------------------------------------------------------
		// Clusters

		FBdOutCluster& ClusterFor(const FVector2D& P, int32 Band, int32 Sector = 0)
		{
			const double CellSize = Band == BNear ? 10000.0 : Band == BMid ? 30000.0 : Band == BGround ? 150000.0 : 100000.0;
			int64 Key;
			FVector2D Centre;
			if (Band == BHorizon)
			{
				Key = ((int64)Band << 40) | (int64)(Sector & 0xFFFF);
				Centre = P;
			}
			else
			{
				const int32 Cx = FMath::FloorToInt32(P.X / CellSize);
				const int32 Cy = FMath::FloorToInt32(P.Y / CellSize);
				Key = ((int64)Band << 40) | ((int64)(Cx + 32768) << 20) | (int64)(Cy + 32768);
				Centre = FVector2D((Cx + 0.5) * CellSize, (Cy + 0.5) * CellSize);
			}
			if (const int32* Found = ClusterIndex.Find(Key))
			{
				return Clusters[*Found];
			}
			const int32 Index = Clusters.AddDefaulted();
			ClusterIndex.Add(Key, Index);
			FBdOutCluster& C = Clusters[Index];
			C.Band = Band;
			C.bFade = Band == BNear || Band == BMid;
			C.bShadow = Band == BNear;
			// Whole 15 cm steps, so the material's voxel lines stay on the world grid.
			C.Mesh.Offset = FVector3d(FMath::RoundToDouble(Centre.X / 1500.0) * 1500.0, FMath::RoundToDouble(Centre.Y / 1500.0) * 1500.0, 0.0);
			return C;
		}

		int32 BandFor(const FVector2D& P) const
		{
			// Only what stands right by the roads casts shadows (they are what the cameras see up close).
			const double D = RoadDist(P);
			if (D < 5000.0)
			{
				return BNear;
			}
			if (OnGroundStrip(P, 15000.0) || D < 30000.0)
			{
				return BMid;
			}
			return BFar;
		}

		int32 DetailFor(const FVector2D& P) const
		{
			const double D = RoadDist(P);
			if (D < 8000.0)
			{
				return 0;
			}
			return (OnGroundStrip(P, 0.0) || D < 18000.0) ? 1 : 2;
		}

		void AddBox(FBdOutCluster& C, const FBdRect& R, double Z0, double Z1, bool bCollide)
		{
			FBdOutBox B;
			B.Centre = FVector(R.C.X, R.C.Y, (Z0 + Z1) * 0.5);
			B.Half = FVector(R.Half.X, R.Half.Y, (Z1 - Z0) * 0.5);
			B.Yaw = R.Yaw;
			B.bCollide = bCollide && C.Band != BFar && C.Band != BHorizon;
			C.Boxes.Add(B);
		}

		// -----------------------------------------------------------------------------------------
		// Placing things

		/** Height of the terraced ground under a point of a rising zone (0 elsewhere). */
		double RiseAt(const FBdZoneCtx* Ctx, const FVector2D& P) const
		{
			if (!Ctx || Ctx->Steps <= 0)
			{
				return 0.0;
			}
			return StepUnits(*Ctx, P) * Vox::Size;
		}

		/** Height of the terraced ground under a landmark: that of the first rising zone it stands in, if any. */
		double PieceRise(const FVector2D& P) const
		{
			for (const FBdZoneCtx& Ctx : RiseZones)
			{
				if (Ctx.Z->Shape.Contains(P))
				{
					return RiseAt(&Ctx, P);
				}
			}
			return 0.0;
		}

		/** Height of a terrace step in whole voxels (what the surface map stores). */
		int32 StepUnits(const FBdZoneCtx& Ctx, const FVector2D& P) const
		{
			return FMath::Clamp(FMath::RoundToInt32(StepAt(Ctx, P) * Ctx.StepH / Vox::Size), 0, 255);
		}

		int32 StepAt(const FBdZoneCtx& Ctx, const FVector2D& P) const
		{
			const double T = (FVector2D::DotProduct(P, Ctx.Z->RiseDir) - Ctx.RiseLo) / FMath::Max(Ctx.RiseHi - Ctx.RiseLo, 1.0);
			return FMath::Clamp(FMath::FloorToInt32(T * (Ctx.Steps + 1)), 0, Ctx.Steps);
		}

		bool RectInShape(const FBackdropShape& S, const FBdRect& R) const
		{
			for (int32 i = 0; i < 4; ++i)
			{
				if (!S.Contains(R.Corner(i)))
				{
					return false;
				}
			}
			return S.Contains(R.C);
		}

		/**
		 * Put one building on a footprint whose +Y side is its front. Returns false if anything is in the way.
		 * Storeys and HouseW are for terraces and guest houses.
		 */
		bool PlaceBuilding(FBdZoneCtx* Ctx, const FBdRect& Foot, EBdKind Kind, double Height, uint8 Bits, bool bCollide,
			int32 Storeys = 2, double HouseW = 550.0, bool bShops = false, const FBdLook* ForcedLook = nullptr)
		{
			if (Foot.Half.X < 150.0 || Foot.Half.Y < 150.0 || !Mask.RectFree(Foot, Bits))
			{
				return false;
			}
			if (Ctx && !RectInShape(Ctx->Z->Shape, Foot))
			{
				return false;
			}
			FRandomStream& R = Ctx ? Ctx->R : PieceRand;
			double Rise = 0.0;
			for (int32 i = 0; i < 4; ++i)
			{
				Rise = FMath::Max(Rise, Ctx ? RiseAt(Ctx, Foot.Corner(i)) : PieceRise(Foot.Corner(i)));
			}
			const int32 Band = BandFor(Foot.C);
			FBdOutCluster& C = ClusterFor(Foot.C, Band);
			const FBdPalette& Pal = Ctx && Ctx->Pal ? *Ctx->Pal : TotalledBackdropLook::Palette(NAME_None);
			static const TArray<FColor> NoWalls;
			const TArray<FColor>& Walls = Ctx ? Ctx->Z->Colors : NoWalls;
			FBdSpec S;
			S.HU = Foot.Half.X;
			S.HV = Foot.Half.Y;
			S.Height = Height;
			S.Z0 = -(BaseZ + Rise) - 30.0;
			S.Detail = DetailFor(Foot.C);
			S.Look = ForcedLook ? *ForcedLook : TotalledBackdropLook::Pick(Pal, Walls, R);
			const FBdFrame F(Foot.C, BaseZ + Rise, Foot.Yaw);
			double Top = Height + 400.0;
			switch (Kind)
			{
			case EBdKind::Office: Office(C.Mesh, F, S, R, R.FRand() < 0.6 ? EBdWindows::Ribbon : EBdWindows::Grid, bShops && S.Detail < 2); break;
			case EBdKind::Tower: Tower(C.Mesh, F, S, R); Top = Height + 800.0; break;
			case EBdKind::Flats: Flats(C.Mesh, F, S, R); break;
			case EBdKind::Hotel: Hotel(C.Mesh, F, S, R); break;
			case EBdKind::Terrace:
				Terrace(C.Mesh, F, S, R, Storeys, HouseW, false, Pal, Walls);
				Top = Storeys * 275.0 + 40.0 + S.HV * 0.72 + 120.0;
				break;
			case EBdKind::GuestHouse:
				Terrace(C.Mesh, F, S, R, Storeys, HouseW, true, Pal, Walls);
				Top = Storeys * 300.0 + 40.0 + S.HV * 0.62 + 120.0;
				break;
			case EBdKind::House:
				S.Height = Height > 0.0 ? Height : 560.0;
				House(C.Mesh, F, S, R);
				Top = S.Height + FMath::Min(S.HU, S.HV) * 0.8 + 80.0;
				break;
			case EBdKind::Shed: Shed(C.Mesh, F, S, R); Top = Height; break;
			case EBdKind::Unit: Unit(C.Mesh, F, S, R); Top = Height + S.HV * 0.18; break;
			case EBdKind::Barn: Barn(C.Mesh, F, S, R); Top = Height + S.HV * 0.5; break;
			case EBdKind::MultiStorey: MultiStorey(C.Mesh, F, S, R); Top = Height + 380.0; break;
			case EBdKind::Church: Church(C.Mesh, F, S, R); Top = Height; break;
			case EBdKind::Skyline: S.Detail = 2; SkylineBlock(C.Mesh, F, S, R); Top = Height * 1.08; break;
			}
			AddBox(C, Foot, -30.0, BaseZ + Rise + Top, bCollide);
			Mask.MarkRect(Foot, 150.0, MTaken);
			++Pieces;
			return true;
		}

		/** A small thing (tree, car, hedge, mast) at a point; Radius is its footprint. */
		bool SpotFree(const FVector2D& P, double Radius, uint8 Bits) const
		{
			return Mask.RectFree(FBdRect(P, FVector2D(Radius, Radius), 0.0), Bits);
		}

		FRandomStream PieceRand;

		void PlaceTree(FBdZoneCtx* Ctx, const FVector2D& P, double Height, bool bConifer, bool bCollide)
		{
			FRandomStream& R = Ctx ? Ctx->R : PieceRand;
			const double Rise = Ctx ? RiseAt(Ctx, P) : PieceRise(P);
			const int32 Band = BandFor(P);
			FBdOutCluster& C = ClusterFor(P, Band);
			Tree(C.Mesh, FBdFrame(P, BaseZ + Rise, R.FRandRange(0.0f, 90.0f)), Height, R, bConifer);
			if (bCollide && Band == BNear)
			{
				AddBox(C, FBdRect(P, FVector2D(Height * 0.25, Height * 0.25), 0.0), -30.0, BaseZ + Rise + Height, true);
			}
			Mask.MarkDisc(P, Height * 0.25, MTaken);
			++Pieces;
		}

		// -----------------------------------------------------------------------------------------
		// Surfaces

		/** Lay a surface over a shape (optionally only inside a local rectangle of a zone), on cells still free for ground. */
		void LaySurface(const FBackdropShape& Shape, uint8 Id, const FBdZoneCtx* Ctx, const FBdRect* Within = nullptr, bool bOverwrite = true)
		{
			const FBox2D Box = Within ? Within->Bounds() : Shape.Bounds;
			Mask.ForBox(Box, [&](int32 Ii, int32 Jj, int32 Idx)
			{
				if (Mask.Flags[Idx] & (MGround | MNearRoad))
				{
					return;
				}
				if (!bOverwrite && Mask.Surf[Idx] != 0)
				{
					return;
				}
				const FVector2D P = Mask.Centre(Ii, Jj);
				if (Within && !Within->Contains(P))
				{
					return;
				}
				if (!Shape.Contains(P))
				{
					return;
				}
				Mask.Surf[Idx] = Id;
				if (Ctx && Ctx->Steps > 0)
				{
					Mask.Step[Idx] = (uint8)StepUnits(*Ctx, P);
				}
			});
		}

		/** Carried-on streets: pavement, asphalt and a dashed centre line, right up to the level's own road ends. */
		void LayStreets()
		{
			const uint8 Paving = TotalledBackdropLook::SurfaceId(TEXT("paving"));
			const uint8 Asphalt = TotalledBackdropLook::SurfaceId(TEXT("asphalt"));
			for (const FBackdropStreet& S : Bd.Streets)
			{
				const double Len = FVector2D::Distance(S.A, S.B);
				if (Len < 100.0)
				{
					continue;
				}
				const FVector2D Dir = (S.B - S.A) / Len;
				const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
				const FVector2D Mid = (S.A + S.B) * 0.5;
				for (int32 Pass = 0; Pass < 2; ++Pass)
				{
					const FBdRect R(Mid, FVector2D(Len * 0.5, S.Width * 0.5 + (Pass == 0 ? S.Pavement : 0.0)), Yaw);
					const uint8 Id = Pass == 0 ? Paving : Asphalt;
					Mask.ForBox(R.Bounds(Mask.Cell), [&](int32 Ii, int32 Jj, int32 Idx)
					{
						if (!(Mask.Flags[Idx] & MGround) && R.Contains(Mask.Centre(Ii, Jj)))
						{
							Mask.Surf[Idx] = Id;
							Mask.Step[Idx] = 0;
						}
					});
				}
				if (S.bDashes)
				{
					for (double D = 300.0; D + 300.0 < Len; D += 900.0)
					{
						Dashes.Add({ S.A + Dir * D, S.A + Dir * (D + 300.0) });
					}
				}
			}
		}

		void EmitSurfaces()
		{
			const int32 W = Mask.W;
			const int32 H = Mask.H;
			TArray<uint8> Done;
			Done.Init(0, W * H);
			auto Key = [&](int32 Idx) -> uint32
			{
				return Mask.Surf[Idx] == 0 ? 0u : ((uint32)Mask.Surf[Idx] | ((uint32)Mask.Step[Idx] << 8) | ((uint32)Mask.Raised[Idx] << 16));
			};
			const double StepH = Vox::Size;
			for (int32 Jj = 0; Jj < H; ++Jj)
			{
				for (int32 Ii = 0; Ii < W; ++Ii)
				{
					const int32 Idx = Ii + Jj * W;
					const uint32 K = Key(Idx);
					if (K == 0 || Done[Idx])
					{
						continue;
					}
					int32 I1 = Ii + 1;
					while (I1 < W && !Done[I1 + Jj * W] && Key(I1 + Jj * W) == K)
					{
						++I1;
					}
					int32 J1 = Jj + 1;
					for (; J1 < H; ++J1)
					{
						bool bRow = true;
						for (int32 X = Ii; X < I1; ++X)
						{
							if (Done[X + J1 * W] || Key(X + J1 * W) != K)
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
					for (int32 Y = Jj; Y < J1; ++Y)
					{
						FMemory::Memset(&Done[Ii + Y * W], 1, I1 - Ii);
					}
					const uint8 Id = Mask.Surf[Idx];
					const int32 Step = Mask.Step[Idx];
					const double Z = (Mask.Raised[Idx] ? Vox::Size : 0.0) + 3.0 + Step * StepH;
					const FVector2D A = Mask.Org + FVector2D(Ii * Mask.Cell, Jj * Mask.Cell);
					const FVector2D B = Mask.Org + FVector2D(I1 * Mask.Cell, J1 * Mask.Cell);
					EmitSurfaceRect(A, B, Z, Id, Step > 0 ? BaseZ - 20.0 : Z);
				}
			}
		}

		double CurrentStepH = 0.0;

		void EmitSurfaceRect(const FVector2D& A, const FVector2D& B, double Z, uint8 Id, double Bottom)
		{
			const FVector2D Mid = (A + B) * 0.5;
			FBdOutCluster& C = ClusterFor(Mid, BGround);
			// A slight shade per patch so big areas read as separate plots.
			const uint32 Hv = GetTypeHash(FIntPoint(FMath::FloorToInt32(A.X), FMath::FloorToInt32(A.Y)));
			const float K = 0.97f + (Hv % 61) / 1000.0f;
			const FColor Col = Shade(TotalledBackdropLook::SurfaceColor(Id), K);
			const FVector2f RM = TotalledBackdropLook::SurfaceFinish(Id);
			if (Bottom < Z - 1.0)
			{
				// A terrace step: the flat top and its retaining walls.
				const FBdFrame F(Mid, 0.0, 0.0);
				const FVector2D Hh = (B - A) * 0.5;
				C.Mesh.Box(F, -Hh.X, -Hh.Y, Bottom, Hh.X, Hh.Y, Z, FColor(150, 144, 132, 0), Col, RM);
			}
			else
			{
				C.Mesh.Quad(FVector3d(A.X, A.Y, Z), FVector3d(B.X, A.Y, Z), FVector3d(B.X, B.Y, Z), FVector3d(A.X, B.Y, Z), FVector3f::UpVector, Col, RM);
			}
		}

		/** A flat piece of ground outside the keep-clear map, as one quad (or a fan for a circle). */
		void EmitLooseSurface(const TArray<FVector2D>& Poly, double Z, uint8 Id, const FColor* Override)
		{
			if (Poly.Num() < 3)
			{
				return;
			}
			FVector2D Mid = FVector2D::ZeroVector;
			for (const FVector2D& P : Poly)
			{
				Mid += P;
			}
			Mid /= Poly.Num();
			FBdOutCluster& C = ClusterFor(Mid, BGround);
			const FColor Col = Override ? FColor(Override->R, Override->G, Override->B, 0) : TotalledBackdropLook::SurfaceColor(Id);
			const FVector2f RM = TotalledBackdropLook::SurfaceFinish(Id);
			for (int32 i = 0; i < Poly.Num(); ++i)
			{
				const FVector2D& P0 = Poly[i];
				const FVector2D& P1 = Poly[(i + 1) % Poly.Num()];
				C.Mesh.Tri(FVector3d(Mid.X, Mid.Y, Z), FVector3d(P0.X, P0.Y, Z), FVector3d(P1.X, P1.Y, Z), FVector3f::UpVector, Col, RM);
			}
		}

		void EmitDashes()
		{
			const uint8 Asphalt = TotalledBackdropLook::SurfaceId(TEXT("asphalt"));
			const FColor White(226, 226, 220, 0);
			for (const FDash& D : Dashes)
			{
				const int32 Ia = Mask.IndexAt(D.A);
				const int32 Ib = Mask.IndexAt(D.B);
				if (Ia == INDEX_NONE || Ib == INDEX_NONE || Mask.Surf[Ia] != Asphalt || Mask.Surf[Ib] != Asphalt || Mask.Step[Ia] != 0 || Mask.Step[Ib] != 0)
				{
					continue;
				}
				const double Z = (Mask.Raised[Ia] ? Vox::Size : 0.0) + 5.0;
				const FVector2D Dir = (D.B - D.A).GetSafeNormal();
				const FVector2D Side(-Dir.Y * 8.0, Dir.X * 8.0);
				FBdOutCluster& C = ClusterFor((D.A + D.B) * 0.5, BGround);
				C.Mesh.Quad(FVector3d(D.A.X - Side.X, D.A.Y - Side.Y, Z), FVector3d(D.B.X - Side.X, D.B.Y - Side.Y, Z), FVector3d(D.B.X + Side.X, D.B.Y + Side.Y, Z),
					FVector3d(D.A.X + Side.X, D.A.Y + Side.Y, Z), FVector3f::UpVector, White, BdFinish::Paint);
			}
		}

		// -----------------------------------------------------------------------------------------
		// Zones

		FBdZoneCtx MakeCtx(const FBackdropZone& Z, int32 Index)
		{
			FBdZoneCtx Ctx;
			Ctx.Z = &Z;
			Ctx.R.Initialize(Bd.Seed * 7919 + Z.Seed * 104729 + Index * 31 + 1);
			Ctx.O = Z.Shape.Bounds.GetCenter();
			Ctx.Yaw = Z.Yaw;
			Ctx.Cs = FMath::Cos(FMath::DegreesToRadians(Z.Yaw));
			Ctx.Sn = FMath::Sin(FMath::DegreesToRadians(Z.Yaw));
			FBox2D L(ForceInit);
			if (Z.Shape.bCircle)
			{
				for (int32 i = 0; i < 4; ++i)
				{
					L += Ctx.ToLocal(FVector2D(i & 1 ? Z.Shape.Bounds.Max.X : Z.Shape.Bounds.Min.X, i & 2 ? Z.Shape.Bounds.Max.Y : Z.Shape.Bounds.Min.Y));
				}
			}
			else
			{
				for (const FVector2D& P : Z.Shape.Poly)
				{
					L += Ctx.ToLocal(P);
				}
			}
			Ctx.LMin = L.Min;
			Ctx.LMax = L.Max;
			Ctx.Pal = &TotalledBackdropLook::Palette(Z.Palette);
			if (Z.Rise > 1.0)
			{
				double Lo = 1.0e12, Hi = -1.0e12;
				const TArray<FVector2D> Pts = Z.Shape.bCircle ? TArray<FVector2D>{ Z.Shape.Bounds.Min, Z.Shape.Bounds.Max, FVector2D(Z.Shape.Bounds.Min.X, Z.Shape.Bounds.Max.Y), FVector2D(Z.Shape.Bounds.Max.X, Z.Shape.Bounds.Min.Y) } : Z.Shape.Poly;
				for (const FVector2D& P : Pts)
				{
					const double D = FVector2D::DotProduct(P, Z.RiseDir);
					Lo = FMath::Min(Lo, D);
					Hi = FMath::Max(Hi, D);
				}
				Ctx.RiseLo = Lo;
				Ctx.RiseHi = Hi;
				Ctx.Steps = FMath::Clamp(FMath::RoundToInt32(Z.Rise / 300.0), 1, 30);
				Ctx.StepH = Z.Rise / Ctx.Steps;
				CurrentStepH = Ctx.StepH;
			}
			return Ctx;
		}

		/** Cut a span into pieces of random length with gaps between them. */
		static void Cuts(FRandomStream& R, double Lo, double Hi, const FVector2D& Piece, double Gap, TArray<FVector2D>& Out)
		{
			Out.Reset();
			double X = Lo - R.FRandRange(0.0f, (float)(Piece.X * 0.5));
			while (X < Hi)
			{
				const double Len = RandIn(R, Piece);
				Out.Add(FVector2D(X, X + Len));
				X += Len + Gap;
			}
		}

		/** Streets between blocks: asphalt with a pavement either side, and a dashed centre line. */
		void LayStreet(FBdZoneCtx& Ctx, const FVector2D& LA, const FVector2D& LB, double Width)
		{
			const FVector2D A = Ctx.ToWorld(LA);
			const FVector2D B = Ctx.ToWorld(LB);
			const FVector2D Mid = (A + B) * 0.5;
			const double Len = FVector2D::Distance(A, B);
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X));
			const FBdRect Road(Mid, FVector2D(Len * 0.5, FMath::Max(150.0, Width * 0.5 - 220.0)), Yaw);
			LaySurface(Ctx.Z->Shape, TotalledBackdropLook::SurfaceId(TEXT("asphalt")), &Ctx, &Road);
			if (Ctx.Steps == 0 && Width >= 900.0)
			{
				const FVector2D Dir = (B - A) / FMath::Max(Len, 1.0);
				for (double S = 300.0; S + 300.0 < Len; S += 900.0)
				{
					Dashes.Add({ A + Dir * S, A + Dir * (S + 300.0) });
				}
			}
		}

		/** Split a block into plots no bigger than LotMax on a side. */
		static void SplitLots(FRandomStream& R, const FBox2D& B, const FVector2D& Lot, TArray<FBox2D>& Out, int32 Depth = 0)
		{
			const FVector2D Size = B.GetSize();
			if ((Size.X <= Lot.Y && Size.Y <= Lot.Y) || Depth > 10 || (Size.X < Lot.X * 2.0 && Size.Y < Lot.X * 2.0))
			{
				Out.Add(B);
				return;
			}
			const bool bAlongX = Size.X >= Size.Y;
			const double Len = bAlongX ? Size.X : Size.Y;
			const double Cut = Len * R.FRandRange(0.38f, 0.62f);
			if (bAlongX)
			{
				SplitLots(R, FBox2D(B.Min, FVector2D(B.Min.X + Cut, B.Max.Y)), Lot, Out, Depth + 1);
				SplitLots(R, FBox2D(FVector2D(B.Min.X + Cut, B.Min.Y), B.Max), Lot, Out, Depth + 1);
			}
			else
			{
				SplitLots(R, FBox2D(B.Min, FVector2D(B.Max.X, B.Min.Y + Cut)), Lot, Out, Depth + 1);
				SplitLots(R, FBox2D(FVector2D(B.Min.X, B.Min.Y + Cut), B.Max), Lot, Out, Depth + 1);
			}
		}

		/**
		 * A footprint for a plot given in zone-local coordinates. Its front faces whichever block edge it touches that is
		 * nearest the level's roads (any side if it touches none).
		 */
		FBdRect PlotFootprint(FBdZoneCtx& Ctx, const FBox2D& Lot, const FBox2D& Block, double Setback)
		{
			const FBox2D In(Lot.Min + FVector2D(Setback), Lot.Max - FVector2D(Setback));
			const FVector2D LC = In.GetCenter();
			const FVector2D LH = In.GetExtent();
			// Sides: 0 -Y, 1 +Y, 2 -X, 3 +X.
			int32 Best = INDEX_NONE;
			double BestD = 1.0e12;
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const bool bTouch = (Side == 0 && Lot.Min.Y <= Block.Min.Y + 1.0) || (Side == 1 && Lot.Max.Y >= Block.Max.Y - 1.0)
					|| (Side == 2 && Lot.Min.X <= Block.Min.X + 1.0) || (Side == 3 && Lot.Max.X >= Block.Max.X - 1.0);
				if (!bTouch)
				{
					continue;
				}
				const FVector2D Out = Side == 0 ? FVector2D(0, -1) : Side == 1 ? FVector2D(0, 1) : Side == 2 ? FVector2D(-1, 0) : FVector2D(1, 0);
				const FVector2D Edge = LC + Out * (Side < 2 ? LH.Y : LH.X);
				const double D = RoadDist(Ctx.ToWorld(Edge + Out * 1500.0)) + Ctx.R.FRandRange(0.0f, 300.0f);
				if (D < BestD)
				{
					BestD = D;
					Best = Side;
				}
			}
			if (Best == INDEX_NONE)
			{
				Best = Ctx.R.RandRange(0, 3);
			}
			const double Yaw = Ctx.Yaw + (Best == 0 ? 180.0 : Best == 1 ? 0.0 : Best == 2 ? 90.0 : -90.0);
			const FVector2D Half = Best < 2 ? LH : FVector2D(LH.Y, LH.X);
			return FBdRect(Ctx.ToWorld(LC), Half, Yaw);
		}

		/** Try a footprint; if it is blocked, try its two halves (and theirs), so plots fill up to the level's edges. */
		int32 PlaceSplitting(FBdZoneCtx& Ctx, const FBdRect& Foot, EBdKind Kind, double Height, bool bShops, int32 Depth = 0)
		{
			const uint8 Bits = MBuild | MTaken;
			if (PlaceBuilding(&Ctx, Foot, Kind, Height, Bits, Ctx.Z->bCollide, 2, 550.0, bShops))
			{
				return 1;
			}
			if (Depth >= 2 || FMath::Max(Foot.Half.X, Foot.Half.Y) < 900.0)
			{
				return 0;
			}
			// Halve along the longer side, keeping the front where it was.
			int32 Placed = 0;
			if (Foot.Half.X >= Foot.Half.Y)
			{
				const double Q = Foot.Half.X * 0.5;
				for (int32 s = -1; s <= 1; s += 2)
				{
					const FBdRect Part(Foot.ToWorld(s * Q, 0.0), FVector2D(Q - 100.0, Foot.Half.Y), Foot.Yaw);
					Placed += PlaceSplitting(Ctx, Part, Kind, Height * Ctx.R.FRandRange(0.8f, 1.0f), bShops, Depth + 1);
				}
			}
			else
			{
				// Shallower plot from the front back.
				const double Q = Foot.Half.Y * 0.5;
				const FBdRect Front(Foot.ToWorld(0.0, Q), FVector2D(Foot.Half.X, Q - 100.0), Foot.Yaw);
				Placed += PlaceSplitting(Ctx, Front, Kind, Height * Ctx.R.FRandRange(0.7f, 1.0f), bShops, Depth + 1);
				if (Placed == 0)
				{
					const FBdRect Back(Foot.ToWorld(0.0, -Q), FVector2D(Foot.Half.X, Q - 100.0), Foot.Yaw);
					Placed += PlaceSplitting(Ctx, Back, Kind, Height * Ctx.R.FRandRange(0.7f, 1.0f), bShops, Depth + 1);
				}
			}
			return Placed;
		}

		void FillZone(const FBackdropZone& Z, int32 Index)
		{
			FBdZoneCtx Ctx = MakeCtx(Z, Index);
			const FString Style = Z.Style.ToString();
			// The zone's ground first; buildings and streets go on top of it.
			FName GroundName = Z.Ground;
			if (GroundName.IsNone())
			{
				if (Style == TEXT("city_block") || Style == TEXT("offices") || Style == TEXT("towers") || Style == TEXT("flats") || Style == TEXT("hotels"))
				{
					GroundName = TEXT("paving");
				}
				else if (Style == TEXT("sheds") || Style == TEXT("industrial") || Style == TEXT("containers"))
				{
					GroundName = TEXT("tarmac");
				}
				else if (Style == TEXT("tanks"))
				{
					GroundName = TEXT("gravel");
				}
				else if (Style == TEXT("car_park"))
				{
					GroundName = TEXT("car_park");
				}
				else if (Style == TEXT("woodland"))
				{
					GroundName = TEXT("garden");
				}
				else if (Style == TEXT("terraces") || Style == TEXT("houses") || Style == TEXT("guesthouses"))
				{
					GroundName = TEXT("paving");
				}
			}
			const uint8 GroundId = TotalledBackdropLook::SurfaceId(GroundName);
			if (GroundId != 0)
			{
				// Earlier zones keep their ground where zones overlap.
				LaySurface(Z.Shape, GroundId, &Ctx, nullptr, false);
			}
			const int32 Before = Pieces;
			if (Style == TEXT("city_block") || Style == TEXT("offices") || Style == TEXT("flats") || Style == TEXT("towers") || Style == TEXT("hotels"))
			{
				FillCity(Ctx, Style);
			}
			else if (Style == TEXT("terraces") || Style == TEXT("guesthouses"))
			{
				FillTerraces(Ctx, Style == TEXT("guesthouses"));
			}
			else if (Style == TEXT("houses"))
			{
				FillHouses(Ctx);
			}
			else if (Style == TEXT("sheds") || Style == TEXT("industrial"))
			{
				FillSheds(Ctx, Style == TEXT("industrial"));
			}
			else if (Style == TEXT("car_park"))
			{
				FillCarPark(Ctx);
			}
			else if (Style == TEXT("fields"))
			{
				FillFields(Ctx);
			}
			else if (Style == TEXT("woodland") || Style == TEXT("trees"))
			{
				FillTrees(Ctx, Style == TEXT("woodland"));
			}
			else if (Style == TEXT("turbines"))
			{
				FillTurbines(Ctx);
			}
			else if (Style == TEXT("skyline"))
			{
				FillSkyline(Ctx);
			}
			else if (Style == TEXT("containers"))
			{
				FillContainers(Ctx);
			}
			else if (Style == TEXT("tanks"))
			{
				FillTanks(Ctx);
			}
			else
			{
				UE_LOG(LogTotalled, Warning, TEXT("Backdrop: zone %d has an unknown style '%s'"), Index, *Style);
			}
			UE_LOG(LogTotalled, Verbose, TEXT("Backdrop: zone %d (%s) placed %d pieces"), Index, *Style, Pieces - Before);
		}

		void FillCity(FBdZoneCtx& Ctx, const FString& Style)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const bool bTowers = Style == TEXT("towers");
			const FVector2D Block = OrDefault(Z.Block, bTowers ? FVector2D(7000.0, 11000.0) : FVector2D(5500.0, 9000.0));
			const FVector2D Lot = OrDefault(Z.Lot, bTowers ? FVector2D(2600.0, 4200.0) : FVector2D(1600.0, 3400.0));
			const FVector2D Height = OrDefault(Z.Height, bTowers ? FVector2D(5000.0, 12000.0) : FVector2D(1200.0, 3000.0));
			const double Street = Z.Street >= 0.0 ? Z.Street : 1400.0;
			TArray<FVector2D> Cols, Rows;
			Cuts(Ctx.R, Ctx.LMin.X, Ctx.LMax.X, Block, Street, Cols);
			Cuts(Ctx.R, Ctx.LMin.Y, Ctx.LMax.Y, Block, Street, Rows);
			if (Street > 0.0)
			{
				for (int32 c = 0; c + 1 < Cols.Num(); ++c)
				{
					const double X = (Cols[c].Y + Cols[c + 1].X) * 0.5;
					LayStreet(Ctx, FVector2D(X, Ctx.LMin.Y), FVector2D(X, Ctx.LMax.Y), Street);
				}
				for (int32 r = 0; r + 1 < Rows.Num(); ++r)
				{
					const double Y = (Rows[r].Y + Rows[r + 1].X) * 0.5;
					LayStreet(Ctx, FVector2D(Ctx.LMin.X, Y), FVector2D(Ctx.LMax.X, Y), Street);
				}
			}
			for (const FVector2D& C : Cols)
			{
				for (const FVector2D& R : Rows)
				{
					const FBox2D B(FVector2D(C.X, R.X), FVector2D(C.Y, R.Y));
					TArray<FBox2D> Lots;
					SplitLots(Ctx.R, B, Lot, Lots);
					for (const FBox2D& L : Lots)
					{
						if (Ctx.R.FRand() > Z.Density)
						{
							continue;
						}
						EBdKind Kind = EBdKind::Office;
						const float Roll = Ctx.R.FRand();
						if (bTowers)
						{
							Kind = EBdKind::Tower;
						}
						else if (Style == TEXT("flats"))
						{
							Kind = Roll < 0.85f ? EBdKind::Flats : EBdKind::Office;
						}
						else if (Style == TEXT("hotels"))
						{
							Kind = Roll < 0.7f ? EBdKind::Hotel : EBdKind::Flats;
						}
						else if (Style == TEXT("offices"))
						{
							Kind = Roll < 0.85f ? EBdKind::Office : EBdKind::Tower;
						}
						else
						{
							Kind = Roll < 0.45f ? EBdKind::Office : Roll < 0.85f ? EBdKind::Flats : Roll < 0.93f ? EBdKind::Hotel : EBdKind::MultiStorey;
						}
						double Hgt = RandIn(Ctx.R, Height);
						if (Kind == EBdKind::MultiStorey)
						{
							Hgt = FMath::Min(Hgt, 1500.0);
						}
						const FBdRect Foot = PlotFootprint(Ctx, L, B, bTowers ? Ctx.R.FRandRange(300.0f, 700.0f) : Ctx.R.FRandRange(40.0f, 160.0f));
						const bool bShops = !bTowers && Kind != EBdKind::MultiStorey && Ctx.R.FRand() < 0.55f;
						if (PlaceSplitting(Ctx, Foot, Kind, Hgt, bShops) == 0 && Ctx.R.FRand() < 0.4f)
						{
							// An empty plot becomes a little car park.
							const FBdRect Plot(Foot.C, Foot.Half - FVector2D(100.0), Foot.Yaw);
							LaySurface(Z.Shape, TotalledBackdropLook::SurfaceId(TEXT("car_park")), &Ctx, &Plot);
							ParkCars(Ctx, Plot, 0.5f);
						}
					}
				}
			}
		}

		/** Rows of parked cars across a plot. */
		void ParkCars(FBdZoneCtx& Ctx, const FBdRect& Plot, float Fill)
		{
			const double RowPitch = 1600.0;
			for (double V = -Plot.Half.Y + 300.0; V < Plot.Half.Y - 250.0; V += RowPitch)
			{
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const double Vr = V + Side * 520.0;
					if (Vr > Plot.Half.Y - 250.0)
					{
						break;
					}
					for (double U = -Plot.Half.X + 150.0; U < Plot.Half.X - 150.0; U += 260.0)
					{
						if (Ctx.R.FRand() > Fill)
						{
							continue;
						}
						const FVector2D P = Plot.ToWorld(U, Vr);
						if (!SpotFree(P, 260.0, MBuild | MTaken) || !Ctx.Z->Shape.Contains(P))
						{
							continue;
						}
						const int32 Band = BandFor(P);
						FBdOutCluster& C = ClusterFor(P, Band);
						Car(C.Mesh, FBdFrame(P, BaseZ + RiseAt(&Ctx, P), Plot.Yaw + 90.0 + (Side ? 180.0 : 0.0)), Ctx.R);
						if (Band == BNear)
						{
							// Something for a flying wreck to land on.
							AddBox(C, FBdRect(P, FVector2D(220.0, 95.0), Plot.Yaw + 90.0), -30.0, BaseZ + 140.0, Ctx.Z->bCollide);
						}
						++Pieces;
					}
				}
			}
		}

		void FillTerraces(FBdZoneCtx& Ctx, bool bGuest)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const FVector2D Height = OrDefault(Z.Height, bGuest ? FVector2D(900.0, 1500.0) : FVector2D(550.0, 850.0));
			const double Street = Z.Street >= 0.0 ? Z.Street : 1100.0;
			const double HouseD = bGuest ? 1100.0 : 850.0;
			const double FrontG = bGuest ? 250.0 : 300.0;
			const double BackG = bGuest ? 700.0 : 900.0;
			const double BlockDepth = 2.0 * (FrontG + HouseD + BackG);
			const FVector2D Run = OrDefault(Z.Block, FVector2D(4000.0, 9000.0));
			const FVector2D HouseW = OrDefault(Z.Lot, bGuest ? FVector2D(650.0, 850.0) : FVector2D(500.0, 620.0));
			TArray<FVector2D> Rows;
			Cuts(Ctx.R, Ctx.LMin.Y, Ctx.LMax.Y, FVector2D(BlockDepth, BlockDepth), Street, Rows);
			if (Street > 0.0)
			{
				for (int32 r = 0; r + 1 < Rows.Num(); ++r)
				{
					const double Y = (Rows[r].Y + Rows[r + 1].X) * 0.5;
					LayStreet(Ctx, FVector2D(Ctx.LMin.X, Y), FVector2D(Ctx.LMax.X, Y), Street);
				}
			}
			const uint8 Garden = TotalledBackdropLook::SurfaceId(TEXT("garden"));
			for (const FVector2D& Row : Rows)
			{
				// Back gardens down the middle of the block.
				const FBdRect Gardens(Ctx.ToWorld(FVector2D((Ctx.LMin.X + Ctx.LMax.X) * 0.5, (Row.X + Row.Y) * 0.5)),
					FVector2D((Ctx.LMax.X - Ctx.LMin.X) * 0.5, BackG), Ctx.Yaw);
				LaySurface(Z.Shape, Garden, &Ctx, &Gardens);
				for (int32 Side = 0; Side < 2; ++Side)
				{
					// Side 0 faces -Y, side 1 faces +Y.
					const double VFront = Side == 0 ? Row.X + FrontG : Row.Y - FrontG;
					const double VMid = Side == 0 ? VFront + HouseD * 0.5 : VFront - HouseD * 0.5;
					TArray<FVector2D> Runs;
					Cuts(Ctx.R, Ctx.LMin.X, Ctx.LMax.X, Run, Ctx.R.FRandRange(300.0f, 700.0f), Runs);
					for (const FVector2D& Rn : Runs)
					{
						if (Ctx.R.FRand() > Z.Density)
						{
							continue;
						}
						const double W = RandIn(Ctx.R, HouseW);
						const int32 Storeys = FMath::Clamp(FMath::RoundToInt32(RandIn(Ctx.R, Height) / (bGuest ? 300.0 : 275.0)), 2, 6);
						const EBdKind Kind = bGuest ? EBdKind::GuestHouse : EBdKind::Terrace;
						// Shorten the run from the far end until it fits.
						int32 Houses = FMath::Max(2, FMath::FloorToInt32((Rn.Y - Rn.X) / W));
						while (Houses >= 2)
						{
							const double Len = Houses * W;
							const FVector2D LC((Rn.X + Rn.X + Len) * 0.5, VMid);
							const FBdRect Foot(Ctx.ToWorld(LC), FVector2D(Len * 0.5, HouseD * 0.5), Ctx.Yaw + (Side == 0 ? 180.0 : 0.0));
							if (PlaceBuilding(&Ctx, Foot, Kind, 0.0, MBuild | MTaken, Z.bCollide, Storeys, W))
							{
								break;
							}
							Houses -= FMath::Max(1, Houses / 3);
						}
					}
				}
			}
		}

		void FillHouses(FBdZoneCtx& Ctx)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const double Street = Z.Street >= 0.0 ? Z.Street : 1000.0;
			const FVector2D Plot = OrDefault(Z.Lot, FVector2D(1300.0, 1900.0));
			const double Depth = 3200.0;
			TArray<FVector2D> Rows;
			Cuts(Ctx.R, Ctx.LMin.Y, Ctx.LMax.Y, FVector2D(Depth * 2.0, Depth * 2.0), Street, Rows);
			for (int32 r = 0; Street > 0.0 && r + 1 < Rows.Num(); ++r)
			{
				const double Y = (Rows[r].Y + Rows[r + 1].X) * 0.5;
				LayStreet(Ctx, FVector2D(Ctx.LMin.X, Y), FVector2D(Ctx.LMax.X, Y), Street);
			}
			const uint8 Lawn = TotalledBackdropLook::SurfaceId(TEXT("lawn"));
			const uint8 Garden = TotalledBackdropLook::SurfaceId(TEXT("garden"));
			for (const FVector2D& Row : Rows)
			{
				for (int32 Side = 0; Side < 2; ++Side)
				{
					TArray<FVector2D> Plots;
					Cuts(Ctx.R, Ctx.LMin.X, Ctx.LMax.X, Plot, 0.0, Plots);
					for (const FVector2D& Pl : Plots)
					{
						const double V0 = Side == 0 ? Row.X : Row.X + Depth;
						const FBdRect PlotR(Ctx.ToWorld(FVector2D((Pl.X + Pl.Y) * 0.5, V0 + Depth * 0.5)), FVector2D((Pl.Y - Pl.X) * 0.5 - 30.0, Depth * 0.5 - 30.0), Ctx.Yaw);
						LaySurface(Z.Shape, Ctx.R.FRand() < 0.5f ? Lawn : Garden, &Ctx, &PlotR);
						if (Ctx.R.FRand() > Z.Density)
						{
							continue;
						}
						const double W = FMath::Min((Pl.Y - Pl.X) * 0.5 - 200.0, Ctx.R.FRandRange(380.0f, 520.0f));
						const double D = Ctx.R.FRandRange(350.0f, 450.0f);
						const double VHouse = Side == 0 ? V0 + 600.0 + D : V0 + Depth - 600.0 - D;
						const FBdRect Foot(Ctx.ToWorld(FVector2D((Pl.X + Pl.Y) * 0.5, VHouse)), FVector2D(W, D), Ctx.Yaw + (Side == 0 ? 180.0 : 0.0));
						PlaceBuilding(&Ctx, Foot, EBdKind::House, RandIn(Ctx.R, OrDefault(Z.Height, FVector2D(520.0, 600.0))), MBuild | MTaken, Z.bCollide);
						if (Ctx.R.FRand() < 0.5f)
						{
							const FVector2D TP = PlotR.ToWorld(Ctx.R.FRandRange(-PlotR.Half.X * 0.6f, PlotR.Half.X * 0.6f), Side == 0 ? PlotR.Half.Y * 0.6 : -PlotR.Half.Y * 0.6);
							if (SpotFree(TP, 250.0, MBuild | MTaken))
							{
								PlaceTree(&Ctx, TP, Ctx.R.FRandRange(600.0f, 1000.0f), Ctx.R.FRand() < 0.2f, true);
							}
						}
					}
				}
			}
		}

		void FillSheds(FBdZoneCtx& Ctx, bool bSmall)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const FVector2D Block = OrDefault(Z.Block, bSmall ? FVector2D(5000.0, 8000.0) : FVector2D(9000.0, 16000.0));
			const FVector2D Lot = OrDefault(Z.Lot, bSmall ? FVector2D(2200.0, 4000.0) : FVector2D(7000.0, 16000.0));
			const FVector2D Height = OrDefault(Z.Height, bSmall ? FVector2D(600.0, 900.0) : FVector2D(1100.0, 1500.0));
			const double Street = Z.Street >= 0.0 ? Z.Street : 1400.0;
			TArray<FVector2D> Cols, Rows;
			Cuts(Ctx.R, Ctx.LMin.X, Ctx.LMax.X, Block, Street, Cols);
			Cuts(Ctx.R, Ctx.LMin.Y, Ctx.LMax.Y, Block, Street, Rows);
			for (int32 c = 0; Street > 0.0 && c + 1 < Cols.Num(); ++c)
			{
				const double X = (Cols[c].Y + Cols[c + 1].X) * 0.5;
				LayStreet(Ctx, FVector2D(X, Ctx.LMin.Y), FVector2D(X, Ctx.LMax.Y), Street);
			}
			for (int32 r = 0; Street > 0.0 && r + 1 < Rows.Num(); ++r)
			{
				const double Y = (Rows[r].Y + Rows[r + 1].X) * 0.5;
				LayStreet(Ctx, FVector2D(Ctx.LMin.X, Y), FVector2D(Ctx.LMax.X, Y), Street);
			}
			bool bChimney = false;
			for (const FVector2D& C : Cols)
			{
				for (const FVector2D& R : Rows)
				{
					// The first and last blocks run over the zone's edges. Trimmed to it, or a shallow zone would get no sheds at all.
					const FBox2D B(FVector2D(FMath::Max(C.X, Ctx.LMin.X), FMath::Max(R.X, Ctx.LMin.Y)), FVector2D(FMath::Min(C.Y, Ctx.LMax.X), FMath::Min(R.Y, Ctx.LMax.Y)));
					if (B.Max.X - B.Min.X < 1800.0 || B.Max.Y - B.Min.Y < 1800.0)
					{
						continue;
					}
					TArray<FBox2D> Lots;
					SplitLots(Ctx.R, B, Lot, Lots);
					for (const FBox2D& L : Lots)
					{
						if (Ctx.R.FRand() > Z.Density)
						{
							continue;
						}
						// The shed takes the back of the plot; the yard in front of it.
						const double Yard = bSmall ? 900.0 : FMath::Clamp(L.GetSize().Y * 0.3, 1800.0, 3500.0);
						FBdRect Foot = PlotFootprint(Ctx, L, B, 200.0);
						const FBdRect Shed(Foot.ToWorld(0.0, -Yard * 0.5), FVector2D(Foot.Half.X, FMath::Max(400.0, Foot.Half.Y - Yard * 0.5)), Foot.Yaw);
						const double Hgt = RandIn(Ctx.R, Height);
						if (!PlaceBuilding(&Ctx, Shed, bSmall ? EBdKind::Unit : EBdKind::Shed, Hgt, MBuild | MTaken, Z.bCollide))
						{
							// Something is in the way: smaller sheds on what is left of the plot.
							PlaceSplitting(Ctx, Shed, bSmall ? EBdKind::Unit : EBdKind::Shed, Hgt, false);
							continue;
						}
						if (!bSmall && DetailFor(Shed.C) < 2)
						{
							// Trailers backed onto the dock doors.
							for (double A = -Shed.Half.X + 1050.0; A < Shed.Half.X - 2200.0; A += 420.0)
							{
								if (Ctx.R.FRand() < 0.45f)
								{
									const FVector2D P = Shed.ToWorld(A + 150.0, Shed.Half.Y + 720.0);
									if (SpotFree(P, 200.0, MBuild | MTaken) && Z.Shape.Contains(P))
									{
										FBdOutCluster& Cl = ClusterFor(P, BandFor(P));
										Trailer(Cl.Mesh, FBdFrame(P, BaseZ + RiseAt(&Ctx, P), Shed.Yaw + 90.0), Ctx.R);
										++Pieces;
									}
								}
							}
						}
						else if (bSmall && Ctx.R.FRand() < 0.25f)
						{
							// Tanks or a chimney in the yard.
							const FVector2D P = Foot.ToWorld(Ctx.R.FRandRange(-Foot.Half.X * 0.5f, Foot.Half.X * 0.5f), Foot.Half.Y - Yard * 0.5);
							if (SpotFree(P, 600.0, MBuild | MTaken) && Z.Shape.Contains(P))
							{
								FBdOutCluster& Cl = ClusterFor(P, BandFor(P));
								if (!bChimney && Ctx.R.FRand() < 0.3f)
								{
									bChimney = true;
									const double H = Ctx.R.FRandRange(4000.0f, 6500.0f);
									Chimney(Cl.Mesh, FBdFrame(P, BaseZ, 0.0), H, Ctx.R);
									AddBox(Cl, FBdRect(P, FVector2D(330.0, 330.0), 0.0), -30.0, H, Z.bCollide);
								}
								else
								{
									const FColor TankC(214, 214, 206, 0);
									Cl.Mesh.Prism(FVector3d(P.X, P.Y, BaseZ - 20.0), 450.0, 450.0, Ctx.R.FRandRange(700.0f, 1100.0f), 12, TankC, Shade(TankC, 0.9f), BdFinish::Metal);
									AddBox(Cl, FBdRect(P, FVector2D(450.0, 450.0), 0.0), -30.0, 1100.0, Z.bCollide);
								}
								Mask.MarkDisc(P, 600.0, MTaken);
								++Pieces;
							}
						}
					}
				}
			}
		}

		void FillCarPark(FBdZoneCtx& Ctx)
		{
			const FBackdropZone& Z = *Ctx.Z;
			if (Z.Height.Y > 0.0)
			{
				// Multi-storey car parks on plots.
				TArray<FBox2D> Lots;
				const FBox2D All(Ctx.LMin, Ctx.LMax);
				SplitLots(Ctx.R, All, OrDefault(Z.Lot, FVector2D(3000.0, 6000.0)), Lots);
				for (const FBox2D& L : Lots)
				{
					const FBdRect Foot = PlotFootprint(Ctx, L, All, 400.0);
					PlaceSplitting(Ctx, Foot, EBdKind::MultiStorey, RandIn(Ctx.R, Z.Height), false);
				}
				return;
			}
			const FBdRect Whole(Ctx.ToWorld((Ctx.LMin + Ctx.LMax) * 0.5), (Ctx.LMax - Ctx.LMin) * 0.5, Ctx.Yaw);
			ParkCars(Ctx, Whole, Z.Density * 0.8f);
			// Bay lines.
			if (DetailFor(Whole.C) == 0)
			{
				const FColor White(226, 226, 220, 0);
				const double RowPitch = 1600.0;
				for (double V = -Whole.Half.Y + 300.0; V < Whole.Half.Y - 250.0; V += RowPitch)
				{
					for (double U = -Whole.Half.X + 20.0; U < Whole.Half.X - 150.0; U += 260.0)
					{
						const FVector2D A = Whole.ToWorld(U, V - 230.0);
						const FVector2D B = Whole.ToWorld(U, V + 750.0);
						Dashes.Add({ A, B });
					}
				}
			}
		}

		void FillFields(FBdZoneCtx& Ctx)
		{
			const FBackdropZone& Z = *Ctx.Z;
			static const TCHAR* Crops[] = { TEXT("pasture"), TEXT("field"), TEXT("field_dark"), TEXT("pasture"), TEXT("wheat"), TEXT("ploughed"), TEXT("field"), TEXT("pasture"), TEXT("barley"), TEXT("field_dark"), TEXT("pasture"), TEXT("rapeseed") };
			const FVector2D Size = OrDefault(Z.Block, FVector2D(6000.0, 18000.0));
			TArray<FBox2D> Fields;
			SplitLots(Ctx.R, FBox2D(Ctx.LMin, Ctx.LMax), FVector2D(Size.X, Size.Y), Fields);
			bool bFarm = false;
			for (const FBox2D& F : Fields)
			{
				const FBdRect FR(Ctx.ToWorld(F.GetCenter()), F.GetExtent(), Ctx.Yaw);
				LaySurface(Z.Shape, TotalledBackdropLook::SurfaceId(Crops[Ctx.R.RandRange(0, (int32)UE_ARRAY_COUNT(Crops) - 1)]), &Ctx, &FR, false);
				// Hedges on the south and west edges (and the zone's own north and east edges), in short lengths with gaps.
				auto HedgeLine = [&](const FVector2D& LA, const FVector2D& LB)
				{
					const double Len = FVector2D::Distance(LA, LB);
					const FVector2D Dir = (LB - LA) / FMath::Max(Len, 1.0);
					for (double S = 0.0; S < Len - 400.0; S += 2600.0)
					{
						const double SegLen = FMath::Min(2400.0, Len - S);
						if (Ctx.R.FRand() < 0.12f)
						{
							continue;
						}
						const FVector2D Mid = Ctx.ToWorld(LA + Dir * (S + SegLen * 0.5));
						const double Yaw = Ctx.Yaw + FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
						const FBdRect Hr(Mid, FVector2D(SegLen * 0.5, 80.0), Yaw);
						if (!Mask.RectFree(Hr, MBuild | MTaken) || !RectInShape(Z.Shape, Hr))
						{
							continue;
						}
						FBdOutCluster& C = ClusterFor(Mid, BandFor(Mid));
						Hedge(C.Mesh, FBdFrame(Mid, BaseZ + RiseAt(&Ctx, Mid), Yaw), SegLen * 0.5, Ctx.R);
						++Pieces;
						if (Ctx.R.FRand() < 0.35f)
						{
							const FVector2D TP = Ctx.ToWorld(LA + Dir * (S + Ctx.R.FRandRange(0.0f, (float)SegLen)));
							if (SpotFree(TP, 300.0, MBuild))
							{
								PlaceTree(&Ctx, TP, Ctx.R.FRandRange(900.0f, 1500.0f), false, true);
							}
						}
					}
				};
				HedgeLine(F.Min, FVector2D(F.Max.X, F.Min.Y));
				HedgeLine(F.Min, FVector2D(F.Min.X, F.Max.Y));
				if (F.Max.Y >= Ctx.LMax.Y - 1.0)
				{
					HedgeLine(FVector2D(F.Min.X, F.Max.Y), F.Max);
				}
				if (F.Max.X >= Ctx.LMax.X - 1.0)
				{
					HedgeLine(FVector2D(F.Max.X, F.Min.Y), F.Max);
				}
				// Now and then a farm in a corner.
				if (Z.Density > 0.0f && Ctx.R.FRand() < 0.12f * Z.Density + (bFarm ? 0.0f : 0.05f))
				{
					const FVector2D Corner(F.Min.X + 2500.0, F.Min.Y + 2500.0);
					if (F.GetSize().X > 6000.0 && F.GetSize().Y > 6000.0)
					{
						const FBdRect Yard(Ctx.ToWorld(Corner), FVector2D(2000.0, 2000.0), Ctx.Yaw);
						if (Mask.RectFree(Yard, MBuild | MTaken) && RectInShape(Z.Shape, Yard))
						{
							LaySurface(Z.Shape, TotalledBackdropLook::SurfaceId(TEXT("gravel")), &Ctx, &Yard);
							FBdLook BarnLook = TotalledBackdropLook::Pick(TotalledBackdropLook::Palette(TEXT("rural")), Z.Colors, Ctx.R);
							PlaceBuilding(&Ctx, FBdRect(Yard.ToWorld(-500.0, 600.0), FVector2D(1100.0, 600.0), Ctx.Yaw), EBdKind::Barn, Ctx.R.FRandRange(500.0f, 700.0f), MBuild | MTaken, Z.bCollide, 2, 550.0, false, &BarnLook);
							FBdLook HouseLook = TotalledBackdropLook::Pick(TotalledBackdropLook::Palette(TEXT("rural")), Z.Colors, Ctx.R);
							PlaceBuilding(&Ctx, FBdRect(Yard.ToWorld(900.0, -1000.0), FVector2D(500.0, 420.0), Ctx.Yaw + 180.0), EBdKind::House, 560.0, MBuild | MTaken, Z.bCollide, 2, 550.0, false, &HouseLook);
							bFarm = true;
						}
					}
				}
			}
		}

		void FillTrees(FBdZoneCtx& Ctx, bool bWood)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const double Spacing = Z.Spacing > 0.0 ? Z.Spacing : (bWood ? 900.0 : 2500.0);
			const FVector2D Height = OrDefault(Z.Height, bWood ? FVector2D(900.0, 1700.0) : FVector2D(700.0, 1300.0));
			for (double Y = Ctx.LMin.Y + Spacing * 0.5; Y < Ctx.LMax.Y; Y += Spacing)
			{
				for (double X = Ctx.LMin.X + Spacing * 0.5; X < Ctx.LMax.X; X += Spacing)
				{
					if (Ctx.R.FRand() > Z.Density)
					{
						continue;
					}
					const FVector2D L(X + Ctx.R.FRandRange(-0.4f, 0.4f) * Spacing, Y + Ctx.R.FRandRange(-0.4f, 0.4f) * Spacing);
					const FVector2D P = Ctx.ToWorld(L);
					const double H = RandIn(Ctx.R, Height);
					if (!Z.Shape.Contains(P) || !SpotFree(P, H * 0.22, MBuild | MTaken))
					{
						continue;
					}
					PlaceTree(&Ctx, P, H, Ctx.R.FRand() < (bWood ? 0.3f : 0.15f), Z.bCollide);
				}
			}
		}

		void FillTurbines(FBdZoneCtx& Ctx)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const double Spacing = Z.Spacing > 0.0 ? Z.Spacing : 26000.0;
			const FVector2D Height = OrDefault(Z.Height, FVector2D(7000.0, 9000.0));
			for (double Y = Ctx.LMin.Y + Spacing * 0.5; Y < Ctx.LMax.Y; Y += Spacing)
			{
				const double Shift = Ctx.R.FRandRange(0.0f, 0.5f) * Spacing;
				for (double X = Ctx.LMin.X + Spacing * 0.5 + Shift; X < Ctx.LMax.X; X += Spacing)
				{
					const FVector2D P = Ctx.ToWorld(FVector2D(X, Y) + FVector2D(Ctx.R.FRandRange(-0.15f, 0.15f), Ctx.R.FRandRange(-0.15f, 0.15f)) * Spacing);
					if (Ctx.R.FRand() > Z.Density || !Z.Shape.Contains(P) || !SpotFree(P, 500.0, MHard | MTaken))
					{
						continue;
					}
					PlaceTurbine(P, Z.Yaw + 90.0, RandIn(Ctx.R, Height), Ctx.R);
				}
			}
		}

		void PlaceTurbine(const FVector2D& P, double Yaw, double Height, FRandomStream& R)
		{
			const int32 Band = BandFor(P);
			FBdOutCluster& C = ClusterFor(P, Band);
			Turbine(C.Mesh, FBdFrame(P, BaseZ, Yaw), Height, R);
			AddBox(C, FBdRect(P, FVector2D(250.0, 250.0), 0.0), -30.0, Height, true);
			Mask.MarkDisc(P, 600.0, MTaken);
			++Pieces;
		}

		void FillSkyline(FBdZoneCtx& Ctx)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const FVector2D Lot = OrDefault(Z.Lot, FVector2D(2500.0, 6000.0));
			const FVector2D Height = OrDefault(Z.Height, FVector2D(2500.0, 9000.0));
			TArray<FBox2D> Lots;
			SplitLots(Ctx.R, FBox2D(Ctx.LMin, Ctx.LMax), Lot, Lots);
			for (const FBox2D& L : Lots)
			{
				if (Ctx.R.FRand() > Z.Density)
				{
					continue;
				}
				const FVector2D Inset = L.GetExtent() * Ctx.R.FRandRange(0.6f, 0.85f);
				const FBdRect Foot(Ctx.ToWorld(L.GetCenter()), Inset, Ctx.Yaw);
				PlaceBuilding(&Ctx, Foot, EBdKind::Skyline, RandIn(Ctx.R, Height), MBuild | MTaken, false);
			}
		}

		/** A container yard: blocks of stacked boxes in rows, with lanes between them for the straddle carriers. */
		void FillContainers(FBdZoneCtx& Ctx)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const FVector2D Depth = OrDefault(Z.Block, FVector2D(1300.0, 1850.0));
			const FVector2D Length = OrDefault(Z.Lot, FVector2D(5000.0, 10000.0));
			const FVector2D Height = OrDefault(Z.Height, FVector2D(520.0, 1040.0));
			const double Lane = Z.Street >= 0.0 ? Z.Street : 900.0;
			TArray<FVector2D> Rows;
			Cuts(Ctx.R, Ctx.LMin.Y, Ctx.LMax.Y, Depth, Lane, Rows);
			for (const FVector2D& Rw : Rows)
			{
				TArray<FVector2D> Runs;
				Cuts(Ctx.R, Ctx.LMin.X, Ctx.LMax.X, Length, Lane * 0.7, Runs);
				for (const FVector2D& Rn : Runs)
				{
					if (Ctx.R.FRand() > Z.Density)
					{
						continue;
					}
					const int32 Tiers = FMath::Clamp(FMath::RoundToInt32(RandIn(Ctx.R, Height) / 259.0), 1, 6);
					const FBdRect Foot(Ctx.ToWorld(FVector2D((Rn.X + Rn.Y) * 0.5, (Rw.X + Rw.Y) * 0.5)), FVector2D((Rn.Y - Rn.X) * 0.5, (Rw.Y - Rw.X) * 0.5), Ctx.Yaw);
					PlaceContainers(&Ctx, Foot, Tiers, MBuild | MTaken, 0);
				}
			}
		}

		/** One block of containers; if it is blocked, its halves (and theirs) are tried. Returns the blocks placed. */
		int32 PlaceContainers(FBdZoneCtx* Ctx, const FBdRect& Foot, int32 Tiers, uint8 Bits, int32 Depth)
		{
			FRandomStream& R = Ctx ? Ctx->R : PieceRand;
			if (Foot.Half.X >= 600.0 && Foot.Half.Y >= 120.0 && Mask.RectFree(Foot, Bits) && (!Ctx || RectInShape(Ctx->Z->Shape, Foot)))
			{
				const int32 Band = BandFor(Foot.C);
				FBdOutCluster& C = ClusterFor(Foot.C, Band);
				const int32 Detail = DetailFor(Foot.C);
				const double Rise = Ctx ? RiseAt(Ctx, Foot.C) : PieceRise(Foot.C);
				const FBdRect Wide(Foot.C, Foot.Half + FVector2D(0.0, 250.0), Foot.Yaw);
				const bool bGantry = Detail < 2 && Foot.Half.Y > 500.0 && R.FRand() < 0.3f && Mask.RectFree(Wide, Bits);
				const double Top = Containers(C.Mesh, FBdFrame(Foot.C, BaseZ + Rise, Foot.Yaw), Foot.Half.X, Foot.Half.Y, Tiers, Detail, bGantry, R);
				AddBox(C, bGantry ? Wide : Foot, -30.0, BaseZ + Rise + Top, Ctx ? Ctx->Z->bCollide : true);
				Mask.MarkRect(bGantry ? Wide : Foot, 150.0, MTaken);
				++Pieces;
				return 1;
			}
			if (Depth >= 3)
			{
				return 0;
			}
			int32 Placed = 0;
			if (Foot.Half.X >= 1300.0)
			{
				// Halve along the rows.
				const double Q = Foot.Half.X * 0.5;
				for (int32 s = -1; s <= 1; s += 2)
				{
					Placed += PlaceContainers(Ctx, FBdRect(Foot.ToWorld(s * Q, 0.0), FVector2D(Q - 80.0, Foot.Half.Y), Foot.Yaw), Tiers, Bits, Depth + 1);
				}
			}
			else if (Foot.Half.Y >= 500.0)
			{
				// Fewer rows.
				const double Q = Foot.Half.Y * 0.5;
				for (int32 s = -1; s <= 1; s += 2)
				{
					Placed += PlaceContainers(Ctx, FBdRect(Foot.ToWorld(0.0, s * Q), FVector2D(Foot.Half.X, Q - 60.0), Foot.Yaw), Tiers, Bits, Depth + 1);
				}
			}
			return Placed;
		}

		/** A tank farm: round storage tanks on a loose grid, the odd small building between them. */
		void FillTanks(FBdZoneCtx& Ctx)
		{
			const FBackdropZone& Z = *Ctx.Z;
			const FVector2D Diameter = OrDefault(Z.Lot, FVector2D(1400.0, 2800.0));
			const FVector2D Height = OrDefault(Z.Height, FVector2D(900.0, 1600.0));
			const double Spacing = Z.Spacing > 0.0 ? Z.Spacing : Diameter.Y + 1200.0;
			for (double Y = Ctx.LMin.Y + Spacing * 0.5; Y < Ctx.LMax.Y; Y += Spacing)
			{
				for (double X = Ctx.LMin.X + Spacing * 0.5; X < Ctx.LMax.X; X += Spacing)
				{
					if (Ctx.R.FRand() > Z.Density)
					{
						continue;
					}
					const FVector2D P = Ctx.ToWorld(FVector2D(X, Y) + FVector2D(Ctx.R.FRandRange(-0.08f, 0.08f), Ctx.R.FRandRange(-0.08f, 0.08f)) * Spacing);
					if (Ctx.R.FRand() < 0.1f)
					{
						PlaceBuilding(&Ctx, FBdRect(P, FVector2D(Ctx.R.FRandRange(700.0f, 1100.0f), Ctx.R.FRandRange(450.0f, 650.0f)), Ctx.Yaw), EBdKind::Unit,
							Ctx.R.FRandRange(500.0f, 750.0f), MBuild | MTaken, Z.bCollide);
						continue;
					}
					PlaceTank(&Ctx, P, RandIn(Ctx.R, Diameter) * 0.5, RandIn(Ctx.R, Height), MBuild | MTaken);
				}
			}
		}

		bool PlaceTank(FBdZoneCtx* Ctx, const FVector2D& P, double Radius, double Height, uint8 Bits)
		{
			FRandomStream& R = Ctx ? Ctx->R : PieceRand;
			const FBdRect Foot(P, FVector2D(Radius, Radius), 0.0);
			if (!Mask.RectFree(FBdRect(P, FVector2D(Radius + 250.0, Radius + 250.0), 0.0), Bits) || (Ctx && !RectInShape(Ctx->Z->Shape, Foot)))
			{
				return false;
			}
			static const FColor Paints[] = { FColor(226, 226, 220, 0), FColor(206, 208, 204, 0), FColor(236, 232, 218, 0), FColor(180, 186, 184, 0) };
			const double Rise = Ctx ? RiseAt(Ctx, P) : PieceRise(P);
			FBdOutCluster& C = ClusterFor(P, BandFor(P));
			Tank(C.Mesh, FBdFrame(P, BaseZ + Rise, 0.0), Radius, Height, Paints[R.RandRange(0, UE_ARRAY_COUNT(Paints) - 1)]);
			// A concrete pad and a low bund wall round it.
			const FBdRect Pad(P, FVector2D(Radius + 220.0, Radius + 220.0), 0.0);
			FBackdropShape PadShape;
			for (const int32 i : { 0, 1, 3, 2 })
			{
				PadShape.Poly.Add(Pad.Corner(i));
			}
			PadShape.Bounds = Pad.Bounds();
			LaySurface(Ctx ? Ctx->Z->Shape : PadShape, TotalledBackdropLook::SurfaceId(TEXT("concrete")), Ctx, &Pad);
			if (DetailFor(P) < 2)
			{
				const FColor Bund(168, 166, 158, 0);
				const FBdFrame F(P, BaseZ + Rise, 0.0);
				const double B = Radius + 220.0;
				C.Mesh.Box(F, -B, -B, -20.0, B, -B + 40.0, 90.0, Bund, Bund, BdFinish::Matt);
				C.Mesh.Box(F, -B, B - 40.0, -20.0, B, B, 90.0, Bund, Bund, BdFinish::Matt);
				C.Mesh.Box(F, -B, -B + 40.0, -20.0, -B + 40.0, B - 40.0, 90.0, Bund, Bund, BdFinish::Matt);
				C.Mesh.Box(F, B - 40.0, -B + 40.0, -20.0, B, B - 40.0, 90.0, Bund, Bund, BdFinish::Matt);
			}
			AddBox(C, FBdRect(P, FVector2D(Radius * 0.85, Radius * 0.85), 0.0), -30.0, BaseZ + Rise + Height + Radius * 0.1, Ctx ? Ctx->Z->bCollide : true);
			Mask.MarkDisc(P, Radius + 200.0, MTaken);
			++Pieces;
			return true;
		}

		// -----------------------------------------------------------------------------------------
		// Landmarks

		void PlacePiece(const FBackdropPiece& P, int32 Index)
		{
			PieceRand.Initialize(Bd.Seed * 7919 + P.Seed * 15485863 + Index * 131 + 7);
			FRandomStream& R = PieceRand;
			const FString Type = P.Type.ToString();
			const uint8 Bits = P.bForce ? (MHard | MTaken) : (MBuild | MTaken);
			const FBdPalette& Pal = TotalledBackdropLook::Palette(P.Palette);
			static const TArray<FColor> NoWalls;
			FBdLook Look = TotalledBackdropLook::Pick(Pal, NoWalls, R);
			if (P.bHasColor)
			{
				Look.Wall = FColor(P.Color.R, P.Color.G, P.Color.B, 0);
				Look.Wall2 = Shade(Look.Wall, 0.85f);
			}
			auto Size = [&](double W, double D, double H) { return FVector(P.Size.X > 0.0 ? P.Size.X : W, P.Size.Y > 0.0 ? P.Size.Y : D, P.Size.Z > 0.0 ? P.Size.Z : H); };
			auto Building = [&](EBdKind Kind, const FVector& S)
			{
				if (!PlaceBuilding(nullptr, FBdRect(P.Pos, FVector2D(S.X * 0.5, S.Y * 0.5), P.Yaw), Kind, S.Z, Bits, true, 2, 550.0, false, &Look))
				{
					UE_LOG(LogTotalled, Display, TEXT("Backdrop: piece %d (%s) is blocked where it stands, left out"), Index, *Type);
				}
			};
			if (Type == TEXT("office")) { Building(EBdKind::Office, Size(3000.0, 2400.0, 3000.0)); return; }
			if (Type == TEXT("tower")) { Building(EBdKind::Tower, Size(3200.0, 3200.0, 12000.0)); return; }
			if (Type == TEXT("flats")) { Building(EBdKind::Flats, Size(4000.0, 1600.0, 3000.0)); return; }
			if (Type == TEXT("hotel")) { Building(EBdKind::Hotel, Size(4000.0, 2000.0, 2400.0)); return; }
			if (Type == TEXT("church")) { Building(EBdKind::Church, Size(3400.0, 1300.0, 4200.0)); return; }
			if (Type == TEXT("shed")) { Building(EBdKind::Shed, Size(12000.0, 7000.0, 1400.0)); return; }
			if (Type == TEXT("multistorey")) { Building(EBdKind::MultiStorey, Size(5000.0, 3200.0, 1500.0)); return; }
			if (Type == TEXT("terrace"))
			{
				const FVector S = Size(4000.0, 850.0, 800.0);
				PlaceBuilding(nullptr, FBdRect(P.Pos, FVector2D(S.X * 0.5, S.Y * 0.5), P.Yaw), EBdKind::Terrace, 0.0, Bits, true, FMath::Clamp(FMath::RoundToInt32(S.Z / 275.0), 2, 5), 560.0, false, &Look);
				return;
			}
			const FVector S = Size(0.0, 0.0, 0.0);
			auto Simple = [&](double Radius, double Height, TFunctionRef<void(FBdMesh&, const FBdFrame&)> Make)
			{
				if (!SpotFree(P.Pos, Radius, Bits))
				{
					UE_LOG(LogTotalled, Display, TEXT("Backdrop: piece %d (%s) is blocked where it stands, left out"), Index, *Type);
					return;
				}
				FBdOutCluster& C = ClusterFor(P.Pos, BandFor(P.Pos));
				const double Rise = PieceRise(P.Pos);
				Make(C.Mesh, FBdFrame(P.Pos, BaseZ + Rise, P.Yaw));
				AddBox(C, FBdRect(P.Pos, FVector2D(Radius * 0.7, Radius * 0.7), P.Yaw), -30.0, BaseZ + Rise + Height, true);
				Mask.MarkDisc(P.Pos, Radius, MTaken);
				++Pieces;
			};
			if (Type == TEXT("turbine"))
			{
				const double H = S.Z > 0.0 ? S.Z : 8000.0;
				if (SpotFree(P.Pos, 500.0, MHard | MTaken))
				{
					PlaceTurbine(P.Pos, P.Yaw, H, R);
				}
				return;
			}
			if (Type == TEXT("crane")) { const double H = S.Z > 0.0 ? S.Z : 5500.0; Simple(300.0, H, [&](FBdMesh& M, const FBdFrame& F) { Crane(M, F, H, R); }); return; }
			if (Type == TEXT("chimney")) { const double H = S.Z > 0.0 ? S.Z : 6000.0; Simple(450.0, H, [&](FBdMesh& M, const FBdFrame& F) { Chimney(M, F, H, R); }); return; }
			if (Type == TEXT("water_tower"))
			{
				const double H = S.Z > 0.0 ? S.Z : 3000.0;
				const FColor Col = P.bHasColor ? P.Color : FColor(220, 222, 216);
				Simple(800.0, H, [&](FBdMesh& M, const FBdFrame& F) { WaterTower(M, F, H, Col); });
				return;
			}
			if (Type == TEXT("gasholder"))
			{
				const double Rr = S.X > 0.0 ? S.X * 0.5 : 3000.0;
				const double H = S.Z > 0.0 ? S.Z : 3500.0;
				Simple(Rr + 300.0, H, [&](FBdMesh& M, const FBdFrame& F) { Gasholder(M, F, Rr, H); });
				return;
			}
			if (Type == TEXT("mast")) { const double H = S.Z > 0.0 ? S.Z : 9000.0; Simple(250.0, H, [&](FBdMesh& M, const FBdFrame& F) { Mast(M, F, H); }); return; }
			if (Type == TEXT("tree")) { const double H = S.Z > 0.0 ? S.Z : 1200.0; if (SpotFree(P.Pos, H * 0.25, Bits)) { PlaceTree(nullptr, P.Pos, H, false, true); } return; }
			if (Type == TEXT("big_wheel"))
			{
				const double H = S.Z > 0.0 ? S.Z : 3500.0;
				const FBdRect Foot(P.Pos, FVector2D(H * 0.5, 700.0), P.Yaw);
				if (!Mask.RectFree(Foot, Bits))
				{
					UE_LOG(LogTotalled, Display, TEXT("Backdrop: piece %d (%s) is blocked where it stands, left out"), Index, *Type);
					return;
				}
				FBdOutCluster& C = ClusterFor(P.Pos, BandFor(P.Pos));
				BigWheel(C.Mesh, FBdFrame(P.Pos, BaseZ, P.Yaw), H, R);
				AddBox(C, Foot, -30.0, H, true);
				Mask.MarkRect(Foot, 100.0, MTaken);
				++Pieces;
				return;
			}
			if (Type == TEXT("ship"))
			{
				// Ships sit on water, which the keep-clear map avoids, so only the hard limits apply.
				const double L = S.X > 0.0 ? S.X : 9000.0;
				const FBdRect Foot(P.Pos, FVector2D(L * 0.5, L / 12.0), P.Yaw);
				if (!Mask.RectFree(Foot, MHard | MTaken))
				{
					return;
				}
				FBdOutCluster& C = ClusterFor(P.Pos, BandFor(P.Pos));
				Ship(C.Mesh, FBdFrame(P.Pos, 0.0, P.Yaw), L, R, P.bHasColor ? &P.Color : nullptr);
				AddBox(C, Foot, -300.0, 1600.0, true);
				Mask.MarkRect(Foot, 300.0, MTaken);
				++Pieces;
				return;
			}
			if (Type == TEXT("quay_crane"))
			{
				// Only the legs need room on the quay; the boom reaches out over the water.
				const double H = S.Z > 0.0 ? S.Z : 4200.0;
				const FBdRect Legs(P.Pos, FVector2D(1000.0, 1080.0), P.Yaw);
				if (!Mask.RectFree(Legs, Bits))
				{
					UE_LOG(LogTotalled, Display, TEXT("Backdrop: piece %d (%s) is blocked where it stands, left out"), Index, *Type);
					return;
				}
				FBdOutCluster& C = ClusterFor(P.Pos, BandFor(P.Pos));
				QuayCrane(C.Mesh, FBdFrame(P.Pos, BaseZ + PieceRise(P.Pos), P.Yaw), H, R);
				AddBox(C, Legs, -30.0, BaseZ + H + 2760.0, true);
				Mask.MarkRect(Legs, 150.0, MTaken);
				++Pieces;
				return;
			}
			if (Type == TEXT("silos"))
			{
				const FVector Sz = Size(6000.0, 1700.0, 3500.0);
				const FBdRect Foot(P.Pos, FVector2D(Sz.X * 0.5 + 450.0, Sz.Y * 0.5), P.Yaw);
				if (!Mask.RectFree(Foot, Bits))
				{
					UE_LOG(LogTotalled, Display, TEXT("Backdrop: piece %d (%s) is blocked where it stands, left out"), Index, *Type);
					return;
				}
				FBdOutCluster& C = ClusterFor(P.Pos, BandFor(P.Pos));
				// The head house stands at the +U end, so shift the silos back by half its width.
				const FVector2D Shift = FVector2D(FMath::Cos(FMath::DegreesToRadians(P.Yaw)), FMath::Sin(FMath::DegreesToRadians(P.Yaw))) * -450.0;
				Silos(C.Mesh, FBdFrame(P.Pos + Shift, BaseZ + PieceRise(P.Pos), P.Yaw), Sz.X * 0.5, Sz.Y * 0.5, Sz.Z);
				AddBox(C, Foot, -30.0, BaseZ + Sz.Z + 1100.0, true);
				Mask.MarkRect(Foot, 150.0, MTaken);
				++Pieces;
				return;
			}
			if (Type == TEXT("tank"))
			{
				const FVector Sz = Size(2000.0, 0.0, 1400.0);
				if (!PlaceTank(nullptr, P.Pos, Sz.X * 0.5, Sz.Z, Bits))
				{
					UE_LOG(LogTotalled, Display, TEXT("Backdrop: piece %d (%s) is blocked where it stands, left out"), Index, *Type);
				}
				return;
			}
			if (Type == TEXT("containers"))
			{
				const FVector Sz = Size(7500.0, 1570.0, 1040.0);
				if (PlaceContainers(nullptr, FBdRect(P.Pos, FVector2D(Sz.X * 0.5, Sz.Y * 0.5), P.Yaw), FMath::Clamp(FMath::RoundToInt32(Sz.Z / 259.0), 1, 6), Bits, 0) == 0)
				{
					UE_LOG(LogTotalled, Display, TEXT("Backdrop: piece %d (%s) is blocked where it stands, left out"), Index, *Type);
				}
				return;
			}
			if (Type == TEXT("pylons"))
			{
				const FVector2D To = P.bHasTo ? P.To : P.Pos + FVector2D(10000.0, 0.0);
				const int32 Count = FMath::Max(2, P.Count);
				const double H = S.Z > 0.0 ? S.Z : 4200.0;
				const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y - P.Pos.Y, To.X - P.Pos.X)) + 90.0;
				TArray<FVector3d> Prev;
				const FColor Wire(60, 62, 64, 0);
				for (int32 i = 0; i < Count; ++i)
				{
					const FVector2D Pos = FMath::Lerp(P.Pos, To, (double)i / (Count - 1));
					TArray<FVector3d> Points;
					if (!SpotFree(Pos, 700.0, Bits))
					{
						Prev.Reset();
						continue;
					}
					FBdOutCluster& C = ClusterFor(Pos, BandFor(Pos));
					Pylon(C.Mesh, FBdFrame(Pos, BaseZ, Yaw), H, Points);
					AddBox(C, FBdRect(Pos, FVector2D(450.0, 450.0), 0.0), -30.0, H, true);
					Mask.MarkDisc(Pos, 700.0, MTaken);
					++Pieces;
					if (Prev.Num() == Points.Num())
					{
						for (int32 w = 0; w < Points.Num(); ++w)
						{
							const double Span = FVector3d::Dist(Prev[w], Points[w]);
							const FVector3d Mid = (Prev[w] + Points[w]) * 0.5 - FVector3d(0.0, 0.0, Span * 0.035);
							C.Mesh.Bar(Prev[w], Mid, 14.0, 14.0, Wire, BdFinish::Metal);
							C.Mesh.Bar(Mid, Points[w], 14.0, 14.0, Wire, BdFinish::Metal);
						}
					}
					Prev = Points;
				}
				return;
			}
			UE_LOG(LogTotalled, Warning, TEXT("Backdrop: piece %d has an unknown type '%s'"), Index, *Type);
		}

		// -----------------------------------------------------------------------------------------
		// Horizon

		void BuildHorizon(const FBackdropHorizon& Hz, int32 Index)
		{
			FRandomStream R(Bd.Seed * 7919 + Hz.Seed * 49979687 + Index * 17 + 3);
			const FVector2D C = Hz.bHasCentre ? Hz.Centre : Def.Focus;
			const FString Style = Hz.Style.ToString();
			const FBdPalette& Pal = TotalledBackdropLook::Palette(Hz.Palette);
			static const TArray<FColor> NoWalls;
			const double Arc0 = Hz.Arc.X;
			const double Arc1 = Hz.Arc.Y > Hz.Arc.X ? Hz.Arc.Y : Hz.Arc.X + 360.0;
			const uint8 GroundId = TotalledBackdropLook::SurfaceId(Style == TEXT("sea") && Hz.Ground.IsNone() ? FName(TEXT("water")) : Hz.Ground);
			if (GroundId != 0)
			{
				HorizonGround(C, Arc0, Arc1, (Hz.Radius + Hz.Depth) * 2.5, GroundId);
			}
			const int32 Count = Style == TEXT("sea") ? FMath::Min(Hz.Count, 12) : Hz.Count;
			for (int32 i = 0; i < Count; ++i)
			{
				const double Ang = Arc0 + (Arc1 - Arc0) * ((i + R.FRandRange(0.1f, 0.9f)) / Count);
				const double Rad = FMath::DegreesToRadians(Ang);
				const double Dist = Hz.Radius + R.FRand() * Hz.Depth;
				const FVector2D P = C + FVector2D(FMath::Cos(Rad), FMath::Sin(Rad)) * Dist;
				if (Mask.IndexAt(P) != INDEX_NONE && !SpotFree(P, 1500.0, MBuild | MTaken))
				{
					continue;
				}
				const int32 Sector = Index * 64 + FMath::FloorToInt32(FMath::Fmod(Ang - Arc0, 360.0) / 90.0);
				FBdOutCluster& Cl = ClusterFor(P, BHorizon, Sector);
				// Faces turned towards the middle of the level.
				const double Face = Ang + 90.0;
				FBdSpec S;
				S.Detail = 2;
				S.Look = TotalledBackdropLook::Pick(Pal, NoWalls, R);
				S.Z0 = -30.0;
				const FBdFrame F(P, BaseZ, Face);
				if (Style == TEXT("skyline"))
				{
					S.HU = R.FRandRange(1500.0f, 4000.0f);
					S.HV = R.FRandRange(1500.0f, 3500.0f);
					// Taller towards the middle of the arc, like a city centre.
					const double Mid = 1.0 - FMath::Abs(((Ang - Arc0) / FMath::Max(Arc1 - Arc0, 1.0)) * 2.0 - 1.0);
					S.Height = FMath::Lerp(Hz.Height.X, Hz.Height.Y, FMath::Clamp(R.FRand() * 0.7 + Mid * 0.4, 0.0, 1.0));
					SkylineBlock(Cl.Mesh, F, S, R);
				}
				else if (Style == TEXT("town"))
				{
					if (R.FRand() < 0.06f)
					{
						S.HU = 1600.0;
						S.HV = 600.0;
						S.Height = R.FRandRange(3500.0f, 5000.0f);
						S.Look = TotalledBackdropLook::Pick(TotalledBackdropLook::Palette(TEXT("stone")), NoWalls, R);
						Church(Cl.Mesh, F, S, R);
					}
					else
					{
						S.HU = R.FRandRange(1200.0f, 3500.0f);
						S.HV = R.FRandRange(450.0f, 700.0f);
						Terrace(Cl.Mesh, F, S, R, R.RandRange(2, 3) + (Hz.Height.Y > 1500.0 ? 1 : 0), 600.0, false, Pal, NoWalls);
					}
				}
				else if (Style == TEXT("trees"))
				{
					Tree(Cl.Mesh, FBdFrame(P, BaseZ, R.FRandRange(0.0f, 90.0f)), RandIn(R, Hz.Height), R, R.FRand() < 0.3f);
				}
				else if (Style == TEXT("hills"))
				{
					Hill(Cl.Mesh, F, R.FRandRange(8000.0f, 20000.0f), R.FRandRange(5000.0f, 12000.0f), RandIn(R, Hz.Height), R);
				}
				else if (Style == TEXT("sea"))
				{
					Ship(Cl.Mesh, FBdFrame(P, 0.0, Face + R.FRandRange(-30.0f, 30.0f)), R.FRandRange(6000.0f, 14000.0f), R, nullptr);
				}
				++Pieces;
			}
		}

		/**
		 * Ground over everything outside the level's own ground within an arc, out to a radius: the sea, or a town's
		 * paving. Its inner edge follows the edge of the level's ground exactly, so the two never overlap.
		 */
		void HorizonGround(const FVector2D& C, double Arc0, double Arc1, double Far, uint8 Id)
		{
			const FVector2D Hh = GroundHalf;
			auto Inner = [&](double AngDeg)
			{
				const double A = FMath::DegreesToRadians(AngDeg);
				const FVector2D D(FMath::Cos(A), FMath::Sin(A));
				double T = 1.0e12;
				if (D.X > 1.0e-9) { T = FMath::Min(T, (Hh.X - C.X) / D.X); }
				if (D.X < -1.0e-9) { T = FMath::Min(T, (-Hh.X - C.X) / D.X); }
				if (D.Y > 1.0e-9) { T = FMath::Min(T, (Hh.Y - C.Y) / D.Y); }
				if (D.Y < -1.0e-9) { T = FMath::Min(T, (-Hh.Y - C.Y) / D.Y); }
				return C + D * T;
			};
			// Sample angles, plus the corners of the ground so each inner edge lies along one side of it.
			TArray<double> Angles;
			for (double A = Arc0; A < Arc1; A += 4.0)
			{
				Angles.Add(A);
			}
			Angles.Add(Arc1);
			const FVector2D Corners[4] = { FVector2D(Hh.X, Hh.Y), FVector2D(-Hh.X, Hh.Y), FVector2D(-Hh.X, -Hh.Y), FVector2D(Hh.X, -Hh.Y) };
			for (const FVector2D& K : Corners)
			{
				double A = FMath::RadiansToDegrees(FMath::Atan2(K.Y - C.Y, K.X - C.X));
				while (A < Arc0) { A += 360.0; }
				while (A >= Arc0 + 360.0) { A -= 360.0; }
				if (A > Arc0 && A < Arc1)
				{
					Angles.Add(A);
				}
			}
			Angles.Sort();
			const FColor Col = TotalledBackdropLook::SurfaceColor(Id);
			const FVector2f RM = TotalledBackdropLook::SurfaceFinish(Id);
			const double Z = BaseZ + 1.0;
			for (int32 i = 0; i + 1 < Angles.Num(); ++i)
			{
				const double A0 = Angles[i];
				const double A1 = Angles[i + 1];
				if (A1 - A0 < 1.0e-4)
				{
					continue;
				}
				const FVector2D I0 = Inner(A0);
				const FVector2D I1 = Inner(A1);
				const FVector2D O0 = C + FVector2D(FMath::Cos(FMath::DegreesToRadians(A0)), FMath::Sin(FMath::DegreesToRadians(A0))) * Far;
				const FVector2D O1 = C + FVector2D(FMath::Cos(FMath::DegreesToRadians(A1)), FMath::Sin(FMath::DegreesToRadians(A1))) * Far;
				const int32 Sector = 100000 + FMath::FloorToInt32(A0 / 90.0);
				FBdOutCluster& Cl = ClusterFor((I0 + O1) * 0.5, BHorizon, Sector);
				Cl.Mesh.Quad(FVector3d(I0.X, I0.Y, Z), FVector3d(I1.X, I1.Y, Z), FVector3d(O1.X, O1.Y, Z), FVector3d(O0.X, O0.Y, Z), FVector3f::UpVector, Col, RM);
				if (BaseZ > 1.0)
				{
					// The level's raised apron steps up at the edge of its ground; face that step in the same colour.
					// Just inside the edge, so it covers the ground's own step face rather than fighting it.
					const FVector2D In = (C - (I0 + I1) * 0.5).GetSafeNormal();
					const FVector2D S0 = I0 + In * 3.0;
					const FVector2D S1 = I1 + In * 3.0;
					Cl.Mesh.Quad(FVector3d(S0.X, S0.Y, -5.0), FVector3d(S1.X, S1.Y, -5.0), FVector3d(S1.X, S1.Y, Z), FVector3d(S0.X, S0.Y, Z),
						FVector3f((float)In.X, (float)In.Y, 0.0f), Col, RM);
				}
			}
		}
	};
}

// -------------------------------------------------------------------------------------------------
// Actor

ATotalledBackdrop::ATotalledBackdrop()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Tags.Add(TEXT("Backdrop"));
}

bool ATotalledBackdrop::FViewBox::Segment(const FVector& A, const FVector& B, double Margin, double& OutEnter) const
{
	// In the box's own frame, where it is square to the axes.
	const FVector Da = A - Centre;
	const FVector LocalA(Da.X * Cos + Da.Y * Sin, -Da.X * Sin + Da.Y * Cos, Da.Z);
	const FVector Db = B - A;
	const FVector Along(Db.X * Cos + Db.Y * Sin, -Db.X * Sin + Db.Y * Cos, Db.Z);
	const double Length = Along.Size();
	if (Length < 1.0)
	{
		return false;
	}
	const FVector H = Half + FVector(Margin);
	double T0 = 0.0;
	double T1 = 1.0;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const double Start = LocalA[Axis];
		const double Step = Along[Axis];
		if (FMath::Abs(Step) < 1.0e-6)
		{
			if (FMath::Abs(Start) > H[Axis])
			{
				return false;
			}
			continue;
		}
		double Near = (-H[Axis] - Start) / Step;
		double Far = (H[Axis] - Start) / Step;
		if (Near > Far)
		{
			Swap(Near, Far);
		}
		T0 = FMath::Max(T0, Near);
		T1 = FMath::Min(T1, Far);
		if (T0 > T1)
		{
			return false;
		}
	}
	OutEnter = T0 * Length;
	return true;
}

bool ATotalledBackdrop::FViewBox::Holds(const FVector& P, double Margin) const
{
	const FVector D = P - Centre;
	const FVector L(D.X * Cos + D.Y * Sin, -D.X * Sin + D.Y * Cos, D.Z);
	return FMath::Abs(L.X) <= Half.X + Margin && FMath::Abs(L.Y) <= Half.Y + Margin && FMath::Abs(L.Z) <= Half.Z + Margin;
}

void ATotalledBackdrop::Build(const ATotalledLevel* Level)
{
	if (!Level || !Level->GetDef().Backdrop.bEnabled)
	{
		return;
	}
	// -TotalledNoBackdrop: leave it out (for before/after comparisons).
	if (FParse::Param(FCommandLine::Get(), TEXT("TotalledNoBackdrop")))
	{
		UE_LOG(LogTotalled, Display, TEXT("Backdrop %s: left out (-TotalledNoBackdrop)"), *Level->GetDef().Id);
		return;
	}
	const double Start = FPlatformTime::Seconds();
	FBdBuilder B(*Level);
	B.Run();
	const double Generated = FPlatformTime::Seconds();

	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	int32 Tris = 0;
	int32 CollisionBoxes = 0;
	int32 Fading = 0;
	int32 BandTris[5] = { 0, 0, 0, 0, 0 };
	int32 BandComps[5] = { 0, 0, 0, 0, 0 };
	for (FBdOutCluster& Out : B.Clusters)
	{
		if (Out.Mesh.NumTris() == 0)
		{
			continue;
		}
		UDynamicMeshComponent* Comp = NewObject<UDynamicMeshComponent>(this);
		Comp->SetupAttachment(GetRootComponent());
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetWorldLocation(FVector(Out.Mesh.Offset));
		Comp->bDeferCollisionUpdates = true;
		Comp->bEnableComplexCollision = false;
		Comp->CollisionType = ECollisionTraceFlag::CTF_UseSimpleAsComplex;
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCanEverAffectNavigation(false);
		Comp->RegisterComponent();
		Comp->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
		Comp->SetVertexColorSpaceTransformMode(EDynamicMeshVertexColorTransformMode::NoTransform);
		Comp->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
		Comp->SetEnableRaytracing(false);
		Comp->SetCastShadow(Out.bShadow);
		FDynamicMesh3 Mesh;
		VoxelMesher::ToDynamicMesh(Out.Mesh.Data, Mesh);
		Tris += Out.Mesh.NumTris();
		BandTris[FMath::Clamp(Out.Band, 0, 4)] += Out.Mesh.NumTris();
		BandComps[FMath::Clamp(Out.Band, 0, 4)] += 1;
		Comp->SetMesh(MoveTemp(Mesh));
		if (Lib)
		{
			SolidMaterial = Lib->GetVoxelMaterial();
			FadeMaterial = Lib->GetFadeMaterial();
			Comp->SetMaterial(0, SolidMaterial);
		}

		FKAggregateGeom Geom;
		for (const FBdOutBox& Bx : Out.Boxes)
		{
			if (!Bx.bCollide)
			{
				continue;
			}
			FKBoxElem Elem;
			Elem.Center = Bx.Centre - Out.Mesh.Offset;
			Elem.Rotation = FRotator(0.0f, (float)Bx.Yaw, 0.0f);
			Elem.X = (float)(Bx.Half.X * 2.0);
			Elem.Y = (float)(Bx.Half.Y * 2.0);
			Elem.Z = (float)(Bx.Half.Z * 2.0);
			Geom.BoxElems.Add(Elem);
		}
		CollisionBoxes += Geom.BoxElems.Num();
		if (Geom.BoxElems.Num() > 0)
		{
			// Solid to wrecks and debris like the voxel buildings (blocks everything, ignored by the camera), but a static
			// world object, so the traffic's look-ahead and spawn checks (which only look for physics bodies) never see it.
			Comp->SetCollisionObjectType(ECC_WorldStatic);
			Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Comp->SetCollisionResponseToAllChannels(ECR_Block);
			Comp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			Comp->SetSimpleCollisionShapes(Geom, true);
		}
		else
		{
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Comp->SetMobility(EComponentMobility::Static);
		Components.Add(Comp);

		FCluster& C = Clusters.AddDefaulted_GetRef();
		C.Comp = Comp;
		C.bFade = Out.bFade && Out.Boxes.Num() > 0;
		Fading += C.bFade ? 1 : 0;
		for (const FBdOutBox& Bx : Out.Boxes)
		{
			FViewBox V;
			V.Centre = Bx.Centre;
			V.Half = Bx.Half;
			V.Cos = FMath::Cos(FMath::DegreesToRadians(Bx.Yaw));
			V.Sin = FMath::Sin(FMath::DegreesToRadians(Bx.Yaw));
			C.Boxes.Add(V);
			const double Ex = FMath::Abs(V.Cos) * V.Half.X + FMath::Abs(V.Sin) * V.Half.Y;
			const double Ey = FMath::Abs(V.Sin) * V.Half.X + FMath::Abs(V.Cos) * V.Half.Y;
			C.Bounds += FBox(V.Centre - FVector(Ex, Ey, V.Half.Z), V.Centre + FVector(Ex, Ey, V.Half.Z));
		}
	}
	NumPieces = B.Pieces;
	const double End = FPlatformTime::Seconds();
	UE_LOG(LogTotalled, Display, TEXT("Backdrop %s: %d pieces, %d components (%d fade), %d triangles, %d collision boxes, %d map cells, built in %.1f ms (%.1f generating)"),
		*Level->GetDef().Id, NumPieces, Components.Num(), Fading, Tris, CollisionBoxes, B.MaskCells, (End - Start) * 1000.0, (Generated - Start) * 1000.0);
	UE_LOG(LogTotalled, Log, TEXT("Backdrop %s by band (triangles/components): near %d/%d, mid %d/%d, far %d/%d, ground %d/%d, horizon %d/%d"),
		*Level->GetDef().Id, BandTris[0], BandComps[0], BandTris[1], BandComps[1], BandTris[2], BandComps[2], BandTris[3], BandComps[3], BandTris[4], BandComps[4]);
}

void ATotalledBackdrop::UpdateFade(const FVector& Eye, TArrayView<const FVector> Targets, const FVector& DepthDir, double SubjectDepth, const FVector& Subject, float Dt)
{
	if (Clusters.Num() == 0)
	{
		return;
	}
	TArray<bool, TInlineAllocator<128>> Hit;
	Hit.Init(false, Clusters.Num());
	for (const FVector& Target : Targets)
	{
		// The same sight lines as the voxel buildings: stop short of the target so a wall right behind it stays solid.
		const FVector ToTarget = Target - Eye;
		const double Len = ToTarget.Size();
		if (Len < 300.0)
		{
			continue;
		}
		const FVector End = Eye + ToTarget * ((Len - 250.0) / Len);
		const FVector Dir = ToTarget / Len;
		for (int32 c = 0; c < Clusters.Num(); ++c)
		{
			const FCluster& C = Clusters[c];
			if (!C.bFade || Hit[c] || !FMath::LineBoxIntersection(C.Bounds.ExpandBy(40.0), Eye, End, End - Eye))
			{
				continue;
			}
			for (const FViewBox& Box : C.Boxes)
			{
				double Enter = 0.0;
				if (!Box.Segment(Eye, End, 40.0, Enter))
				{
					continue;
				}
				// On the camera's side of the subject, and not the piece the subject is in.
				const double Depth = ((Dir * Enter) | DepthDir);
				if (Depth < SubjectDepth - 250.0 && !Box.Holds(Subject, 0.0))
				{
					Hit[c] = true;
					break;
				}
			}
		}
	}
	FString Set;
	static const bool bFadeLog = FParse::Param(FCommandLine::Get(), TEXT("TotalledFadeLog"));
	for (int32 c = 0; c < Clusters.Num(); ++c)
	{
		FCluster& C = Clusters[c];
		if (!C.bFade)
		{
			continue;
		}
		// As AVoxelStructure::UpdateFade: hold a moment after the line clears so a grazing sight line does not flicker.
		float Target = Hit[c] ? 0.86f : 0.0f;
		if (Target > 0.0f)
		{
			C.FadeHold = 0.35f;
			C.FadeHeld = Target;
		}
		else if (C.FadeHold > 0.0f)
		{
			C.FadeHold -= Dt;
			Target = C.FadeHeld;
		}
		C.Fade = FMath::FInterpConstantTo(C.Fade, Target, Dt, 3.5f);
		if (FMath::Abs(C.Fade - C.FadeApplied) > 0.01f || (C.Fade != C.FadeApplied && (C.Fade == 0.0f || C.Fade == Target)))
		{
			C.FadeApplied = C.Fade;
			if (C.Comp)
			{
				C.Comp->SetCustomPrimitiveDataFloat(0, C.Fade);
				const bool bWantFade = C.Fade > 0.0f;
				if (bWantFade != C.bFadeMaterial && SolidMaterial && FadeMaterial)
				{
					C.bFadeMaterial = bWantFade;
					C.Comp->SetMaterial(0, bWantFade ? FadeMaterial.Get() : SolidMaterial.Get());
				}
			}
		}
		if (bFadeLog && Hit[c])
		{
			Set += FString::Printf(TEXT(" %d"), c);
		}
	}
	if (bFadeLog && Set != LastFadeLog)
	{
		LastFadeLog = Set;
		UE_LOG(LogTotalled, Display, TEXT("FADE backdrop see-through:%s"), Set.IsEmpty() ? TEXT(" none") : *Set);
	}
}

bool ATotalledBackdrop::LineBlocked(const FVector& A, const FVector& B) const
{
	for (const FCluster& C : Clusters)
	{
		if (C.Boxes.Num() == 0 || !FMath::LineBoxIntersection(C.Bounds, A, B, B - A))
		{
			continue;
		}
		for (const FViewBox& Box : C.Boxes)
		{
			double Enter = 0.0;
			if (Box.Half.Z > 200.0 && Box.Segment(A, B, 0.0, Enter))
			{
				return true;
			}
		}
	}
	return false;
}

bool ATotalledBackdrop::IsInside(const FVector& P, double Margin) const
{
	for (const FCluster& C : Clusters)
	{
		if (C.Boxes.Num() == 0 || !C.Bounds.ExpandBy(Margin).IsInside(P))
		{
			continue;
		}
		for (const FViewBox& Box : C.Boxes)
		{
			if (Box.Half.Z > 200.0 && Box.Holds(P, Margin))
			{
				return true;
			}
		}
	}
	return false;
}
