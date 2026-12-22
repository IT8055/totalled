#include "Game/LevelDef.h"
#include "Game/TotalledBackdropDef.h"
#include "Voxel/VoxelLibrary.h"
#include "Totalled.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	typedef TSharedPtr<FJsonObject> FObj;
	const float M = 100.0f; // metres to cm
	const float KMH = 100.0f / 3.6f; // km/h to cm/s

	bool GetVec2(const FObj& Obj, const TCHAR* Key, FVector2D& Out, float Scale = M)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj->TryGetArrayField(Key, Arr) && Arr->Num() >= 2)
		{
			Out = FVector2D((*Arr)[0]->AsNumber() * Scale, (*Arr)[1]->AsNumber() * Scale);
			return true;
		}
		return false;
	}

	/** Added to every position in the file ("origin_m"), so a level can be authored around its junction and then slid along the map. */
	FVector2D GOrigin = FVector2D::ZeroVector;

	bool GetPos(const FObj& Obj, const TCHAR* Key, FVector2D& Out)
	{
		if (GetVec2(Obj, Key, Out))
		{
			Out += GOrigin;
			return true;
		}
		return false;
	}

	bool GetNumbers(const FObj& Obj, const TCHAR* Key, TArray<double>& Out)
	{
		Out.Reset();
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj->TryGetArrayField(Key, Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				Out.Add(V->AsNumber());
			}
			return Out.Num() > 0;
		}
		return false;
	}

	float GetNum(const FObj& Obj, const TCHAR* Key, float Default)
	{
		double V = 0.0;
		return Obj->TryGetNumberField(Key, V) ? (float)V : Default;
	}

	bool GetColor(const FObj& Obj, const TCHAR* Key, FColor& Out)
	{
		FString Name;
		if (Obj->TryGetStringField(Key, Name))
		{
			if (Name == TEXT("yellow"))
			{
				Out = FColor(240, 198, 40);
			}
			else if (Name == TEXT("red"))
			{
				Out = FColor(200, 50, 45);
			}
			else
			{
				Out = FColor(236, 236, 230);
			}
			return true;
		}
		TArray<double> N;
		if (GetNumbers(Obj, Key, N) && N.Num() >= 3)
		{
			Out = FColor((uint8)N[0], (uint8)N[1], (uint8)N[2], 255);
			return true;
		}
		return false;
	}

	/** Rough vehicle lengths, used only to space out queues before the models are loaded. */
	float ApproxLength(FName Model)
	{
		const FString S = Model.ToString();
		FString Cab, Trailer;
		if (S.Split(TEXT("+"), &Cab, &Trailer))
		{
			// A rig: cab, the gap at the hitch, and the trailer behind it.
			return 600.0f + 60.0f + (Trailer.Contains(TEXT("tanker")) ? 1155.0f : 1365.0f);
		}
		if (S.StartsWith(TEXT("bus")) || S == TEXT("coach"))
		{
			return 1150.0f;
		}
		if (S == TEXT("truck_rigid"))
		{
			return 760.0f;
		}
		if (S == TEXT("van") || S == TEXT("ice_cream_van") || S == TEXT("pickup"))
		{
			return 560.0f;
		}
		if (S == TEXT("motorbike") || S == TEXT("scooter"))
		{
			return 220.0f;
		}
		return 470.0f;
	}

	/** Length of the leading unit: the cab of a rig, otherwise the whole vehicle. A vehicle is placed by the centre of this. */
	float ApproxLeadLength(FName Model)
	{
		return Model.ToString().Contains(TEXT("+")) ? 600.0f : ApproxLength(Model);
	}

	const FColor GCarColors[] =
	{
		FColor(214, 48, 49), FColor(9, 132, 227), FColor(0, 184, 148), FColor(253, 203, 110), FColor(225, 112, 85),
		FColor(108, 92, 231), FColor(236, 240, 241), FColor(45, 52, 54), FColor(178, 190, 195), FColor(0, 206, 201),
		FColor(232, 67, 147), FColor(99, 110, 114), FColor(250, 177, 160), FColor(85, 239, 196), FColor(116, 185, 255),
		FColor(162, 155, 254), FColor(255, 234, 167), FColor(30, 39, 46), FColor(192, 57, 43), FColor(39, 174, 96),
	};

	void ParseMix(const FObj& Obj, TArray<FLevelMixEntry>& Out)
	{
		const FObj* Mix = nullptr;
		if (Obj->TryGetObjectField(TEXT("mix"), Mix))
		{
			for (const auto& Pair : (*Mix)->Values)
			{
				FLevelMixEntry E;
				E.Model = FName(*FString(Pair.Key));
				E.Weight = (float)Pair.Value->AsNumber();
				Out.Add(E);
			}
		}
		if (Out.Num() == 0)
		{
			Out.Add({ FName(TEXT("hatchback")), 1.0f });
		}
	}

	FName PickModel(const TArray<FLevelMixEntry>& Mix, FRandomStream& Rng)
	{
		float Total = 0.0f;
		for (const FLevelMixEntry& E : Mix)
		{
			Total += E.Weight;
		}
		float Roll = Rng.FRand() * Total;
		for (const FLevelMixEntry& E : Mix)
		{
			Roll -= E.Weight;
			if (Roll <= 0.0f)
			{
				return E.Model;
			}
		}
		return Mix.Last().Model;
	}

	bool UsesRandomTint(FName Model)
	{
		// Liveried vehicles keep their own colours.
		static const TSet<FName> Fixed = {
			TEXT("black_cab"), TEXT("bus_single"), TEXT("bus_double"), TEXT("coach"), TEXT("ice_cream_van"),
			TEXT("truck_rigid"), TEXT("truck_cab"), TEXT("trailer_box"), TEXT("trailer_tanker"), TEXT("van") };
		return !Fixed.Contains(Model);
	}

	void AssignTint(FLevelTrafficSpawn& Spawn, FRandomStream& Rng)
	{
		const int32 Pick = Rng.RandRange(0, UE_ARRAY_COUNT(GCarColors) - 1);
		if (UsesRandomTint(Spawn.Model))
		{
			Spawn.bHasTint = true;
			Spawn.Tint = GCarColors[Pick];
		}
	}

	void ParsePlacement(const FObj& Obj, FLevelPlacement& Out)
	{
		FString Model;
		Obj->TryGetStringField(TEXT("model"), Model);
		Out.Model = FName(*Model);
		GetPos(Obj, TEXT("pos"), Out.Pos);
		Out.Yaw = GetNum(Obj, TEXT("yaw"), 0.0f);
		Out.bHasTint = GetColor(Obj, TEXT("tint"), Out.Tint);
	}

	void ParsePaint(const FObj& Obj, FLevelDef& Def)
	{
		FLevelPaint P;
		FString Type;
		Obj->TryGetStringField(TEXT("type"), Type);
		P.Type = FName(*Type);
		TArray<double> N;
		if (GetNumbers(Obj, TEXT("rect"), N) && N.Num() >= 4)
		{
			P.Rect = FBox2D(FVector2D(FMath::Min(N[0], N[2]) * M, FMath::Min(N[1], N[3]) * M),
				FVector2D(FMath::Max(N[0], N[2]) * M, FMath::Max(N[1], N[3]) * M));
		}
		else if (GetNumbers(Obj, TEXT("circle"), N) && N.Num() >= 3)
		{
			P.bCircle = true;
			P.Centre = FVector2D(N[0] * M, N[1] * M);
			P.Radius = (float)N[2] * M;
		}
		else if (GetNumbers(Obj, TEXT("ring"), N) && N.Num() >= 4)
		{
			P.bCircle = true;
			P.Centre = FVector2D(N[0] * M, N[1] * M);
			P.InnerRadius = (float)N[2] * M;
			P.Radius = (float)N[3] * M;
		}
		else if (GetPos(Obj, TEXT("from"), P.A) && GetPos(Obj, TEXT("to"), P.B))
		{
			P.bStrip = true;
			P.HalfWidth = GetNum(Obj, TEXT("width_m"), 4.0f) * M * 0.5f;
		}
		if (P.Rect.bIsValid)
		{
			P.Rect = P.Rect.ShiftBy(GOrigin);
		}
		if (P.bCircle)
		{
			P.Centre += GOrigin;
		}
		FString Along;
		if (Obj->TryGetStringField(TEXT("along"), Along))
		{
			P.bAlongX = !Along.Equals(TEXT("y"), ESearchCase::IgnoreCase);
		}
		const bool bLate = (Type == TEXT("zebra") || Type == TEXT("boxjunction") || Type == TEXT("hatch"));
		(bLate ? Def.LatePaint : Def.Paint).Add(P);
	}

	void ParseLine(const FObj& Obj, TArray<FLevelLine>& Out)
	{
		FLevelLine L;
		GetPos(Obj, TEXT("from"), L.A);
		GetPos(Obj, TEXT("to"), L.B);
		GetColor(Obj, TEXT("color"), L.Color);
		L.WidthVox = FMath::Max(1, (int32)GetNum(Obj, TEXT("width"), 1.0f));
		TArray<double> Dash;
		if (GetNumbers(Obj, TEXT("dash"), Dash) && Dash.Num() >= 2)
		{
			L.DashVox = (int32)Dash[0];
			L.GapVox = (int32)Dash[1];
		}
		Out.Add(L);
	}

	/**
	 * A two-way road along a line or a polyline ("points"): pavements, carriageway, markings and
	 * one lane path per lane and direction (left-hand traffic).
	 */
	void ExpandRoad(const FObj& Obj, FLevelDef& Def, TArray<FLevelPaint>& Surfaces)
	{
		FString Id;
		Obj->TryGetStringField(TEXT("id"), Id);

		TArray<FVector2D> Pts;
		const TArray<TSharedPtr<FJsonValue>>* PtArr = nullptr;
		if (Obj->TryGetArrayField(TEXT("points"), PtArr))
		{
			for (const TSharedPtr<FJsonValue>& V : *PtArr)
			{
				const TArray<TSharedPtr<FJsonValue>>& Pair = V->AsArray();
				if (Pair.Num() >= 2)
				{
					Pts.Add(FVector2D(Pair[0]->AsNumber() * M, Pair[1]->AsNumber() * M) + GOrigin);
				}
			}
		}
		else
		{
			FVector2D A, B;
			if (GetPos(Obj, TEXT("from"), A) && GetPos(Obj, TEXT("to"), B))
			{
				Pts.Add(A);
				Pts.Add(B);
			}
		}
		const int32 N = Pts.Num();
		if (N < 2)
		{
			return;
		}

		const int32 NumLanes = FMath::Max(1, (int32)GetNum(Obj, TEXT("lanes"), 1.0f));
		const float LaneW = GetNum(Obj, TEXT("lane_width"), 3.4f) * M;
		const float Pavement = GetNum(Obj, TEXT("pavement"), 4.0f) * M;
		const float Median = GetNum(Obj, TEXT("median"), 0.0f) * M;
		const float Speed = GetNum(Obj, TEXT("speed_kmh"), 48.0f) * KMH;
		FString CentreStyle = TEXT("dash");
		Obj->TryGetStringField(TEXT("centre"), CentreStyle);
		bool bYellowEdge = true;
		Obj->TryGetBoolField(TEXT("yellow_edge"), bYellowEdge);
		FString Verge = TEXT("pavement");
		Obj->TryGetStringField(TEXT("verge"), Verge);
		bool bOneWay = false;
		Obj->TryGetBoolField(TEXT("one_way"), bOneWay);
		const float HalfW = (bOneWay ? NumLanes * 0.5f : (float)NumLanes) * LaneW + Median * 0.5f;

		// The surface runs on past both ends of the lanes, so traffic never meets a kerb where the road "stops".
		const float Overrun = GetNum(Obj, TEXT("overrun"), 25.0f) * M;
		TArray<FVector2D> Paint = Pts;
		Paint[0] -= (Pts[1] - Pts[0]).GetSafeNormal() * Overrun;
		Paint[N - 1] += (Pts[N - 1] - Pts[N - 2]).GetSafeNormal() * Overrun;

		auto AddSurface = [&](TArray<FLevelPaint>& Out, FName Type, float HalfWidth)
		{
			for (int32 i = 0; i + 1 < N; ++i)
			{
				FLevelPaint P;
				P.Type = Type;
				P.bStrip = true;
				P.A = Paint[i];
				P.B = Paint[i + 1];
				P.HalfWidth = HalfWidth;
				Out.Add(P);
			}
			// Round off the outside of each bend.
			for (int32 i = 1; i + 1 < N; ++i)
			{
				FLevelPaint P;
				P.Type = Type;
				P.bCircle = true;
				P.Centre = Pts[i];
				P.Radius = HalfWidth;
				Out.Add(P);
			}
		};
		if (Pavement > 0.0f)
		{
			AddSurface(Def.Paint, FName(*Verge), HalfW + Pavement);
		}
		AddSurface(Surfaces, TEXT("road"), HalfW);
		if (Median > 0.0f)
		{
			AddSurface(Surfaces, TEXT("median"), Median * 0.5f);
		}

		// Shift a polyline sideways (positive = left of travel), mitring the corners.
		auto Offset = [N](const TArray<FVector2D>& In, float Dist)
		{
			TArray<FVector2D> Out;
			Out.Reserve(N);
			for (int32 i = 0; i < N; ++i)
			{
				const FVector2D DirIn = (i > 0 ? In[i] - In[i - 1] : In[1] - In[0]).GetSafeNormal();
				const FVector2D DirOut = (i + 1 < N ? In[i + 1] - In[i] : In[i] - In[i - 1]).GetSafeNormal();
				const FVector2D LeftIn(DirIn.Y, -DirIn.X);
				const FVector2D LeftOut(DirOut.Y, -DirOut.X);
				const FVector2D Miter = (LeftIn + LeftOut).GetSafeNormal();
				const double Cos = FMath::Max(0.35, FVector2D::DotProduct(Miter, LeftIn));
				Out.Add(In[i] + Miter * (Dist / Cos));
			}
			return Out;
		};

		auto AddLine = [&](float Off, const FColor& Color, int32 Dash, int32 Gap, int32 Width)
		{
			const TArray<FVector2D> P = Offset(Paint, Off);
			for (int32 i = 0; i + 1 < N; ++i)
			{
				FLevelLine L;
				L.A = P[i];
				L.B = P[i + 1];
				L.Color = Color;
				L.DashVox = Dash;
				L.GapVox = Gap;
				L.WidthVox = Width;
				Def.RoadLines.Add(L);
			}
		};
		const FColor White(236, 236, 230);
		const FColor Yellow(240, 198, 40);
		if (bOneWay)
		{
			for (int32 i = 1; i < NumLanes; ++i)
			{
				AddLine(-HalfW + i * LaneW, White, 8, 16, 1);
			}
		}
		else
		{
			if (Median <= 0.0f)
			{
				if (CentreStyle == TEXT("double"))
				{
					AddLine(15.0f, White, 0, 0, 1);
					AddLine(-15.0f, White, 0, 0, 1);
				}
				else if (CentreStyle == TEXT("solid"))
				{
					AddLine(0.0f, White, 0, 0, 1);
				}
				else
				{
					AddLine(0.0f, White, 26, 14, 1);
				}
			}
			for (int32 i = 1; i < NumLanes; ++i)
			{
				const float Off = Median * 0.5f + i * LaneW;
				AddLine(Off, White, 8, 16, 1);
				AddLine(-Off, White, 8, 16, 1);
			}
		}
		AddLine(HalfW - 30.0f, bYellowEdge ? Yellow : White, 0, 0, 1);
		AddLine(-(HalfW - 30.0f), bYellowEdge ? Yellow : White, 0, 0, 1);

		const float SmoothR = GetNum(Obj, TEXT("smooth"), N > 2 ? 30.0f : 0.0f) * M;
		auto AddRoadLane = [&](const FString& LaneId, float Off, bool bReverse)
		{
			TArray<FVector2D> P = Offset(Pts, Off);
			TSharedPtr<FRailPath> Lane = MakeShared<FRailPath>();
			Lane->Id = FName(*LaneId);
			for (int32 i = 0; i < N; ++i)
			{
				const FVector2D& Pt = P[bReverse ? N - 1 - i : i];
				Lane->Points.Add(FVector(Pt.X, Pt.Y, 0.0));
			}
			Lane->SpeedLimit = Speed;
			Lane->Build();
			if (SmoothR > 0.0f)
			{
				Lane->Smooth(SmoothR);
			}
			Def.Lanes.Add(Lane);
		};
		if (bOneWay)
		{
			// Lane 0 is the right-hand (fast) lane, all lanes run first point to last.
			for (int32 i = 0; i < NumLanes; ++i)
			{
				AddRoadLane(FString::Printf(TEXT("%s_f%d"), *Id, i), -HalfW + (i + 0.5f) * LaneW, false);
			}
		}
		else
		{
			// Lane 0 is nearest the centre line. Forward lanes run first point to last, on the left of the centre line.
			for (int32 i = 0; i < NumLanes; ++i)
			{
				const float Off = Median * 0.5f + (i + 0.5f) * LaneW;
				AddRoadLane(FString::Printf(TEXT("%s_f%d"), *Id, i), Off, false);
				AddRoadLane(FString::Printf(TEXT("%s_b%d"), *Id, i), -Off, true);
			}
		}
	}

	void ParseTraffic(const FObj& Obj, FLevelDef& Def)
	{
		const FObj* Sub = nullptr;
		if (Obj->TryGetObjectField(TEXT("stream"), Sub))
		{
			// Moving vehicles spread along a lane at the start.
			FString Lane;
			(*Sub)->TryGetStringField(TEXT("lane"), Lane);
			TArray<FLevelMixEntry> Mix;
			ParseMix(*Sub, Mix);
			FRandomStream Rng((int32)GetNum(*Sub, TEXT("seed"), 1.0f));
			const float From = GetNum(*Sub, TEXT("from_s_m"), 0.0f) * M;
			const float To = GetNum(*Sub, TEXT("to_s_m"), 100.0f) * M;
			TArray<double> Gap;
			float GapMin = 1800.0f, GapMax = 3000.0f;
			if (GetNumbers(*Sub, TEXT("gap_m"), Gap) && Gap.Num() >= 2)
			{
				GapMin = (float)Gap[0] * M;
				GapMax = (float)Gap[1] * M;
			}
			const float SpeedKmh = GetNum(*Sub, TEXT("speed_kmh"), -1.0f);
			// Place from the front of the stream backwards so the lead vehicle is deterministic.
			float S = To;
			while (S >= From)
			{
				FLevelTrafficSpawn Spawn;
				Spawn.Lane = FName(*Lane);
				Spawn.Model = PickModel(Mix, Rng);
				Spawn.S = S;
				Spawn.Speed = SpeedKmh >= 0.0f ? SpeedKmh * KMH : -1.0f;
				AssignTint(Spawn, Rng);
				Def.Traffic.Add(Spawn);
				S -= ApproxLength(Spawn.Model) + Rng.FRandRange(GapMin, GapMax);
			}
			return;
		}
		if (Obj->TryGetObjectField(TEXT("queue"), Sub))
		{
			// Stationary vehicles nose to tail, for example waiting at a red light.
			FString Lane;
			(*Sub)->TryGetStringField(TEXT("lane"), Lane);
			TArray<FLevelMixEntry> Mix;
			ParseMix(*Sub, Mix);
			FRandomStream Rng((int32)GetNum(*Sub, TEXT("seed"), 1.0f));
			const int32 Count = (int32)GetNum(*Sub, TEXT("count"), 4.0f);
			const float Gap = GetNum(*Sub, TEXT("gap_m"), 2.2f) * M;
			float Front = GetNum(*Sub, TEXT("head_s_m"), 100.0f) * M;
			for (int32 i = 0; i < Count; ++i)
			{
				FLevelTrafficSpawn Spawn;
				Spawn.Lane = FName(*Lane);
				Spawn.Model = PickModel(Mix, Rng);
				const float Len = ApproxLength(Spawn.Model);
				Spawn.S = Front - ApproxLeadLength(Spawn.Model) * 0.5f;
				Spawn.Speed = 0.0f;
				AssignTint(Spawn, Rng);
				Def.Traffic.Add(Spawn);
				Front -= Len + Gap + Rng.FRandRange(0.0f, 80.0f);
			}
			return;
		}
		if (Obj->TryGetObjectField(TEXT("flow"), Sub))
		{
			// Vehicles entering at the lane start over a time window.
			FString Lane;
			(*Sub)->TryGetStringField(TEXT("lane"), Lane);
			TArray<FLevelMixEntry> Mix;
			ParseMix(*Sub, Mix);
			FRandomStream Rng((int32)GetNum(*Sub, TEXT("seed"), 1.0f));
			const float FromT = GetNum(*Sub, TEXT("from_t"), 0.0f);
			const float ToT = GetNum(*Sub, TEXT("to_t"), 30.0f);
			const float FlowKmh = GetNum(*Sub, TEXT("speed_kmh"), -1.0f);
			TArray<double> Gap;
			float GapMin = 2.0f, GapMax = 4.0f;
			if (GetNumbers(*Sub, TEXT("gap_s"), Gap) && Gap.Num() >= 2)
			{
				GapMin = (float)Gap[0];
				GapMax = (float)Gap[1];
			}
			float T = FromT + Rng.FRandRange(0.0f, GapMin);
			while (T <= ToT)
			{
				FLevelTrafficSpawn Spawn;
				Spawn.Lane = FName(*Lane);
				Spawn.Model = PickModel(Mix, Rng);
				// A small positive time so it counts as a timed spawn even at T = 0.
				Spawn.Time = FMath::Max(T, 0.01f);
				Spawn.Speed = FlowKmh >= 0.0f ? FlowKmh * KMH : -1.0f;
				AssignTint(Spawn, Rng);
				Def.Traffic.Add(Spawn);
				// Long vehicles need a longer gap behind them.
				T += Rng.FRandRange(GapMin, GapMax) + ApproxLength(Spawn.Model) / 1400.0f;
			}
			return;
		}

		FLevelTrafficSpawn Spawn;
		FString Lane, Model;
		Obj->TryGetStringField(TEXT("lane"), Lane);
		Obj->TryGetStringField(TEXT("model"), Model);
		Spawn.Lane = FName(*Lane);
		Spawn.Model = FName(*Model);
		Spawn.Time = GetNum(Obj, TEXT("t"), 0.0f);
		Spawn.S = GetNum(Obj, TEXT("s_m"), 0.0f) * M;
		const float SpeedKmh = GetNum(Obj, TEXT("speed_kmh"), -1.0f);
		Spawn.Speed = SpeedKmh >= 0.0f ? SpeedKmh * KMH : -1.0f;
		Spawn.bHasTint = GetColor(Obj, TEXT("tint"), Spawn.Tint);
		Obj->TryGetBoolField(TEXT("jackpot"), Spawn.bJackpot);
		if (!Spawn.bHasTint)
		{
			FRandomStream Rng(GetTypeHash(Spawn.Lane) + (int32)(Spawn.S + Spawn.Time * 977.0f));
			AssignTint(Spawn, Rng);
		}
		Def.Traffic.Add(Spawn);
	}
}

