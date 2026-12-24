#include "Game/VoxelVehicle.h"
#include "Game/TotalledAudio.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/AudioComponent.h"

namespace
{
	const FName GroundTag(TEXT("Ground"));

	/** -TotalledDebug logs why each vehicle left its lane. */
	bool DebugCauses()
	{
		static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("TotalledDebug"));
		return bOn;
	}

	struct FCategoryTuning
	{
		float Accel;
		float ComfortDecel;
		float PanicDecel;
		float BlastRadius;
		float BlastStrength;
		float ImpulsePerVoxel;
		int32 MaxCarve;
		int32 MaxBoxes;
	};

	FCategoryTuning GetTuning(FName Category, FName ModelName)
	{
		const FString Cat = Category.ToString();
		if (ModelName == TEXT("trailer_tanker"))
		{
			return { 140.0f, 260.0f, 420.0f, 2100.0f, 2100.0f, 5200.0f, 1500, 26 };
		}
		if (Cat == TEXT("train"))
		{
			// A loaded train cannot stop for whatever is on the crossing: it barely slows, and a tank wagon goes up like a tanker.
			const bool bTank = ModelName.ToString().Contains(TEXT("tank"));
			return { 60.0f, 110.0f, 130.0f, bTank ? 2100.0f : 1100.0f, bTank ? 2100.0f : 1300.0f, 6000.0f, 1600, 30 };
		}
		if (Cat == TEXT("bus"))
		{
			return { 170.0f, 280.0f, 470.0f, 950.0f, 1150.0f, 5000.0f, 1400, 26 };
		}
		if (Cat == TEXT("truck") || Cat == TEXT("trailer"))
		{
			return { 150.0f, 260.0f, 430.0f, 900.0f, 1100.0f, 5200.0f, 1400, 26 };
		}
		if (Cat == TEXT("van") || Cat == TEXT("taxi"))
		{
			return { 230.0f, 330.0f, 620.0f, 760.0f, 1000.0f, 3600.0f, 1000, 20 };
		}
		if (Cat == TEXT("bike"))
		{
			return { 380.0f, 380.0f, 700.0f, 380.0f, 500.0f, 2600.0f, 200, 6 };
		}
		return { 260.0f, 340.0f, 680.0f, 680.0f, 950.0f, 3200.0f, 900, 18 };
	}

	FString MakeDisplayName(FName ModelName)
	{
		static const TMap<FName, FString> Names =
		{
			{ TEXT("player_coupe"), TEXT("YOUR CAR") },
			{ TEXT("hatchback"), TEXT("HATCHBACK") },
			{ TEXT("saloon"), TEXT("SALOON") },
			{ TEXT("estate"), TEXT("ESTATE CAR") },
			{ TEXT("suv"), TEXT("4X4") },
			{ TEXT("pickup"), TEXT("PICKUP TRUCK") },
			{ TEXT("black_cab"), TEXT("BLACK CAB") },
			{ TEXT("van"), TEXT("WHITE VAN") },
			{ TEXT("ice_cream_van"), TEXT("ICE CREAM VAN") },
			{ TEXT("bus_single"), TEXT("SINGLE-DECKER BUS") },
			{ TEXT("bus_double"), TEXT("DOUBLE-DECKER BUS") },
			{ TEXT("coach"), TEXT("COACH") },
			{ TEXT("truck_rigid"), TEXT("BOX LORRY") },
			{ TEXT("truck_cab"), TEXT("LORRY CAB") },
			{ TEXT("trailer_box"), TEXT("LORRY TRAILER") },
			{ TEXT("trailer_tanker"), TEXT("FUEL TANKER") },
			{ TEXT("motorbike"), TEXT("MOTORBIKE") },
			{ TEXT("scooter"), TEXT("DELIVERY SCOOTER") },
		};
		if (const FString* Found = Names.Find(ModelName))
		{
			return *Found;
		}
		return ModelName.ToString().ToUpper().Replace(TEXT("_"), TEXT(" "));
	}

	int32 CountSolidIn(const FVoxelGrid& Grid, const FIntVector& Lo, const FIntVector& Hi)
	{
		int32 Count = 0;
		for (int32 Z = Lo.Z; Z <= Hi.Z; ++Z)
		{
			for (int32 Y = Lo.Y; Y <= Hi.Y; ++Y)
			{
				for (int32 X = Lo.X; X <= Hi.X; ++X)
				{
					Count += Grid.Solid(X, Y, Z) ? 1 : 0;
				}
			}
		}
		return Count;
	}
}

AVoxelVehicle::AVoxelVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	Body = CreateDefaultSubobject<UVoxelBodyComponent>(TEXT("Body"));
	SetRootComponent(Body);
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	AutoPossessAI = EAutoPossessAI::Disabled;
}

bool AVoxelVehicle::InitVehicle(FName InModelName, const FColor* Tint)
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!Lib)
	{
		return false;
	}
	Model = Lib->FindModel(InModelName);
	if (!Model.IsValid())
	{
		return false;
	}

	ModelName = InModelName;
	Category = Model->Category;
	DisplayName = MakeDisplayName(ModelName);
	BaseValue = Model->Value;
	MassKg = Model->MassKg;
	HalfLength = Model->Grid.Dim.X * Vox::Size * 0.5f;
	HalfWidth = Model->Grid.Dim.Y * Vox::Size * 0.5f;
	BodyHeight = Model->Grid.Dim.Z * Vox::Size;

	const FCategoryTuning Tune = GetTuning(Category, ModelName);
	Body->ImpulsePerVoxel = Tune.ImpulsePerVoxel;
	Body->MaxCarvePerHit = Tune.MaxCarve;
	Body->MaxCollisionBoxes = Tune.MaxBoxes;

	// Wheels: a visual mesh each, plus a collision sphere on the body.
	const FVector Pivot = Model->DefaultPivotVox();
	Wheels.Reset();
	for (const FVoxWheelDef& Def : Model->Wheels)
	{
		TSharedPtr<const FVoxelModel> WheelModel = Lib->FindModel(Def.Model);
		if (!WheelModel.IsValid())
		{
			continue;
		}
		FWheel W;
		W.LocalPos = (Def.PosVox - Pivot) * Vox::Size;
		W.Radius = WheelModel->Grid.Dim.X * Vox::Size * 0.5f;
		W.bSteer = Def.bSteer;
		W.bDrive = Def.bDrive;
		// Body cells the wheel hangs from: just inboard of the wheel and above the axle.
		const int32 Inboard = Def.PosVox.Y < Model->Grid.Dim.Y * 0.5 ? 3 : -3;
		W.MountCell = FIntVector(FMath::FloorToInt32(Def.PosVox.X), FMath::FloorToInt32(Def.PosVox.Y) + Inboard, FMath::FloorToInt32(Def.PosVox.Z) + 1);
		Wheels.Add(W);

		UDynamicMeshComponent* Visual = NewObject<UDynamicMeshComponent>(this);
		Visual->SetupAttachment(Body);
		Visual->SetRelativeLocation(W.LocalPos);
		Visual->SetMobility(EComponentMobility::Movable);
		Visual->RegisterComponent();
		VoxelMesher::SetupVisual(Visual, *WheelModel, nullptr, Lib->GetVoxelMaterial());
		WheelVisuals.Add(Visual);
	}

	Body->ExtraSpheres.Reset();
	for (const FWheel& W : Wheels)
	{
		FKSphereElem Sphere;
		Sphere.Center = W.LocalPos;
		Sphere.Radius = W.Radius;
		Body->ExtraSpheres.Add(Sphere);
	}

	Body->InitFromModel(Model.ToSharedRef(), Tint);
	Body->OnImpact.AddUObject(this, &AVoxelVehicle::HandleBodyImpact);
	Body->OnDamaged.AddUObject(this, &AVoxelVehicle::HandleBodyDamaged);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	// Bodies that end up overlapping ease apart rather than firing each other across the map.
	Body->GetBodyInstance()->SetMaxDepenetrationVelocity(350.0f);
	return true;
}

