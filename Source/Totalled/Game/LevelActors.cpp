#include "Game/LevelActors.h"
#include "Game/TotalledGround.h"
#include "Game/TotalledAudio.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

FString MakeScoreName(FName ModelName)
{
	FString S = ModelName.ToString().ToUpper();
	// Drop a trailing variant letter or number: SHOP_TERRACE_A, PED_03.
	int32 Under = INDEX_NONE;
	if (S.FindLastChar(TEXT('_'), Under) && S.Len() - Under <= 3)
	{
		S.LeftInline(Under);
	}
	S.ReplaceInline(TEXT("_"), TEXT(" "));
	return S;
}

// ---------------------------------------------------------------------------------------------
// Structure

AVoxelStructure::AVoxelStructure()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool AVoxelStructure::InitStructure(FName InModelName)
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	TSharedPtr<const FVoxelModel> Model = Lib ? Lib->FindModel(InModelName) : nullptr;
	if (!Model.IsValid())
	{
		return false;
	}
	ModelName = InModelName;
	DisplayName = MakeScoreName(InModelName);
	BaseValue = Model->Value;

	const FIntVector Dim = Model->Grid.Dim;
	const FIntVector Pivot(Dim.X / 2, Dim.Y / 2, 0);
	HalfSize = FVector(Dim) * Vox::Size * 0.5;
	{
		// Things that span or stand over the road are part of the scene being watched: they only ever go half see-through.
		const FString Name = InModelName.ToString();
		FadeScale = (Name.StartsWith(TEXT("overpass")) || Name.StartsWith(TEXT("gantry")) || Name.StartsWith(TEXT("billboard"))) ? 0.55f : 1.0f;
	}

	TSharedRef<FVoxPaletteLUT> LUT = MakeShared<FVoxPaletteLUT>();
	Model->BuildLUT(*LUT, nullptr);

	const int32 NX = FMath::Max(1, FMath::RoundToInt32(Dim.X / 30.0f));
	const int32 NY = FMath::Max(1, FMath::RoundToInt32(Dim.Y / 30.0f));
	const float KgPerVoxel = 9.0f;

	for (int32 By = 0; By < NY; ++By)
	{
		for (int32 Bx = 0; Bx < NX; ++Bx)
		{
			const FIntVector Lo(Bx * Dim.X / NX, By * Dim.Y / NY, 0);
			const FIntVector Hi((Bx + 1) * Dim.X / NX, (By + 1) * Dim.Y / NY, Dim.Z);

			// Trim the bay to what is actually there.
			int32 TopZ = 0;
			int32 Solid = 0;
			for (int32 Z = 0; Z < Dim.Z; ++Z)
			{
				for (int32 Y = Lo.Y; Y < Hi.Y; ++Y)
				{
					for (int32 X = Lo.X; X < Hi.X; ++X)
					{
						if (Model->Grid.Cells[Model->Grid.Index(X, Y, Z)] != 0)
						{
							++Solid;
							TopZ = Z + 1;
						}
					}
				}
			}
			if (Solid == 0)
			{
				continue;
			}

			FVoxelGrid Sub;
			Sub.Init(FIntVector(Hi.X - Lo.X, Hi.Y - Lo.Y, TopZ));
			for (int32 Z = 0; Z < TopZ; ++Z)
			{
				for (int32 Y = Lo.Y; Y < Hi.Y; ++Y)
				{
					const int32 Src = Model->Grid.Index(Lo.X, Y, Z);
					const int32 Dst = Sub.Index(0, Y - Lo.Y, Z);
					FMemory::Memcpy(&Sub.Cells[Dst], &Model->Grid.Cells[Src], Hi.X - Lo.X);
				}
			}

			// A bay with parts held up only by its neighbours (a canopy, a sign) cannot use the ground rule.
			TArray<int32> Labels;
			TArray<int32> Sizes;
			const int32 NumLabels = VoxelMesher::LabelComponents(Sub, Labels, Sizes);
			TArray<bool> Grounded;
			Grounded.Init(false, NumLabels);
			const int32 LayerCount = Sub.Dim.X * Sub.Dim.Y;
			for (int32 I = 0; I < LayerCount; ++I)
			{
				if (Labels[I] > 0)
				{
					Grounded[Labels[I] - 1] = true;
				}
			}
			const bool bAllGrounded = !Grounded.Contains(false);

			UVoxelBodyComponent* Bay = NewObject<UVoxelBodyComponent>(this);
			Bay->SetupAttachment(GetRootComponent());
			Bay->RegisterComponent();
			Bay->bAnchored = bAllGrounded;
			Bay->bFillCollision = false;
			Bay->MaxCollisionBoxes = 44;
			Bay->ImpulsePerVoxel = 5600.0f;
			Bay->MinImpulse = 260000.0f;
			Bay->MaxCarvePerHit = 1300;
			Bay->InitFromGrid(MoveTemp(Sub), LUT, FVector(Pivot - Lo), KgPerVoxel);
			Bay->SetMaterial(0, Lib->GetFadeMaterial());
			Bay->OnDamaged.AddUObject(this, &AVoxelStructure::HandleBayDamaged);
			InitialSolid += Bay->InitialSolid;
			Bays.Add(Bay);
		}
	}
	return Bays.Num() > 0;
}

