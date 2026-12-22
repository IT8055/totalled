#include "Game/TotalledBackdropDef.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace
{
	typedef TSharedPtr<FJsonObject> FBdObj;
	const float BdM = 100.0f;

	bool BdNumbers(const FBdObj& Obj, const TCHAR* Key, TArray<double>& Out)
	{
		Out.Reset();
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj->TryGetArrayField(Key, Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				double D = 0.0;
				if (V.IsValid() && V->TryGetNumber(D))
				{
					Out.Add(D);
				}
			}
		}
		return Out.Num() > 0;
	}

	float BdNum(const FBdObj& Obj, const TCHAR* Key, float Default)
	{
		double V = 0.0;
		return Obj->TryGetNumberField(Key, V) ? (float)V : Default;
	}

	FName BdName(const FBdObj& Obj, const TCHAR* Key)
	{
		FString S;
		return Obj->TryGetStringField(Key, S) ? FName(*S.ToLower()) : NAME_None;
	}

	bool BdPos(const FBdObj& Obj, const TCHAR* Key, const FVector2D& Origin, FVector2D& Out)
	{
		TArray<double> N;
		if (BdNumbers(Obj, Key, N) && N.Num() >= 2)
		{
			Out = FVector2D(N[0], N[1]) * BdM + Origin;
			return true;
		}
		return false;
	}

	bool BdRange(const FBdObj& Obj, const TCHAR* Key, FVector2D& Out)
	{
		TArray<double> N;
		if (BdNumbers(Obj, Key, N))
		{
			Out = N.Num() >= 2 ? FVector2D(FMath::Min(N[0], N[1]), FMath::Max(N[0], N[1])) * BdM : FVector2D(N[0], N[0]) * BdM;
			return true;
		}
		return false;
	}

	bool BdColor(const FBdObj& Obj, const TCHAR* Key, FColor& Out)
	{
		TArray<double> N;
		if (BdNumbers(Obj, Key, N) && N.Num() >= 3)
		{
			Out = FColor((uint8)FMath::Clamp(N[0], 0.0, 255.0), (uint8)FMath::Clamp(N[1], 0.0, 255.0), (uint8)FMath::Clamp(N[2], 0.0, 255.0), 255);
			return true;
		}
		return false;
	}

	void BdNames(const FBdObj& Obj, const TCHAR* Key, TArray<FName>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj->TryGetArrayField(Key, Arr))
		{
			Out.Reset();
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				FString S;
				if (V.IsValid() && V->TryGetString(S))
				{
					Out.Add(FName(*S.ToLower()));
				}
			}
		}
	}

	/** Reads "rect", "poly", "circle" or "strip". */
	bool BdShape(const FBdObj& Obj, const FVector2D& Origin, FBackdropShape& Out)
	{
		Out = FBackdropShape();
		TArray<double> N;
		if (BdNumbers(Obj, TEXT("rect"), N) && N.Num() >= 4)
		{
			const double X0 = FMath::Min(N[0], N[2]) * BdM + Origin.X;
			const double X1 = FMath::Max(N[0], N[2]) * BdM + Origin.X;
			const double Y0 = FMath::Min(N[1], N[3]) * BdM + Origin.Y;
			const double Y1 = FMath::Max(N[1], N[3]) * BdM + Origin.Y;
			Out.Poly = { FVector2D(X0, Y0), FVector2D(X1, Y0), FVector2D(X1, Y1), FVector2D(X0, Y1) };
		}
		else if (BdNumbers(Obj, TEXT("circle"), N) && N.Num() >= 3)
		{
			Out.bCircle = true;
			Out.Centre = FVector2D(N[0], N[1]) * BdM + Origin;
			Out.Radius = (float)(N[2] * BdM);
			Out.Bounds = FBox2D(Out.Centre - FVector2D(Out.Radius), Out.Centre + FVector2D(Out.Radius));
			return true;
		}
		else if (BdNumbers(Obj, TEXT("strip"), N) && N.Num() >= 5)
		{
			const FVector2D A = FVector2D(N[0], N[1]) * BdM + Origin;
			const FVector2D B = FVector2D(N[2], N[3]) * BdM + Origin;
			const FVector2D Dir = (B - A).GetSafeNormal();
			const FVector2D Side = FVector2D(-Dir.Y, Dir.X) * (N[4] * BdM * 0.5);
			Out.Poly = { A - Side, B - Side, B + Side, A + Side };
		}
		else
		{
			const TArray<TSharedPtr<FJsonValue>>* Pts = nullptr;
			if (Obj->TryGetArrayField(TEXT("poly"), Pts))
			{
				for (const TSharedPtr<FJsonValue>& P : *Pts)
				{
					const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
					if (P.IsValid() && P->TryGetArray(Pair) && Pair->Num() >= 2)
					{
						Out.Poly.Add(FVector2D((*Pair)[0]->AsNumber(), (*Pair)[1]->AsNumber()) * BdM + Origin);
					}
				}
			}
		}
		if (Out.Poly.Num() < 3)
		{
			Out.Poly.Reset();
			return false;
		}
		for (const FVector2D& P : Out.Poly)
		{
			Out.Bounds += P;
		}
		return true;
	}
}