void AVoxelVehicle::ApplyPlayerTune(const FPlayerTune& InTune, const FString& InNoun)
{
	DriveTune = InTune;
	DisplayName = FString::Printf(TEXT("YOUR %s"), *InNoun);
	if (!DriveTune.bBike)
	{
		return;
	}

	// A two wheeler has no wheel models. Four invisible outriggers carry it on the same suspension as everything else,
	// and TickDriven leans it into corners with a roll stabiliser.
	const float CentreY = Model->Grid.Dim.Y % 2 == 0 ? 0.0f : 0.5f * Vox::Size;
	for (int32 i = 0; i < 4; ++i)
	{
		FWheel W;
		const float SideX = (i & 1) ? DriveTune.OutriggerX : -DriveTune.OutriggerX;
		const float SideY = (i & 2) ? DriveTune.OutriggerY : -DriveTune.OutriggerY;
		// The frame rides a little above the road, so that leaning does not dig the tyres into it.
		W.LocalPos = FVector(SideX, CentreY + SideY, DriveTune.OutriggerRadius - DriveTune.OutriggerClearance);
		W.Radius = DriveTune.OutriggerRadius;
		W.bSteer = SideX > 0.0f;
		W.bDrive = SideX < 0.0f;
		W.bVirtual = true;
		Wheels.Add(W);
	}

	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (Lib && !DriveTune.RiderModel.IsNone())
	{
		RiderModelData = Lib->FindModel(DriveTune.RiderModel);
		if (RiderModelData.IsValid())
		{
			const FVector Pivot = Model->DefaultPivotVox();
			RiderLocal = (DriveTune.RiderOffsetVox + FVector(RiderModelData->Grid.Dim) * 0.5 - Pivot) * Vox::Size;
			RiderVisual = NewObject<UDynamicMeshComponent>(this);
			RiderVisual->SetupAttachment(Body);
			RiderVisual->SetRelativeLocation(RiderLocal);
			RiderVisual->SetMobility(EComponentMobility::Movable);
			RiderVisual->RegisterComponent();
			VoxelMesher::SetupVisual(RiderVisual, *RiderModelData, nullptr, Lib->GetVoxelMaterial());
		}
	}
}

void AVoxelVehicle::DetachRider()
{
	if (!RiderVisual || !RiderModelData.IsValid())
	{
		return;
	}
	RiderVisual->SetVisibility(false);
	UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
	if (VW)
	{
		// The rider leaves the bike as a body of their own, and breaks up like anything else when they land.
		TSharedRef<FVoxPaletteLUT> LUT = MakeShared<FVoxPaletteLUT>();
		RiderModelData->BuildLUT(*LUT, nullptr);
		const FTransform& Xf = Body->GetComponentTransform();
		const FVector HalfSize = FVector(RiderModelData->Grid.Dim) * Vox::Size * 0.5;
		const FVector CentreWorld = Xf.TransformPosition(RiderLocal) + Xf.GetUnitAxis(EAxis::Z) * 20.0f;
		const FVector OriginWorld = CentreWorld - Xf.TransformVector(HalfSize);
		const FVector Vel = Body->GetPhysicsLinearVelocityAtPoint(CentreWorld) + Xf.GetUnitAxis(EAxis::X) * 150.0f + FVector(0, 0, 320.0f);
		FVoxelGrid GridCopy = RiderModelData->Grid;
		VW->SpawnChunk(MoveTemp(GridCopy), LUT, FTransform(Xf.GetRotation(), OriginWorld),
			Vel, Xf.GetUnitAxis(EAxis::Y) * 9.0f, 75.0f / FMath::Max(1, RiderModelData->SolidCount), true);
	}
	RiderVisual->DestroyComponent();
	RiderVisual = nullptr;
	RiderModelData.Reset();
}

void AVoxelVehicle::RebuildWheelSpheres(bool bInclude)
{
	Body->ExtraSpheres.Reset();
	if (bInclude)
	{
		for (const FWheel& W : Wheels)
		{
			if (W.bAttached && !W.bVirtual)
			{
				FKSphereElem Sphere;
				Sphere.Center = W.LocalPos;
				Sphere.Radius = W.Radius;
				Body->ExtraSpheres.Add(Sphere);
			}
		}
	}
	Body->RefreshCollision();
}

void AVoxelVehicle::StartParked()
{
	Mode = EVehicleMode::Parked;
	Body->SetLinearDamping(0.05f);
	Body->SetAngularDamping(0.35f);
	Body->SetSimulatePhysics(true);
	Body->SetEnableGravity(true);
	Body->PutRigidBodyToSleep();
}

void AVoxelVehicle::FollowLeader(AVoxelVehicle* InLeader, float InOffset)
{
	Leader = InLeader;
	LeaderOffset = InOffset;
	bHasLeader = (InLeader != nullptr);
}

FVector AVoxelVehicle::GetHitchWorld() const
{
	if (Model.IsValid() && Model->bHasHitch)
	{
		return Body->VoxToWorld(Model->HitchVox);
	}
	return Body->GetComponentLocation();
}

void AVoxelVehicle::HoldAtStart()
{
	Mode = EVehicleMode::Parked;
	bIsPlayer = true;
	Body->SetSimulatePhysics(false);
}

