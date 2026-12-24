#include "Game/TotalledLevel.h"
#include "Game/TotalledGarage.h"
#include "Game/TotalledGround.h"
#include "Game/TotalledBoostPad.h"
#include "Game/TotalledRamp.h"
#include "Game/TotalledBackdrop.h"
#include "Game/TotalledScoring.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Totalled.h"
#include "Engine/World.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

namespace
{
	int32 TierForVehicle(FName Category)
	{
		const FString Cat = Category.ToString();
		if (Cat == TEXT("bus") || Cat == TEXT("truck") || Cat == TEXT("trailer") || Cat == TEXT("train"))
		{
			return 2;
		}
		return 1;
	}
}

ATotalledLevel::ATotalledLevel()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool ATotalledLevel::BuildLevel(const FString& LevelId, FString& OutError)
{
	Def = FLevelDef::Load(LevelId, OutError);
	if (!Def.IsValid())
	{
		return false;
	}
	UWorld* World = GetWorld();
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!World || !Lib)
	{
		OutError = TEXT("no world");
		return false;
	}

	Ground = World->SpawnActor<ATotalledGround>(ATotalledGround::StaticClass(), FTransform::Identity);
	Ground->Build(*Def);
	if (Def->BoostPads.Num() > 0)
	{
		BoostPads = World->SpawnActor<ATotalledBoostPads>(ATotalledBoostPads::StaticClass(), FTransform::Identity);
		BoostPads->Build(this);
	}

	// Work out where every fixed thing goes once, so a restart can put back just the broken ones.
	StructureSpawns.Reset();
	for (const FLevelPlacement& P : Def->Structures)
	{
		FPlaced Out;
		Out.Model = P.Model;
		Out.Pos = FVector(P.Pos.X, P.Pos.Y, Ground->GetHeightAt(P.Pos));
		Out.Yaw = P.Yaw;
		StructureSpawns.Add(Out);
	}
	for (const FLevelRow& Row : Def->Rows)
	{
		// Start is one end of the building line (the facades); buildings sit behind it.
		const float YawRad = FMath::DegreesToRadians(Row.FaceYaw);
		const FVector2D Facing(FMath::Cos(YawRad), FMath::Sin(YawRad));
		float Along = 0.0f;
		for (const FName& ModelName : Row.Models)
		{
			TSharedPtr<const FVoxelModel> Model = Lib->FindModel(ModelName);
			if (!Model.IsValid())
			{
				UE_LOG(LogTotalled, Warning, TEXT("Level %s: missing building %s"), *LevelId, *ModelName.ToString());
				continue;
			}
			const float Width = Model->Grid.Dim.Y * Vox::Size;
			const float Depth = Model->Grid.Dim.X * Vox::Size;
			const FVector2D Centre = Row.Start + Row.Dir * (Along + Width * 0.5f) - Facing * (Depth * 0.5f);
			FPlaced Out;
			Out.Model = ModelName;
			Out.Pos = FVector(Centre.X, Centre.Y, Ground->GetHeightAt(Centre));
			Out.Yaw = Row.FaceYaw;
			StructureSpawns.Add(Out);
			Along += Width + Row.Gap;
		}
	}
	PropSpawns.Reset();
	for (const FLevelPlacement& P : Def->Props)
	{
		FPlaced Out;
		Out.Model = P.Model;
		Out.Pos = FVector(P.Pos.X, P.Pos.Y, Ground->GetHeightAt(P.Pos));
		Out.Yaw = P.Yaw;
		Out.bHasTint = P.bHasTint;
		Out.Tint = P.Tint;
		PropSpawns.Add(Out);
	}

	Structures.SetNum(StructureSpawns.Num());
	for (int32 i = 0; i < StructureSpawns.Num(); ++i)
	{
		Structures[i] = SpawnStructure(StructureSpawns[i]);
	}
	Props.SetNum(PropSpawns.Num());
	for (int32 i = 0; i < PropSpawns.Num(); ++i)
	{
		Props[i] = SpawnProp(PropSpawns[i]);
	}
	// Jump ramps: fixed and unbreakable, so they are built once and never reset.
	for (const FLevelRamp& R : Def->Ramps)
	{
		FActorSpawnParameters RampParams;
		RampParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATotalledRamp* Ramp = World->SpawnActor<ATotalledRamp>(ATotalledRamp::StaticClass(),
			ATotalledRamp::GetSpawnTransform(R, Ground->GetHeightAt(R.Pos)), RampParams);
		if (Ramp)
		{
			Ramp->InitRamp(R);
			Ramps.Add(Ramp);
		}
	}
	// Scenery around the route, kept clear of everything placed above.
	if (Def->Backdrop.bEnabled)
	{
		Backdrop = World->SpawnActor<ATotalledBackdrop>(ATotalledBackdrop::StaticClass(), FTransform::Identity);
		if (Backdrop)
		{
			Backdrop->Build(this);
		}
	}

	JackpotTraffic = TotalledScoring::ChooseJackpot(*Def, Lib);
	SpawnDynamic();
	UE_LOG(LogTotalled, Display, TEXT("Level %s built: %d structures, %d props, %d vehicles, %d peds, %d lanes"),
		*LevelId, Structures.Num(), Props.Num(), Vehicles.Num(), Peds.Num(), Def->Lanes.Num());
	return true;
}