void AVoxelStructure::HandleBayDamaged(UVoxelBodyComponent* Body, const FVoxDamageEvent& Event)
{
	bDamaged = true;
	if (Event.Removed > 40)
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->PlayVariantAt(TEXT("brick_crumble"), 2, Event.WorldPoint, FMath::Clamp(Event.Removed / 400.0f, 0.4f, 1.0f));
		}
	}
	if (Event.Glass > 6)
	{
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			Audio->PlayVariantAt(TEXT("glass_smash"), 3, Event.WorldPoint, 0.8f);
		}
	}
}

float AVoxelStructure::GetDamageFraction() const
{
	if (InitialSolid <= 0)
	{
		return 0.0f;
	}
	int32 Current = 0;
	for (const UVoxelBodyComponent* Bay : Bays)
	{
		Current += Bay ? Bay->CurrentSolid : 0;
	}
	return 1.0f - (float)Current / (float)InitialSolid;
}

float AVoxelStructure::GetDamageValue() const
{
	if (!bDamaged)
	{
		return 0.0f;
	}
	// Buildings are worth far more than vehicles, so they pay out strictly by how much is gone.
	return BaseValue * FMath::Clamp(GetDamageFraction() * 1.5f, 0.0f, 1.0f);
}

FBox AVoxelStructure::GetWorldBox() const
{
	const FVector Centre = GetCentre();
	const FQuat Rot = GetActorQuat();
	const FVector AxisX = Rot.GetAxisX() * HalfSize.X;
	const FVector AxisY = Rot.GetAxisY() * HalfSize.Y;
	const FVector Extent(FMath::Abs(AxisX.X) + FMath::Abs(AxisY.X), FMath::Abs(AxisX.Y) + FMath::Abs(AxisY.Y), HalfSize.Z);
	return FBox(Centre - Extent, Centre + Extent);
}

bool AVoxelStructure::LineThroughBox(const FVector& A, const FVector& B, double Margin, double& OutEnter, double& OutExit) const
{
	// Work in the building's own frame, where its box is square to the axes.
	const FVector Centre = GetCentre();
	const FQuat Rot = GetActorQuat();
	const FVector LocalA = Rot.UnrotateVector(A - Centre);
	const FVector Along = Rot.UnrotateVector(B - A);
	const double Length = Along.Size();
	if (Length < 1.0)
	{
		return false;
	}
	const FVector Half = HalfSize + FVector(Margin);
	double T0 = 0.0;
	double T1 = 1.0;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		const double Start = LocalA[Axis];
		const double Step = Along[Axis];
		if (FMath::Abs(Step) < 1.0e-6)
		{
			if (FMath::Abs(Start) > Half[Axis])
			{
				return false;
			}
			continue;
		}
		double Near = (-Half[Axis] - Start) / Step;
		double Far = (Half[Axis] - Start) / Step;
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
	OutExit = T1 * Length;
	return true;
}

bool AVoxelStructure::OverFootprint(const FVector& Point, double Margin) const
{
	const FVector Local = GetActorQuat().UnrotateVector(Point - GetCentre());
	return FMath::Abs(Local.X) <= HalfSize.X + Margin && FMath::Abs(Local.Y) <= HalfSize.Y + Margin;
}

bool AVoxelStructure::HoldsPoint(const FVector& Point, double Margin) const
{
	const FVector Local = GetActorQuat().UnrotateVector(Point - GetCentre());
	return FMath::Abs(Local.X) <= HalfSize.X + Margin && FMath::Abs(Local.Y) <= HalfSize.Y + Margin && FMath::Abs(Local.Z) <= HalfSize.Z + Margin;
}

