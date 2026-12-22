#include "Game/TotalledRamp.h"
#include "Game/LevelDef.h"
#include "Game/TotalledAudio.h"
#include "Game/TotalledBonusHud.h"
#include "Game/VoxelVehicle.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelModel.h"
#include "Voxel/VoxelTypes.h"
#include "Totalled.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

using namespace UE::Geometry;

namespace
{
	/** How far the wedge reaches below the road so no gap shows at the toe or the sides, cm. */
	const float RampSink = 30.0f;

	/** Add a flat quad. The corners may run either way round: they are put in order for the outward normal. */
	void AddRampQuad(FDynamicMesh3& Mesh, FVector3d P0, FVector3d P1, FVector3d P2, FVector3d P3, const FVector3d& Outward)
	{
		if (FVector3d::DotProduct(FVector3d::CrossProduct(P1 - P0, P2 - P0), Outward) < 0.0)
		{
			Swap(P1, P3);
		}
		FDynamicMeshNormalOverlay* Normals = Mesh.Attributes()->PrimaryNormals();
		const FVector3f N = (FVector3f)Outward.GetSafeNormal();
		const int32 V0 = Mesh.AppendVertex(P0);
		const int32 V1 = Mesh.AppendVertex(P1);
		const int32 V2 = Mesh.AppendVertex(P2);
		const int32 V3 = Mesh.AppendVertex(P3);
		const int32 N0 = Normals->AppendElement(N);
		const int32 N1 = Normals->AppendElement(N);
		const int32 N2 = Normals->AppendElement(N);
		const int32 N3 = Normals->AppendElement(N);
		// Unreal front faces wind the opposite way to the right-hand rule (as in TotalledGround.cpp).
		int32 Tid = Mesh.AppendTriangle(V0, V2, V1);
		if (Tid >= 0)
		{
			Normals->SetTriangle(Tid, FIndex3i(N0, N2, N1));
		}
		Tid = Mesh.AppendTriangle(V0, V3, V2);
		if (Tid >= 0)
		{
			Normals->SetTriangle(Tid, FIndex3i(N0, N3, N2));
		}
	}

	FString RampMoney(int64 Value)
	{
		const FString Digits = FString::Printf(TEXT("%lld"), FMath::Abs(Value));
		FString Grouped;
		for (int32 Index = 0; Index < Digits.Len(); ++Index)
		{
			if (Index > 0 && (Digits.Len() - Index) % 3 == 0)
			{
				Grouped.AppendChar(TEXT(','));
			}
			Grouped.AppendChar(Digits[Index]);
		}
		return FString::Printf(TEXT("+\u00A3%s"), *Grouped);
	}
}