void AVoxelVehicle::StartRail(const TSharedPtr<const FRailPath>& InPath, float InS, float InSpeed, float InInitialSpeed)
{
	Path = InPath;
	Mode = EVehicleMode::Rail;
	// Steered along its lane, it cannot be hurt by the road itself: a bump from a kerb or a frame hitch is not a crash.
	Body->IgnoreDamageFromTag = GroundTag;
	RailS = InS;
	CruiseSpeed = InSpeed;
	RailSpeed = InInitialSpeed >= 0.0f ? InInitialSpeed : InSpeed;

	// Small repeatable differences between drivers.
	FRandomStream Rng(TrafficIndex * 7919 + 101);
	ReactionTime *= Rng.FRandRange(0.75f, 1.35f);

	FVector Tangent = FVector::ForwardVector;
	const FVector Pos = Path->Eval(RailS, &Tangent) + FVector(0, 0, Model->PivotHeightCm() + 1.0f);
	SetActorLocationAndRotation(Pos, Tangent.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);

	Body->SetLinearDamping(0.0f);
	Body->SetAngularDamping(0.0f);
	Body->SetSimulatePhysics(true);
	Body->SetEnableGravity(false);
	Body->SetPhysicsLinearVelocity(Tangent * RailSpeed);
}

void AVoxelVehicle::StartDriven(float InitialSpeed)
{
	Mode = EVehicleMode::Driven;
	Body->IgnoreDamageFromTag = NAME_None;
	bIsPlayer = true;
	Health = 100.0f;
	LastKnockTime = -10.0f;
	LastKnockDv = 0.0f;
	KnockStartTime = -10.0f;
	LastVel = GetActorForwardVector() * InitialSpeed;
	BoostFuel = 1.0f;
	PadHold = 0.0f;
	PadEase = 0.0f;

	// The suspension rays carry the car, so the wheel spheres would only get in the way.
	RebuildWheelSpheres(false);
	Body->SetLinearDamping(0.02f);
	Body->SetAngularDamping(0.3f);
	Body->SetSimulatePhysics(true);
	Body->SetEnableGravity(true);
	Body->SetUseCCD(true);
	Body->SetCenterOfMass(FVector(0.0f, 0.0f, -DriveTune.ComDrop));
	Body->SetPhysicsLinearVelocity(GetActorForwardVector() * InitialSpeed);
}

void AVoxelVehicle::BecomeWreck()
{
	if (Mode == EVehicleMode::Wreck)
	{
		return;
	}
	const bool bWasDriven = (Mode == EVehicleMode::Driven);
	if (bWasDriven)
	{
		EndRampJump(false);
	}
	Mode = EVehicleMode::Wreck;
	Body->IgnoreDamageFromTag = NAME_None;
	if (SkidAudio.IsValid())
	{
		SkidAudio->FadeOut(0.5f, 0.0f);
		SkidAudio.Reset();
	}
	// A rig crashes as one: when the trailer comes off its lane it takes the tractor unit with it.
	if (AVoxelVehicle* Lead = Leader.Get())
	{
		if (Lead->GetMode() == EVehicleMode::Rail)
		{
			Lead->BecomeWreck();
		}
	}
	Body->SetEnableGravity(true);
	Body->SetLinearDamping(0.05f);
	Body->SetAngularDamping(0.3f);
	if (bWasDriven)
	{
		Body->SetCenterOfMass(FVector::ZeroVector);
		RebuildWheelSpheres(true);
		DetachRider();
	}
	MarkInvolved();
}

void AVoxelVehicle::MarkInvolved()
{
	if (!bInvolved)
	{
		bInvolved = true;
		OnInvolved.Broadcast(this);
	}
}

float AVoxelVehicle::GetForwardSpeed() const
{
	return (float)FVector::DotProduct(Body->GetPhysicsLinearVelocity(), Body->GetForwardVector());
}

float AVoxelVehicle::GetDamageValue() const
{
	if (!bInvolved)
	{
		return 0.0f;
	}
	if (bExploded)
	{
		return BaseValue;
	}
	// A dent costs a little; losing about a third of the body is a write-off.
	const float K = FMath::Clamp(0.06f + Body->GetDamageFraction() * 2.7f, 0.0f, 1.0f);
	return BaseValue * K;
}

void AVoxelVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	if (Dt <= 0.0f || !Model.IsValid())
	{
		return;
	}

	switch (Mode)
	{
	case EVehicleMode::Rail:
		TickRail(Dt);
		break;
	case EVehicleMode::Driven:
		TickDriven(Dt);
		break;
	case EVehicleMode::Wreck:
		TickWreck(Dt);
		break;
	default:
		break;
	}

	if (bPendingWheelCheck)
	{
		bPendingWheelCheck = false;
		CheckWheelMounts();
	}

	if (FuseRemaining >= 0.0f && !bExploded)
	{
		FuseRemaining -= Dt;
		if (FuseRemaining < 0.0f)
		{
			ExplodeNow();
		}
	}
}

void AVoxelVehicle::UpdateObstacle()
{
	UWorld* World = GetWorld();
	if (!World || !Path.IsValid())
	{
		return;
	}
	const float FrontS = RailS + HalfLength + 40.0f;
	FVector Tangent = FVector::ForwardVector;
	const FVector Start = Path->Eval(FrontS, &Tangent) + FVector(0, 0, 70.0f);
	const FVector End = Path->Eval(FrontS + SightDistance) + FVector(0, 0, 70.0f);

	ObstacleDist = 1.0e9f;
	ObstacleSpeed = 0.0f;
	const bool bWasHazard = bObstacleIsHazard;
	bObstacleIsHazard = false;

	if (FVector::DistSquared(Start, End) < 100.0f)
	{
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VoxTraffic), false, this);
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FQuat Rot = (End - Start).ToOrientationQuat();
	FHitResult Hit;
	if (World->SweepSingleByObjectType(Hit, Start, End, Rot, ObjParams, FCollisionShape::MakeBox(FVector(25.0f, HalfWidth * 0.8f, 45.0f)), Params))
	{
		ObstacleDist = Hit.Distance + 40.0f;
		const AVoxelVehicle* OtherVehicle = Cast<AVoxelVehicle>(Hit.GetActor());
		const UPrimitiveComponent* OtherComp = Hit.GetComponent();
		const FVector OtherVel = OtherComp ? OtherComp->GetPhysicsLinearVelocity() : FVector::ZeroVector;
		ObstacleSpeed = FMath::Max(0.0f, (float)FVector::DotProduct(OtherVel, Tangent));
		// Orderly traffic is followed smoothly. Anything else is trouble the driver has to notice first.
		bObstacleIsHazard = !(OtherVehicle && OtherVehicle->GetMode() == EVehicleMode::Rail);
	}

	if (!bObstacleIsHazard)
	{
		HazardSeenFor = 0.0f;
	}
	else if (!bWasHazard)
	{
		HazardSeenFor = 0.0f;
	}
}

