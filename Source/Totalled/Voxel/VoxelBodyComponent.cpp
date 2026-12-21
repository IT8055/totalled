#include "Voxel/VoxelBodyComponent.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Tasks/Task.h"
#include <atomic>

using namespace UE::Geometry;

/** One background mesh build. The worker fills Mesh and then sets bDone; the game thread reads Mesh only after that. */
struct FVoxMeshJob
{
	FDynamicMesh3 Mesh;
	std::atomic<bool> bDone{ false };
	uint32 Version = 0;
};

namespace
{
	/** Grids this small mesh faster than a round trip through a worker thread. */
	constexpr int32 SyncMeshCells = 600;

	FORCEINLINE uint32 CellHash(int32 X, int32 Y, int32 Z)
	{
		uint32 H = (uint32)X * 73856093u ^ (uint32)Y * 19349663u ^ (uint32)Z * 83492791u;
		H ^= H >> 13;
		H *= 0x5bd1e995u;
		H ^= H >> 15;
		return H;
	}
}

UVoxelBodyComponent::UVoxelBodyComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	bDeferCollisionUpdates = true;
	bEnableComplexCollision = false;
	CollisionType = ECollisionTraceFlag::CTF_UseSimpleAsComplex;
	SetMobility(EComponentMobility::Movable);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	CanCharacterStepUpOn = ECB_No;
}

void UVoxelBodyComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!bHitBound)
	{
		bHitBound = true;
		OnComponentHit.AddDynamic(this, &UVoxelBodyComponent::HandleHit);
	}
}

void UVoxelBodyComponent::ApplyCommonSetup()
{
	SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
	SetVertexColorSpaceTransformMode(EDynamicMeshVertexColorTransformMode::NoTransform);
	SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
	SetEnableRaytracing(false);

	SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	SetCollisionObjectType(bIsDebris ? ECC_GameTraceChannel1 : ECC_PhysicsBody);
	SetCollisionResponseToAllChannels(ECR_Block);
	SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	if (bIsDebris)
	{
		SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
	}
	SetNotifyRigidBodyCollision(!bIsDebris);

	if (UVoxelLibrary* Lib = UVoxelLibrary::Get(this))
	{
		SetMaterial(0, Lib->GetVoxelMaterial());
		SetPhysMaterialOverride(bIsDebris ? Lib->GetDebrisPhysMaterial() : Lib->GetBodyPhysMaterial());
	}

	if (!bHitBound && HasBegunPlay())
	{
		bHitBound = true;
		OnComponentHit.AddDynamic(this, &UVoxelBodyComponent::HandleHit);
	}
}

void UVoxelBodyComponent::InitFromModel(const TSharedRef<const FVoxelModel>& Model, const FColor* Tint)
{
	Grid = Model->Grid;
	TSharedRef<FVoxPaletteLUT> NewLUT = MakeShared<FVoxPaletteLUT>();
	Model->BuildLUT(*NewLUT, Tint);
	LUT = NewLUT;
	PivotVox = Model->DefaultPivotVox();
	InitialSolid = CurrentSolid = Model->SolidCount;
	KgPerVoxel = Model->MassKg / (float)FMath::Max(1, Model->SolidCount);
	CarvedSinceCollision = 0;
	PendingImpulse = 0.0f;

	ApplyCommonSetup();
	RefreshMesh();
	RefreshCollision();
}

void UVoxelBodyComponent::InitFromGrid(FVoxelGrid&& InGrid, const TSharedPtr<const FVoxPaletteLUT>& InLUT, const FVector& InPivotVox, float InKgPerVoxel)
{
	Grid = MoveTemp(InGrid);
	LUT = InLUT;
	PivotVox = InPivotVox;
	InitialSolid = CurrentSolid = Grid.CountSolid();
	KgPerVoxel = InKgPerVoxel;
	CarvedSinceCollision = 0;
	PendingImpulse = 0.0f;

	ApplyCommonSetup();
	RefreshMesh();
	RefreshCollision();
}

