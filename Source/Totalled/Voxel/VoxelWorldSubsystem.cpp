#include "Voxel/VoxelWorldSubsystem.h"
#include "Voxel/VoxelDebris.h"
#include "Voxel/VoxelLibrary.h"
#include "Totalled.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "RenderTimer.h"

CSV_DEFINE_CATEGORY(Totalled, true);

namespace
{
	/** Velocity change from a blast, with a lift so wrecks jump rather than just slide. */
	// The most a blast shoves the body it came from (cm/s before the mass scale): an ordinary car's own blast, no more.
	const float SelfBlastStrength = 950.0f;

	void ApplyBlastImpulse(UPrimitiveComponent* Comp, const FVector& Location, float RadiusCm, float Strength, float Falloff)
	{
		if (!Comp || !Comp->IsSimulatingPhysics())
		{
			return;
		}
		const FVector Centre = Comp->GetCenterOfMass();
		FVector Dir = (Centre - Location);
		Dir.Z = FMath::Max(Dir.Z, 0.0f) + RadiusCm * 0.35f;
		Dir.Normalize();
		const float MassKg = Comp->GetMass();
		// Heavy bodies get less of a shove.
		const float MassScale = FMath::Clamp(2500.0f / FMath::Max(MassKg, 1.0f), 0.25f, 1.6f);
		const FVector DeltaV = Dir * Strength * Falloff * MassScale;
		Comp->AddImpulse(DeltaV, NAME_None, true);
		const FVector Spin = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-0.4f, 0.4f)) * 2.5f * Falloff * MassScale;
		Comp->AddAngularImpulseInRadians(Spin, NAME_None, true);
	}
}

AVoxelChunk::AVoxelChunk()
{
	PrimaryActorTick.bCanEverTick = false;
	Body = CreateDefaultSubobject<UVoxelBodyComponent>(TEXT("Body"));
	SetRootComponent(Body);
}

UVoxelWorldSubsystem* UVoxelWorldSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UVoxelWorldSubsystem>() : nullptr;
}

TStatId UVoxelWorldSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVoxelWorldSubsystem, STATGROUP_Tickables);
}

bool UVoxelWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

AVoxelDebris* UVoxelWorldSubsystem::GetDebris()
{
	if (!Debris)
	{
		if (UWorld* World = GetWorld())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Debris = World->SpawnActor<AVoxelDebris>(AVoxelDebris::StaticClass(), FTransform::Identity, Params);
		}
	}
	return Debris;
}

void UVoxelWorldSubsystem::QueueDamage(UVoxelBodyComponent* Body)
{
	if (Body)
	{
		DamageQueue.Add(Body);
	}
}

void UVoxelWorldSubsystem::QueueMeshPoll(UVoxelBodyComponent* Body)
{
	if (Body)
	{
		MeshPolls.Add(Body);
	}
}

bool UVoxelWorldSubsystem::CanSpawnChunk() const
{
	return ChunksThisFrame < MaxChunksPerFrame && ChunkSpawnSecondsThisFrame < ChunkSpawnBudgetSeconds;
}

void UVoxelWorldSubsystem::UpdateDetail()
{
	if (!bBudgetRead)
	{
		bBudgetRead = true;
		float Wanted = 0.0f;
		if (FParse::Value(FCommandLine::Get(), TEXT("TotalledFrameBudgetMs="), Wanted) && Wanted > 1.0f)
		{
			FrameBudgetMs = Wanted;
		}
	}
	// What the last frame cost on the busier of the two threads. Waiting (for the display, or for each other) is not counted.
	const float FrameMs = FMath::Max(FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime));
	// Smoothed over a handful of frames: one slow frame on a fast machine is not a reason to thin the effects, a run of them is.
	SmoothedFrameMs = FMath::Lerp(SmoothedFrameMs, FMath::Min(FrameMs, FrameBudgetMs * 3.0f), 0.2f);
	if (SmoothedFrameMs > FrameBudgetMs)
	{
		// Over: shed quickly, and harder the further over it is.
		Detail = FMath::Max(MinDetail, Detail * (SmoothedFrameMs > FrameBudgetMs * 1.25f ? 0.85f : 0.93f));
	}
	else if (SmoothedFrameMs < FrameBudgetMs * 0.75f)
	{
		// Room to spare: come back over a second or two, so it does not see-saw.
		Detail = FMath::Min(1.0f, Detail + 0.5f * FMath::Min((float)FApp::GetDeltaTime(), 0.05f));
	}
	// The player's cap sits on top: the governor still sheds below it when frames run long.
	Detail = FMath::Clamp(Detail, FMath::Min(MinDetail, MaxDetail), FMath::Max(MaxDetail, 0.05f));
	CSV_CUSTOM_STAT(Totalled, Detail, Detail, ECsvCustomStatOp::Set);
	if (Debris)
	{
		// Explosions keep at least half their fire and smoke, so they still read as explosions.
		Debris->DetailScale = FMath::Lerp(0.5f, 1.0f, (Detail - MinDetail) / FMath::Max(1.0f - MinDetail, 0.01f));
	}
}

