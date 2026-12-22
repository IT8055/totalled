#include "Voxel/VoxelDebris.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelTypes.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	// Free instances are parked under the ground at a size too small to see.
	const FTransform GHiddenXf(FQuat::Identity, FVector(0.0, 0.0, -1000.0), FVector(0.001));

	// Custom data layout shared with M_VoxelCrumb: R, G, B (linear), Emissive.
	void SetInstanceColor(UInstancedStaticMeshComponent* ISM, int32 Index, const FLinearColor& Color, float Emissive)
	{
		const float Data[4] = { Color.R, Color.G, Color.B, Emissive };
		ISM->SetCustomData(Index, MakeArrayView(Data, 4), false);
	}

	template <typename TCrumb>
	FVoxCrumbKey MakeCrumbKey(const TCrumb& C)
	{
		FVoxCrumbKey Key;
		Key.Pos = C.Pos;
		Key.Vel = C.Vel;
		Key.Rot = C.Rot;
		Key.AngVel = C.AngVel;
		Key.Size = C.Size;
		Key.State = C.State;
		return Key;
	}
}

AVoxelDebris::AVoxelDebris()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeISM = [this, Root](const TCHAR* Name, bool bShadows)
	{
		UInstancedStaticMeshComponent* ISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetupAttachment(Root);
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetGenerateOverlapEvents(false);
		ISM->SetCanEverAffectNavigation(false);
		ISM->SetCastShadow(bShadows);
		ISM->bDisableCollision = true;
		ISM->NumCustomDataFloats = 4;
		ISM->SetMobility(EComponentMobility::Movable);
		ISM->bUseAsOccluder = false;
		// One huge bound: instances are everywhere, per-instance culling is not worth it here.
		ISM->SetBoundsScale(1.0f);
		return ISM;
	};
	CrumbISM = MakeISM(TEXT("Crumbs"), true);
	FxISM = MakeISM(TEXT("Fx"), false);

	Rng.Initialize(1234567);
}

void AVoxelDebris::BeginPlay()
{
	Super::BeginPlay();

	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	UStaticMesh* Cube = Lib ? Lib->GetCubeMesh() : nullptr;
	UMaterialInterface* Mat = Lib ? Lib->GetCrumbMaterial() : nullptr;

	auto Setup = [Cube, Mat](UInstancedStaticMeshComponent* ISM, int32 Count)
	{
		ISM->SetStaticMesh(Cube);
		if (Mat)
		{
			ISM->SetMaterial(0, Mat);
		}
		TArray<FTransform> Xfs;
		Xfs.Init(GHiddenXf, Count);
		ISM->PreAllocateInstancesMemory(Count);
		ISM->AddInstances(Xfs, false, true, false);
	};
	Setup(CrumbISM, MaxCrumbs);
	Setup(FxISM, MaxFx);

	Crumbs.SetNumZeroed(MaxCrumbs);
	Fx.SetNumZeroed(MaxFx);
	ActiveCrumbs.Reserve(MaxCrumbs);
	ActiveFx.Reserve(MaxFx);
}

void AVoxelDebris::ClearAll()
{
	for (int32 Index : ActiveCrumbs)
	{
		Crumbs[Index].State = 0;
		CrumbISM->UpdateInstanceTransform(Index, GHiddenXf, true, false, true);
	}
	// Resting crumbs are not in the active list: sweep the whole pool.
	for (int32 i = 0; i < Crumbs.Num(); ++i)
	{
		if (Crumbs[i].State != 0)
		{
			Crumbs[i].State = 0;
			CrumbISM->UpdateInstanceTransform(i, GHiddenXf, true, false, true);
		}
	}
	for (int32 Index : ActiveFx)
	{
		Fx[Index].bActive = false;
		FxISM->UpdateInstanceTransform(Index, GHiddenXf, true, false, true);
	}
	ActiveCrumbs.Reset();
	ActiveFx.Reset();
	Emitters.Reset();
	CrumbISM->MarkRenderStateDirty();
	FxISM->MarkRenderStateDirty();
	if (Observer)
	{
		Observer->OnDebrisCleared();
	}
}