FVector UVoxelBodyComponent::VoxToWorld(const FVector& V) const
{
	return GetComponentTransform().TransformPosition((V - PivotVox) * Vox::Size);
}

FVector UVoxelBodyComponent::WorldToVox(const FVector& W) const
{
	return GetComponentTransform().InverseTransformPosition(W) * Vox::InvSize + PivotVox;
}

void UVoxelBodyComponent::RefreshMesh()
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxRemesh);
	if (!LUT.IsValid())
	{
		return;
	}
	FVoxMeshData Data;
	VoxelMesher::BuildMesh(Grid, FIntVector::ZeroValue, Grid.Dim, *LUT, FVector3f(PivotVox), Data);
	FDynamicMesh3 Mesh;
	VoxelMesher::ToDynamicMesh(Data, Mesh);
	SetMesh(MoveTemp(Mesh));
	// Anything still being built in the background is older than this and will be dropped.
	MeshVersion = ++GridVersion;
	NotifyGridChanged();
}

void UVoxelBodyComponent::NotifyGridChanged()
{
	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
	{
		if (VW->OnBodyMeshRefreshed.IsBound())
		{
			VW->OnBodyMeshRefreshed.Broadcast(this);
		}
	}
}

void UVoxelBodyComponent::RequestMeshRefresh()
{
	if (!LUT.IsValid())
	{
		return;
	}
	UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
	if (!VW || Grid.Num() <= SyncMeshCells)
	{
		RefreshMesh();
		return;
	}
	++GridVersion;
	// Observers (the replay recorder) read the grid, which is already final, so they hear about it now.
	NotifyGridChanged();
	if (!MeshJob.IsValid())
	{
		StartMeshJob();
	}
	// Otherwise the build in flight is swapped in when it lands and a fresh one follows it.
	if (!bMeshPollQueued)
	{
		bMeshPollQueued = true;
		VW->QueueMeshPoll(this);
	}
}

void UVoxelBodyComponent::StartMeshJob()
{
	TSharedRef<FVoxMeshJob, ESPMode::ThreadSafe> Job = MakeShared<FVoxMeshJob, ESPMode::ThreadSafe>();
	Job->Version = GridVersion;
	MeshJob = Job;
	// The worker gets its own copy of the grid (a plain byte array) and a shared, immutable palette.
	UE::Tasks::Launch(UE_SOURCE_LOCATION, [Job, GridCopy = Grid, Palette = LUT, Pivot = FVector3f(PivotVox)]()
	{
		FVoxMeshData Data;
		VoxelMesher::BuildMesh(GridCopy, FIntVector::ZeroValue, GridCopy.Dim, *Palette, Pivot, Data);
		VoxelMesher::ToDynamicMesh(Data, Job->Mesh);
		Job->bDone.store(true, std::memory_order_release);
	});
}

bool UVoxelBodyComponent::PollMeshRefresh()
{
	if (MeshJob.IsValid())
	{
		if (!MeshJob->bDone.load(std::memory_order_acquire))
		{
			return true;
		}
		const TSharedPtr<FVoxMeshJob, ESPMode::ThreadSafe> Job = MoveTemp(MeshJob);
		MeshJob.Reset();
		if (Job->Version > MeshVersion && CurrentSolid > 0)
		{
			CSV_SCOPED_TIMING_STAT(Totalled, VoxMeshSet);
			SetMesh(MoveTemp(Job->Mesh));
			MeshVersion = Job->Version;
		}
	}
	if (MeshVersion != GridVersion && CurrentSolid > 0 && LUT.IsValid())
	{
		// The grid changed again while that build was running.
		StartMeshJob();
		return true;
	}
	bMeshPollQueued = false;
	return false;
}