AVoxelStructure* ATotalledLevel::SpawnStructure(const FPlaced& P)
{
	AVoxelStructure* S = GetWorld()->SpawnActor<AVoxelStructure>(AVoxelStructure::StaticClass(),
		FTransform(FRotator(0.0f, P.Yaw, 0.0f), P.Pos));
	if (S && !S->InitStructure(P.Model))
	{
		UE_LOG(LogTotalled, Warning, TEXT("Missing building model %s"), *P.Model.ToString());
		S->Destroy();
		return nullptr;
	}
	return S;
}

AVoxelProp* ATotalledLevel::SpawnProp(const FPlaced& P)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVoxelProp* Prop = GetWorld()->SpawnActor<AVoxelProp>(AVoxelProp::StaticClass(),
		FTransform(FRotator(0.0f, P.Yaw, 0.0f), P.Pos + FVector(0.0, 0.0, 1.0)), Params);
	if (Prop && !Prop->InitProp(P.Model, P.bHasTint ? &P.Tint : nullptr))
	{
		UE_LOG(LogTotalled, Warning, TEXT("Missing prop model %s"), *P.Model.ToString());
		Prop->Destroy();
		return nullptr;
	}
	return Prop;
}

AVoxelVehicle* ATotalledLevel::SpawnVehicle(FName Model, const FColor* Tint, const FVector& Pos, float Yaw)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVoxelVehicle* V = GetWorld()->SpawnActor<AVoxelVehicle>(AVoxelVehicle::StaticClass(),
		FTransform(FRotator(0.0f, Yaw, 0.0f), Pos), Params);
	if (!V)
	{
		return nullptr;
	}
	if (!V->InitVehicle(Model, Tint))
	{
		UE_LOG(LogTotalled, Warning, TEXT("Missing vehicle model %s"), *Model.ToString());
		V->Destroy();
		return nullptr;
	}
	V->TrafficIndex = NextTrafficIndex++;
	V->SightDistance = Def->Sight;
	V->ReactionTime = Def->Reaction;
	V->OnInvolved.AddUObject(this, &ATotalledLevel::HandleInvolved);
	V->OnExploded.AddUObject(this, &ATotalledLevel::HandleExploded);
	Vehicles.Add(V);
	return V;
}

