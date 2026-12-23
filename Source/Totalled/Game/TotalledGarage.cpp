#include "Game/TotalledGarage.h"
#include "Game/TotalledSave.h"
#include "Game/LevelDef.h"
#include "Game/TotalledLevelList.h"
#include "Totalled.h"
#include "Dom/JsonObject.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	FGarageVehicle Make(const TCHAR* Id, const TCHAR* Name, const TCHAR* Noun, const TCHAR* Model, const TCHAR* Level, const TCHAR* Medal, const TCHAR* Blurb)
	{
		FGarageVehicle V;
		V.Id = FName(Id);
		V.Name = Name;
		V.Noun = Noun;
		V.Model = FName(Model);
		V.UnlockLevel = FName(Level);
		V.UnlockMedal = Medal;
		V.Blurb = Blurb;
		return V;
	}

	TArray<FGarageVehicle> BuildRoster()
	{
		TArray<FGarageVehicle> R;

		// The coupe keeps the default tune: it is the reference every other vehicle is measured against.
		R.Add(Make(TEXT("coupe"), TEXT("COUPE"), TEXT("CAR"), TEXT("player_coupe"), TEXT(""), TEXT(""), TEXT("QUICK, TIGHT AND TOUGH ENOUGH.")));

		{
			FGarageVehicle V = Make(TEXT("black_cab"), TEXT("BLACK CAB"), TEXT("CAB"), TEXT("black_cab"), TEXT("downtown"), TEXT("GOLD"), TEXT("SOLID, HANDY, TURNS ON A SIXPENCE."));
			FPlayerTune& T = V.Tune;
			T.TopSpeed = 4900.0f; T.BoostTopSpeed = 6000.0f; T.EngineAccel = 1000.0f; T.BoostAccel = 1800.0f;
			T.MaxCornering = 2600.0f; T.YawGain = 8.5f; T.SteerRate = 15.0f; T.DamageScale = 0.85f; T.HitMassRef = 1250.0f;
			T.ComDrop = 25.0f; T.GripHeight = 40.0f;
			T.CamBack = 690.0f; T.CamUp = 290.0f; T.CamAhead = 400.0f; T.CamLookZ = 110.0f;
			R.Add(V);
		}
		{
			FGarageVehicle V = Make(TEXT("bus_double"), TEXT("DOUBLE-DECKER BUS"), TEXT("BUS"), TEXT("bus_double"), TEXT("downtown"), TEXT("PLATINUM"), TEXT("SLOW TO TURN. NOTHING STOPS IT."));
			FPlayerTune& T = V.Tune;
			T.TopSpeed = 4000.0f; T.BoostTopSpeed = 4900.0f; T.EngineAccel = 520.0f; T.BoostAccel = 900.0f;
			T.MaxCornering = 1500.0f; T.YawGain = 6.0f; T.SteerRate = 9.0f; T.DamageScale = 0.5f;
			// Heavy enough that one car does not write it off: it takes a second car, or one lorry.
			T.HitMassRef = 3000.0f;
			T.ComDrop = 110.0f; T.GripHeight = 110.0f; T.BlastScale = 2.0f;
			// High enough to see the road over the roof: the lane ahead must not hide behind the vehicle.
			T.CamBack = 1100.0f; T.CamUp = 1060.0f; T.CamAhead = 1080.0f; T.CamLookZ = 130.0f;
			R.Add(V);
		}
		{
			FGarageVehicle V = Make(TEXT("van"), TEXT("WHITE VAN"), TEXT("VAN"), TEXT("van"), TEXT("motorway"), TEXT("GOLD"), TEXT("SOME WEIGHT, SOME SPEED, NO MANNERS."));
			FPlayerTune& T = V.Tune;
			T.TopSpeed = 4700.0f; T.BoostTopSpeed = 5900.0f; T.EngineAccel = 950.0f; T.BoostAccel = 1700.0f;
			T.MaxCornering = 2300.0f; T.YawGain = 8.0f; T.SteerRate = 14.0f; T.DamageScale = 0.8f; T.HitMassRef = 1250.0f;
			T.ComDrop = 40.0f; T.GripHeight = 55.0f;
			T.CamBack = 760.0f; T.CamUp = 410.0f; T.CamAhead = 500.0f; T.CamLookZ = 115.0f;
			R.Add(V);
		}
		{
			FGarageVehicle V = Make(TEXT("truck_rigid"), TEXT("BOX LORRY"), TEXT("LORRY"), TEXT("truck_rigid"), TEXT("motorway"), TEXT("PLATINUM"), TEXT("NINE TONNES OF BAD NEWS."));
			FPlayerTune& T = V.Tune;
			T.TopSpeed = 4400.0f; T.BoostTopSpeed = 5300.0f; T.EngineAccel = 640.0f; T.BoostAccel = 1100.0f;
			T.MaxCornering = 1700.0f; T.YawGain = 6.5f; T.SteerRate = 10.0f; T.DamageScale = 0.55f; T.HitMassRef = 2400.0f;
			T.ComDrop = 85.0f; T.GripHeight = 90.0f; T.BlastScale = 1.5f;
			// High enough to see the road over the box: the lane ahead must not hide behind the vehicle.
			T.CamBack = 960.0f; T.CamUp = 900.0f; T.CamAhead = 1000.0f; T.CamLookZ = 100.0f;
			R.Add(V);
		}
		{
			FGarageVehicle V = Make(TEXT("ice_cream_van"), TEXT("ICE CREAM VAN"), TEXT("VAN"), TEXT("ice_cream_van"), TEXT("seaside"), TEXT("GOLD"), TEXT("SUGAR RUSH: A BOOST THAT KEEPS GOING."));
			FPlayerTune& T = V.Tune;
			T.TopSpeed = 4300.0f; T.BoostTopSpeed = 6000.0f; T.EngineAccel = 900.0f; T.BoostAccel = 1800.0f;
			T.BoostSeconds = 5.0f; T.BoostRefill = 0.08f;
			T.MaxCornering = 2100.0f; T.YawGain = 7.5f; T.SteerRate = 13.0f; T.DamageScale = 0.8f; T.HitMassRef = 1250.0f;
			T.ComDrop = 50.0f; T.GripHeight = 65.0f;
			T.CamBack = 800.0f; T.CamUp = 470.0f; T.CamAhead = 540.0f; T.CamLookZ = 120.0f;
			R.Add(V);
		}
		{
			FGarageVehicle V = Make(TEXT("motorbike"), TEXT("MOTORBIKE"), TEXT("BIKE"), TEXT("motorbike"), TEXT("seaside"), TEXT("PLATINUM"), TEXT("FAST, TINY, BREAKABLE. THREAD THE GAPS."));
			FPlayerTune& T = V.Tune;
			T.TopSpeed = 6200.0f; T.BoostTopSpeed = 7600.0f; T.EngineAccel = 1700.0f; T.BoostAccel = 2800.0f;
			T.MaxCornering = 3600.0f; T.YawGain = 11.0f; T.SteerRate = 22.0f; T.DamageScale = 1.0f; T.HitMassRef = 0.0f;
			T.ComDrop = 8.0f; T.GripHeight = 50.0f;
			// Further back and higher than the coupe: the bike is lower than every car around it, so a low camera
			// sees nothing but the back of the car in front.
			T.CamBack = 680.0f; T.CamUp = 380.0f; T.CamAhead = 620.0f; T.CamLookZ = 60.0f;
			T.BlastScale = 2.0f; T.Downforce = 0.00002f; T.OutriggerClearance = 12.0f;
			T.bBike = true;
			T.RiderModel = FName(TEXT("rider_01_sit"));
			T.RiderOffsetVox = FVector(3.0, 0.0, 5.0);
			R.Add(V);
		}
		{
			FGarageVehicle V = Make(TEXT("coach"), TEXT("COACH"), TEXT("COACH"), TEXT("coach"), TEXT(""), TEXT("PLATINUM"), TEXT("THE LAST WORD IN MOMENTUM."));
			FPlayerTune& T = V.Tune;
			T.TopSpeed = 4700.0f; T.BoostTopSpeed = 5700.0f; T.EngineAccel = 560.0f; T.BoostAccel = 1000.0f;
			T.MaxCornering = 1500.0f; T.YawGain = 6.0f; T.SteerRate = 9.0f; T.DamageScale = 0.5f; T.HitMassRef = 3000.0f;
			T.ComDrop = 100.0f; T.GripHeight = 100.0f; T.BlastScale = 1.6f;
			// High enough to see the road over the roof: the lane ahead must not hide behind the vehicle.
			T.CamBack = 1180.0f; T.CamUp = 940.0f; T.CamAhead = 1050.0f; T.CamLookZ = 120.0f;
			R.Add(V);
		}
		return R;
	}

	bool HasFlag(const TCHAR* Name)
	{
		return FParse::Param(FCommandLine::Get(), Name);
	}
}