void UVoxelBodyComponent::RefreshCollision()
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxCollision);
	CarvedSinceCollision = 0;

	// A negative box budget means spheres only (wheels that should roll).
	TArray<FVoxBox> Boxes;
	if (MaxCollisionBoxes >= 0)
	{
		VoxelMesher::BuildBoxes(Grid, FIntVector::ZeroValue, Grid.Dim, bFillCollision, MaxCollisionBoxes, Boxes);
	}

	FKAggregateGeom NewGeom;
	NewGeom.BoxElems.Reserve(Boxes.Num());
	for (const FVoxBox& B : Boxes)
	{
		const FVector Mn = VoxToLocal(FVector(B.Min));
		const FVector Mx = VoxToLocal(FVector(B.Max));
		FKBoxElem Elem;
		Elem.Center = (Mn + Mx) * 0.5;
		Elem.Rotation = FRotator::ZeroRotator;
		Elem.X = Mx.X - Mn.X;
		Elem.Y = Mx.Y - Mn.Y;
		Elem.Z = Mx.Z - Mn.Z;
		NewGeom.BoxElems.Add(Elem);
	}
	for (const FKSphereElem& S : ExtraSpheres)
	{
		NewGeom.SphereElems.Add(S);
	}

	const bool bSim = IsSimulatingPhysics();
	FVector Lin = FVector::ZeroVector;
	FVector Ang = FVector::ZeroVector;
	if (bSim)
	{
		Lin = GetPhysicsLinearVelocity();
		Ang = GetPhysicsAngularVelocityInRadians();
	}

	if (NewGeom.GetElementCount() == 0)
	{
		ClearSimpleCollisionShapes(true);
		SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}

	SetSimpleCollisionShapes(NewGeom, true);
	SetMassOverrideInKg(NAME_None, GetVoxelMassKg(), true);

	if (bSim)
	{
		SetPhysicsLinearVelocity(Lin);
		SetPhysicsAngularVelocityInRadians(Ang);
	}
}

void UVoxelBodyComponent::HandleHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float Impulse = (float)NormalImpulse.Size();
	if (Impulse < 3000.0f)
	{
		return;
	}
	OnImpact.Broadcast(this, OtherActor, OtherComp, Hit.ImpactPoint, Impulse);
	if (bDamageable && !(!IgnoreDamageFromTag.IsNone() && OtherActor && OtherActor->ActorHasTag(IgnoreDamageFromTag)))
	{
		AddImpact(Hit.ImpactPoint, Impulse, OtherActor);
	}
}

void UVoxelBodyComponent::AddImpact(const FVector& WorldPoint, float Impulse, AActor* Other)
{
	if (!bDamageable || CurrentSolid <= 0)
	{
		return;
	}
	// Resting contact on a heavy body is a large impulse every frame, so the floor scales with mass.
	const float Threshold = FMath::Max(MinImpulse, IsSimulatingPhysics() ? GetVoxelMassKg() * 70.0f : 0.0f);
	if (Impulse < Threshold)
	{
		return;
	}
	const float Total = PendingImpulse + Impulse;
	PendingPoint = (PendingPoint * PendingImpulse + WorldPoint * Impulse) / Total;
	PendingImpulse = Total;
	PendingOther = Other;
	if (!bQueued)
	{
		if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
		{
			bQueued = true;
			VW->QueueDamage(this);
		}
	}
}

bool UVoxelBodyComponent::ProcessPendingDamage()
{
	bQueued = false;
	const float Impulse = PendingImpulse;
	PendingImpulse = 0.0f;
	if (Impulse <= 0.0f || CurrentSolid <= 0)
	{
		return false;
	}

	const float MassKg = GetVoxelMassKg();
	const float Threshold = FMath::Max(MinImpulse, IsSimulatingPhysics() ? MassKg * 70.0f : 0.0f);
	float Voxels = (Impulse - Threshold * 0.6f) / FMath::Max(ImpulsePerVoxel, 1.0f);
	Voxels = FMath::Min3(Voxels, (float)MaxCarvePerHit, CurrentSolid * 0.45f);
	if (Voxels < 3.0f)
	{
		return false;
	}

	// The carve sphere sits partly outside the body, so only about two thirds of it bites.
	const float RadiusVox = FMath::Pow(Voxels * 3.0f / (4.0f * PI * 0.65f), 1.0f / 3.0f);
	const FVector Inward = (Bounds.Origin - PendingPoint).GetSafeNormal();
	const FVector Centre = PendingPoint + Inward * RadiusVox * Vox::Size * 0.45f;

	FVoxDamageEvent Ev;
	Ev.WorldPoint = PendingPoint;
	Ev.Impulse = Impulse;
	Ev.Other = PendingOther;
	const float Burst = FMath::Clamp(Impulse / MassKg * 0.45f, 150.0f, 950.0f);
	return CarveSphere(Centre, RadiusVox, Burst, Ev);
}

