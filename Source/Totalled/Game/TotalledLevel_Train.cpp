#include "Game/TotalledLevel.h"
#include "Game/VoxelVehicle.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelModel.h"
#include "Voxel/VoxelTypes.h"
#include "Totalled.h"
#include "Engine/World.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

namespace
{
	/** Space between the buffers of two coupled units, cm. */
	const float TrainCouplingGap = 15.0f;
	/** Height of the couplings above the rail, cm. */
	const float TrainCouplingZ = 120.0f;

	/** Container colours for the wagons of a train, picked in turn so every attempt looks the same. */
	const FColor GContainerColors[] =
	{
		FColor(150, 44, 36), FColor(30, 84, 150), FColor(42, 118, 70), FColor(214, 112, 30),
		FColor(132, 136, 142), FColor(22, 124, 132), FColor(196, 160, 40), FColor(96, 60, 120),
	};
}

bool ATotalledLevel::SpawnTrain(const FLevelTrafficSpawn& Spawn, const TSharedPtr<FRailPath>& Lane, bool bCheckClear)
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!Lib || !Lane.IsValid())
	{
		return true;
	}

	// The units from the front: "freight_loco+container_wagon+*tank_wagon". A "*" marks the unit that carries the
	// jackpot when the train is the jackpot (the locomotive if none is marked).
	TArray<FString> Names;
	Spawn.Model.ToString().ParseIntoArray(Names, TEXT("+"));
	TArray<FName> Models;
	TArray<float> Halves;
	int32 JackpotUnit = 0;
	for (FString Name : Names)
	{
		if (Name.RemoveFromStart(TEXT("*")))
		{
			JackpotUnit = Models.Num();
		}
		TSharedPtr<const FVoxelModel> Model = Lib->FindModel(FName(*Name));
		if (!Model.IsValid())
		{
			UE_LOG(LogTotalled, Warning, TEXT("Missing train unit model %s"), *Name);
			continue;
		}
		Models.Add(FName(*Name));
		Halves.Add(Model->Grid.Dim.X * Vox::Size * 0.5f);
	}
	if (Models.Num() == 0)
	{
		return true;
	}

	// How far each unit's centre is behind the front unit's centre, buffer to buffer.
	TArray<float> Offsets;
	Offsets.Add(0.0f);
	for (int32 i = 1; i < Models.Num(); ++i)
	{
		Offsets.Add(Offsets[i - 1] + Halves[i - 1] + TrainCouplingGap + Halves[i]);
	}
	const float RearLength = Offsets.Last() + Halves.Last();
	const bool bTimed = Spawn.Time > 0.0f;
	const float S = bTimed ? RearLength + 30.0f : FMath::Clamp(Spawn.S, RearLength + 30.0f, Lane->Length - Halves[0] - 50.0f);

	if (bCheckClear)
	{
		// Not on top of anything still standing at the lane entrance.
		FCollisionObjectQueryParams ObjParams;
		ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
		FVector Tangent = FVector::ForwardVector;
		const FVector Mid = Lane->Eval(S - Offsets.Last() * 0.5f, &Tangent) + FVector(0, 0, 110.0f);
		const FVector Extent((RearLength + Halves[0]) * 0.5f + 180.0f, 100.0f, 80.0f);
		if (GetWorld()->OverlapAnyTestByObjectType(Mid, Tangent.ToOrientationQuat(), ObjParams, FCollisionShape::MakeBox(Extent)))
		{
			return false;
		}
	}

	const float Cruise = Spawn.Speed > 0.0f ? Spawn.Speed : Lane->SpeedLimit;
	const float Initial = Spawn.Speed == 0.0f ? 0.0f : Cruise;
	const bool bIsJackpot = Def->Traffic.IsValidIndex(JackpotTraffic) && &Spawn == &Def->Traffic[JackpotTraffic];
	const FColor GoldTint(255, 200, 28);

	AVoxelVehicle* Prev = nullptr;
	int32 ContainerIndex = (int32)(FMath::Abs(Spawn.S) / 100.0f + Spawn.Time * 7.0f);
	for (int32 i = 0; i < Models.Num(); ++i)
	{
		TSharedPtr<const FVoxelModel> Model = Lib->FindModel(Models[i]);
		const float UnitS = S - Offsets[i];
		FVector Tangent = FVector::ForwardVector;
		const FVector Pos = Lane->Eval(UnitS, &Tangent);

		const FColor* Tint = nullptr;
		FColor UnitTint;
		if (bIsJackpot && i == JackpotUnit)
		{
			Tint = &GoldTint;
		}
		else if (i == 0)
		{
			Tint = Spawn.bHasTint ? &Spawn.Tint : nullptr;
		}
		else if (Models[i].ToString().Contains(TEXT("container")))
		{
			UnitTint = GContainerColors[(ContainerIndex++ * 3) % UE_ARRAY_COUNT(GContainerColors)];
			Tint = &UnitTint;
		}

		AVoxelVehicle* Unit = SpawnVehicle(Models[i], Tint, Pos + FVector(0, 0, Model->PivotHeightCm() + 1.0f), Tangent.Rotation().Yaw);
		if (!Unit)
		{
			continue;
		}
		Unit->StartRail(Lane, UnitS, Cruise, Initial);
		if (bIsJackpot && i == JackpotUnit)
		{
			JackpotVehicle = Unit;
		}
		if (i > 0 && Prev)
		{
			// Each wagon copies the unit in front, which has always moved first this frame, so the couplings never stretch.
			Unit->FollowLeader(Prev, Offsets[i] - Offsets[i - 1]);
			Unit->AddTickPrerequisiteActor(Prev);

			// A real coupling, so a derailed train folds up as one.
			UPhysicsConstraintComponent* Coupling = NewObject<UPhysicsConstraintComponent>(Prev);
			Coupling->SetupAttachment(Prev->Body);
			Coupling->RegisterComponent();
			const float CouplingS = S - Offsets[i - 1] - Halves[i - 1] - TrainCouplingGap * 0.5f;
			Coupling->SetWorldLocation(Lane->Eval(CouplingS) + FVector(0, 0, TrainCouplingZ));
			Coupling->SetDisableCollision(true);
			Coupling->SetLinearXLimit(LCM_Locked, 0.0f);
			Coupling->SetLinearYLimit(LCM_Locked, 0.0f);
			Coupling->SetLinearZLimit(LCM_Locked, 0.0f);
			Coupling->SetAngularSwing1Limit(ACM_Limited, 60.0f);
			Coupling->SetAngularSwing2Limit(ACM_Limited, 18.0f);
			Coupling->SetAngularTwistLimit(ACM_Limited, 20.0f);
			Coupling->SetConstrainedComponents(Prev->Body, NAME_None, Unit->Body, NAME_None);
		}
		Prev = Unit;
	}
	UE_LOG(LogTotalled, Display, TEXT("Train on lane %s: %d units, %.0f m long, %.0f km/h, front at s=%.0f m"),
		*Lane->Id.ToString(), Models.Num(), (RearLength + Halves[0]) / 100.0f, Cruise * 0.036f, S / 100.0f);
	return true;
}