namespace TotalledGarage
{
	const TArray<FGarageVehicle>& All()
	{
		static const TArray<FGarageVehicle> Roster = BuildRoster();
		return Roster;
	}

	const FGarageVehicle* Find(FName Id)
	{
		for (const FGarageVehicle& V : All())
		{
			if (V.Id == Id)
			{
				return &V;
			}
		}
		return nullptr;
	}

	const FGarageVehicle& Starter()
	{
		return All()[0];
	}

	int32 MedalRank(const FString& Medal)
	{
		if (Medal == TEXT("PLATINUM")) { return 4; }
		if (Medal == TEXT("GOLD")) { return 3; }
		if (Medal == TEXT("SILVER")) { return 2; }
		if (Medal == TEXT("BRONZE")) { return 1; }
		return 0;
	}

	FString MedalName(int32 Rank)
	{
		static const TCHAR* Names[5] = { TEXT(""), TEXT("BRONZE"), TEXT("SILVER"), TEXT("GOLD"), TEXT("PLATINUM") };
		return Names[FMath::Clamp(Rank, 0, 4)];
	}

	FGarageStats Stats(const FGarageVehicle& Vehicle, float MassKg)
	{
		const FPlayerTune& T = Vehicle.Tune;
		FGarageStats S;
		S.Speed = FMath::Clamp((T.TopSpeed - 3600.0f) / (6200.0f - 3600.0f), 0.04f, 1.0f);
		S.Handling = FMath::Clamp((T.MaxCornering - 1400.0f) / (3700.0f - 1400.0f), 0.04f, 1.0f);
		S.Smash = FMath::Clamp(FMath::Loge(FMath::Max(MassKg, 1.0f) / 150.0f) / FMath::Loge(14000.0f / 150.0f), 0.04f, 1.0f);
		S.Tough = FMath::Clamp((1.7f - T.DamageScale) / (1.7f - 0.45f), 0.04f, 1.0f);
		return S;
	}