void AVoxelDebris::SpawnCrumb(const FVector& Pos, const FVector& Vel, const FColor& Color, float Emissive, float SizeCm)
{
	if (Crumbs.Num() == 0)
	{
		return;
	}
	// Ring allocation: the oldest crumb is recycled when the pool is full.
	const int32 Index = CrumbCursor;
	CrumbCursor = (CrumbCursor + 1) % MaxCrumbs;

	FCrumb& C = Crumbs[Index];
	const bool bWasFlying = (C.State == 1 || C.State == 3);
	C.Pos = FVector3f(Pos);
	C.Vel = FVector3f(Vel);
	C.Rot = FQuat4f(FRotator3f(Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.f, 360.f)));
	C.AngVel = FVector3f(Rng.FRandRange(-12.f, 12.f), Rng.FRandRange(-12.f, 12.f), Rng.FRandRange(-12.f, 12.f));
	C.Size = SizeCm;
	C.Age = 0.0f;
	C.RestTime = 0.0f;
	C.State = 1;
	C.bOnDynamic = false;
	if (!bWasFlying)
	{
		ActiveCrumbs.Add(Index);
	}
	SetInstanceColor(CrumbISM, Index, FLinearColor::FromSRGBColor(Color), Emissive);
	if (Observer)
	{
		Observer->OnCrumbSpawned(Index, MakeCrumbKey(C), FLinearColor::FromSRGBColor(Color), Emissive);
	}
}

void AVoxelDebris::SpawnFxCube(const FVector& Pos, const FVector& Vel, float Size0, float Size1, float Life,
	const FLinearColor& Color0, const FLinearColor& Color1, float Emissive0, float Emissive1, float Gravity, float Drag)
{
	if (Fx.Num() == 0)
	{
		return;
	}
	const int32 Index = FxCursor;
	FxCursor = (FxCursor + 1) % MaxFx;

	FFxCube& F = Fx[Index];
	const bool bWasActive = F.bActive;
	F.Pos = FVector3f(Pos);
	F.Vel = FVector3f(Vel);
	F.Rot = FQuat4f(FRotator3f(Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.f, 360.f)));
	F.AngVel = FVector3f(Rng.FRandRange(-3.f, 3.f), Rng.FRandRange(-3.f, 3.f), Rng.FRandRange(-3.f, 3.f));
	F.Size0 = Size0;
	F.Size1 = Size1;
	F.Age = 0.0f;
	F.Life = FMath::Max(Life, 0.05f);
	F.Gravity = Gravity;
	F.Drag = Drag;
	F.Color0 = Color0;
	F.Color1 = Color1;
	F.Emissive0 = Emissive0;
	F.Emissive1 = Emissive1;
	F.bActive = true;
	if (!bWasActive)
	{
		ActiveFx.Add(Index);
	}
	if (Observer)
	{
		FVoxFxSpawn Spawn;
		Spawn.Pos = F.Pos;
		Spawn.Vel = F.Vel;
		Spawn.Rot = F.Rot;
		Spawn.AngVel = F.AngVel;
		Spawn.Size0 = F.Size0;
		Spawn.Size1 = F.Size1;
		Spawn.Life = F.Life;
		Spawn.Gravity = F.Gravity;
		Spawn.Drag = F.Drag;
		Spawn.Color0 = F.Color0;
		Spawn.Color1 = F.Color1;
		Spawn.Emissive0 = F.Emissive0;
		Spawn.Emissive1 = F.Emissive1;
		Observer->OnFxSpawned(Index, Spawn);
	}
}