ATotalledRamp::ATotalledRamp()
{
	PrimaryActorTick.bCanEverTick = false;
	Collision = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->SetMobility(EComponentMobility::Static);
	Collision->SetCollisionObjectType(ECC_WorldStatic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	// The chase camera must not snap in front of the car when the ramp passes behind it.
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetGenerateOverlapEvents(false);
	Collision->bEnableComplexCollision = true;
	Collision->CollisionType = ECollisionTraceFlag::CTF_UseComplexAsSimple;
	Collision->bDeferCollisionUpdates = true;
	Collision->SetCastShadow(false);
	Collision->SetVisibility(false);
	Collision->SetHiddenInGame(true);
	Tags.Add(TEXT("Ground"));
	Tags.Add(TEXT("Ramp"));
}

float ATotalledRamp::ProfileZ(float Along, float Length, float Height, float Toe)
{
	const float TanA = Height / FMath::Max(Length - Toe * 0.5f, 1.0f);
	if (Along <= 0.0f)
	{
		return 0.0f;
	}
	if (Along < Toe)
	{
		return TanA * Along * Along / (2.0f * Toe);
	}
	return FMath::Min(Height, TanA * (Along - Toe * 0.5f));
}

FTransform ATotalledRamp::GetSpawnTransform(const FLevelRamp& Def, float GroundZ)
{
	return FTransform(FRotator(0.0f, Def.Yaw, 0.0f), FVector(Def.Pos.X, Def.Pos.Y, GroundZ));
}

void ATotalledRamp::InitRamp(const FLevelRamp& Def)
{
	// The wedge, in the actor's frame: +X up the ramp from the toe, centred across Y, the road at Z = 0.
	TArray<FVector2d> Prof;
	const int32 ToeSteps = 12;
	for (int32 i = 0; i <= ToeSteps; ++i)
	{
		const float X = Def.Toe * (float)i / (float)ToeSteps;
		Prof.Add(FVector2d(X, ProfileZ(X, Def.Length, Def.Height, Def.Toe)));
	}
	Prof.Add(FVector2d(Def.Length, Def.Height));
	if (Def.Back > 1.0f)
	{
		Prof.Add(FVector2d(Def.Length + Def.Back, 0.0));
	}
	const double HalfW = Def.Width * 0.5;
	const double Bottom = -RampSink;

	FDynamicMesh3 Geo;
	Geo.EnableAttributes();
	for (int32 i = 0; i + 1 < Prof.Num(); ++i)
	{
		const FVector2d A = Prof[i];
		const FVector2d B = Prof[i + 1];
		const FVector3d Slope(B.X - A.X, 0.0, B.Y - A.Y);
		const FVector3d Up = FVector3d::CrossProduct(FVector3d(0.0, -1.0, 0.0), Slope);
		// Top of the ramp.
		AddRampQuad(Geo, FVector3d(A.X, -HalfW, A.Y), FVector3d(B.X, -HalfW, B.Y), FVector3d(B.X, HalfW, B.Y), FVector3d(A.X, HalfW, A.Y),
			Up.Z >= 0.0 ? Up : -Up);
		// Both sides.
		AddRampQuad(Geo, FVector3d(A.X, -HalfW, Bottom), FVector3d(B.X, -HalfW, Bottom), FVector3d(B.X, -HalfW, B.Y), FVector3d(A.X, -HalfW, A.Y),
			FVector3d(0.0, -1.0, 0.0));
		AddRampQuad(Geo, FVector3d(A.X, HalfW, Bottom), FVector3d(B.X, HalfW, Bottom), FVector3d(B.X, HalfW, B.Y), FVector3d(A.X, HalfW, A.Y),
			FVector3d(0.0, 1.0, 0.0));
	}
	const FVector2d First = Prof[0];
	const FVector2d Last = Prof.Last();
	// The toe face below the road, the back (a sheer drop at the lip, or the foot of the back slope) and the bottom.
	AddRampQuad(Geo, FVector3d(First.X, -HalfW, Bottom), FVector3d(First.X, HalfW, Bottom), FVector3d(First.X, HalfW, First.Y), FVector3d(First.X, -HalfW, First.Y),
		FVector3d(-1.0, 0.0, 0.0));
	AddRampQuad(Geo, FVector3d(Last.X, -HalfW, Bottom), FVector3d(Last.X, HalfW, Bottom), FVector3d(Last.X, HalfW, FMath::Max(Last.Y, 0.0)), FVector3d(Last.X, -HalfW, FMath::Max(Last.Y, 0.0)),
		FVector3d(1.0, 0.0, 0.0));
	AddRampQuad(Geo, FVector3d(First.X, -HalfW, Bottom), FVector3d(Last.X, -HalfW, Bottom), FVector3d(Last.X, HalfW, Bottom), FVector3d(First.X, HalfW, Bottom),
		FVector3d(0.0, 0.0, -1.0));

	Collision->SetMobility(EComponentMobility::Movable);
	Collision->SetMesh(MoveTemp(Geo));
	Collision->UpdateCollision(false);
	Collision->SetMobility(EComponentMobility::Static);

	// Dressing: the voxel model with its rear on the toe, centred across the ramp, standing on the road.
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	TSharedPtr<const FVoxelModel> Model = (Lib && !Def.Model.IsNone()) ? Lib->FindModel(Def.Model) : nullptr;
	if (!Model.IsValid())
	{
		if (!Def.Model.IsNone())
		{
			UE_LOG(LogTotalled, Warning, TEXT("Missing ramp model %s"), *Def.Model.ToString());
		}
		return;
	}
	Visual = NewObject<UDynamicMeshComponent>(this, TEXT("Visual"));
	Visual->SetupAttachment(Collision);
	Visual->SetMobility(EComponentMobility::Movable);
	Visual->RegisterComponent();
	VoxelMesher::SetupVisual(Visual, *Model, nullptr, Lib->GetVoxelMaterial());
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector Size = FVector(Model->Grid.Dim) * Vox::Size;
	Visual->SetRelativeLocation(FVector(Size.X * 0.5, 0.0, Size.Z * 0.5));
}

// -------------------------------------------------------------------------------------------------
// Jump call-outs

int32 FTotalledRampJumps::JumpBonus(float DistanceM, float AirSeconds)
{
	if (DistanceM < 10.0f || AirSeconds < 0.4f)
	{
		return 0;
	}
	const double Raw = DistanceM * 400.0 + AirSeconds * 10000.0;
	return (int32)(FMath::RoundToDouble(Raw / 100.0) * 100.0);
}

void FTotalledRampJumps::Reset(const UObject* InWorldContext, const TSharedPtr<FTotalledHudState>& InHud, const FString& InLevelId,
	FName InVehicleId, const AVoxelVehicle* Player)
{
	WorldContext = InWorldContext;
	Hud = InHud;
	LevelId = InLevelId;
	VehicleId = InVehicleId;
	Seen = Player;
	SeenTakeoffs = Player ? Player->GetRampTakeoffs() : 0;
	SeenDone = Player ? Player->GetRampJumpsDone() : 0;
	Jumps = 0;
	Bonus = 0;
}

void FTotalledRampJumps::Tick(const AVoxelVehicle* Player, ETotalledPhase Phase)
{
	if (!Player)
	{
		return;
	}
	if (Seen.Get() != Player)
	{
		Seen = Player;
		SeenTakeoffs = Player->GetRampTakeoffs();
		SeenDone = Player->GetRampJumpsDone();
		return;
	}
	const bool bLive = (Phase == ETotalledPhase::Run || Phase == ETotalledPhase::Pileup);
	UTotalledAudio* Audio = WorldContext.IsValid() ? UTotalledAudio::Get(WorldContext.Get()) : nullptr;
	if (Player->GetRampTakeoffs() != SeenTakeoffs)
	{
		SeenTakeoffs = Player->GetRampTakeoffs();
		if (bLive && Audio)
		{
			Audio->Play2D(TEXT("whoosh_pass"), 0.9f, 0.75f);
		}
	}
	if (Player->GetRampJumpsDone() == SeenDone)
	{
		return;
	}
	SeenDone = Player->GetRampJumpsDone();
	const FRampJumpRecord& J = Player->GetLastRampJump();
	const int32 Pay = JumpBonus(J.DistanceM, J.AirSeconds);
	UE_LOG(LogTotalled, Display, TEXT("RAMP JUMP level=%s vehicle=%s takeoff_mph=%.0f air_s=%.2f distance_m=%.1f peak_m=%.1f landed=%s driveable=%s bonus=%d"),
		*LevelId, *VehicleId.ToString(), J.TakeoffMph, J.AirSeconds, J.DistanceM, J.PeakM, J.bLanded ? TEXT("yes") : TEXT("no"),
		J.bDriveable ? TEXT("yes") : TEXT("no"), Pay);
	if (Pay <= 0 || !bLive)
	{
		return;
	}
	++Jumps;
	Bonus += Pay;
	if (Audio)
	{
		Audio->Play2D(TEXT("bonus_big"), 0.8f, 1.1f);
	}
	if (TSharedPtr<FTotalledHudState> H = Hud.Pin())
	{
		FHudToast T;
		T.Label = FString::Printf(TEXT("RAMP JUMP %d M"), FMath::RoundToInt32(J.DistanceM));
		T.Amount = RampMoney(Pay);
		T.Style = EBonusStyle::Gold;
		T.Side = 0;
		T.Life = 3.0f;
		TArray<FHudToast>& List = H->Bonus.Toasts;
		int32 OnSide = 0;
		for (const FHudToast& Other : List)
		{
			OnSide += (Other.Side == T.Side) ? 1 : 0;
		}
		for (int32 i = 0; i < List.Num() && OnSide >= 4; )
		{
			if (List[i].Side == T.Side)
			{
				List.RemoveAt(i);
				--OnSide;
			}
			else
			{
				++i;
			}
		}
		List.Add(T);
	}
}