	FString LevelDisplayName(FName LevelId)
	{
		static TMap<FName, FString> Cache;
		if (const FString* Found = Cache.Find(LevelId))
		{
			return *Found;
		}
		FString Error;
		const TSharedPtr<FLevelDef> Def = FLevelDef::Load(LevelId.ToString(), Error);
		const FString Name = Def.IsValid() ? Def->Name.ToUpper() : LevelId.ToString().ToUpper();
		Cache.Add(LevelId, Name);
		return Name;
	}

	FString RequirementText(const FGarageVehicle& Vehicle)
	{
		if (Vehicle.UnlockMedal.IsEmpty())
		{
			return FString();
		}
		if (Vehicle.UnlockLevel.IsNone())
		{
			return FString::Printf(TEXT("%s ON EVERY LEVEL"), *Vehicle.UnlockMedal);
		}
		return FString::Printf(TEXT("%s ON %s"), *Vehicle.UnlockMedal, *LevelDisplayName(Vehicle.UnlockLevel));
	}
}

// ---------------------------------------------------------------------------------------------

FString FGarageSave::GetPath()
{
	return TotalledSave::PathFor(TEXT("TotalledGarage.json"));
}

bool FGarageSave::UnlockAllFlag()
{
	return HasFlag(TEXT("TotalledUnlockAll"));
}

bool FGarageSave::IsSaveAllowed()
{
	if (UnlockAllFlag())
	{
		return false;
	}
	// A test profile (-TotalledSaveDir) may always be written.
	if (!TotalledSave::SandboxDir().IsEmpty())
	{
		return true;
	}
	if (HasFlag(TEXT("TotalledNoSave")))
	{
		return false;
	}
	if (HasFlag(TEXT("TotalledAllowSave")))
	{
		return true;
	}
	return !(HasFlag(TEXT("TotalledAuto")) || HasFlag(TEXT("TotalledIdle")));
}

bool FGarageSave::IsUnlocked(FName Id) const
{
	const FGarageVehicle* V = TotalledGarage::Find(Id);
	if (!V)
	{
		return false;
	}
	return V->UnlockMedal.IsEmpty() || Unlocked.Contains(Id) || UnlockAllFlag();
}

