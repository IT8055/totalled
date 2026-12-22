#include "Game/TotalledPickup.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelMesher.h"
#include "Components/DynamicMeshComponent.h"

namespace
{
	const FName CashModel(TEXT("tok_cash"));
	const FName MultModel(TEXT("tok_mult"));
	const FName ChargeModel(TEXT("tok_charge"));
	const FName JackpotModel(TEXT("tok_jackpot_gem"));
	const FName WreckModel(TEXT("tok_wreck_mult"));

	void SetPal(FVoxelModel& M, int32 Index, const FColor& Colour, EVoxMat Mat)
	{
		M.Palette[Index] = Colour;
		M.Mats[Index] = Mat;
		M.TintMul[Index] = 0.0f;
	}

	/** A flat diamond standing in the Y/Z plane, X is the thickness. Outer ring palette 2, inner palette 3, core palette 1. */
	TSharedRef<FVoxelModel> MakeDiamond(FName Name, int32 Half, const FColor& Body, const FColor& Rim, const FColor& Core)
	{
		TSharedRef<FVoxelModel> M = MakeShared<FVoxelModel>();
		M->Name = Name;
		M->Category = TEXT("token");
		const int32 Size = Half * 2 + 1;
		M->Grid.Init(FIntVector(3, Size, Size));
		SetPal(*M, 1, Body, EVoxMat::LightSign);
		SetPal(*M, 2, Rim, EVoxMat::LightHead);
		SetPal(*M, 3, Core, EVoxMat::LightHead);
		for (int32 Z = 0; Z < Size; ++Z)
		{
			for (int32 Y = 0; Y < Size; ++Y)
			{
				const int32 D = FMath::Abs(Y - Half) + FMath::Abs(Z - Half);
				if (D > Half)
				{
					continue;
				}
				for (int32 X = 0; X < 3; ++X)
				{
					uint8 Idx = 1;
					if (D >= Half - 1)
					{
						Idx = 2;
					}
					else if (D <= 1 && X != 1)
					{
						Idx = 3;
					}
					M->Grid.Set(X, Y, Z, Idx);
				}
			}
		}
		M->SolidCount = M->Grid.CountSolid();
		return M;
	}

	TSharedRef<FVoxelModel> MakeCoin()
	{
		TSharedRef<FVoxelModel> M = MakeShared<FVoxelModel>();
		M->Name = CashModel;
		M->Category = TEXT("token");
		M->Grid.Init(FIntVector(3, 9, 9));
		SetPal(*M, 1, FColor(255, 206, 40), EVoxMat::LightSign);
		SetPal(*M, 2, FColor(224, 146, 16), EVoxMat::LightSign);
		SetPal(*M, 3, FColor(255, 248, 205), EVoxMat::LightHead);
		for (int32 Z = 0; Z < 9; ++Z)
		{
			for (int32 Y = 0; Y < 9; ++Y)
			{
				const float D = FMath::Sqrt(FMath::Square((float)(Y - 4)) + FMath::Square((float)(Z - 4)));
				if (D > 4.35f)
				{
					continue;
				}
				for (int32 X = 0; X < 3; ++X)
				{
					uint8 Idx = D > 3.3f ? 2 : 1;
					// A raised bar and two ticks on both faces: reads as a pound sign from the road.
					if (X != 1 && D <= 3.3f && ((Y == 4 && FMath::Abs(Z - 4) <= 2) || (Z == 6 && Y >= 3 && Y <= 5) || (Z == 3 && Y >= 3 && Y <= 5)))
					{
						Idx = 3;
					}
					M->Grid.Set(X, Y, Z, Idx);
				}
			}
		}
		M->SolidCount = M->Grid.CountSolid();
		return M;
	}

	TSharedRef<FVoxelModel> MakeBomb()
	{
		TSharedRef<FVoxelModel> M = MakeShared<FVoxelModel>();
		M->Name = ChargeModel;
		M->Category = TEXT("token");
		M->Grid.Init(FIntVector(7, 7, 10));
		SetPal(*M, 1, FColor(255, 64, 40), EVoxMat::LightSign);
		SetPal(*M, 2, FColor(255, 214, 20), EVoxMat::LightAmber);
		SetPal(*M, 3, FColor(150, 16, 24), EVoxMat::LightTail);
		for (int32 Z = 0; Z < 7; ++Z)
		{
			for (int32 Y = 0; Y < 7; ++Y)
			{
				for (int32 X = 0; X < 7; ++X)
				{
					const float D = FMath::Sqrt(FMath::Square((float)(X - 3)) + FMath::Square((float)(Y - 3)) + FMath::Square((float)(Z - 3)));
					if (D <= 3.45f)
					{
						M->Grid.Set(X, Y, Z, (Z == 3 && D > 2.2f) ? 3 : 1);
					}
				}
			}
		}
		// Fuse.
		M->Grid.Set(3, 3, 7, 3);
		M->Grid.Set(3, 3, 8, 2);
		M->Grid.Set(3, 4, 9, 2);
		M->Grid.Set(3, 3, 9, 2);
		M->SolidCount = M->Grid.CountSolid();
		return M;
	}