void AVoxelStructure::UpdateFade(float Target, float Dt)
{
	if (Target > 0.0f)
	{
		FadeHold = 0.35f;
		FadeHeld = Target;
	}
	else if (FadeHold > 0.0f)
	{
		FadeHold -= Dt;
		Target = FadeHeld;
	}
	Target *= FadeScale;
	Fade = FMath::FInterpConstantTo(Fade, Target, Dt, 3.5f);
	if (FMath::Abs(Fade - FadeApplied) > 0.01f || (Fade != FadeApplied && (Fade == 0.0f || Fade == Target)))
	{
		FadeApplied = Fade;
		for (UVoxelBodyComponent* Bay : Bays)
		{
			if (Bay)
			{
				Bay->SetCustomPrimitiveDataFloat(0, Fade);
			}
		}
	}
}

FVector AVoxelStructure::GetCentre() const
{
	return GetActorLocation() + FVector(0.0, 0.0, HalfSize.Z);
}

// ---------------------------------------------------------------------------------------------
// Prop

AVoxelProp::AVoxelProp()
{
	PrimaryActorTick.bCanEverTick = false;
	Body = CreateDefaultSubobject<UVoxelBodyComponent>(TEXT("Body"));
	SetRootComponent(Body);
}

bool AVoxelProp::InitProp(FName InModelName, const FColor* Tint)
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	TSharedPtr<const FVoxelModel> Model = Lib ? Lib->FindModel(InModelName) : nullptr;
	if (!Model.IsValid())
	{
		return false;
	}
	ModelName = InModelName;
	DisplayName = MakeScoreName(InModelName);
	BaseValue = Model->Value;

	Body->ImpulsePerVoxel = 2400.0f;
	Body->MinImpulse = 60000.0f;
	Body->MaxCarvePerHit = 300;
	Body->MaxCollisionBoxes = 6;
	Body->InitFromModel(Model.ToSharedRef(), Tint);
	Body->OnDamaged.AddUObject(this, &AVoxelProp::HandleDamaged);

	Body->SetLinearDamping(0.05f);
	Body->SetAngularDamping(0.4f);
	Body->SetSimulatePhysics(true);
	Body->PutRigidBodyToSleep();
	StartTransform = GetActorTransform();
	return true;
}

bool AVoxelProp::IsDisturbed() const
{
	if (bExploded || Body->GetDamageFraction() > 0.01f)
	{
		return true;
	}
	const FTransform Now = Body->GetComponentTransform();
	return FVector::DistSquared(Now.GetLocation(), StartTransform.GetLocation()) > FMath::Square(35.0)
		|| FVector::DotProduct(Now.GetUnitAxis(EAxis::Z), StartTransform.GetUnitAxis(EAxis::Z)) < 0.9;
}

float AVoxelProp::GetDamageValue() const
{
	if (!IsDisturbed())
	{
		return 0.0f;
	}
	if (bExploded)
	{
		return BaseValue;
	}
	return BaseValue * FMath::Clamp(0.5f + Body->GetDamageFraction() * 2.0f, 0.0f, 1.0f);
}

void AVoxelProp::HandleDamaged(UVoxelBodyComponent* InBody, const FVoxDamageEvent& Event)
{
	FuelLost += Event.Fuel;
	if (Event.Fuel > 0 && !bExploded && !FuseTimer.IsValid())
	{
		// Anything holding fuel goes up shortly after it is breached.
		const float Fuse = 0.25f + (GetTypeHash(GetActorLocation()) % 100) * 0.007f;
		GetWorldTimerManager().SetTimer(FuseTimer, this, &AVoxelProp::Explode, Fuse, false);
		if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
		{
			if (AVoxelDebris* Debris = VW->GetDebris())
			{
				Debris->AddEmitter(Body, FVector(0.0f, 0.0f, 40.0f), Fuse + 0.2f, 14.0f, 4.0f, 50.0f);
			}
		}
	}
}