void UVoxelWorldSubsystem::Tick(float DeltaTime)
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxQueue);
	Super::Tick(DeltaTime);
	ChunksThisFrame = 0;
	ChunkSpawnSecondsThisFrame = 0.0;
	UpdateDetail();

	// Swap in the meshes that worker threads have finished.
	for (int32 i = MeshPolls.Num() - 1; i >= 0; --i)
	{
		UVoxelBodyComponent* Body = MeshPolls[i].Get();
		if (!Body || !Body->PollMeshRefresh())
		{
			MeshPolls.RemoveAtSwap(i, 1, EAllowShrinking::No);
		}
	}

	// One time budget for all carving this frame, a little smaller on a machine that is struggling: the damage still all lands,
	// spread over a few more frames. At least one carve always goes through.
	const double Start = FPlatformTime::Seconds();
	const double Budget = CarveBudgetSeconds * FMath::Lerp(0.6, 1.0, (double)Detail);
	int32 Carved = 0;

	if (BlastQueue.Num() > 0)
	{
		// Blast damage first: it was dealt in one instant, so as much of it as fits lands together.
		int32 Next = 0;
		for (; Next < BlastQueue.Num(); ++Next)
		{
			if (Carved > 0 && FPlatformTime::Seconds() - Start > Budget)
			{
				break;
			}
			// Work on a copy: the damage can set off another blast, which grows the queue under us.
			FPendingCarve P = BlastQueue[Next];
			UVoxelBodyComponent* Body = P.Body.Get();
			if (!Body)
			{
				continue;
			}
			if (Body->bDamageable && Body->CurrentSolid > 0)
			{
				const FVector Centre = Body->VoxToWorld(P.CentreVox);
				P.Event.WorldPoint = Centre;
				Body->CarveSphere(Centre, P.RadiusVox, P.Burst, P.Event);
				++Carved;
			}
			// After the carve, as the damage is what turns scripted traffic into a simulating wreck.
			ApplyBlastImpulse(Body, P.BlastLocation, P.BlastRadiusCm, P.BlastStrength, P.Falloff);
		}
		BlastQueue.RemoveAt(0, Next, EAllowShrinking::No);
	}

	if (DamageQueue.Num() > 0)
	{
		// Biggest hits first; the rest wait for a later frame.
		DamageQueue.RemoveAllSwap([](const TWeakObjectPtr<UVoxelBodyComponent>& B) { return !B.IsValid(); });
		DamageQueue.Sort([](const TWeakObjectPtr<UVoxelBodyComponent>& A, const TWeakObjectPtr<UVoxelBodyComponent>& B)
		{
			return A->GetPendingImpulse() > B->GetPendingImpulse();
		});
		const int32 Count = FMath::Min(DamageQueue.Num(), MaxCarvesPerFrame);
		TArray<TWeakObjectPtr<UVoxelBodyComponent>> Batch(DamageQueue.GetData(), Count);
		DamageQueue.RemoveAt(0, Count, EAllowShrinking::No);
		// Carving a large body can cost a millisecond or more, so stop once the frame's share is spent.
		int32 Done = 0;
		for (; Done < Batch.Num(); ++Done)
		{
			if (Carved > 0 && FPlatformTime::Seconds() - Start > Budget)
			{
				break;
			}
			if (Batch[Done].IsValid())
			{
				Batch[Done]->ProcessPendingDamage();
				++Carved;
			}
		}
		for (; Done < Batch.Num(); ++Done)
		{
			DamageQueue.Add(Batch[Done]);
		}
	}

	// Retire the oldest chunks when over budget.
	while (Chunks.Num() > MaxChunks)
	{
		AVoxelChunk* Old = Chunks[0];
		Chunks.RemoveAt(0, 1, EAllowShrinking::No);
		if (IsValid(Old))
		{
			if (AVoxelDebris* D = GetDebris())
			{
				D->SpawnDust(Old->GetActorLocation(), 3, FColor(90, 90, 90));
			}
			Old->Destroy();
		}
	}
}