	/** A big upright ring with a plus sign inside, in the Y/Z plane (X is the thickness). Lime ring, yellow rim, white plus. */
	TSharedRef<FVoxelModel> MakeWreckRing()
	{
		TSharedRef<FVoxelModel> M = MakeShared<FVoxelModel>();
		M->Name = WreckModel;
		M->Category = TEXT("token");
		const int32 Half = 10;
		const int32 Size = Half * 2 + 1;
		M->Grid.Init(FIntVector(4, Size, Size));
		SetPal(*M, 1, FColor(30, 235, 60), EVoxMat::Paint);
		SetPal(*M, 2, FColor(255, 238, 90), EVoxMat::LightAmber);
		SetPal(*M, 3, FColor(255, 255, 255), EVoxMat::LightHead);
		SetPal(*M, 4, FColor(10, 120, 40), EVoxMat::Paint);
		for (int32 Z = 0; Z < Size; ++Z)
		{
			for (int32 Y = 0; Y < Size; ++Y)
			{
				const float D = FMath::Sqrt(FMath::Square((float)(Y - Half)) + FMath::Square((float)(Z - Half)));
				const int32 AY = FMath::Abs(Y - Half);
				const int32 AZ = FMath::Abs(Z - Half);
				for (int32 X = 0; X < 4; ++X)
				{
					uint8 Idx = 0;
					if (D <= Half + 0.4f && D >= Half - 3.2f)
					{
						// Thick ring, with a bright rim on both faces and a darker band in the middle slice.
						Idx = (X == 0 || X == 3) && D >= Half - 1.2f ? 2 : ((X == 1 || X == 2) && D < Half - 1.2f ? 4 : 1);
					}
					else if (D < Half - 3.2f && ((AY <= 1 && AZ <= 6) || (AZ <= 1 && AY <= 6)))
					{
						Idx = 3;
					}
					if (Idx != 0)
					{
						M->Grid.Set(X, Y, Z, Idx);
					}
				}
			}
		}
		M->SolidCount = M->Grid.CountSolid();
		return M;
	}

	/** Built in code on first use and kept: nothing here is loaded from disk. */
	TSharedPtr<const FVoxelModel> GetModel(EPickupKind Kind)
	{
		static TSharedPtr<const FVoxelModel> Cache[5];
		TSharedPtr<const FVoxelModel>& Slot = Cache[(int32)Kind];
		if (Slot.IsValid())
		{
			return Slot;
		}
		TSharedRef<FVoxelModel> Made = MakeCoin();
		switch (Kind)
		{
		case EPickupKind::Mult:
			Made = MakeDiamond(MultModel, 5, FColor(255, 64, 176), FColor(255, 226, 250), FColor(30, 222, 255));
			break;
		case EPickupKind::Charge:
			Made = MakeBomb();
			break;
		case EPickupKind::Jackpot:
			Made = MakeDiamond(JackpotModel, 5, FColor(255, 196, 24), FColor(255, 250, 210), FColor(255, 255, 255));
			break;
		case EPickupKind::Wreck:
			Made = MakeWreckRing();
			break;
		default:
			break;
		}
		Slot = Made;
		return Slot;
	}
}

ATotalledPickup::ATotalledPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("Mesh"));
	Mesh->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Mesh);
}

void ATotalledPickup::Init(EPickupKind InKind)
{
	Kind = InKind;
	UVoxelLibrary* Lib = UVoxelLibrary::Get(this);
	if (!Lib)
	{
		return;
	}
	TSharedPtr<const FVoxelModel> Model = GetModel(Kind);
	if (Model.IsValid())
	{
		VoxelMesher::SetupVisual(Mesh, *Model, nullptr, Lib->GetVoxelMaterial());
	}
	// Big enough to read from a long way down the road, small enough to stay out of the way.
	const float Scale = Kind == EPickupKind::Wreck ? 1.35f : (Kind == EPickupKind::Jackpot ? 1.0f : (Kind == EPickupKind::Cash ? 1.3f : 1.2f));
	SetActorScale3D(FVector(Scale));
	Bob = Kind == EPickupKind::Wreck ? 25.0f : (Kind == EPickupKind::Jackpot ? 12.0f : 14.0f);
}

void ATotalledPickup::Animate(double Time)
{
	// The wreck token turns slowly and bobs slowly, so it reads as a different thing from the quick drive-in tokens.
	const bool bSlow = Kind == EPickupKind::Wreck;
	const float Spin = (float)FMath::Fmod(Time * (bSlow ? 50.0 : 150.0) + Phase * 57.0, 360.0);
	const float Lift = FMath::Sin((float)Time * (bSlow ? 1.6f : 3.0f) + Phase) * Bob;
	SetActorLocationAndRotation(BasePos + FVector(0.0, 0.0, Lift), FRotator(0.0f, Spin, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void ATotalledPickup::SetShown(bool bShown)
{
	SetActorHiddenInGame(!bShown);
}