void AVoxelDebris::SpawnExplosion(const FVector& Pos, float RadiusCm)
{
	const float R = RadiusCm;
	// A big blast gets more cubes, each a smaller share of the radius, and they last a little longer:
	// it should read as a fireball, not as a handful of giant blocks.
	const float Big = FMath::Clamp(R / 600.0f, 1.0f, 4.0f);
	const float Cube = 1.0f / FMath::Sqrt(Big);
	const float Linger = 1.0f + 0.2f * (Big - 1.0f);
	// Core flash.
	for (int32 i = 0, N = ScaledCount(FMath::RoundToInt32(26.0f * Big)); i < N; ++i)
	{
		const FVector Dir = Rng.VRand();
		SpawnFxCube(Pos + Dir * R * 0.1f, Dir * Rng.FRandRange(0.6f, 2.2f) * R + FVector(0, 0, R * 0.8f),
			Rng.FRandRange(0.18f, 0.34f) * R * Cube, 0.0f, Rng.FRandRange(0.35f, 0.75f) * Linger,
			FLinearColor(1.0f, 0.85f, 0.35f), FLinearColor(1.0f, 0.25f, 0.02f), 40.0f, 6.0f, -200.0f, 2.2f);
	}
	// Rolling fire.
	for (int32 i = 0, N = ScaledCount(FMath::RoundToInt32(34.0f * Big)); i < N; ++i)
	{
		const FVector Dir = Rng.VRand();
		SpawnFxCube(Pos + Dir * R * 0.25f, Dir * Rng.FRandRange(0.4f, 1.4f) * R + FVector(0, 0, R * 1.2f),
			Rng.FRandRange(0.12f, 0.26f) * R * Cube, Rng.FRandRange(0.02f, 0.08f) * R * Cube, Rng.FRandRange(0.6f, 1.3f) * Linger,
			FLinearColor(1.0f, 0.45f, 0.05f), FLinearColor(0.25f, 0.03f, 0.0f), 18.0f, 1.0f, -500.0f, 1.6f);
	}
	// Smoke column: small puffs that climb away quickly, so the wrecks underneath stay in view.
	for (int32 i = 0, N = ScaledCount(FMath::RoundToInt32(30.0f * Big)); i < N; ++i)
	{
		const FVector Dir = Rng.VRand();
		const float Grey = Rng.FRandRange(0.015f, 0.06f);
		SpawnFxCube(Pos + Dir * R * 0.25f, Dir * Rng.FRandRange(0.15f, 0.5f) * R + FVector(0, 0, R * Rng.FRandRange(1.4f, 2.6f)),
			Rng.FRandRange(0.06f, 0.11f) * R * Cube, Rng.FRandRange(0.12f, 0.2f) * R * Cube, Rng.FRandRange(1.1f, 2.2f),
			FLinearColor(Grey, Grey, Grey), FLinearColor(Grey * 2.0f, Grey * 2.0f, Grey * 2.0f), 0.0f, 0.0f, -450.0f, 1.0f);
	}
	SpawnSparks(Pos, FVector::UpVector, FMath::RoundToInt32(50.0f * Big), R * 4.0f);
}

void AVoxelDebris::SpawnShockwave(const FVector& Pos, float RadiusCm)
{
	const int32 Count = ScaledCount(FMath::Clamp(FMath::RoundToInt32(RadiusCm / 15.0f), 60, 220));
	const float Life = 0.55f;
	const float Drag = 2.0f;
	// With this drag a cube covers Speed / Drag * (1 - exp(-Drag * Life)) in its life: set the speed so that is the blast radius.
	const float Speed = RadiusCm * Drag / (1.0f - FMath::Exp(-Drag * Life));
	const float Start = Rng.FRandRange(0.0f, 2.0f * PI);
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = Start + 2.0f * PI * i / Count;
		const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		const float Size = RadiusCm * Rng.FRandRange(0.022f, 0.04f);
		// Bright at the start, dust by the end, and small enough that the wrecks behind it stay in view.
		SpawnFxCube(Pos + Dir * RadiusCm * 0.06f + FVector(0, 0, Size * 0.6f),
			Dir * Speed * Rng.FRandRange(0.9f, 1.0f) + FVector(0, 0, Speed * Rng.FRandRange(0.0f, 0.03f)),
			Size, Size * 1.6f, Life * Rng.FRandRange(0.85f, 1.0f),
			FLinearColor(1.0f, 0.82f, 0.5f), FLinearColor(0.36f, 0.33f, 0.3f), 4.0f, 0.0f, 0.0f, Drag);
	}
}

