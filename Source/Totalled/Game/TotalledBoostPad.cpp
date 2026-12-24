#include "Game/TotalledBoostPad.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledGround.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelTypes.h"
#include "Totalled.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/World.h"

namespace
{
	const float CmsToMph = 0.0223694f;
	/** Seconds before the same pad can kick the car again (a second pass, or a retry after the level has reset). */
	const float RehitSeconds = 3.0f;
	const float ChasePerSecond = 9.0f;

	/** Appends flat quads to a mesh. Corners are in world cm; all share one height. */
	struct FPaintQuads
	{
		FVoxMeshData Data;

		void Add(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D, float Z, const FColor& Colour, uint8 Emissive, float Rough = 0.8f)
		{
			// Same winding rule as the voxel mesher for an upward face: corners must run +X, then +Y.
			FVector2D P[4] = { A, B, C, D };
			const FVector2D E1 = P[1] - P[0];
			const FVector2D E2 = P[2] - P[1];
			if (E1.X * E2.Y - E1.Y * E2.X < 0.0)
			{
				Swap(P[1], P[3]);
			}
			const int32 Base = Data.Positions.Num();
			for (int32 i = 0; i < 4; ++i)
			{
				Data.Positions.Add(FVector3f((float)P[i].X, (float)P[i].Y, Z));
				Data.Normals.Add(FVector3f(0.0f, 0.0f, 1.0f));
				Data.Colors.Add(FColor(Colour.R, Colour.G, Colour.B, Emissive));
				Data.UVs.Add(FVector2f(Rough, 0.0f));
			}
			Data.Indices.Add(Base + 0);
			Data.Indices.Add(Base + 2);
			Data.Indices.Add(Base + 1);
			Data.Indices.Add(Base + 0);
			Data.Indices.Add(Base + 3);
			Data.Indices.Add(Base + 2);
		}
	};
}

ATotalledBoostPads::ATotalledBoostPads()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ATotalledBoostPads::Build(ATotalledLevel* InLevel)
{
	Level = InLevel;
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!InLevel || !Lib)
	{
		return;
	}
	const FLevelDef& Def = InLevel->GetDef();
	ATotalledGround* Ground = InLevel->GetGround();

	auto Finish = [this, Lib](FPaintQuads& Quads) -> UDynamicMeshComponent*
	{
		UDynamicMeshComponent* Comp = NewObject<UDynamicMeshComponent>(this);
		UE::Geometry::FDynamicMesh3 Mesh;
		VoxelMesher::ToDynamicMesh(Quads.Data, Mesh);
		Comp->bDeferCollisionUpdates = true;
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
		Comp->SetVertexColorSpaceTransformMode(EDynamicMeshVertexColorTransformMode::NoTransform);
		Comp->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
		Comp->SetEnableRaytracing(false);
		Comp->SetCastShadow(false);
		Comp->SetMesh(MoveTemp(Mesh));
		Comp->SetMaterial(0, Lib->GetVoxelMaterial());
		Comp->SetupAttachment(GetRootComponent());
		Comp->RegisterComponent();
		Comps.Add(Comp);
		return Comp;
	};

	for (const FLevelBoostPad& Def0 : Def.BoostPads)
	{
		FPad Pad;
		Pad.Def = Def0;
		const float Rad = FMath::DegreesToRadians(Def0.Yaw);
		Pad.Fwd = FVector2D(FMath::Cos(Rad), FMath::Sin(Rad));
		Pad.Right = FVector2D(-Pad.Fwd.Y, Pad.Fwd.X);
		Pad.Z = Ground ? Ground->GetHeightAt(Def0.Pos) : 0.0f;

		const float L = Def0.Length;
		const float HalfW = Def0.Width * 0.5f;
		// Local frame: F along travel from the pad's centre, R to the right.
		auto W = [&](float F, float R) { return Def0.Pos + Pad.Fwd * F + Pad.Right * R; };

		// Chevrons: five on a 14 m pad. Each is a V pointing the way of travel.
		const int32 Count = FMath::Max(3, FMath::RoundToInt(L / 280.0f));
		const float Pitch = L / (float)Count;
		const float Thick = Pitch * 0.40f;
		const float ArmW = HalfW - 38.0f;
		const float Drop = ArmW * 0.78f;

		const FColor Dark(18, 20, 32);
		const FColor Paint(255, 196, 24);
		const FColor Lit(255, 250, 190);
		const float ZUnder = Pad.Z + 1.2f;
		const float ZPaint = Pad.Z + 2.2f;
		const float ZLit = Pad.Z + 3.2f;

		FPaintQuads Base;
		// A dark panel so the paint reads on any surface, with a bright edge line down each side.
		Base.Add(W(-L * 0.5f, -HalfW), W(L * 0.5f, -HalfW), W(L * 0.5f, HalfW), W(-L * 0.5f, HalfW), ZUnder, Dark, 0, 0.9f);
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const float Outer = Side * (HalfW - 6.0f);
			const float Inner = Side * (HalfW - 30.0f);
			Base.Add(W(-L * 0.5f, Outer), W(L * 0.5f, Outer), W(L * 0.5f, Inner), W(-L * 0.5f, Inner), ZPaint, Paint, 70, 0.7f);
		}
		FPaintQuads Chase[3];
		for (int32 i = 0; i < Count; ++i)
		{
			// Tip of chevron i, rear to front.
			const float Tip = -L * 0.5f + Pitch * (i + 0.5f) + Thick * 0.5f;
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const float R = Side * ArmW;
				const FVector2D A = W(Tip, 0.0f);
				const FVector2D B = W(Tip - Drop, R);
				const FVector2D C = W(Tip - Drop - Thick, R);
				const FVector2D D = W(Tip - Thick, 0.0f);
				Base.Add(A, B, C, D, ZPaint, Paint, 90, 0.7f);
				Chase[i % 3].Add(A, B, C, D, ZLit, Lit, 255, 0.5f);
			}
		}
		Finish(Base);
		for (int32 k = 0; k < 3; ++k)
		{
			Pad.Lit[k] = Finish(Chase[k]);
		}
		Pads.Add(Pad);
	}
	UE_LOG(LogTotalled, Display, TEXT("BoostPads: %d pads built for level %s"), Pads.Num(), *Def.Id);
}