bool FBackdropShape::Contains(const FVector2D& P) const
{
	if (!Bounds.bIsValid || !Bounds.IsInside(P))
	{
		return false;
	}
	if (bCircle)
	{
		return FVector2D::DistSquared(P, Centre) <= (double)Radius * Radius;
	}
	// Even-odd rule.
	bool bIn = false;
	for (int32 i = 0, j = Poly.Num() - 1; i < Poly.Num(); j = i++)
	{
		const FVector2D& A = Poly[i];
		const FVector2D& B = Poly[j];
		if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X)
		{
			bIn = !bIn;
		}
	}
	return bIn;
}

void TotalledBackdropDef::Parse(const TSharedPtr<FJsonObject>& Obj, const FVector2D& Origin, FLevelBackdrop& Out)
{
	Out = FLevelBackdrop();
	if (!Obj.IsValid())
	{
		return;
	}
	Out.bEnabled = true;
	Out.Seed = (int32)BdNum(Obj, TEXT("seed"), 1.0f);
	Out.RoadMargin = BdNum(Obj, TEXT("road_margin_m"), Out.RoadMargin / BdM) * BdM;
	Out.GroundMargin = BdNum(Obj, TEXT("ground_margin_m"), Out.GroundMargin / BdM) * BdM;
	Out.LaneMargin = BdNum(Obj, TEXT("lane_margin_m"), Out.LaneMargin / BdM) * BdM;
	Out.Clear = BdNum(Obj, TEXT("clear_m"), Out.Clear / BdM) * BdM;
	Out.Cell = FMath::Clamp(BdNum(Obj, TEXT("cell_m"), 1.0f), 0.5f, 3.0f) * BdM;
	Out.AvoidGround = { TEXT("road"), TEXT("shoulder"), TEXT("median"), TEXT("island"), TEXT("plaza"), TEXT("water"), TEXT("sand") };
	BdNames(Obj, TEXT("avoid_ground"), Out.AvoidGround);
	BdNames(Obj, TEXT("paint_over"), Out.PaintOver);

	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (Obj->TryGetArrayField(TEXT("keep_out"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			FBackdropShape S;
			if (V.IsValid() && V->AsObject().IsValid() && BdShape(V->AsObject(), Origin, S))
			{
				Out.KeepOut.Add(S);
			}
		}
	}
	if (Obj->TryGetArrayField(TEXT("ground"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FBdObj G = V.IsValid() ? V->AsObject() : nullptr;
			FBackdropGround Out1;
			if (G.IsValid() && BdShape(G, Origin, Out1.Shape))
			{
				Out1.Type = BdName(G, TEXT("type"));
				Out1.bHasColor = BdColor(G, TEXT("color"), Out1.Color);
				Out.Ground.Add(Out1);
			}
		}
	}
	if (Obj->TryGetArrayField(TEXT("streets"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FBdObj S = V.IsValid() ? V->AsObject() : nullptr;
			FBackdropStreet Street;
			if (S.IsValid() && BdPos(S, TEXT("from"), Origin, Street.A) && BdPos(S, TEXT("to"), Origin, Street.B))
			{
				Street.Width = BdNum(S, TEXT("width_m"), Street.Width / BdM) * BdM;
				Street.Pavement = BdNum(S, TEXT("pavement_m"), Street.Pavement / BdM) * BdM;
				bool bDashes = true;
				Street.bDashes = S->TryGetBoolField(TEXT("dashes"), bDashes) ? bDashes : true;
				Out.Streets.Add(Street);
			}
		}
	}
	if (Obj->TryGetArrayField(TEXT("zones"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FBdObj Z = V.IsValid() ? V->AsObject() : nullptr;
			FBackdropZone Zone;
			if (!Z.IsValid() || !BdShape(Z, Origin, Zone.Shape))
			{
				continue;
			}
			Zone.Style = BdName(Z, TEXT("style"));
			BdRange(Z, TEXT("height_m"), Zone.Height);
			Zone.Density = FMath::Clamp(BdNum(Z, TEXT("density"), 1.0f), 0.0f, 1.0f);
			Zone.Palette = BdName(Z, TEXT("palette"));
			const TArray<TSharedPtr<FJsonValue>>* Cols = nullptr;
			if (Z->TryGetArrayField(TEXT("colors"), Cols))
			{
				for (const TSharedPtr<FJsonValue>& C : *Cols)
				{
					const TArray<TSharedPtr<FJsonValue>>* Rgb = nullptr;
					if (C.IsValid() && C->TryGetArray(Rgb) && Rgb->Num() >= 3)
					{
						Zone.Colors.Add(FColor((uint8)(*Rgb)[0]->AsNumber(), (uint8)(*Rgb)[1]->AsNumber(), (uint8)(*Rgb)[2]->AsNumber(), 255));
					}
				}
			}
			Zone.Seed = (int32)BdNum(Z, TEXT("seed"), 1.0f);
			Zone.Yaw = BdNum(Z, TEXT("yaw"), 0.0f);
			BdRange(Z, TEXT("block_m"), Zone.Block);
			BdRange(Z, TEXT("lot_m"), Zone.Lot);
			Zone.Street = Z->HasField(TEXT("street_m")) ? BdNum(Z, TEXT("street_m"), 0.0f) * BdM : -1.0f;
			Zone.Spacing = BdNum(Z, TEXT("spacing_m"), 0.0f) * BdM;
			Zone.Ground = BdName(Z, TEXT("ground"));
			if (Z->HasField(TEXT("ground")) && Zone.Ground.IsNone())
			{
				// FName("none") is NAME_None (names ignore case), which would mean the style's default: use a name no surface has.
				Zone.Ground = FName(TEXT("bare"));
			}
			Zone.Rise = BdNum(Z, TEXT("rise_m"), 0.0f) * BdM;
			TArray<double> N;
			if (BdNumbers(Z, TEXT("rise_dir"), N) && N.Num() >= 2)
			{
				Zone.RiseDir = FVector2D(N[0], N[1]).GetSafeNormal();
			}
			Z->TryGetBoolField(TEXT("collide"), Zone.bCollide);
			Out.Zones.Add(Zone);
		}
	}
	if (Obj->TryGetArrayField(TEXT("pieces"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FBdObj P = V.IsValid() ? V->AsObject() : nullptr;
			FBackdropPiece Piece;
			if (!P.IsValid() || !BdPos(P, TEXT("pos"), Origin, Piece.Pos))
			{
				continue;
			}
			Piece.Type = BdName(P, TEXT("type"));
			Piece.bHasTo = BdPos(P, TEXT("to"), Origin, Piece.To);
			Piece.Yaw = BdNum(P, TEXT("yaw"), 0.0f);
			TArray<double> N;
			if (BdNumbers(P, TEXT("size_m"), N))
			{
				Piece.Size = FVector(N[0], N.Num() > 1 ? N[1] : 0.0, N.Num() > 2 ? N[2] : 0.0) * BdM;
			}
			Piece.bHasColor = BdColor(P, TEXT("color"), Piece.Color);
			Piece.Palette = BdName(P, TEXT("palette"));
			Piece.Count = FMath::Max(1, (int32)BdNum(P, TEXT("count"), 1.0f));
			Piece.Seed = (int32)BdNum(P, TEXT("seed"), 1.0f);
			P->TryGetBoolField(TEXT("force"), Piece.bForce);
			Out.Pieces.Add(Piece);
		}
	}
	if (Obj->TryGetArrayField(TEXT("horizon"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const FBdObj H = V.IsValid() ? V->AsObject() : nullptr;
			if (!H.IsValid())
			{
				continue;
			}
			FBackdropHorizon Hz;
			Hz.Style = BdName(H, TEXT("style"));
			Hz.bHasCentre = BdPos(H, TEXT("centre"), Origin, Hz.Centre);
			Hz.Radius = BdNum(H, TEXT("radius_m"), Hz.Radius / BdM) * BdM;
			Hz.Depth = BdNum(H, TEXT("depth_m"), Hz.Depth / BdM) * BdM;
			BdRange(H, TEXT("height_m"), Hz.Height);
			TArray<double> N;
			if (BdNumbers(H, TEXT("arc"), N) && N.Num() >= 2)
			{
				Hz.Arc = FVector2D(N[0], N[1]);
			}
			Hz.Count = FMath::Clamp((int32)BdNum(H, TEXT("count"), (float)Hz.Count), 1, 2000);
			Hz.Palette = BdName(H, TEXT("palette"));
			Hz.Seed = (int32)BdNum(H, TEXT("seed"), 1.0f);
			Hz.Ground = BdName(H, TEXT("ground"));
			Out.Horizons.Add(Hz);
		}
	}
}