void AVoxelDebris::SpawnSparks(const FVector& Pos, const FVector& Dir, int32 Count, float Speed)
{
	Count = ScaledCount(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector D = (Dir * 0.6f + Rng.VRand()).GetSafeNormal();
		SpawnFxCube(Pos, D * Rng.FRandRange(0.3f, 1.0f) * Speed, Rng.FRandRange(3.0f, 7.0f), 0.0f, Rng.FRandRange(0.25f, 0.8f),
			FLinearColor(1.0f, 0.8f, 0.3f), FLinearColor(1.0f, 0.3f, 0.05f), 30.0f, 8.0f, 1400.0f, 0.6f);
	}
}

void AVoxelDebris::SpawnSmokePuff(const FVector& Pos, int32 Count, float SizeCm, const FColor& Color)
{
	Count = ScaledCount(Count);
	const FLinearColor C = FLinearColor::FromSRGBColor(Color);
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector D = Rng.VRand();
		SpawnFxCube(Pos + D * SizeCm * 0.5f, D * 60.0f + FVector(0, 0, Rng.FRandRange(120.0f, 320.0f)),
			SizeCm * Rng.FRandRange(0.5f, 0.9f), SizeCm * Rng.FRandRange(1.4f, 2.2f), Rng.FRandRange(1.2f, 2.6f),
			C, C * 1.6f, 0.0f, 0.0f, -120.0f, 0.9f);
	}
}

void AVoxelDebris::SpawnDust(const FVector& Pos, int32 Count, const FColor& Color)
{
	Count = ScaledCount(Count);
	const FLinearColor C = FLinearColor::FromSRGBColor(Color);
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector D = Rng.VRand();
		SpawnFxCube(Pos + D * 20.0f, D * Rng.FRandRange(80.0f, 380.0f) + FVector(0, 0, 80.0f),
			Rng.FRandRange(12.0f, 26.0f), Rng.FRandRange(30.0f, 60.0f), Rng.FRandRange(0.5f, 1.3f),
			C, C, 0.0f, 0.0f, 150.0f, 2.5f);
	}
}

void AVoxelDebris::SpawnFire(const FVector& Pos, int32 Count, float SizeCm)
{
	Count = ScaledCount(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector D = Rng.VRand();
		SpawnFxCube(Pos + D * SizeCm * 0.6f, FVector(D.X * 40.0f, D.Y * 40.0f, Rng.FRandRange(180.0f, 420.0f)),
			SizeCm * Rng.FRandRange(0.5f, 1.0f), 0.0f, Rng.FRandRange(0.35f, 0.8f),
			FLinearColor(1.0f, 0.6f, 0.1f), FLinearColor(0.8f, 0.08f, 0.0f), 22.0f, 3.0f, -250.0f, 0.8f);
	}
}

void AVoxelDebris::AddEmitter(USceneComponent* Attach, const FVector& LocalOffset, float Duration, float FireRate, float SmokeRate, float SizeCm)
{
	if (!Attach || Emitters.Num() >= 64)
	{
		return;
	}
	FVoxEmitter E;
	E.Attach = Attach;
	E.LocalOffset = LocalOffset;
	E.Remaining = Duration;
	E.FireRate = FireRate;
	E.SmokeRate = SmokeRate;
	E.SizeCm = SizeCm;
	Emitters.Add(E);
}

void AVoxelDebris::Tick(float DeltaSeconds)
{
	CSV_SCOPED_TIMING_STAT(Totalled, DebrisTick);
	Super::Tick(DeltaSeconds);
	++FrameCounter;
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	if (Dt <= 0.0f)
	{
		return;
	}
	TickEmitters(Dt);
	TickCrumbs(Dt);
	TickFx(Dt);
}