bool UVoxelBodyComponent::CarveSphere(const FVector& WorldCentre, float RadiusVox, float BurstSpeed, FVoxDamageEvent& InOutEvent)
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxCarve);
	CSV_CUSTOM_STAT(Totalled, Carves, 1, ECsvCustomStatOp::Accumulate);
	if (!LUT.IsValid() || CurrentSolid <= 0 || RadiusVox < 0.3f)
	{
		return false;
	}

	const FVector C = WorldToVox(WorldCentre);
	const float MaxReach = RadiusVox * 2.2f + 2.0f;
	const FIntVector Lo(
		FMath::Max(0, FMath::FloorToInt32(C.X - MaxReach)),
		FMath::Max(0, FMath::FloorToInt32(C.Y - MaxReach)),
		FMath::Max(0, FMath::FloorToInt32(C.Z - MaxReach)));
	const FIntVector Hi(
		FMath::Min(Grid.Dim.X - 1, FMath::CeilToInt32(C.X + MaxReach)),
		FMath::Min(Grid.Dim.Y - 1, FMath::CeilToInt32(C.Y + MaxReach)),
		FMath::Min(Grid.Dim.Z - 1, FMath::CeilToInt32(C.Z + MaxReach)));
	if (Lo.X > Hi.X || Lo.Y > Hi.Y || Lo.Z > Hi.Z)
	{
		return false;
	}

	TArray<FRemovedCell> Removed;
	Removed.Reserve(256);
	bool bScorched = false;

	for (int32 Z = Lo.Z; Z <= Hi.Z; ++Z)
	{
		for (int32 Y = Lo.Y; Y <= Hi.Y; ++Y)
		{
			for (int32 X = Lo.X; X <= Hi.X; ++X)
			{
				const int32 I = Grid.Index(X, Y, Z);
				const uint8 V = Grid.Cells[I];
				if (V == 0)
				{
					continue;
				}
				const float DX = (float)(X + 0.5 - C.X);
				const float DY = (float)(Y + 0.5 - C.Y);
				const float DZ = (float)(Z + 0.5 - C.Z);
				const float Dist = FMath::Sqrt(DX * DX + DY * DY + DZ * DZ);
				// Ragged edge so holes do not look like perfect spheres.
				const float Jitter = 0.82f + 0.36f * (float)(CellHash(X, Y, Z) & 0xFF) / 255.0f;
				const EVoxMat Mat = LUT->Mat[V];
				const float Reach = RadiusVox * Jitter / GetVoxMatInfo(Mat).Hardness;
				if (Dist <= Reach)
				{
					Removed.Add({ FIntVector(X, Y, Z), V });
					Grid.Cells[I] = 0;
					if (Mat == EVoxMat::Glass)
					{
						++InOutEvent.Glass;
					}
					else if (Mat == EVoxMat::Fuel)
					{
						++InOutEvent.Fuel;
					}
				}
				else if (Dist <= RadiusVox * Jitter + 1.7f && (V & Vox::ScorchBit) == 0 && Mat != EVoxMat::Glass)
				{
					Grid.Cells[I] = V | Vox::ScorchBit;
					bScorched = true;
				}
			}
		}
	}

	if (Removed.Num() == 0 && !bScorched)
	{
		return false;
	}

	bool bSplit = false;
	int32 TotalRemoved = 0;
	if (Removed.Num() > 0)
	{
		CurrentSolid -= Removed.Num();
		InOutEvent.Carved += Removed.Num();
		ThrowFragments(Removed, WorldCentre, BurstSpeed);

		const int32 Before = CurrentSolid;
		bSplit = SplitIslands();
		TotalRemoved = Removed.Num() + (Before - CurrentSolid);
		InOutEvent.Removed += TotalRemoved;
	}

	if (CurrentSolid <= 0)
	{
		SetVisibility(false);
		SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		RequestMeshRefresh();
		CarvedSinceCollision += TotalRemoved;
		if (bSplit || CarvedSinceCollision > FMath::Max(12, InitialSolid / 28))
		{
			RefreshCollision();
		}
	}

	if (TotalRemoved > 0)
	{
		OnDamaged.Broadcast(this, InOutEvent);
		if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
		{
			VW->OnAnyDamage.Broadcast(this, InOutEvent);
		}
	}
	return TotalRemoved > 0;
}