bool ATotalledLevel::SpawnTraffic(const FLevelTrafficSpawn& Spawn, bool bCheckClear)
{
	TSharedPtr<FRailPath> Lane = Def->FindLane(Spawn.Lane);
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!Lane.IsValid() || !Lib)
	{
		UE_LOG(LogTotalled, Warning, TEXT("Traffic names unknown lane %s"), *Spawn.Lane.ToString());
		return true;
	}

	// "truck_cab+trailer_tanker" is a tractor unit pulling a trailer.
	FString CabName = Spawn.Model.ToString();
	FString TrailerName;
	CabName.Split(TEXT("+"), &CabName, &TrailerName);
	TSharedPtr<const FVoxelModel> CabModel = Lib->FindModel(FName(*CabName));
	const bool bTrain = CabModel.IsValid() && CabModel->Category == TEXT("train");
	TSharedPtr<const FVoxelModel> TrailerModel = (TrailerName.IsEmpty() || bTrain) ? nullptr : Lib->FindModel(FName(*TrailerName));
	if (!CabModel.IsValid())
	{
		UE_LOG(LogTotalled, Warning, TEXT("Missing vehicle model %s"), *CabName);
		return true;
	}
	if (bTrain)
	{
		return SpawnTrain(Spawn, Lane, bCheckClear);
	}

	const float CabHalf = CabModel->Grid.Dim.X * Vox::Size * 0.5f;
	float TrailerOffset = 0.0f;
	if (TrailerModel.IsValid())
	{
		const float CabHitchX = ((float)CabModel->HitchVox.X - CabModel->Grid.Dim.X / 2) * Vox::Size;
		const float TrailerHitchX = ((float)TrailerModel->HitchVox.X - TrailerModel->Grid.Dim.X / 2) * Vox::Size;
		TrailerOffset = TrailerHitchX - CabHitchX;
	}
	const float RearLength = TrailerModel.IsValid() ? TrailerOffset + TrailerModel->Grid.Dim.X * Vox::Size * 0.5f : CabHalf;

	const bool bTimed = Spawn.Time > 0.0f;
	const float S = bTimed ? RearLength + 30.0f : FMath::Clamp(Spawn.S, RearLength + 30.0f, Lane->Length - CabHalf - 50.0f);
	FVector Tangent = FVector::ForwardVector;
	const FVector Pos = Lane->Eval(S, &Tangent);

	if (bCheckClear)
	{
		// Do not materialise on top of a queue that has backed up to the lane entrance.
		FCollisionObjectQueryParams ObjParams;
		ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
		const FVector Mid = Lane->Eval(S - (RearLength - CabHalf) * 0.5f) + FVector(0, 0, 110.0f);
		const FVector Extent((CabHalf + RearLength) * 0.5f + 180.0f, 100.0f, 80.0f);
		if (GetWorld()->OverlapAnyTestByObjectType(Mid, Tangent.ToOrientationQuat(), ObjParams, FCollisionShape::MakeBox(Extent)))
		{
			return false;
		}
	}

	const float Cruise = Spawn.Speed > 0.0f ? Spawn.Speed : Lane->SpeedLimit;
	const float Initial = Spawn.Speed == 0.0f ? 0.0f : Cruise;

	// The jackpot vehicle is painted gold so it can be told apart at a glance.
	const bool bIsJackpot = Def->Traffic.IsValidIndex(JackpotTraffic) && &Spawn == &Def->Traffic[JackpotTraffic];
	const FColor GoldTint(255, 200, 28);
	AVoxelVehicle* Cab = SpawnVehicle(FName(*CabName), bIsJackpot ? &GoldTint : (Spawn.bHasTint ? &Spawn.Tint : nullptr),
		Pos + FVector(0, 0, CabModel->PivotHeightCm() + 1.0f), Tangent.Rotation().Yaw);
	if (!Cab)
	{
		return true;
	}
	if (bIsJackpot)
	{
		JackpotVehicle = Cab;
	}
	Cab->StartRail(Lane, S, Cruise, Initial);

	if (TrailerModel.IsValid())
	{
		FVector TrailerTangent = FVector::ForwardVector;
		const FVector TrailerPos = Lane->Eval(S - TrailerOffset, &TrailerTangent);
		AVoxelVehicle* Trailer = SpawnVehicle(FName(*TrailerName), nullptr,
			TrailerPos + FVector(0, 0, TrailerModel->PivotHeightCm() + 1.0f), TrailerTangent.Rotation().Yaw);
		if (Trailer)
		{
			Trailer->StartRail(Lane, S - TrailerOffset, Cruise, Initial);
			Trailer->FollowLeader(Cab, TrailerOffset);

			// A real hitch, so the rig jack-knifes as one when it crashes.
			UPhysicsConstraintComponent* Hitch = NewObject<UPhysicsConstraintComponent>(Cab);
			Hitch->SetupAttachment(Cab->Body);
			Hitch->RegisterComponent();
			Hitch->SetWorldLocation(Cab->GetHitchWorld());
			Hitch->SetDisableCollision(true);
			Hitch->SetLinearXLimit(LCM_Locked, 0.0f);
			Hitch->SetLinearYLimit(LCM_Locked, 0.0f);
			Hitch->SetLinearZLimit(LCM_Locked, 0.0f);
			Hitch->SetAngularSwing1Limit(ACM_Limited, 75.0f);
			Hitch->SetAngularSwing2Limit(ACM_Limited, 14.0f);
			Hitch->SetAngularTwistLimit(ACM_Limited, 14.0f);
			Hitch->SetConstrainedComponents(Cab->Body, NAME_None, Trailer->Body, NAME_None);
		}
	}
	return true;
}