void ATotalledBoostPads::ResetAttempt()
{
	for (FPad& Pad : Pads)
	{
		Pad.LastHitTime = -100.0f;
	}
	bHavePrev = false;
}

bool ATotalledBoostPads::Crosses(const FPad& Pad, const FVector& From, const FVector& To) const
{
	if (FMath::Abs(From.Z - Pad.Z) > 260.0 && FMath::Abs(To.Z - Pad.Z) > 260.0)
	{
		return false;
	}
	// Clip the move against the pad rectangle in its own frame (Liang-Barsky). A little slack at the sides.
	auto Local = [&](const FVector& P)
	{
		const FVector2D D = FVector2D(P.X, P.Y) - Pad.Def.Pos;
		return FVector2D(FVector2D::DotProduct(D, Pad.Fwd), FVector2D::DotProduct(D, Pad.Right));
	};
	const FVector2D A = Local(From);
	const FVector2D B = Local(To);
	const FVector2D Half(Pad.Def.Length * 0.5f, Pad.Def.Width * 0.5f + 20.0f);
	double T0 = 0.0;
	double T1 = 1.0;
	const FVector2D D = B - A;
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const double P = Axis == 0 ? D.X : D.Y;
		const double Lo = (Axis == 0 ? -Half.X : -Half.Y) - (Axis == 0 ? A.X : A.Y);
		const double Hi = (Axis == 0 ? Half.X : Half.Y) - (Axis == 0 ? A.X : A.Y);
		if (FMath::Abs(P) < 1.0e-6)
		{
			if (Lo > 0.0 || Hi < 0.0)
			{
				return false;
			}
			continue;
		}
		double Ta = Lo / P;
		double Tb = Hi / P;
		if (Ta > Tb)
		{
			Swap(Ta, Tb);
		}
		T0 = FMath::Max(T0, Ta);
		T1 = FMath::Min(T1, Tb);
		if (T0 > T1)
		{
			return false;
		}
	}
	return true;
}

void ATotalledBoostPads::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	ATotalledLevel* L = Level.Get();
	if (!World || !L || Pads.Num() == 0)
	{
		return;
	}

	// The chase of lit chevrons runs along each pad in the way of travel, in real time.
	const int32 Step = FMath::FloorToInt32((float)World->GetRealTimeSeconds() * ChasePerSecond);
	if (Step != LastStep)
	{
		LastStep = Step;
		// The lit layer shifts forward one step at a time: layer (Step mod 3) is on, the others are off.
		for (FPad& Pad : Pads)
		{
			for (int32 k = 0; k < 3; ++k)
			{
				if (UDynamicMeshComponent* C = Pad.Lit[k].Get())
				{
					C->SetVisibility(k == (Step % 3));
				}
			}
		}
	}

	AVoxelVehicle* Player = L->GetPlayer();
	if (!Player || Player->GetMode() != EVehicleMode::Driven || !Player->Body)
	{
		bHavePrev = false;
		return;
	}
	const FVector Pos = Player->Body->Bounds.Origin;
	if (bHavePrev && FVector::DistSquared(PrevPos, Pos) < FMath::Square(2500.0))
	{
		const float Now = L->GetLevelTime();
		for (int32 i = 0; i < Pads.Num(); ++i)
		{
			FPad& Pad = Pads[i];
			const bool bCool = Now < Pad.LastHitTime || Now - Pad.LastHitTime > RehitSeconds;
			if (bCool && Crosses(Pad, PrevPos, Pos))
			{
				Pad.LastHitTime = Now;
				const float Before = Player->GetForwardSpeed();
				Player->ApplyBoostPad();
				const float After = Player->GetForwardSpeed();
				UE_LOG(LogTotalled, Display, TEXT("BOOSTPAD %d crossed at level_t=%.2f: %.0f mph -> %.0f mph (%s)"),
					i, Now, Before * CmsToMph, After * CmsToMph, *Player->GetModelName().ToString());
				OnHit.Broadcast(i, Before * CmsToMph, After * CmsToMph);
			}
		}
	}
	PrevPos = Pos;
	bHavePrev = true;
}