void UVoxelBodyComponent::ThrowFragments(const TArray<FRemovedCell>& Removed, const FVector& WorldCentre, float BurstSpeed)
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxFragments);
	UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
	AVoxelDebris* Debris = VW ? VW->GetDebris() : nullptr;
	if (!VW || !Debris)
	{
		return;
	}

	const FTransform& Xf = GetComponentTransform();
	const bool bSim = IsSimulatingPhysics();
	const FVector AngVel = bSim ? GetPhysicsAngularVelocityInRadians() : FVector::ZeroVector;

	auto FragmentVelocity = [&](const FVector& WorldPos, uint32 Seed)
	{
		const FVector Base = bSim ? GetPhysicsLinearVelocityAtPoint(WorldPos) : FVector::ZeroVector;
		FVector Dir = (WorldPos - WorldCentre).GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			Dir = FVector::UpVector;
		}
		const float R0 = (float)(Seed & 0xFF) / 255.0f;
		const float R1 = (float)((Seed >> 8) & 0xFF) / 255.0f;
		return Base + Dir * BurstSpeed * (0.35f + 0.9f * R0) + FVector(0.0, 0.0, BurstSpeed * (0.15f + 0.55f * R1));
	};

	// Group the removed voxels into coarse bins. Dense bins fly off as rigid chunks, the rest as loose crumbs.
	const int32 BinSize = Removed.Num() > 220 ? 4 : 3;
	const uint32 Seed0 = CellHash(Removed[0].Cell.X + Removed.Num(), Removed[0].Cell.Y, Removed[0].Cell.Z);
	const FIntVector Offset((int32)(Seed0 % BinSize), (int32)((Seed0 >> 4) % BinSize), (int32)((Seed0 >> 8) % BinSize));

	TMap<FIntVector, TArray<int32>> Bins;
	for (int32 i = 0; i < Removed.Num(); ++i)
	{
		const FIntVector Key(
			(Removed[i].Cell.X + Offset.X) / BinSize,
			(Removed[i].Cell.Y + Offset.Y) / BinSize,
			(Removed[i].Cell.Z + Offset.Z) / BinSize);
		Bins.FindOrAdd(Key).Add(i);
	}

	int32 ChunkBudget = 7;
	// Fewer loose crumbs per hit on a machine that is running out of frame time. Chunks are not thinned: traffic can hit those.
	int32 CrumbBudget = VW->ScaleBudget(54, 16);
	int32 GlassBudget = VW->ScaleBudget(22, 6);
	// Thin the crumbs evenly when there are far more voxels than budget.
	const int32 CrumbStride = FMath::Max(1, Removed.Num() / VW->ScaleBudget(70, 20));

	for (const auto& Pair : Bins)
	{
		const TArray<int32>& Indices = Pair.Value;
		if (Indices.Num() >= 5 && ChunkBudget > 0 && VW->CanSpawnChunk())
		{
			FIntVector Mn(MAX_int32, MAX_int32, MAX_int32);
			FIntVector Mx(MIN_int32, MIN_int32, MIN_int32);
			for (int32 Idx : Indices)
			{
				const FIntVector& Cell = Removed[Idx].Cell;
				Mn = FIntVector(FMath::Min(Mn.X, Cell.X), FMath::Min(Mn.Y, Cell.Y), FMath::Min(Mn.Z, Cell.Z));
				Mx = FIntVector(FMath::Max(Mx.X, Cell.X), FMath::Max(Mx.Y, Cell.Y), FMath::Max(Mx.Z, Cell.Z));
			}
			FVoxelGrid Sub;
			Sub.Init(Mx - Mn + FIntVector(1, 1, 1));
			for (int32 Idx : Indices)
			{
				const FIntVector L = Removed[Idx].Cell - Mn;
				Sub.Cells[Sub.Index(L.X, L.Y, L.Z)] = Removed[Idx].Value;
			}
			const FVector OriginWorld = Xf.TransformPosition(VoxToLocal(FVector(Mn)));
			const FVector CentreWorld = Xf.TransformPosition(VoxToLocal(FVector(Mn + Mx + FIntVector(1, 1, 1)) * 0.5));
			const uint32 Seed = CellHash(Mn.X, Mn.Y, Mn.Z + Removed.Num());
			const FVector Spin = AngVel + FVector(
				((Seed & 0xFF) / 127.5f - 1.0f), (((Seed >> 8) & 0xFF) / 127.5f - 1.0f), (((Seed >> 16) & 0xFF) / 127.5f - 1.0f)) * 6.0f;
			VW->SpawnChunk(MoveTemp(Sub), LUT, FTransform(Xf.GetRotation(), OriginWorld),
				FragmentVelocity(CentreWorld, Seed), Spin, KgPerVoxel, false);
			--ChunkBudget;
		}
		else
		{
			for (int32 Idx : Indices)
			{
				const FRemovedCell& R = Removed[Idx];
				const EVoxMat Mat = LUT->Mat[R.Value];
				const uint32 Seed = CellHash(R.Cell.X, R.Cell.Y, R.Cell.Z + Idx);
				const FVector WorldPos = Xf.TransformPosition(VoxToLocal(FVector(R.Cell) + FVector(0.5)));
				if (Mat == EVoxMat::Glass)
				{
					if (GlassBudget > 0 && (Idx % 2) == 0)
					{
						--GlassBudget;
						Debris->SpawnCrumb(WorldPos, FragmentVelocity(WorldPos, Seed), FColor(190, 225, 235), 0.6f, 7.0f);
					}
					continue;
				}
				if (CrumbBudget > 0 && (Idx % CrumbStride) == 0)
				{
					--CrumbBudget;
					Debris->SpawnCrumb(WorldPos, FragmentVelocity(WorldPos, Seed), LUT->Color[R.Value], 0.0f, Vox::Size);
				}
			}
		}
	}

	if (Removed.Num() > 30)
	{
		Debris->SpawnDust(WorldCentre, FMath::Min(10, Removed.Num() / 30), FColor(120, 116, 110));
	}
}