void ATotalledLevel::SpawnDynamic()
{
	UWorld* World = GetWorld();
	LevelTime = 0.0f;
	NextTrafficIndex = 0;
	VehiclesInvolved = 0;
	Explosions = 0;
	Pending.Reset();
	JackpotVehicle = nullptr;

	// Player, held on the start line until the countdown ends.
	const FVector PlayerPos(Def->PlayerPos.X, Def->PlayerPos.Y, 2.0);
	const FGarageVehicle* Pick = TotalledGarage::Find(PlayerVehicleId);
	const bool bStarter = !Pick || Pick->UnlockMedal.IsEmpty();
	Player = bStarter ? SpawnVehicle(Def->PlayerModel, &Def->PlayerTint, PlayerPos, Def->PlayerYaw)
		: SpawnVehicle(Pick->Model, nullptr, PlayerPos, Def->PlayerYaw);
	if (Player)
	{
		const FGarageVehicle& Chosen = Pick ? *Pick : TotalledGarage::Starter();
		Player->ApplyPlayerTune(Chosen.Tune, Chosen.Noun);
		PlayerNoun = Chosen.Noun;
		Player->OnTotalled.AddUObject(this, &ATotalledLevel::HandleTotalled);
		Player->HoldAtStart();
	}

	for (const FLevelPlacement& P : Def->Parked)
	{
		const float Z = Ground->GetHeightAt(P.Pos) + 3.0f;
		if (AVoxelVehicle* V = SpawnVehicle(P.Model, P.bHasTint ? &P.Tint : nullptr, FVector(P.Pos.X, P.Pos.Y, Z), P.Yaw))
		{
			V->StartParked();
		}
	}

	for (int32 i = 0; i < Def->Traffic.Num(); ++i)
	{
		const FLevelTrafficSpawn& Spawn = Def->Traffic[i];
		if (Spawn.Time > 0.0f)
		{
			Pending.Add({ i, Spawn.Time });
		}
		else
		{
			SpawnTraffic(Spawn, false);
		}
	}
	Pending.Sort([](const FPendingSpawn& A, const FPendingSpawn& B) { return A.Time < B.Time; });

	int32 PedIndex = 0;
	for (const FLevelPedGroup& Group : Def->Peds)
	{
		FRandomStream Rng(Group.Seed * 131 + 7);
		float RouteLen = 0.0f;
		for (int32 i = 1; i < Group.Points.Num(); ++i)
		{
			RouteLen += (float)FVector2D::Distance(Group.Points[i - 1], Group.Points[i]);
		}
		for (int32 i = 0; i < Group.Count; ++i)
		{
			const FString Base = FString::Printf(TEXT("ped_%02d"), Rng.RandRange(1, 10));
			AVoxelPed* Ped = World->SpawnActor<AVoxelPed>(AVoxelPed::StaticClass(), FTransform::Identity);
			if (!Ped)
			{
				continue;
			}
			Ped->Ground = Ground;
			Ped->Threats = &Threats;
			// Each walker keeps a little to one side so groups do not march in single file.
			TArray<FVector2D> Route = Group.Points;
			const FVector2D Jitter(Rng.FRandRange(-70.0f, 70.0f), Rng.FRandRange(-70.0f, 70.0f));
			for (FVector2D& Pt : Route)
			{
				Pt += Jitter;
			}
			const float StartDist = Rng.FRandRange(0.0f, RouteLen);
			const float Speed = Rng.FRandRange(Group.SpeedMin, Group.SpeedMax);
			const bool bReverse = Rng.FRand() < 0.5f;
			if (Ped->InitPed(Base, Route, StartDist, Speed, bReverse, PedIndex++))
			{
				Peds.Add(Ped);
			}
			else
			{
				Ped->Destroy();
			}
		}
	}
}