void AVoxelVehicle::TickRail(float Dt)
{
	if (!Path.IsValid())
	{
		return;
	}
	const FCategoryTuning Tune = GetTuning(Category, ModelName);

	if (bHasLeader)
	{
		// A trailer has no driver: it copies its tractor unit, and comes off the lane with it.
		const AVoxelVehicle* Lead = Leader.Get();
		if (!Lead || Lead->GetMode() != EVehicleMode::Rail)
		{
			if (!Lead && RailS + LeaderOffset >= Path->Length - 400.0f)
			{
				// The tractor unit drove off the end of its lane: the trailer leaves with it.
				OnRailFinished.Broadcast(this);
				Destroy();
				return;
			}
			if (DebugCauses())
			{
				UE_LOG(LogTotalled, Display, TEXT("CAUSE leader t=%.2f %s"), SignalTime, *ModelName.ToString());
			}
			BecomeWreck();
			return;
		}
		RailSpeed = Lead->GetRailSpeed();
		RailS = Lead->GetRailS() - LeaderOffset;
		FVector Tangent = FVector::ForwardVector;
		const FVector Target = Path->Eval(RailS, &Tangent) + FVector(0, 0, Model->PivotHeightCm() + 1.0f);
		Body->SetPhysicsLinearVelocity(Tangent * RailSpeed + (Target - Body->GetComponentLocation()) * 8.0f);
		FQuat Delta = Tangent.ToOrientationQuat() * Body->GetComponentQuat().Inverse();
		Delta.EnforceShortestArcWith(FQuat::Identity);
		FVector Axis;
		double Angle = 0.0;
		Delta.ToAxisAndAngle(Axis, Angle);
		Body->SetPhysicsAngularVelocityInRadians(Axis * Angle * 8.0);
		UpdateWheelVisuals(Dt, RailSpeed);
		return;
	}

	ObstacleTimer -= Dt;
	if (ObstacleTimer <= 0.0f)
	{
		// Stagger the sweeps so traffic does not all query on the same frame.
		ObstacleTimer = 0.1f + (TrafficIndex % 7) * 0.004f;
		UpdateObstacle();
	}
	else if (ObstacleDist < 1.0e8f)
	{
		ObstacleDist = FMath::Max(0.0f, ObstacleDist - (RailSpeed - ObstacleSpeed) * Dt);
	}

	float Desired = CruiseSpeed;
	bool bEmergency = false;
	if (ObstacleDist < 1.0e8f)
	{
		if (bObstacleIsHazard)
		{
			HazardSeenFor += Dt;
		}
		if (!bObstacleIsHazard || HazardSeenFor >= ReactionTime)
		{
			const float Gap = FMath::Max(0.0f, ObstacleDist - (bObstacleIsHazard ? 260.0f : 190.0f));
			const float Decel = bObstacleIsHazard ? Tune.PanicDecel : Tune.ComfortDecel;
			Desired = FMath::Min(Desired, FMath::Sqrt(ObstacleSpeed * ObstacleSpeed + 2.0f * Decel * Gap));
			bEmergency = bObstacleIsHazard;
		}
	}

	if (Path->Signal.bEnabled && !Path->Signal.IsGreen(SignalTime))
	{
		const float ToLine = Path->Signal.StopS - (RailS + HalfLength);
		if (ToLine > -150.0f)
		{
			Desired = FMath::Min(Desired, FMath::Sqrt(2.0f * Tune.ComfortDecel * FMath::Max(0.0f, ToLine - 60.0f)));
		}
	}

	if (RailSpeed > Desired)
	{
		const float Decel = bEmergency ? Tune.PanicDecel : Tune.ComfortDecel * 1.3f;
		RailSpeed = FMath::Max(Desired, RailSpeed - Decel * Dt);
	}
	else
	{
		RailSpeed = FMath::Min(Desired, RailSpeed + Tune.Accel * Dt);
	}

	if (bEmergency && RailSpeed > 350.0f && !bPanicBraking)
	{
		bPanicBraking = true;
		if (UTotalledAudio* Audio = UTotalledAudio::Get(this))
		{
			const FVector Loc = Body->GetComponentLocation();
			const FString Cat = Category.ToString();
			const FName Horn = Cat == TEXT("bus") ? FName(TEXT("horn_bus"))
				: ((Cat == TEXT("truck") || Cat == TEXT("train")) ? FName(TEXT("horn_truck")) : FName((TrafficIndex & 1) ? TEXT("horn_car_a") : TEXT("horn_car_b")));
			Audio->PlayAt(Horn, Loc, 0.8f, 1.0f);
			SkidAudio = Audio->StartLoopAttached(TEXT("skid_loop"), Body, 0.6f, 1.0f);
		}
	}

	if (SkidAudio.IsValid() && RailSpeed < 150.0f)
	{
		SkidAudio->FadeOut(0.2f, 0.0f);
		SkidAudio.Reset();
	}

	RailS += RailSpeed * Dt;
	if (RailS >= Path->Length - 1.0f)
	{
		OnRailFinished.Broadcast(this);
		Destroy();
		return;
	}

	// Drive the dynamic body along the lane by setting its velocity, so collisions stay physical.
	FVector Tangent = FVector::ForwardVector;
	const FVector Target = Path->Eval(RailS, &Tangent) + FVector(0, 0, Model->PivotHeightCm() + 1.0f);
	const FVector Pos = Body->GetComponentLocation();
	Body->SetPhysicsLinearVelocity(Tangent * RailSpeed + (Target - Pos) * 8.0f);

	const FQuat Want = Tangent.ToOrientationQuat();
	const FQuat Cur = Body->GetComponentQuat();
	FQuat Delta = Want * Cur.Inverse();
	Delta.EnforceShortestArcWith(FQuat::Identity);
	FVector Axis;
	double Angle = 0.0;
	Delta.ToAxisAndAngle(Axis, Angle);
	Body->SetPhysicsAngularVelocityInRadians(Axis * Angle * 8.0);

	UpdateWheelVisuals(Dt, RailSpeed);
}