bool UVoxelBodyComponent::SplitIslands()
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxIslands);
	if (CurrentSolid <= 0)
	{
		return false;
	}
	TArray<int32> Labels;
	TArray<int32> Sizes;
	const int32 NumLabels = VoxelMesher::LabelComponents(Grid, Labels, Sizes);
	if (NumLabels <= 0)
	{
		return false;
	}

	TArray<bool> KeepFlags;
	KeepFlags.Init(false, NumLabels);
	if (bAnchored)
	{
		// Whatever is still joined to the bottom layer stays standing.
		const int32 LayerCount = Grid.Dim.X * Grid.Dim.Y;
		for (int32 I = 0; I < LayerCount; ++I)
		{
			if (Labels[I] > 0)
			{
				KeepFlags[Labels[I] - 1] = true;
			}
		}
	}
	else
	{
		int32 Largest = 0;
		for (int32 i = 1; i < NumLabels; ++i)
		{
			if (Sizes[i] > Sizes[Largest])
			{
				Largest = i;
			}
		}
		KeepFlags[Largest] = true;
	}
	int32 KeptSolid = 0;
	int32 NumLeaving = 0;
	for (int32 i = 0; i < NumLabels; ++i)
	{
		if (KeepFlags[i])
		{
			KeptSolid += Sizes[i];
		}
		else
		{
			++NumLeaving;
		}
	}
	if (NumLeaving == 0)
	{
		return false;
	}

	// Bounds of every island that is leaving.
	TArray<FIntVector> Mins;
	TArray<FIntVector> Maxs;
	Mins.Init(FIntVector(MAX_int32, MAX_int32, MAX_int32), NumLabels);
	Maxs.Init(FIntVector(MIN_int32, MIN_int32, MIN_int32), NumLabels);
	const int32 N = Grid.Num();
	for (int32 I = 0; I < N; ++I)
	{
		const int32 L = Labels[I];
		if (L == 0 || KeepFlags[L - 1])
		{
			continue;
		}
		const FIntVector Cell = Grid.Coord(I);
		FIntVector& Mn = Mins[L - 1];
		FIntVector& Mx = Maxs[L - 1];
		Mn = FIntVector(FMath::Min(Mn.X, Cell.X), FMath::Min(Mn.Y, Cell.Y), FMath::Min(Mn.Z, Cell.Z));
		Mx = FIntVector(FMath::Max(Mx.X, Cell.X), FMath::Max(Mx.Y, Cell.Y), FMath::Max(Mx.Z, Cell.Z));
	}

	TArray<FVoxelGrid> Islands;
	Islands.SetNum(NumLabels);
	for (int32 i = 0; i < NumLabels; ++i)
	{
		if (!KeepFlags[i])
		{
			Islands[i].Init(Maxs[i] - Mins[i] + FIntVector(1, 1, 1));
		}
	}
	for (int32 I = 0; I < N; ++I)
	{
		const int32 L = Labels[I];
		if (L == 0 || KeepFlags[L - 1])
		{
			continue;
		}
		const FIntVector Local = Grid.Coord(I) - Mins[L - 1];
		FVoxelGrid& Island = Islands[L - 1];
		Island.Cells[Island.Index(Local.X, Local.Y, Local.Z)] = Grid.Cells[I];
		Grid.Cells[I] = 0;
	}

	UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
	AVoxelDebris* Debris = VW ? VW->GetDebris() : nullptr;
	const FTransform& Xf = GetComponentTransform();
	const bool bSim = IsSimulatingPhysics();
	const FVector AngVel = bSim ? GetPhysicsAngularVelocityInRadians() : FVector::ZeroVector;
	const FVector BodyCentre = Bounds.Origin;

	for (int32 i = 0; i < NumLabels; ++i)
	{
		if (KeepFlags[i])
		{
			continue;
		}
		const FVector CentreWorld = Xf.TransformPosition(VoxToLocal(FVector(Mins[i] + Maxs[i] + FIntVector(1, 1, 1)) * 0.5));
		FVector Vel = bSim ? GetPhysicsLinearVelocityAtPoint(CentreWorld) : FVector::ZeroVector;
		Vel += (CentreWorld - BodyCentre).GetSafeNormal() * 90.0f;

		if (Sizes[i] >= 4 && VW)
		{
			const FVector OriginWorld = Xf.TransformPosition(VoxToLocal(FVector(Mins[i])));
			UVoxelBodyComponent* Chunk = VW->SpawnChunk(MoveTemp(Islands[i]), LUT, FTransform(Xf.GetRotation(), OriginWorld),
				Vel, AngVel, KgPerVoxel, Sizes[i] >= 60);
			if (Chunk)
			{
				Chunk->ImpulsePerVoxel = ImpulsePerVoxel;
				Chunk->MinImpulse = MinImpulse;
			}
		}
		else if (Debris)
		{
			const FVoxelGrid& Island = Islands[i];
			for (int32 J = 0; J < Island.Num(); ++J)
			{
				if (Island.Cells[J] != 0)
				{
					const FIntVector Cell = Island.Coord(J) + Mins[i];
					const FVector WorldPos = Xf.TransformPosition(VoxToLocal(FVector(Cell) + FVector(0.5)));
					Debris->SpawnCrumb(WorldPos, Vel + FVector(0, 0, 80.0f), LUT->Color[Island.Cells[J]], 0.0f, Vox::Size);
				}
			}
		}
	}

	CurrentSolid = KeptSolid;
	return true;
}