TArray<FName> FGarageSave::AwardMedal(const FString& LevelId, int32 MedalRank)
{
	TArray<FName> Opened;
	int32& Best = BestMedal.FindOrAdd(LevelId);
	Best = FMath::Max(Best, MedalRank);

	for (const FGarageVehicle& V : TotalledGarage::All())
	{
		if (V.UnlockMedal.IsEmpty() || Unlocked.Contains(V.Id))
		{
			continue;
		}
		const int32 Need = TotalledGarage::MedalRank(V.UnlockMedal);
		bool bEarned = false;
		if (V.UnlockLevel.IsNone())
		{
			bEarned = true;
			// "On every level" means every level that is installed: one still to come cannot hold a vehicle back.
			for (const FString& Id : TotalledLevels::Installed())
			{
				const int32* Rank = BestMedal.Find(Id);
				bEarned = bEarned && Rank && *Rank >= Need;
			}
		}
		else
		{
			const int32* Rank = BestMedal.Find(V.UnlockLevel.ToString());
			bEarned = Rank && *Rank >= Need;
		}
		if (bEarned)
		{
			Unlocked.Add(V.Id);
			Opened.Add(V.Id);
		}
	}
	if (Opened.Num() > 0 || MedalRank > 0)
	{
		Save();
	}
	return Opened;
}

const FGarageVehicle* FGarageSave::NextTarget(const FString& LevelId) const
{
	const FGarageVehicle* Any = nullptr;
	for (const FGarageVehicle& V : TotalledGarage::All())
	{
		if (IsUnlocked(V.Id))
		{
			continue;
		}
		if (V.UnlockLevel == FName(*LevelId))
		{
			return &V;
		}
		if (!Any)
		{
			Any = &V;
		}
	}
	return Any;
}

void FGarageSave::Load(const TMap<FString, int32>& BestScores)
{
	Unlocked.Reset();
	BestMedal.Reset();

	bool bHaveSet = false;
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *GetPath()))
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
			if (Root->TryGetArrayField(TEXT("unlocked"), List))
			{
				bHaveSet = true;
				for (const TSharedPtr<FJsonValue>& Item : *List)
				{
					Unlocked.Add(FName(*Item->AsString()));
				}
			}
			const TSharedPtr<FJsonObject>* Medals = nullptr;
			if (Root->TryGetObjectField(TEXT("medals"), Medals))
			{
				for (const auto& Pair : (*Medals)->Values)
				{
					BestMedal.Add(FString(Pair.Key), (int32)Pair.Value->AsNumber());
				}
			}
			FString Sel;
			if (Root->TryGetStringField(TEXT("selected"), Sel))
			{
				Selected = FName(*Sel);
			}
		}
	}
	bHasFile = bHaveSet;
	if (bHaveSet)
	{
		return;
	}

	// One-off migration: nothing stored yet, so the medals already won (saved best scores against each level's
	// targets) open what they open. After this the stored set is the only truth and nothing is ever re-locked.
	for (const FString& Id : TotalledLevels::Installed())
	{
		const int32* Score = BestScores.Find(Id);
		if (!Score)
		{
			continue;
		}
		FString Error;
		const TSharedPtr<FLevelDef> Def = FLevelDef::Load(Id, Error);
		if (!Def.IsValid())
		{
			continue;
		}
		int32 Rank = 0;
		Rank = *Score >= Def->Bronze ? 1 : Rank;
		Rank = *Score >= Def->Silver ? 2 : Rank;
		Rank = *Score >= Def->Gold ? 3 : Rank;
		Rank = *Score >= Def->Platinum ? 4 : Rank;
		if (Rank > 0)
		{
			AwardMedal(Id, Rank);
		}
	}
	bHasFile = true;
	UE_LOG(LogTotalled, Display, TEXT("Garage migrated from saved scores: %d vehicles unlocked"), Unlocked.Num());
	Save();
}

void FGarageSave::Save() const
{
	if (!IsSaveAllowed())
	{
		return;
	}
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> List;
	for (const FGarageVehicle& V : TotalledGarage::All())
	{
		if (Unlocked.Contains(V.Id))
		{
			List.Add(MakeShared<FJsonValueString>(V.Id.ToString()));
		}
	}
	Root->SetArrayField(TEXT("unlocked"), List);
	const TSharedRef<FJsonObject> Medals = MakeShared<FJsonObject>();
	for (const auto& Pair : BestMedal)
	{
		Medals->SetNumberField(Pair.Key, Pair.Value);
	}
	Root->SetObjectField(TEXT("medals"), Medals);
	Root->SetStringField(TEXT("selected"), Selected.IsNone() ? FString() : Selected.ToString());
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Root, Writer);
	FFileHelper::SaveStringToFile(Text, *GetPath());
}