void AVoxelProp::Explode()
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
	{
		const float Size = FMath::Clamp(Body->InitialSolid / 500.0f, 0.6f, 1.6f);
		VW->Explode(Body->Bounds.Origin, 620.0f * Size, 900.0f * Size, this);
		if (AVoxelDebris* Debris = VW->GetDebris())
		{
			Debris->AddEmitter(Body, FVector(0.0f, 0.0f, 30.0f), 9.0f, 6.0f, 6.0f, 60.0f);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Pedestrian

AVoxelPed::AVoxelPed()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool AVoxelPed::InitPed(const FString& BaseName, const TArray<FVector2D>& InRoute, float InStartDist, float InSpeed, bool bReverse, int32 InSeed)
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!Lib || InRoute.Num() < 2)
	{
		return false;
	}
	static const TCHAR* Suffix[4] = { TEXT("_stand"), TEXT("_walk_a"), TEXT("_walk_b"), TEXT("_dive") };
	for (int32 i = 0; i < 4; ++i)
	{
		TSharedPtr<const FVoxelModel> Model = Lib->FindModel(FName(*(BaseName + Suffix[i])));
		if (!Model.IsValid())
		{
			if (i == 0)
			{
				return false;
			}
			// Missing poses fall back to standing.
			Poses.Add(Poses[0]);
			PoseHalfHeight.Add(PoseHalfHeight[0]);
			continue;
		}
		UDynamicMeshComponent* Comp = NewObject<UDynamicMeshComponent>(this);
		Comp->SetupAttachment(GetRootComponent());
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->RegisterComponent();
		VoxelMesher::SetupVisual(Comp, *Model, nullptr, Lib->GetVoxelMaterial());
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetVisibility(false);
		Poses.Add(Comp);
		PoseHalfHeight.Add(Model->Grid.Dim.Z * Vox::Size * 0.5f);
	}

	Route = InRoute;
	RouteCum.Reset();
	RouteCum.Add(0.0f);
	RouteLen = 0.0f;
	for (int32 i = 1; i < Route.Num(); ++i)
	{
		RouteLen += (float)FVector2D::Distance(Route[i - 1], Route[i]);
		RouteCum.Add(RouteLen);
	}
	RouteDist = FMath::Clamp(InStartDist, 0.0f, RouteLen);
	RouteDir = bReverse ? -1.0f : 1.0f;
	WalkSpeed = InSpeed;
	Seed = InSeed;
	AnimTime = (InSeed % 10) * 0.07f;
	ThreatTimer = (InSeed % 7) * 0.015f;
	SetPose(1);
	Tick(0.0f);
	return true;
}

void AVoxelPed::SetPose(int32 Index)
{
	if (Index == CurrentPose || !Poses.IsValidIndex(Index))
	{
		return;
	}
	if (Poses.IsValidIndex(CurrentPose) && Poses[CurrentPose] != Poses[Index])
	{
		Poses[CurrentPose]->SetVisibility(false);
	}
	CurrentPose = Index;
	Poses[Index]->SetVisibility(true);
	Poses[Index]->SetRelativeLocation(FVector(0.0f, 0.0f, PoseHalfHeight[Index]));
}

void AVoxelPed::Alarm(const FVector& Where)
{
	if (State == EState::Walk && AlarmDelay < 0.0f)
	{
		FleeFrom = FVector2D(Where.X, Where.Y);
		// Nearer people react sooner.
		const float Dist = (float)FVector2D::Distance(Pos, FleeFrom);
		AlarmDelay = 0.15f + Dist / 6000.0f + (Seed % 9) * 0.06f;
	}
}

void AVoxelPed::StartDive(const FVector& Away)
{
	bScared = true;
	bDived = true;
	State = EState::Dive;
	StateTime = 0.0f;
	DiveFrom = Pos;
	const FVector2D Dir = FVector2D(Away.X, Away.Y).GetSafeNormal();
	DiveTo = Pos + Dir * 300.0f;
	Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
	SetPose(3);
	if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
	{
		Audio->PlayAt(TEXT("crowd_panic"), GetActorLocation(), 0.5f, 0.9f + (Seed % 5) * 0.06f);
	}
}