void AVoxelDebris::TickEmitters(float Dt)
{
	for (int32 i = Emitters.Num() - 1; i >= 0; --i)
	{
		FVoxEmitter& E = Emitters[i];
		E.Remaining -= Dt;
		USceneComponent* Comp = E.Attach.Get();
		if (E.Remaining <= 0.0f || !Comp)
		{
			Emitters.RemoveAtSwap(i);
			continue;
		}
		const FVector Pos = Comp->GetComponentTransform().TransformPosition(E.LocalOffset);
		E.Accum += Dt;
		const float Rate = E.FireRate + E.SmokeRate;
		if (Rate <= 0.0f)
		{
			continue;
		}
		const float Step = 1.0f / (Rate * DetailScale);
		while (E.Accum >= Step)
		{
			E.Accum -= Step;
			if (Rng.FRand() * Rate < E.FireRate)
			{
				SpawnFire(Pos, 1, E.SizeCm * 0.5f);
			}
			else
			{
				SpawnSmokePuff(Pos + FVector(0, 0, E.SizeCm), 1, E.SizeCm * 0.6f, FColor(38, 38, 40));
			}
		}
	}
}

void AVoxelDebris::TickCrumbs(float Dt)
{
	CSV_SCOPED_TIMING_STAT(Totalled, DebrisCrumbs);
	CSV_CUSTOM_STAT(Totalled, ActiveCrumbs, ActiveCrumbs.Num(), ECsvCustomStatOp::Set);
	UWorld* World = GetWorld();
	const float Gravity = World ? World->GetGravityZ() : -1400.0f;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VoxCrumb), false);
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_Vehicle);

	bool bAnyUpdated = false;
	for (int32 a = ActiveCrumbs.Num() - 1; a >= 0; --a)
	{
		const int32 Index = ActiveCrumbs[a];
		FCrumb& C = Crumbs[Index];
		C.Age += Dt;
		// The motion changed this frame, so a watcher needs a new key.
		bool bKey = false;

		if (C.State == 3)
		{
			// Shrinking away.
			C.Size -= Dt * 30.0f;
			if (C.Size <= 0.5f)
			{
				C.State = 0;
				if (Observer)
				{
					Observer->OnCrumbChanged(Index, MakeCrumbKey(C));
				}
				CrumbISM->UpdateInstanceTransform(Index, GHiddenXf, true, false, true);
				ActiveCrumbs.RemoveAtSwap(a, EAllowShrinking::No);
				bAnyUpdated = true;
				continue;
			}
		}
		else
		{
			C.Vel.Z += Gravity * Dt;
			FVector3f NewPos = C.Pos + C.Vel * Dt;
			const float Half = C.Size * 0.5f;
			bool bHit = false;
			FVector3f HitNormal = FVector3f::UpVector;
			bool bHitDynamic = false;

			// Each crumb traces on one frame in three; a floor plane catches anything that slips through.
			if (World && ((Index + FrameCounter) % 3) == 0)
			{
				const FVector Start(C.Pos);
				const FVector Delta = FVector(C.Vel) * Dt * 3.0f;
				const FVector End = Start + Delta + Delta.GetSafeNormal() * Half;
				FHitResult Hit;
				CSV_CUSTOM_STAT(Totalled, CrumbTraces, 1, ECsvCustomStatOp::Accumulate);
				if (World->LineTraceSingleByObjectType(Hit, Start, End, ObjParams, Params) && !Hit.bStartPenetrating)
				{
					// Only react if we would reach the surface this frame.
					const float Reach = (FVector(NewPos) - Start).Size() + Half;
					if (Hit.Distance <= Reach)
					{
						bHit = true;
						HitNormal = FVector3f(Hit.ImpactNormal);
						NewPos = FVector3f(Hit.ImpactPoint + Hit.ImpactNormal * Half);
						const UPrimitiveComponent* Comp = Hit.GetComponent();
						bHitDynamic = Comp && Comp->Mobility == EComponentMobility::Movable && Comp->IsSimulatingPhysics();
					}
				}
			}
			if (!bHit && NewPos.Z < Half)
			{
				bHit = true;
				HitNormal = FVector3f::UpVector;
				NewPos.Z = Half;
			}

			if (bHit)
			{
				const float Vn = FVector3f::DotProduct(C.Vel, HitNormal);
				if (Vn < 0.0f)
				{
					const FVector3f Tangential = C.Vel - HitNormal * Vn;
					C.Vel = Tangential * 0.62f - HitNormal * Vn * 0.28f;
					C.AngVel *= 0.55f;
					bKey = true;
				}
				if (HitNormal.Z > 0.6f && C.Vel.SizeSquared() < 90.0f * 90.0f)
				{
					bKey = true;
					// Settle flat on its nearest face.
					C.State = 2;
					C.Vel = FVector3f::ZeroVector;
					C.bOnDynamic = bHitDynamic;
					const FRotator3f R = C.Rot.Rotator();
					C.Rot = FQuat4f(FRotator3f(0.0f, R.Yaw, 0.0f));
				}
			}
			C.Pos = NewPos;

			if (C.State == 1)
			{
				const float AngSpeed = C.AngVel.Size();
				if (AngSpeed > KINDA_SMALL_NUMBER)
				{
					C.Rot = (FQuat4f(C.AngVel / AngSpeed, AngSpeed * Dt) * C.Rot).GetNormalized();
				}
				if (C.Age > 12.0f || C.Pos.Z < -2000.0f)
				{
					C.State = 3;
					bKey = true;
				}
			}
		}

		CrumbISM->UpdateInstanceTransform(Index,
			FTransform(FQuat(C.Rot), FVector(C.Pos), FVector(C.Size * 0.01f)), true, false, false);
		bAnyUpdated = true;

		if (C.State == 2)
		{
			if (C.bOnDynamic)
			{
				// Resting on something that can move away: fade out instead of floating.
				C.State = 3;
				bKey = true;
			}
			else
			{
				ActiveCrumbs.RemoveAtSwap(a, EAllowShrinking::No);
			}
		}
		if (bKey && Observer)
		{
			Observer->OnCrumbChanged(Index, MakeCrumbKey(C));
		}
	}

	if (bAnyUpdated)
	{
		CrumbISM->MarkRenderStateDirty();
	}
}