TSharedPtr<FLevelDef> FLevelDef::Load(const FString& LevelId, FString& OutError)
{
	const FString Path = UVoxelLibrary::GetDataDir() / TEXT("Levels") / (LevelId + TEXT(".json"));
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		OutError = FString::Printf(TEXT("cannot read %s"), *Path);
		return nullptr;
	}
	FObj Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = FString::Printf(TEXT("bad JSON in %s: %s"), *Path, *Reader->GetErrorMessage());
		return nullptr;
	}

	TSharedPtr<FLevelDef> Def = MakeShared<FLevelDef>();
	Def->Id = LevelId;
	Root->TryGetStringField(TEXT("name"), Def->Name);
	Root->TryGetStringField(TEXT("subtitle"), Def->Subtitle);
	Root->TryGetStringField(TEXT("hint"), Def->Hint);
	GOrigin = FVector2D::ZeroVector;
	GetVec2(Root, TEXT("origin_m"), GOrigin);
	GetVec2(Root, TEXT("size_m"), Def->GroundSize);
	Def->Focus = GOrigin;
	GetPos(Root, TEXT("focus_m"), Def->Focus);
	FString Base;
	if (Root->TryGetStringField(TEXT("base"), Base))
	{
		Def->GroundBase = FName(*Base);
	}

	const FObj* Sun = nullptr;
	if (Root->TryGetObjectField(TEXT("sun"), Sun))
	{
		Def->SunPitch = GetNum(*Sun, TEXT("pitch"), Def->SunPitch);
		Def->SunYaw = GetNum(*Sun, TEXT("yaw"), Def->SunYaw);
		Def->SunIntensity = GetNum(*Sun, TEXT("intensity"), Def->SunIntensity);
		Def->SkyIntensity = GetNum(*Sun, TEXT("sky"), Def->SkyIntensity);
		FColor C;
		if (GetColor(*Sun, TEXT("color"), C))
		{
			Def->SunColor = FLinearColor::FromSRGBColor(C);
		}
		if (GetColor(*Sun, TEXT("fog"), C))
		{
			Def->FogColor = FLinearColor::FromSRGBColor(C);
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;

	// Early paint entries come before roads so roads draw over parks, beaches and so on.
	if (Root->TryGetArrayField(TEXT("paint_under"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			ParsePaint(V->AsObject(), *Def);
		}
	}
	if (Root->TryGetArrayField(TEXT("roads"), Arr))
	{
		// Every verge goes down before any carriageway, so one road's pavement never cuts across another road.
		TArray<FLevelPaint> Surfaces;
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			ExpandRoad(V->AsObject(), *Def, Surfaces);
		}
		Def->Paint.Append(Surfaces);
	}
	if (Root->TryGetArrayField(TEXT("paint"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			ParsePaint(V->AsObject(), *Def);
		}
	}
	if (Root->TryGetArrayField(TEXT("junctions"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			FLevelPaint P;
			P.Type = TEXT("road");
			TArray<double> N;
			if (GetNumbers(Obj, TEXT("rect"), N) && N.Num() >= 4)
			{
				P.Rect = FBox2D(FVector2D(FMath::Min(N[0], N[2]) * M, FMath::Min(N[1], N[3]) * M),
					FVector2D(FMath::Max(N[0], N[2]) * M, FMath::Max(N[1], N[3]) * M));
			}
			else if (GetNumbers(Obj, TEXT("circle"), N) && N.Num() >= 3)
			{
				P.bCircle = true;
				P.Centre = FVector2D(N[0] * M, N[1] * M);
				P.Radius = (float)N[2] * M;
			}
			if (P.Rect.bIsValid)
			{
				P.Rect = P.Rect.ShiftBy(GOrigin);
			}
			if (P.bCircle)
			{
				P.Centre += GOrigin;
			}
			Def->Wipes.Add(P);
			bool bBox = false;
			if (Obj->TryGetBoolField(TEXT("box"), bBox) && bBox)
			{
				FLevelPaint Box = P;
				Box.Type = TEXT("boxjunction");
				Def->LatePaint.Add(Box);
			}
		}
	}
	if (Root->TryGetArrayField(TEXT("lines"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			ParseLine(V->AsObject(), Def->Lines);
		}
	}

	if (Root->TryGetArrayField(TEXT("lanes"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			TSharedPtr<FRailPath> Lane = MakeShared<FRailPath>();
			FString Id;
			Obj->TryGetStringField(TEXT("id"), Id);
			Lane->Id = FName(*Id);
			Lane->SpeedLimit = GetNum(Obj, TEXT("speed_kmh"), 40.0f) * KMH;
			const TArray<TSharedPtr<FJsonValue>>* Pts = nullptr;
			if (Obj->TryGetArrayField(TEXT("points"), Pts))
			{
				for (const TSharedPtr<FJsonValue>& P : *Pts)
				{
					const TArray<TSharedPtr<FJsonValue>>& Pair = P->AsArray();
					if (Pair.Num() >= 2)
					{
						const double Z = Pair.Num() >= 3 ? Pair[2]->AsNumber() * M : 0.0;
						Lane->Points.Add(FVector(Pair[0]->AsNumber() * M + GOrigin.X, Pair[1]->AsNumber() * M + GOrigin.Y, Z));
					}
				}
			}
			Lane->Build();
			const float SmoothR = GetNum(Obj, TEXT("smooth"), 0.0f) * M;
			if (SmoothR > 0.0f)
			{
				Lane->Smooth(SmoothR);
			}
			bool bAutoOnly = false;
			Obj->TryGetBoolField(TEXT("auto_only"), bAutoOnly);
			(bAutoOnly ? Def->AutoLanes : Def->Lanes).Add(Lane);
		}
	}

	if (Root->TryGetArrayField(TEXT("signals"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			FLaneSignal Signal;
			Signal.bEnabled = true;
			Signal.Cycle = GetNum(Obj, TEXT("cycle"), 30.0f);
			const TArray<TSharedPtr<FJsonValue>>* Greens = nullptr;
			if (Obj->TryGetArrayField(TEXT("green"), Greens))
			{
				for (const TSharedPtr<FJsonValue>& G : *Greens)
				{
					const TArray<TSharedPtr<FJsonValue>>& Pair = G->AsArray();
					if (Pair.Num() >= 2)
					{
						Signal.Green.Add(FVector2f((float)Pair[0]->AsNumber(), (float)Pair[1]->AsNumber()));
					}
				}
			}
			FVector2D StopAt;
			const bool bHasStop = GetPos(Obj, TEXT("stop_at"), StopAt);
			const TArray<TSharedPtr<FJsonValue>>* LaneIds = nullptr;
			if (Obj->TryGetArrayField(TEXT("lanes"), LaneIds))
			{
				for (const TSharedPtr<FJsonValue>& L : *LaneIds)
				{
					TSharedPtr<FRailPath> Lane = Def->FindLane(FName(*L->AsString()));
					if (!Lane.IsValid())
					{
						UE_LOG(LogTotalled, Warning, TEXT("Level %s: signal names unknown lane %s"), *LevelId, *L->AsString());
						continue;
					}
					Lane->Signal = Signal;
					if (bHasStop)
					{
						// Stop where the lane passes closest to the given point.
						float BestS = 0.0f;
						double BestD = TNumericLimits<double>::Max();
						for (float S = 0.0f; S <= Lane->Length; S += 50.0f)
						{
							const FVector P = Lane->Eval(S);
							const double D = FVector2D::DistSquared(FVector2D(P.X, P.Y), StopAt);
							if (D < BestD)
							{
								BestD = D;
								BestS = S;
							}
						}
						Lane->Signal.StopS = BestS;
					}
					else
					{
						Lane->Signal.StopS = GetNum(Obj, TEXT("stop_s_m"), 0.0f) * M;
					}
				}
			}
		}
	}

	if (Root->TryGetArrayField(TEXT("structures"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			const FObj* RowObj = nullptr;
			if (Obj->TryGetObjectField(TEXT("row"), RowObj))
			{
				FLevelRow Row;
				const TArray<TSharedPtr<FJsonValue>>* Models = nullptr;
				if ((*RowObj)->TryGetArrayField(TEXT("models"), Models))
				{
					for (const TSharedPtr<FJsonValue>& Mv : *Models)
					{
						Row.Models.Add(FName(*Mv->AsString()));
					}
				}
				GetPos(*RowObj, TEXT("start"), Row.Start);
				GetVec2(*RowObj, TEXT("dir"), Row.Dir, 1.0f);
				Row.Dir = Row.Dir.GetSafeNormal();
				Row.FaceYaw = GetNum(*RowObj, TEXT("face_yaw"), 0.0f);
				Row.Gap = GetNum(*RowObj, TEXT("gap_m"), 0.0f) * M;
				Def->Rows.Add(Row);
			}
			else
			{
				FLevelPlacement P;
				ParsePlacement(Obj, P);
				Def->Structures.Add(P);
			}
		}
	}

	if (Root->TryGetArrayField(TEXT("props"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			FLevelPlacement P;
			ParsePlacement(Obj, P);
			FVector2D From, To;
			if (GetPos(Obj, TEXT("from"), From) && GetPos(Obj, TEXT("to"), To))
			{
				// A row of the same prop at a fixed spacing.
				const float Spacing = FMath::Max(50.0f, GetNum(Obj, TEXT("spacing"), 20.0f) * M);
				const float Len = (float)FVector2D::Distance(From, To);
				const int32 Count = FMath::Max(1, FMath::FloorToInt32(Len / Spacing) + 1);
				for (int32 i = 0; i < Count; ++i)
				{
					FLevelPlacement Q = P;
					Q.Pos = FMath::Lerp(From, To, Count > 1 ? (float)i / (float)(Count - 1) : 0.0f);
					Def->Props.Add(Q);
				}
			}
			else
			{
				Def->Props.Add(P);
			}
		}
	}

	if (Root->TryGetArrayField(TEXT("parked"), Arr))
	{
		int32 Index = 0;
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			FLevelPlacement P;
			ParsePlacement(V->AsObject(), P);
			if (!P.bHasTint && UsesRandomTint(P.Model))
			{
				P.bHasTint = true;
				P.Tint = GCarColors[(Index * 7 + 3) % UE_ARRAY_COUNT(GCarColors)];
			}
			++Index;
			Def->Parked.Add(P);
		}
	}

	if (Root->TryGetArrayField(TEXT("traffic"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			ParseTraffic(V->AsObject(), *Def);
		}
	}

	if (Root->TryGetArrayField(TEXT("ramps"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			FLevelRamp R;
			if (!Obj.IsValid() || !GetPos(Obj, TEXT("pos"), R.Pos))
			{
				continue;
			}
			R.Yaw = GetNum(Obj, TEXT("yaw"), 0.0f);
			R.Length = FMath::Max(2.0f, GetNum(Obj, TEXT("length_m"), 12.0f)) * M;
			R.Height = FMath::Clamp(GetNum(Obj, TEXT("height_m"), 1.5f), 0.2f, 4.0f) * M;
			R.Width = FMath::Max(1.0f, GetNum(Obj, TEXT("width_m"), 3.0f)) * M;
			R.Toe = FMath::Clamp(GetNum(Obj, TEXT("toe_m"), 3.0f) * M, 10.0f, R.Length);
			R.Back = FMath::Max(0.0f, GetNum(Obj, TEXT("back_m"), 0.0f)) * M;
			FString Model;
			if (Obj->TryGetStringField(TEXT("model"), Model))
			{
				R.Model = FName(*Model);
			}
			Def->Ramps.Add(R);

			// "clear_m": [behind, left, ahead, right] in metres about the toe, along and across the ramp (right is +Y when
			// the ramp faces +X). Props in it (on the run-up, under the ramp or in the flight path) are left out of the level.
			TArray<double> Clear;
			if (GetNumbers(Obj, TEXT("clear_m"), Clear) && Clear.Num() >= 4)
			{
				const FVector2D Along(FMath::Cos(FMath::DegreesToRadians(R.Yaw)), FMath::Sin(FMath::DegreesToRadians(R.Yaw)));
				const FVector2D Across(-Along.Y, Along.X);
				const int32 Before = Def->Props.Num();
				Def->Props.RemoveAll([&](const FLevelPlacement& P)
				{
					const FVector2D D = (P.Pos - R.Pos) / M;
					const double A = FVector2D::DotProduct(D, Along);
					const double C = FVector2D::DotProduct(D, Across);
					return A >= -Clear[0] && A <= Clear[2] && C >= -Clear[1] && C <= Clear[3];
				});
				UE_LOG(LogTotalled, Display, TEXT("Level %s: ramp %s clears %d props"), *LevelId, *R.Model.ToString(), Before - Def->Props.Num());
			}

			// "dressing": props that belong to the ramp (warning boards and the like), added after the clear.
			const TArray<TSharedPtr<FJsonValue>>* Dressing = nullptr;
			if (Obj->TryGetArrayField(TEXT("dressing"), Dressing))
			{
				for (const TSharedPtr<FJsonValue>& DV : *Dressing)
				{
					FLevelPlacement P;
					ParsePlacement(DV->AsObject(), P);
					Def->Props.Add(P);
				}
			}
		}
	}

	if (Root->TryGetArrayField(TEXT("pickups"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			const TArray<TSharedPtr<FJsonValue>>* Pos = nullptr;
			if (!Obj.IsValid() || !Obj->TryGetArrayField(TEXT("pos"), Pos) || Pos->Num() < 2)
			{
				continue;
			}
			FLevelPickup P;
			FString Type = TEXT("cash");
			Obj->TryGetStringField(TEXT("type"), Type);
			Type = Type.ToLower();
			if (Type == TEXT("wreck_mult"))
			{
				// Collected by the wreck in the pile-up: kept apart from the drive-in tokens.
				FLevelWreckToken Token;
				const double Zw = Pos->Num() >= 3 ? (*Pos)[2]->AsNumber() : 1.5;
				Token.Pos = FVector((*Pos)[0]->AsNumber() * M + GOrigin.X, (*Pos)[1]->AsNumber() * M + GOrigin.Y, Zw * M);
				Def->WreckTokens.Add(Token);
				continue;
			}
			if (Type != TEXT("cash") && Type != TEXT("mult") && Type != TEXT("charge"))
			{
				UE_LOG(LogTotalled, Warning, TEXT("Level %s: pickup type '%s' is not cash, mult or charge"), *LevelId, *Type);
				continue;
			}
			P.Type = FName(*Type);
			const double Z = Pos->Num() >= 3 ? (*Pos)[2]->AsNumber() : 1.3;
			P.Pos = FVector((*Pos)[0]->AsNumber() * M + GOrigin.X, (*Pos)[1]->AsNumber() * M + GOrigin.Y, Z * M);
			P.Value = (int32)GetNum(Obj, TEXT("value"), 0.0f);
			Def->Pickups.Add(P);
		}
	}

	if (Root->TryGetArrayField(TEXT("boost_pads"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			FLevelBoostPad Pad;
			if (!Obj.IsValid() || !GetPos(Obj, TEXT("pos"), Pad.Pos))
			{
				continue;
			}
			Pad.Yaw = GetNum(Obj, TEXT("yaw"), 0.0f);
			Pad.Length = GetNum(Obj, TEXT("length"), 14.0f) * M;
			Pad.Width = GetNum(Obj, TEXT("width"), 4.4f) * M;
			Def->BoostPads.Add(Pad);
		}
	}

	if (Root->TryGetArrayField(TEXT("bonuses"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			if (!Obj.IsValid())
			{
				continue;
			}
			FLevelBonus B;
			FString Type, Model;
			Obj->TryGetStringField(TEXT("type"), Type);
			Obj->TryGetStringField(TEXT("label"), B.Label);
			Obj->TryGetStringField(TEXT("model"), Model);
			B.Type = FName(*Type.ToLower());
			B.Model = FName(*Model);
			B.Label = B.Label.ToUpper();
			B.Value = (int32)GetNum(Obj, TEXT("value"), 25000.0f);
			B.Fraction = GetNum(Obj, TEXT("fraction"), 0.5f);
			B.Count = FMath::Max(1, (int32)GetNum(Obj, TEXT("count"), 1.0f));
			B.Seconds = GetNum(Obj, TEXT("seconds"), 0.0f);
			B.Threshold = GetNum(Obj, TEXT("mph"), 0.0f);
			const TArray<TSharedPtr<FJsonValue>>* Targets = nullptr;
			if (Obj->TryGetArrayField(TEXT("targets"), Targets))
			{
				for (const TSharedPtr<FJsonValue>& T : *Targets)
				{
					B.Targets.Add(FName(*T->AsString()));
				}
			}
			if (B.Label.IsEmpty())
			{
				B.Label = Type.ToUpper().Replace(TEXT("_"), TEXT(" "));
			}
			Def->Bonuses.Add(B);
		}
	}

	if (Root->TryGetArrayField(TEXT("peds"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FObj Obj = V->AsObject();
			FLevelPedGroup G;
			const TArray<TSharedPtr<FJsonValue>>* Pts = nullptr;
			if (Obj->TryGetArrayField(TEXT("points"), Pts))
			{
				for (const TSharedPtr<FJsonValue>& P : *Pts)
				{
					const TArray<TSharedPtr<FJsonValue>>& Pair = P->AsArray();
					if (Pair.Num() >= 2)
					{
						G.Points.Add(FVector2D(Pair[0]->AsNumber() * M, Pair[1]->AsNumber() * M) + GOrigin);
					}
				}
			}
			G.Count = (int32)GetNum(Obj, TEXT("count"), 1.0f);
			G.Seed = (int32)GetNum(Obj, TEXT("seed"), 1.0f);
			TArray<double> Speed;
			if (GetNumbers(Obj, TEXT("speed"), Speed) && Speed.Num() >= 2)
			{
				G.SpeedMin = (float)Speed[0] * M;
				G.SpeedMax = (float)Speed[1] * M;
			}
			if (G.Points.Num() >= 2)
			{
				Def->Peds.Add(G);
			}
		}
	}

	const FObj* Player = nullptr;
	if (Root->TryGetObjectField(TEXT("player"), Player))
	{
		GetPos(*Player, TEXT("pos"), Def->PlayerPos);
		Def->PlayerYaw = GetNum(*Player, TEXT("yaw"), 0.0f);
		Def->PlayerSpeed = GetNum(*Player, TEXT("speed_kmh"), 70.0f) * KMH;
		FString Model;
		if ((*Player)->TryGetStringField(TEXT("model"), Model))
		{
			Def->PlayerModel = FName(*Model);
		}
		GetColor(*Player, TEXT("tint"), Def->PlayerTint);
	}

	const FObj* Rules = nullptr;
	if (Root->TryGetObjectField(TEXT("rules"), Rules))
	{
		Def->RunTime = GetNum(*Rules, TEXT("run_time"), Def->RunTime);
		Def->PileupTime = GetNum(*Rules, TEXT("pileup_time"), Def->PileupTime);
		Def->DetonateAt = (int32)GetNum(*Rules, TEXT("detonate_at"), (float)Def->DetonateAt);
		Def->Sight = GetNum(*Rules, TEXT("sight_m"), Def->Sight / M) * M;
		Def->Reaction = GetNum(*Rules, TEXT("reaction_s"), Def->Reaction);
	}

	const FObj* Targets = nullptr;
	if (Root->TryGetObjectField(TEXT("targets"), Targets))
	{
		Def->Bronze = (int32)GetNum(*Targets, TEXT("bronze"), (float)Def->Bronze);
		Def->Silver = (int32)GetNum(*Targets, TEXT("silver"), (float)Def->Silver);
		Def->Gold = (int32)GetNum(*Targets, TEXT("gold"), (float)Def->Gold);
		Def->Platinum = (int32)GetNum(*Targets, TEXT("platinum"), (float)Def->Platinum);
	}

	const FObj* BackdropObj = nullptr;
	if (Root->TryGetObjectField(TEXT("backdrop"), BackdropObj))
	{
		TotalledBackdropDef::Parse(*BackdropObj, GOrigin, Def->Backdrop);
	}

	return Def;
}