void AVoxelVehicle::TickDriven(float Dt)
{
	UWorld* World = GetWorld();
	const FTransform Xf = Body->GetComponentTransform();
	const FVector Up = Xf.GetUnitAxis(EAxis::Z);
	const FVector Fwd = Xf.GetUnitAxis(EAxis::X);
	const float Mass = Body->GetMass();
	const FVector Vel = Body->GetPhysicsLinearVelocity();
	const float FwdSpeed = (float)FVector::DotProduct(Vel, Fwd);
	const float Gravity = -World->GetGravityZ();

	// A car that crumples into something is stopped by a run of contacts, none of them hard on its own. So while a knock
	// lasts, all the speed it has taken off so far counts as well (less what hard braking could have done by itself).
	const float Speed = (float)Vel.Size();
	const float KnockAge = World->GetTimeSeconds() - KnockStartTime;
	if (World->GetTimeSeconds() - LastKnockTime < 0.25f)
	{
		const float Taken = (float)KnockStartVel.Size() - Speed - 2500.0f * KnockAge;
		if (Taken > LastKnockDv)
		{
			CountKnock(Taken);
			if (Mode != EVehicleMode::Driven)
			{
				return;
			}
		}
	}
	LastVel = Vel;

	bBoosting = Input.bBoost && BoostFuel > 0.02f && Input.Throttle > 0.1f;
	if (bBoosting)
	{
		BoostFuel = FMath::Max(0.0f, BoostFuel - Dt / DriveTune.BoostSeconds);
	}
	else
	{
		BoostFuel = FMath::Min(1.0f, BoostFuel + Dt * DriveTune.BoostRefill);
	}
	float TopSpeed = bBoosting ? DriveTune.BoostTopSpeed : DriveTune.TopSpeed;
	float EngineAccel = bBoosting ? DriveTune.BoostAccel : DriveTune.EngineAccel;
	if (PadHold > 0.0f || PadEase > 0.0f)
	{
		// Boost pad: the raised limit holds, then eases back to the car's own boost limit.
		float Limit = PadLimit;
		if (PadHold > 0.0f)
		{
			PadHold -= Dt;
			bBoosting = true;
		}
		else
		{
			PadEase = FMath::Max(0.0f, PadEase - Dt);
			Limit = FMath::Lerp(DriveTune.BoostTopSpeed, PadLimit, PadEase / 0.8f);
			// Bleed the extra speed off smoothly instead of leaving it to the tyres' drag.
			if (FwdSpeed > Limit)
			{
				Body->AddForce(-Fwd * Mass * FMath::Min((FwdSpeed - Limit) * 2.5f, 1200.0f));
			}
		}
		TopSpeed = FMath::Max(TopSpeed, Limit);
		EngineAccel = FMath::Max(EngineAccel, DriveTune.BoostAccel);
	}

	// Steering lock shrinks with speed so that full stick asks for about as much cornering as the tyres can hold.
	// Asking for more only makes the car wash wide and slide, which is what feels loose.
	float AxleFront = -1.0e6f;
	float AxleRear = 1.0e6f;
	for (const FWheel& W : Wheels)
	{
		AxleFront = FMath::Max(AxleFront, (float)W.LocalPos.X);
		AxleRear = FMath::Min(AxleRear, (float)W.LocalPos.X);
	}
	const float Wheelbase = FMath::Max(AxleFront - AxleRear, 120.0f);
	const float SteerSpeed = FMath::Max(FMath::Abs(FwdSpeed), 200.0f);
	const float MaxCornering = DriveTune.MaxCornering;
	const float MaxSteer = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Wheelbase * MaxCornering / (SteerSpeed * SteerSpeed))), 1.1f, 32.0f);
	SteerAngle = FMath::FInterpTo(SteerAngle, Input.Steer * MaxSteer, Dt, DriveTune.SteerRate);

	int32 NumWheels = 0;
	int32 NumDrive = 0;
	for (const FWheel& W : Wheels)
	{
		NumWheels += W.bAttached ? 1 : 0;
		NumDrive += (W.bAttached && W.bDrive) ? 1 : 0;
	}
	if (NumWheels == 0)
	{
		return;
	}
	const bool bAllDrive = (NumDrive == 0);
	const int32 DriveCount = bAllDrive ? NumWheels : NumDrive;

	const float StaticSag = 7.0f;
	const float Travel = 14.0f;
	const float Droop = 12.0f;
	const float WheelMass = Mass / NumWheels;
	const float SpringK = Mass * Gravity / (NumWheels * StaticSag);
	const float DamperC = 2.0f * 0.6f * FMath::Sqrt(SpringK * WheelMass);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VoxWheel), false, this);
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);

	GroundedWheels = 0;
	RampJump.BeginTick();
	for (FWheel& W : Wheels)
	{
		if (!W.bAttached)
		{
			continue;
		}
		const FVector Mount = Xf.TransformPosition(W.LocalPos);
		const FVector Start = Mount + Up * Travel;
		const FVector End = Start - Up * (Travel + W.Radius + StaticSag + Droop);
		W.Compression = -Droop;

		FHitResult Hit;
		if (!World->LineTraceSingleByObjectType(Hit, Start, End, ObjParams, Params))
		{
			continue;
		}
		const float Len = Hit.Distance - Travel;
		const float Comp = (W.Radius + StaticSag) - Len;
		W.Compression = FMath::Clamp(Comp - StaticSag, -Droop, Travel);
		RampWheelHit(Hit, Comp);
		if (Comp <= 0.0f)
		{
			continue;
		}
		++GroundedWheels;

		const FVector N = Hit.ImpactNormal;
		const FVector PointVel = Body->GetPhysicsLinearVelocityAtPoint(Mount);
		float SpringF = SpringK * Comp - DamperC * (float)FVector::DotProduct(PointVel, Up);
		SpringF = FMath::Clamp(SpringF, 0.0f, SpringK * (Travel + StaticSag) * 1.8f);
		Body->AddForceAtLocation(N * SpringF, Mount);

		FVector WFwd = W.bSteer ? Fwd.RotateAngleAxis(SteerAngle, Up) : Fwd;
		WFwd = (WFwd - N * FVector::DotProduct(WFwd, N)).GetSafeNormal();
		const FVector WRight = FVector::CrossProduct(N, WFwd);
		const float VLat = (float)FVector::DotProduct(PointVel, WRight);
		const float VLong = (float)FVector::DotProduct(PointVel, WFwd);
		const float Load = FMath::Max(SpringF, Mass * Gravity / NumWheels * 0.5f);
		const bool bRear = W.LocalPos.X < 0.0f;
		const bool bLocked = Input.bHandbrake && bRear;

		// Sideways grip: cancel most of the slip each frame, capped by the friction available.
		const float Mu = bLocked ? 0.55f : (bRear ? 3.3f : 3.0f);
		float LatF = -VLat * WheelMass / Dt * 0.7f;
		LatF = FMath::Clamp(LatF, -Mu * Load, Mu * Load);

		float LongF = 0.0f;
		if (bLocked)
		{
			LongF = FMath::Clamp(-VLong * WheelMass / Dt * 0.25f, -Mu * Load, Mu * Load);
		}
		else
		{
			if (W.bDrive || bAllDrive)
			{
				if (Input.Throttle > 0.0f && FwdSpeed < TopSpeed)
				{
					const float Fade = 1.0f - FMath::Pow(FMath::Clamp(FwdSpeed / TopSpeed, 0.0f, 1.0f), 3.0f);
					LongF += Input.Throttle * EngineAccel * Mass / DriveCount * Fade;
				}
				if (Input.Brake > 0.0f && FwdSpeed <= 150.0f && FwdSpeed > -1300.0f)
				{
					LongF -= Input.Brake * 650.0f * Mass / DriveCount;
				}
			}
			if (Input.Brake > 0.0f && FwdSpeed > 150.0f)
			{
				LongF -= Input.Brake * 1800.0f * WheelMass;
			}
			// Rolling drag, stronger when coasting.
			LongF -= VLong * WheelMass * (Input.Throttle > 0.05f ? 0.03f : 0.4f);
		}

		// Apply near the centre of mass height so the body leans a little without rolling over.
		Body->AddForceAtLocation(WRight * LatF + WFwd * LongF, Hit.ImpactPoint + Up * DriveTune.GripHeight);
	}

	// Speed-dependent downforce keeps the car planted. Not on a ramp or in the air off one: it would slam the car down.
	if (RampAllowsDownforce())
	{
		Body->AddForce(-Up * Mass * DriveTune.Downforce * FwdSpeed * FwdSpeed);
	}

	// Turn-in help: ease the car's rotation towards what the front wheels are asking for, so it answers the stick at once
	// and stops turning the moment the stick is centred. The handbrake switches it off so the tail can still be thrown out.
	if (GroundedWheels >= 2 && !Input.bHandbrake && FMath::Abs(FwdSpeed) > 150.0f)
	{
		const float WantYawRate = FwdSpeed * FMath::Tan(FMath::DegreesToRadians(SteerAngle)) / Wheelbase;
		const float YawRate = (float)FVector::DotProduct(Body->GetPhysicsAngularVelocityInRadians(), Up);
		Body->AddTorqueInRadians(Up * ((WantYawRate - YawRate) * DriveTune.YawGain * GroundedWheels / NumWheels), NAME_None, true);
	}

	// Two wheelers: hold the bike up with a roll stabiliser, leaning it into the turn so it looks like a bike.
	if (DriveTune.bBike && GroundedWheels >= 2)
	{
		const FVector Right = Xf.GetUnitAxis(EAxis::Y);
		const FVector AngVel = Body->GetPhysicsAngularVelocityInRadians();
		// How far the top of the bike leans to the right: the right hand side of the frame drops as it leans that way.
		const float RollSin = -(float)FVector::DotProduct(Right, FVector::UpVector);
		const float TurnRate = (float)FVector::DotProduct(AngVel, FVector::UpVector);
		const float TargetSin = FMath::Clamp(FwdSpeed * TurnRate / Gravity * 0.45f, -0.3f, 0.3f);
		const float RollRate = (float)FVector::DotProduct(AngVel, Fwd);
		Body->AddTorqueInRadians(Fwd * (-120.0f * (TargetSin - RollSin) - 14.0f * RollRate), NAME_None, true);
	}
	Body->SetAngularDamping(GroundedWheels > 0 ? 0.3f : 1.2f);
	TickRampJump(Dt);

	UpdateWheelVisuals(Dt, FwdSpeed);
}