void AVoxelPed::CheckThreats()
{
	if (!Threats || State == EState::Dive)
	{
		return;
	}
	for (const FPedThreat& T : *Threats)
	{
		const FVector2D Rel(Pos.X - T.Pos.X, Pos.Y - T.Pos.Y);
		const FVector2D V(T.Vel.X, T.Vel.Y);
		const double Speed2 = V.SizeSquared();
		if (Rel.SizeSquared() > FMath::Square(2600.0))
		{
			continue;
		}
		// Where will it be when it is closest to me, within the next second or so?
		const double TClosest = Speed2 > 1.0 ? FMath::Clamp(FVector2D::DotProduct(Rel, V) / Speed2, 0.0, 1.1) : 0.0;
		const FVector2D Miss = Rel - V * TClosest;
		const double Clear = T.Radius + 140.0;
		if (Miss.SizeSquared() < Clear * Clear)
		{
			// Leap sideways off its path, to whichever side I am already on.
			FVector2D Side(-V.Y, V.X);
			if (Side.IsNearlyZero())
			{
				Side = Rel;
			}
			if (FVector2D::DotProduct(Side, Rel) < 0.0)
			{
				Side = -Side;
			}
			StartDive(FVector(Side.X, Side.Y, 0.0));
			FleeFrom = FVector2D(T.Pos.X, T.Pos.Y);
			return;
		}
		if ((State == EState::Walk || State == EState::Cower) && Rel.SizeSquared() < FMath::Square(1500.0))
		{
			bScared = true;
			State = EState::Flee;
			StateTime = 0.0f;
			FleeFrom = FVector2D(T.Pos.X, T.Pos.Y);
		}
	}
}

void AVoxelPed::FaceDirection(const FVector2D& Dir, float Dt)
{
	if (!Dir.IsNearlyZero())
	{
		const float Want = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		Yaw = FMath::FixedTurn(Yaw, Want, 540.0f * Dt);
	}
}

void AVoxelPed::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	StateTime += Dt;
	AnimTime += Dt;
	float Hop = 0.0f;

	ThreatTimer -= Dt;
	if (ThreatTimer <= 0.0f)
	{
		ThreatTimer = 0.08f;
		CheckThreats();
	}
	if (AlarmDelay >= 0.0f && State == EState::Walk)
	{
		AlarmDelay -= Dt;
		if (AlarmDelay < 0.0f)
		{
			bScared = true;
			State = EState::Flee;
			StateTime = 0.0f;
		}
	}

	switch (State)
	{
	case EState::Walk:
	{
		RouteDist += WalkSpeed * RouteDir * Dt;
		if (RouteDist >= RouteLen)
		{
			RouteDist = RouteLen;
			RouteDir = -1.0f;
		}
		else if (RouteDist <= 0.0f)
		{
			RouteDist = 0.0f;
			RouteDir = 1.0f;
		}
		int32 Seg = 1;
		while (Seg < RouteCum.Num() - 1 && RouteCum[Seg] < RouteDist)
		{
			++Seg;
		}
		const float SegLen = FMath::Max(RouteCum[Seg] - RouteCum[Seg - 1], 1.0f);
		Pos = FMath::Lerp(Route[Seg - 1], Route[Seg], (RouteDist - RouteCum[Seg - 1]) / SegLen);
		FaceDirection((Route[Seg] - Route[Seg - 1]) * RouteDir, Dt);
		SetPose(FMath::Fmod(AnimTime, 0.56f) < 0.28f ? 1 : 2);
		break;
	}
	case EState::Flee:
	{
		const FVector2D Dir = (Pos - FleeFrom).GetSafeNormal();
		Pos += Dir * 430.0f * Dt;
		FaceDirection(Dir, Dt);
		SetPose(FMath::Fmod(AnimTime, 0.28f) < 0.14f ? 1 : 2);
		if (StateTime > 3.2f + (Seed % 5) * 0.4f)
		{
			State = EState::Cower;
			StateTime = 0.0f;
		}
		break;
	}
	case EState::Dive:
	{
		const float K = FMath::Clamp(StateTime / 0.42f, 0.0f, 1.0f);
		Pos = FMath::Lerp(DiveFrom, DiveTo, K);
		Hop = FMath::Sin(K * PI) * 70.0f;
		if (K >= 1.0f)
		{
			State = EState::Down;
			StateTime = 0.0f;
		}
		break;
	}
	case EState::Down:
		if (StateTime > 1.3f + (Seed % 4) * 0.25f)
		{
			State = EState::Flee;
			StateTime = 0.0f;
		}
		break;
	case EState::Cower:
		SetPose(0);
		// Still watching: run again if trouble comes back.
		break;
	}

	const float GroundZ = Ground.IsValid() ? Ground->GetHeightAt(Pos) : 0.0f;
	SetActorLocationAndRotation(FVector(Pos.X, Pos.Y, GroundZ + Hop), FRotator(0.0f, Yaw, 0.0f));
}