void ATotalledLevel::ResetLevel()
{
	if (!Def.IsValid())
	{
		return;
	}
	for (AVoxelVehicle* V : Vehicles)
	{
		if (IsValid(V))
		{
			V->Destroy();
		}
	}
	Vehicles.Reset();
	Player = nullptr;
	for (AVoxelPed* Ped : Peds)
	{
		if (IsValid(Ped))
		{
			Ped->Destroy();
		}
	}
	Peds.Reset();
	Threats.Reset();
	if (IsValid(BoostPads))
	{
		BoostPads->ResetAttempt();
	}

	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
	{
		VW->ClearDebris();
	}

	for (int32 i = 0; i < Structures.Num(); ++i)
	{
		if (!IsValid(Structures[i]) || Structures[i]->IsDamaged())
		{
			if (IsValid(Structures[i]))
			{
				Structures[i]->Destroy();
			}
			Structures[i] = SpawnStructure(StructureSpawns[i]);
		}
	}
	for (int32 i = 0; i < Props.Num(); ++i)
	{
		if (!IsValid(Props[i]) || Props[i]->IsDisturbed())
		{
			if (IsValid(Props[i]))
			{
				Props[i]->Destroy();
			}
			Props[i] = SpawnProp(PropSpawns[i]);
		}
	}

	SpawnDynamic();
}

void ATotalledLevel::Teardown()
{
	auto DestroyAll = [](auto& Array)
	{
		for (auto& Item : Array)
		{
			if (IsValid(Item))
			{
				Item->Destroy();
			}
		}
		Array.Reset();
	};
	DestroyAll(Vehicles);
	DestroyAll(Peds);
	DestroyAll(Props);
	DestroyAll(Structures);
	DestroyAll(Ramps);
	Player = nullptr;
	Threats.Reset();
	Pending.Reset();
	if (IsValid(Ground))
	{
		Ground->Destroy();
	}
	if (IsValid(BoostPads))
	{
		BoostPads->Destroy();
	}
	BoostPads = nullptr;
	if (IsValid(Backdrop))
	{
		Backdrop->Destroy();
	}
	Backdrop = nullptr;
	Ground = nullptr;
	if (UVoxelWorldSubsystem* VW = UVoxelWorldSubsystem::Get(this))
	{
		VW->ClearDebris();
	}
	Def.Reset();
}

void ATotalledLevel::ReleasePlayer()
{
	if (Player)
	{
		Player->StartDriven(Def->PlayerSpeed);
	}
}

void ATotalledLevel::Alarm(const FVector& Where)
{
	for (AVoxelPed* Ped : Peds)
	{
		if (IsValid(Ped))
		{
			Ped->Alarm(Where);
		}
	}
}

void ATotalledLevel::HandleInvolved(AVoxelVehicle* Vehicle)
{
	if (Vehicle && !Vehicle->bIsPlayer)
	{
		++VehiclesInvolved;
	}
	OnVehicleInvolved.Broadcast(Vehicle);
}

void ATotalledLevel::HandleExploded(AVoxelVehicle* Vehicle)
{
	++Explosions;
	OnVehicleExploded.Broadcast(Vehicle);
}

void ATotalledLevel::HandleTotalled(AVoxelVehicle* Vehicle)
{
	OnPlayerTotalled.Broadcast(Vehicle);
}

int32 ATotalledLevel::GetPedsDived() const
{
	// Only people who actually had to leap out of the way of something count as a narrow escape.
	int32 Count = 0;
	for (const AVoxelPed* Ped : Peds)
	{
		Count += (IsValid(Ped) && Ped->HasDived()) ? 1 : 0;
	}
	return Count;
}