void AVoxelVehicle::ApplyBoostPad()
{
	if (Mode != EVehicleMode::Driven || !bIsPlayer || !Body)
	{
		return;
	}
	// Every figure comes from the car's own tune, so a heavy truck and a motorbike both get a kick that suits them.
	PadLimit = DriveTune.BoostTopSpeed * 1.15f;
	PadHold = 1.5f;
	PadEase = 0.8f;
	BoostFuel = 1.0f;
	const FVector Fwd = Body->GetComponentTransform().GetUnitAxis(EAxis::X);
	const FVector Vel = Body->GetPhysicsLinearVelocity();
	const float FwdSpeed = (float)FVector::DotProduct(Vel, Fwd);
	// Straight up the speed by 12% of boost top speed, never past the limit; any sideways motion is left alone.
	const float Target = FMath::Min(PadLimit, FMath::Max(FwdSpeed, 0.0f) + DriveTune.BoostTopSpeed * 0.12f);
	if (Target > FwdSpeed)
	{
		Body->SetPhysicsLinearVelocity(Vel + Fwd * (Target - FwdSpeed));
	}
	bBoosting = true;
}

void AVoxelVehicle::TickWreck(float Dt)
{
	if (bIsPlayer && !Input.WreckPush.IsNearlyZero() && !bExploded)
	{
		// Wreck steering: shove the tumbling car where the player points.
		const float Mass = Body->GetMass();
		Body->AddForce(Input.WreckPush * Mass * 2300.0f);
		const FVector RollAxis = FVector::CrossProduct(FVector::UpVector, Input.WreckPush);
		Body->AddTorqueInRadians(RollAxis * 2.2f, NAME_None, true);
	}
	const float Z = (float)Body->GetComponentLocation().Z;
	MaxAirHeight = FMath::Max(MaxAirHeight, Z);
}

void AVoxelVehicle::UpdateWheelVisuals(float Dt, float ForwardSpeed)
{
	if (FMath::Abs(ForwardSpeed) < 3.0f && !bIsPlayer)
	{
		return;
	}
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		FWheel& W = Wheels[i];
		UDynamicMeshComponent* Visual = WheelVisuals.IsValidIndex(i) ? WheelVisuals[i].Get() : nullptr;
		if (!W.bAttached || !Visual)
		{
			continue;
		}
		const float SpinStep = FMath::RadiansToDegrees(ForwardSpeed / FMath::Max(W.Radius, 1.0f)) * Dt;
		W.Spin = FMath::Fmod(W.Spin + SpinStep, 360.0f);
		W.SpinTotal += SpinStep;
		const float Steer = (W.bSteer && Mode == EVehicleMode::Driven) ? SteerAngle : 0.0f;
		Visual->SetRelativeRotation(FRotator(-W.Spin, Steer, 0.0f));
		if (Mode == EVehicleMode::Driven)
		{
			Visual->SetRelativeLocation(W.LocalPos + FVector(0.0f, 0.0f, W.Compression));
		}
	}
}

UDynamicMeshComponent* AVoxelVehicle::GetWheelVisual(int32 Index) const
{
	return WheelVisuals.IsValidIndex(Index) ? WheelVisuals[Index].Get() : nullptr;
}