void AVoxelDebris::TickFx(float Dt)
{
	CSV_SCOPED_TIMING_STAT(Totalled, DebrisFx);
	CSV_CUSTOM_STAT(Totalled, ActiveFx, ActiveFx.Num(), ECsvCustomStatOp::Set);
	bool bAnyUpdated = false;
	for (int32 a = ActiveFx.Num() - 1; a >= 0; --a)
	{
		const int32 Index = ActiveFx[a];
		FFxCube& F = Fx[Index];
		F.Age += Dt;
		bAnyUpdated = true;
		if (F.Age >= F.Life)
		{
			F.bActive = false;
			FxISM->UpdateInstanceTransform(Index, GHiddenXf, true, false, true);
			ActiveFx.RemoveAtSwap(a, EAllowShrinking::No);
			continue;
		}
		const float T = F.Age / F.Life;
		F.Vel.Z -= F.Gravity * Dt;
		F.Vel *= FMath::Max(0.0f, 1.0f - F.Drag * Dt);
		F.Pos += F.Vel * Dt;
		if (F.Pos.Z < 2.0f && F.Gravity > 0.0f)
		{
			F.Pos.Z = 2.0f;
			F.Vel.Z = FMath::Abs(F.Vel.Z) * 0.3f;
		}
		const float AngSpeed = F.AngVel.Size();
		if (AngSpeed > KINDA_SMALL_NUMBER)
		{
			F.Rot = (FQuat4f(F.AngVel / AngSpeed, AngSpeed * Dt) * F.Rot).GetNormalized();
		}
		// Ease the size so cubes pop in and shrink out instead of vanishing.
		float Size = FMath::Lerp(F.Size0, F.Size1, T);
		Size *= FMath::Min(1.0f, T * 12.0f) * FMath::Min(1.0f, (1.0f - T) * 5.0f);
		FxISM->UpdateInstanceTransform(Index,
			FTransform(FQuat(F.Rot), FVector(F.Pos), FVector(FMath::Max(Size, 0.01f) * 0.01f)), true, false, false);
		SetInstanceColor(FxISM, Index, FMath::Lerp(F.Color0, F.Color1, T), FMath::Lerp(F.Emissive0, F.Emissive1, T));
	}
	if (bAnyUpdated)
	{
		FxISM->MarkRenderStateDirty();
	}
}