UVoxelBodyComponent* UVoxelWorldSubsystem::SpawnChunk(FVoxelGrid&& Grid, const TSharedPtr<const FVoxPaletteLUT>& LUT, const FTransform& GridOrigin,
	const FVector& LinearVelocity, const FVector& AngularVelocityRad, float KgPerVoxel, bool bDamageable)
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxSpawnChunk);
	UWorld* World = GetWorld();
	if (!World || !LUT.IsValid())
	{
		return nullptr;
	}
	++ChunksThisFrame;
	const double SpawnStart = FPlatformTime::Seconds();
	ON_SCOPE_EXIT { ChunkSpawnSecondsThisFrame += FPlatformTime::Seconds() - SpawnStart; };

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FTransform SpawnXf(GridOrigin.GetRotation(), GridOrigin.GetLocation());
	AVoxelChunk* Chunk = World->SpawnActor<AVoxelChunk>(AVoxelChunk::StaticClass(), SpawnXf, Params);
	if (!Chunk)
	{
		return nullptr;
	}
	Chunk->SpawnTime = World->GetTimeSeconds();

	UVoxelBodyComponent* Body = Chunk->Body;
	const int32 Solid = Grid.CountSolid();
	Body->bIsDebris = Solid < 40;
	Body->bDamageable = bDamageable && !Body->bIsDebris;
	Body->MaxCollisionBoxes = Body->bIsDebris ? 2 : (Solid > 1500 ? 14 : 8);
	Body->bFillCollision = true;
	Body->InitFromGrid(MoveTemp(Grid), LUT, FVector::ZeroVector, KgPerVoxel);

	Body->SetLinearDamping(0.05f);
	Body->SetAngularDamping(0.4f);
	Body->SetSimulatePhysics(true);
	Body->GetBodyInstance()->SetMaxDepenetrationVelocity(250.0f);
	Body->SetPhysicsLinearVelocity(LinearVelocity);
	Body->SetPhysicsAngularVelocityInRadians(AngularVelocityRad);

	Chunks.Add(Chunk);
	return Body;
}

void UVoxelWorldSubsystem::ClearDebris()
{
	for (AVoxelChunk* Chunk : Chunks)
	{
		if (IsValid(Chunk))
		{
			Chunk->Destroy();
		}
	}
	Chunks.Reset();
	DamageQueue.Reset();
	BlastQueue.Reset();
	if (Debris)
	{
		Debris->ClearAll();
	}
}

void UVoxelWorldSubsystem::Explode(const FVector& Location, float RadiusCm, float Strength, AActor* Source, float FireballCm)
{
	CSV_SCOPED_TIMING_STAT(Totalled, VoxExplode);
	CSV_CUSTOM_STAT(Totalled, Explosions, 1, ECsvCustomStatOp::Accumulate);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (AVoxelDebris* D = GetDebris())
	{
		D->SpawnExplosion(Location, FireballCm >= 0.0f ? FireballCm : RadiusCm * 0.45f);
	}

	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_Vehicle);
	ObjParams.AddObjectTypesToQuery(ECC_GameTraceChannel1);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity, ObjParams, FCollisionShape::MakeSphere(RadiusCm));

	TSet<UPrimitiveComponent*> SeenComps;
	TSet<AActor*> HandledActors;
	TSet<AActor*> AskedActors;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Comp = Overlap.GetComponent();
		if (!Comp || SeenComps.Contains(Comp))
		{
			continue;
		}
		SeenComps.Add(Comp);

		AActor* Owner = Comp->GetOwner();
		if (Owner && !AskedActors.Contains(Owner))
		{
			AskedActors.Add(Owner);
			if (IVoxelExplodable* Explodable = Cast<IVoxelExplodable>(Owner))
			{
				if (Explodable->ApplyVoxelExplosion(Location, RadiusCm, Strength, Source))
				{
					HandledActors.Add(Owner);
				}
			}
		}
		if (Owner && HandledActors.Contains(Owner))
		{
			continue;
		}

		FVector Closest = Comp->GetComponentLocation();
		float Dist = Comp->GetClosestPointOnCollision(Location, Closest);
		if (Dist < 0.0f)
		{
			Dist = FVector::Dist(Location, Closest);
		}
		const float Falloff = 1.0f - FMath::Clamp(Dist / RadiusCm, 0.0f, 1.0f);
		if (Falloff <= 0.02f)
		{
			continue;
		}

		if (UVoxelBodyComponent* Body = Cast<UVoxelBodyComponent>(Comp))
		{
			if (Body->bDamageable)
			{
				FVoxDamageEvent Ev;
				Ev.WorldPoint = Closest;
				Ev.bExplosion = true;
				Ev.Other = Source;
				Ev.Impulse = Strength * Falloff * Body->GetVoxelMassKg();
				// The carving itself is queued: one blast can reach twenty bodies, far too much for a single frame.
				FPendingCarve& P = BlastQueue.AddDefaulted_GetRef();
				P.Body = Body;
				P.CentreVox = Body->WorldToVox(Closest);
				P.RadiusVox = FMath::Clamp(RadiusCm * Vox::InvSize * 0.22f * Falloff, 1.0f, 9.0f);
				P.Burst = Strength * 0.5f * Falloff;
				P.Event = Ev;
				P.BlastLocation = Location;
				P.BlastRadiusCm = RadiusCm;
				// Whatever blew up only hops: sent up at full strength it leaves the scene, and the camera that follows it leaves too.
				P.BlastStrength = (Owner == Source) ? FMath::Min(Strength, SelfBlastStrength) : Strength;
				P.Falloff = Falloff;
				// Its shove follows the carve.
				continue;
			}
		}

		ApplyBlastImpulse(Comp, Location, RadiusCm, Strength, Falloff);
	}

	OnExplosion.Broadcast(Location, RadiusCm, Source);
}