TSharedPtr<const FVoxelModel> AVoxelVehicle::GetWheelModel(int32 Index) const
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!Lib || !Model.IsValid() || !Model->Wheels.IsValidIndex(Index))
	{
		return nullptr;
	}
	return Lib->FindModel(Model->Wheels[Index].Model);
}

void AVoxelVehicle::CheckWheelMounts()
{
	if (Mode != EVehicleMode::Wreck)
	{
		return;
	}
	for (int32 i = 0; i < Wheels.Num(); ++i)
	{
		const FWheel& W = Wheels[i];
		if (!W.bAttached || W.bVirtual)
		{
			continue;
		}
		const FIntVector Lo = W.MountCell - FIntVector(2, 1, 1);
		const FIntVector Hi = W.MountCell + FIntVector(2, 1, 2);
		const int32 Now = CountSolidIn(Body->Grid, Lo, Hi);
		const int32 Before = CountSolidIn(Model->Grid, Lo, Hi);
		if (Before > 0 && Now * 100 < Before * 45)
		{
			DetachWheel(i);
		}
	}
}

void AVoxelVehicle::DetachWheel(int32 Index)
{
	FWheel& W = Wheels[Index];
	if (!W.bAttached)
	{
		return;
	}
	W.bAttached = false;
	UDynamicMeshComponent* Visual = WheelVisuals.IsValidIndex(Index) ? WheelVisuals[Index].Get() : nullptr;
	if (Visual)
	{
		Visual->SetVisibility(false);
	}

	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
	const FVoxWheelDef& Def = Model->Wheels[Index];
	TSharedPtr<const FVoxelModel> WheelModel = Lib ? Lib->FindModel(Def.Model) : nullptr;
	if (VW && WheelModel.IsValid())
	{
		// The wheel becomes its own rolling body.
		TSharedRef<FVoxPaletteLUT> WheelLUT = MakeShared<FVoxPaletteLUT>();
		WheelModel->BuildLUT(*WheelLUT, nullptr);
		const FTransform& Xf = Body->GetComponentTransform();
		const FVector HalfSize = FVector(WheelModel->Grid.Dim) * Vox::Size * 0.5;
		const FVector CentreWorld = Xf.TransformPosition(W.LocalPos);
		const FVector OriginWorld = CentreWorld - Xf.TransformVector(HalfSize);
		const FVector Outward = Xf.GetUnitAxis(EAxis::Y) * (W.LocalPos.Y >= 0.0f ? 1.0f : -1.0f);
		const FVector Vel = Body->GetPhysicsLinearVelocityAtPoint(CentreWorld) + Outward * 260.0f + FVector(0, 0, 240.0f);
		FVoxelGrid GridCopy = WheelModel->Grid;
		UVoxelBodyComponent* Chunk = VW->SpawnChunk(MoveTemp(GridCopy), WheelLUT, FTransform(Xf.GetRotation(), OriginWorld),
			Vel, Xf.GetUnitAxis(EAxis::Y) * 14.0f, 14.0f / FMath::Max(1, WheelModel->SolidCount), false);
		if (Chunk)
		{
			FKSphereElem Sphere;
			Sphere.Center = HalfSize;
			Sphere.Radius = W.Radius;
			Chunk->ExtraSpheres.Add(Sphere);
			Chunk->MaxCollisionBoxes = -1;
			Chunk->RefreshCollision();
		}
	}

	RebuildWheelSpheres(true);
}

AVoxelVehicle* AVoxelVehicle::FindRunInto() const
{
	const UWorld* World = GetWorld();
	const FVector Dir = KnockStartVel.GetSafeNormal2D();
	if (!World || !Body || Dir.IsNearlyZero())
	{
		return nullptr;
	}
	// From the middle of the car to a little beyond its nose, the way it was going when it hit.
	const FVector From = Body->Bounds.Origin;
	const FVector To = From + Dir * (GetHalfLength() + 120.0f);
	const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(20.0f, GetHalfWidth() * 0.8f, 40.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TotalledRunInto), false, this);
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, From, To, Dir.ToOrientationQuat(), FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects), Shape, Params);
	for (const FHitResult& Hit : Hits)
	{
		AVoxelVehicle* V = Cast<AVoxelVehicle>(Hit.GetActor());
		if (V && V != this && V->GetMode() == EVehicleMode::Rail)
		{
			return V;
		}
	}
	return nullptr;
}

/**
 * Knocks and scrapes chip the health away; only a big hit writes the car off in one go. Below about 5 km/h of sudden speed
 * change nothing is lost, and the coupe is written off by about 60 km/h. Contacts that follow each other within a quarter of
 * a second (one scrape along a car, a bounce) count as one knock: only the part that is harder than the knock already
 * counted does more damage.
 */
void AVoxelVehicle::CountKnock(float HitDv)
{
	auto Loss = [this](float Dv) { return FMath::Max(0.0f, Dv - 150.0f) * 0.075f * DriveTune.DamageScale; };
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	float Lost = 0.0f;
	if (Now - LastKnockTime < 0.25f)
	{
		if (HitDv > LastKnockDv)
		{
			Lost = Loss(HitDv) - Loss(LastKnockDv);
			LastKnockDv = HitDv;
		}
	}
	else
	{
		Lost = Loss(HitDv);
		LastKnockDv = HitDv;
		KnockStartTime = Now;
		KnockStartVel = LastVel;
		// Even a light first touch opens the count: a soft bumper can be the start of a big crash.
		if (HitDv > 40.0f)
		{
			LastKnockTime = Now;
		}
	}
	if (HitDv > 150.0f)
	{
		LastKnockTime = Now;
	}
	if (Lost <= 0.0f)
	{
		return;
	}
	Health -= Lost;
	if (bIsPlayer && Lost >= 1.0f)
	{
		UE_LOG(LogTotalled, Display, TEXT("PLAYER KNOCK dv=%.0f lost=%.1f health=%.1f"), HitDv, Lost, FMath::Max(Health, 0.0f));
	}
	if (Health <= 0.0f)
	{
		Health = 0.0f;
		BecomeWreck();
		// Whatever the car ran into is in the crash as well. It may never feel a hard knock itself: a train is very heavy,
		// and at the level crossing the broken barrier is caught between the car and the wagon and takes every contact.
		if (AVoxelVehicle* RunInto = FindRunInto())
		{
			RunInto->BecomeWreck();
		}
		OnTotalled.Broadcast(this);
	}
}