int32 ATotalledLevel::GetPedsScared() const
{
	int32 Count = 0;
	for (const AVoxelPed* Ped : Peds)
	{
		Count += (IsValid(Ped) && Ped->WasScared()) ? 1 : 0;
	}
	return Count;
}

bool ATotalledLevel::IsSettled() const
{
	for (const AVoxelVehicle* V : Vehicles)
	{
		if (!IsValid(V) || !V->IsInvolved())
		{
			continue;
		}
		if (V->IsOnFire() && !V->HasExploded())
		{
			return false;
		}
		if (V->Body->GetPhysicsLinearVelocity().SizeSquared() > FMath::Square(90.0)
			|| V->Body->GetPhysicsAngularVelocityInRadians().SizeSquared() > FMath::Square(0.6))
		{
			return false;
		}
	}
	return true;
}

void ATotalledLevel::CollectScoreItems(TArray<FScoreItem>& Out) const
{
	for (AVoxelVehicle* V : Vehicles)
	{
		if (!IsValid(V) || !V->IsInvolved())
		{
			continue;
		}
		const int32 Value = FMath::RoundToInt32(V->GetDamageValue());
		if (Value <= 0)
		{
			continue;
		}
		FScoreItem Item;
		Item.Name = V->GetDisplayName();
		Item.Value = Value;
		Item.Location = V->Body->Bounds.Origin;
		Item.Radius = FMath::Max(V->GetHalfLength(), 220.0f);
		Item.Tier = TierForVehicle(V->GetCategory());
		Item.bVehicle = true;
		Item.bExploded = V->HasExploded();
		Item.Actor = V;
		Out.Add(Item);
	}
	for (AVoxelStructure* S : Structures)
	{
		if (!IsValid(S) || !S->IsDamaged())
		{
			continue;
		}
		const int32 Value = FMath::RoundToInt32(S->GetDamageValue());
		if (Value <= 0)
		{
			continue;
		}
		FScoreItem Item;
		Item.Name = S->DisplayName;
		Item.Value = Value;
		Item.Location = S->GetCentre();
		Item.Radius = 900.0f;
		Item.Tier = 2;
		Item.Actor = S;
		Out.Add(Item);
	}
	for (AVoxelProp* P : Props)
	{
		if (!IsValid(P))
		{
			continue;
		}
		const int32 Value = FMath::RoundToInt32(P->GetDamageValue());
		if (Value <= 0)
		{
			continue;
		}
		FScoreItem Item;
		Item.Name = P->DisplayName;
		Item.Value = Value;
		Item.Location = P->Body->Bounds.Origin;
		Item.Radius = 200.0f;
		Item.Tier = 0;
		Item.Actor = P;
		Out.Add(Item);
	}
}

void ATotalledLevel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Def.IsValid())
	{
		return;
	}
	LevelTime += DeltaSeconds;

	// Scheduled arrivals. A blocked lane entrance holds its vehicle back a moment.
	while (Pending.Num() > 0 && Pending[0].Time <= LevelTime)
	{
		const FPendingSpawn Next = Pending[0];
		Pending.RemoveAt(0);
		if (!SpawnTraffic(Def->Traffic[Next.Index], true))
		{
			if (LevelTime - Def->Traffic[Next.Index].Time < 6.0f)
			{
				Pending.Add({ Next.Index, LevelTime + 0.5f });
				Pending.Sort([](const FPendingSpawn& A, const FPendingSpawn& B) { return A.Time < B.Time; });
			}
			break;
		}
	}

	Vehicles.RemoveAllSwap([](const TObjectPtr<AVoxelVehicle>& V) { return !IsValid(V); });
	Threats.Reset();
	for (AVoxelVehicle* V : Vehicles)
	{
		V->SignalTime = LevelTime;
		const EVehicleMode Mode = V->GetMode();
		if (Mode == EVehicleMode::Driven || Mode == EVehicleMode::Wreck)
		{
			const FVector Vel = V->Body->GetPhysicsLinearVelocity();
			if (Vel.SizeSquared() > FMath::Square(220.0))
			{
				FPedThreat T;
				T.Pos = V->Body->Bounds.Origin;
				T.Vel = Vel;
				T.Radius = V->GetHalfLength();
				Threats.Add(T);
			}
		}
	}
}