void AVoxelVehicle::HandleBodyImpact(UVoxelBodyComponent* InBody, AActor* Other, UPrimitiveComponent* OtherComp, const FVector& Point, float Impulse)
{
	const bool bGround = Other && Other->ActorHasTag(GroundTag);
	const float DeltaV = Impulse / FMath::Max(Body->GetMass(), 1.0f);

	switch (Mode)
	{
	case EVehicleMode::Rail:
	{
		if (bGround)
		{
			return;
		}
		const AVoxelVehicle* OtherVehicle = Cast<AVoxelVehicle>(Other);
		const bool bOtherRail = OtherVehicle && OtherVehicle->GetMode() == EVehicleMode::Rail;
		// A nudge in a queue is ignored; a real knock takes the vehicle off its lane for good. A train is so heavy that a
		// car at full speed barely changes its speed, so any solid hit from off the rails derails it.
		const float KnockDv = bOtherRail ? 130.0f : (Category == TEXT("train") ? 12.0f : 45.0f);
		if (DeltaV > KnockDv)
		{
			if (DebugCauses())
			{
				UE_LOG(LogTotalled, Display, TEXT("CAUSE impact t=%.2f %s s=%.0f lane=%s dv=%.0f other=%s"), SignalTime, *ModelName.ToString(), RailS,
					Path.IsValid() ? *Path->Id.ToString() : TEXT("-"), DeltaV, *GetNameSafe(Other));
			}
			BecomeWreck();
		}
		break;
	}
	case EVehicleMode::Parked:
		if (!bGround && DeltaV > 40.0f && Body->IsSimulatingPhysics())
		{
			BecomeWreck();
		}
		break;
	case EVehicleMode::Driven:
	{
		if (bGround && DeltaV < RampGroundImpactLimit())
		{
			return;
		}
		// Health counts the size of the knock, not how much a heavy vehicle's own weight shrugs it off: a bus is written
		// off by the same impulse as a car (more with DamageScale), it just keeps its momentum afterwards.
		const float HitDv = DriveTune.HitMassRef > 0.0f ? Impulse / DriveTune.HitMassRef : DeltaV;
		CountKnock(HitDv);
		break;
	}
	default:
		break;
	}
}

void AVoxelVehicle::HandleBodyDamaged(UVoxelBodyComponent* InBody, const FVoxDamageEvent& Event)
{
	if (Mode == EVehicleMode::Rail || Mode == EVehicleMode::Parked)
	{
		if (DebugCauses())
		{
			UE_LOG(LogTotalled, Display, TEXT("CAUSE damage t=%.2f %s s=%.0f removed=%d impulse=%.0f expl=%d other=%s"), SignalTime, *ModelName.ToString(), RailS,
				Event.Removed, Event.Impulse, Event.bExplosion ? 1 : 0, *GetNameSafe(Event.Other.Get()));
		}
		BecomeWreck();
	}
	if (Mode == EVehicleMode::Wreck)
	{
		MarkInvolved();
	}
	FuelLost += Event.Fuel;
	bPendingWheelCheck = true;

	// The player's car only blows when they choose to detonate it.
	if (bIsPlayer || bOnFire || bExploded)
	{
		return;
	}
	FRandomStream Rng(TrafficIndex * 7919 + 13);
	const float Damage = Body->GetDamageFraction();
	if (Event.Fuel > 0)
	{
		Ignite(Rng.FRandRange(0.5f, 1.6f));
	}
	else if (Event.bExplosion && Damage > 0.12f)
	{
		Ignite(Rng.FRandRange(0.35f, 1.3f));
	}
	else if (Damage > 0.5f)
	{
		Ignite(Rng.FRandRange(2.0f, 4.5f));
	}
}

void AVoxelVehicle::Ignite(float Fuse)
{
	if (bOnFire || bExploded)
	{
		return;
	}
	bOnFire = true;
	FuseRemaining = Fuse;
	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
	{
		if (AVoxelDebris* Debris = VW->GetDebris())
		{
			Debris->AddEmitter(Body, FVector(0.0f, 0.0f, BodyHeight * 0.6f), Fuse + 0.3f, 16.0f, 6.0f, 70.0f);
		}
	}
}

void AVoxelVehicle::ExplodeNow(float RadiusScale, float FireballScale)
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	bOnFire = true;
	FuseRemaining = -1.0f;
	if (Mode != EVehicleMode::Wreck)
	{
		BecomeWreck();
	}
	MarkInvolved();

	const FCategoryTuning Tune = GetTuning(Category, ModelName);
	const FVector Centre = Body->Bounds.Origin;
	UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this);
	if (bIsPlayer)
	{
		RadiusScale *= DriveTune.BlastScale;
	}
	const float Radius = Tune.BlastRadius * RadiusScale;
	const float Strength = Tune.BlastStrength * RadiusScale;
	// The fireball is normally sized from the blast. The player's is a show: bigger than its reach, but the heavy vehicles and
	// the charge tokens stack up on an already large blast, so past this size it grows slowly and never whites out the screen.
	float Fireball = Radius * 0.45f * FireballScale;
	if (bIsPlayer)
	{
		const float Knee = 1200.0f;
		if (Fireball > Knee)
		{
			Fireball = Knee + (Fireball - Knee) * 0.25f;
		}
	}
	if (VW)
	{
		VW->Explode(Centre, Radius, Strength, this, Fireball);
		if (bIsPlayer)
		{
			UE_LOG(LogTotalled, Display, TEXT("DETONATION vehicle=%s radius_m=%.1f strength=%.0f fireball_m=%.1f"), *ModelName.ToString(), Radius / 100.0f, Strength, Fireball / 100.0f);
			if (AVoxelDebris* Debris = VW->GetDebris())
			{
				// A ring of dust runs out along whatever is under the wreck (the road, or a roof if it ended up on one).
				FVector Ground(Centre.X, Centre.Y, Centre.Z - BodyHeight * 0.5f);
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(BlastGround), false, this);
				if (GetWorld()->LineTraceSingleByObjectType(Hit, Centre, Centre - FVector(0.0, 0.0, 3000.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
				{
					Ground = Hit.ImpactPoint;
				}
				Debris->SpawnShockwave(Ground + FVector(0.0, 0.0, 10.0), Fireball * 2.0f);
			}
		}
	}

	// Burnt-out shell.
	for (int32 i = 0; i < Body->Grid.Num(); ++i)
	{
		uint8& V = Body->Grid.Cells[i];
		if (V != 0 && (i * 2654435761u >> 28) < 14)
		{
			V |= Vox::ScorchBit;
		}
	}
	if (Body->CurrentSolid > 0)
	{
		Body->RequestMeshRefresh();
	}

	if (VW)
	{
		if (AVoxelDebris* Debris = VW->GetDebris())
		{
			Debris->AddEmitter(Body, FVector(0.0f, 0.0f, BodyHeight * 0.5f), 16.0f, 7.0f, 9.0f, 90.0f);
		}
	}
	OnExploded.Broadcast(this);
}
