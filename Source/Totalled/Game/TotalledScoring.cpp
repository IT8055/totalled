#include "Game/TotalledScoring.h"
#include "Game/TotalledSave.h"
#include "Game/TotalledSettings.h"
#include "Game/TotalledAudio.h"
#include "Game/TotalledGround.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledPickup.h"
#include "Game/TotalledBoostPad.h"
#include "Game/VoxelVehicle.h"
#include "Voxel/VoxelBodyComponent.h"
#include "Voxel/VoxelLibrary.h"
#include "Totalled.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// -------------------------------------------------------------------------------------------------
// Tuning. All pound figures are for a level whose silver medal is 600,000 and are scaled up (see Scaled).

namespace
{
	const float CmsToMph = 0.0223694f;

	// Near misses
	const float NearMinMph = 40.0f;
	const float NearGapCm = 130.0f;
	const float CloseShaveGapCm = 60.0f;
	const float NearRelSpeed = 800.0f;
	const float NearChainWindow = 3.0f;
	const int32 NearBase = 1500;
	const int32 CloseShaveBase = 3000;

	// Wrong side
	const float WrongMinMph = 30.0f;
	const float WrongLaneReach = 200.0f;
	const int32 WrongPerSecond = 900;
	const float WrongMaxSeconds = 20.0f;

	// Pickups
	const float PickupReach = 230.0f;
	const int32 CashDefault = 2000;

	// Crash
	const float ChainWindow = 2.0f;
	const int32 ChainStep = 4000;
	const int32 ChainCap = 120000;
	const int32 BlastEach = 2000;
	const int32 BlastMax = 25;
	const int32 FullSetPay = 100000;

	struct FImpactTier
	{
		int32 Mph;
		const TCHAR* Name;
		int32 Pay;
	};
	const FImpactTier ImpactTiers[] =
	{
		{ 50, TEXT("THUMP"), 2500 },
		{ 70, TEXT("SMASH"), 7500 },
		{ 90, TEXT("WRECKING BALL"), 16000 },
		{ 110, TEXT("TERMINAL VELOCITY"), 30000 },
		{ 130, TEXT("SONIC BOOM"), 48000 },
	};

	struct FClassDef
	{
		const TCHAR* Category;
		const TCHAR* SetName;
		int32 Need;
		int32 Pay;
	};
	const FClassDef Classes[6] =
	{
		{ TEXT("car"), TEXT("CAR PARK"), 5, 25000 },
		{ TEXT("taxi"), TEXT("TAXI RANK"), 3, 30000 },
		{ TEXT("van"), TEXT("WHITE VAN MEN"), 3, 25000 },
		{ TEXT("bus"), TEXT("BUS ROUTE"), 3, 60000 },
		{ TEXT("truck"), TEXT("HAULAGE"), 3, 40000 },
		{ TEXT("bike"), TEXT("BIKER GANG"), 3, 20000 },
	};

	int32 ClassOf(FName Category)
	{
		for (int32 i = 0; i < 6; ++i)
		{
			if (Category == FName(Classes[i].Category))
			{
				return i;
			}
		}
		return -1;
	}

	bool DebugOn()
	{
		static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("TotalledDebug"));
		return bOn;
	}

	FString ModelWords(FName Model)
	{
		return Model.ToString().ToUpper().Replace(TEXT("_"), TEXT(" "));
	}

	double PointSegDistSq(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const double Len2 = AB.SizeSquared();
		const double T = Len2 > 1.0e-6 ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / Len2, 0.0, 1.0) : 0.0;
		return FVector2D::DistSquared(P, A + AB * T);
	}

	double Cross2(const FVector2D& A, const FVector2D& B)
	{
		return A.X * B.Y - A.Y * B.X;
	}

	/** Distance between two 2D segments, zero if they cross. */
	float SegSegDist(const FVector2D& P1, const FVector2D& Q1, const FVector2D& P2, const FVector2D& Q2)
	{
		const double D1 = Cross2(Q1 - P1, P2 - P1);
		const double D2 = Cross2(Q1 - P1, Q2 - P1);
		const double D3 = Cross2(Q2 - P2, P1 - P2);
		const double D4 = Cross2(Q2 - P2, Q1 - P2);
		if (((D1 > 0.0 && D2 < 0.0) || (D1 < 0.0 && D2 > 0.0)) && ((D3 > 0.0 && D4 < 0.0) || (D3 < 0.0 && D4 > 0.0)))
		{
			return 0.0f;
		}
		const double Best = FMath::Min(
			FMath::Min(PointSegDistSq(P1, P2, Q2), PointSegDistSq(Q1, P2, Q2)),
			FMath::Min(PointSegDistSq(P2, P1, Q1), PointSegDistSq(Q2, P1, Q1)));
		return (float)FMath::Sqrt(Best);
	}

	/** A vehicle as a capsule on the road: gap between two of them is a fair "paint to paint" distance. */
	struct FCapsule
	{
		FVector2D A;
		FVector2D B;
		float R = 90.0f;
	};

	FCapsule MakeCapsule(const AVoxelVehicle* V)
	{
		const FVector C = V->Body->Bounds.Origin;
		const FVector Fwd = V->GetActorForwardVector();
		FVector2D F(Fwd.X, Fwd.Y);
		F = F.GetSafeNormal();
		if (F.IsNearlyZero())
		{
			F = FVector2D(1.0, 0.0);
		}
		const float Half = FMath::Max(0.0f, V->GetHalfLength() - V->GetHalfWidth());
		FCapsule Cap;
		Cap.A = FVector2D(C.X, C.Y) - F * Half;
		Cap.B = FVector2D(C.X, C.Y) + F * Half;
		Cap.R = V->GetHalfWidth();
		return Cap;
	}

	float CapsuleGap(const FCapsule& A, const FCapsule& B)
	{
		return SegSegDist(A.A, A.B, B.A, B.B) - A.R - B.R;
	}

	int64 RoundTo(double Value, int32 Step)
	{
		return (int64)FMath::RoundToInt64(Value / Step) * Step;
	}
}

// -------------------------------------------------------------------------------------------------
// Jackpot choice

int32 TotalledScoring::ChooseJackpot(const FLevelDef& Def, UVoxelLibrary* Lib)
{
	for (int32 i = 0; i < Def.Traffic.Num(); ++i)
	{
		if (Def.Traffic[i].bJackpot)
		{
			return i;
		}
	}
	if (!Lib)
	{
		return -1;
	}

	// Roughly when the player gets to the middle of the action: the countdown plus the drive at an average pace.
	const float DistToFocus = (float)FVector2D::Distance(Def.PlayerPos, Def.Focus);
	const float CrashTime = 3.0f + DistToFocus / 3400.0f;
	const float ZoneRadius = 3000.0f;

	int32 Best = -1;
	float BestScore = 0.0f;
	for (int32 i = 0; i < Def.Traffic.Num(); ++i)
	{
		const FLevelTrafficSpawn& Spawn = Def.Traffic[i];
		const TSharedPtr<FRailPath> Lane = Def.FindLane(Spawn.Lane);
		if (!Lane.IsValid())
		{
			continue;
		}
		FString Cab = Spawn.Model.ToString();
		FString Trailer;
		Cab.Split(TEXT("+"), &Cab, &Trailer);
		const TSharedPtr<const FVoxelModel> CabModel = Lib->FindModel(FName(*Cab));
		if (!CabModel.IsValid() || CabModel->Category == TEXT("bike"))
		{
			continue;
		}
		float Value = CabModel->Value;
		if (!Trailer.IsEmpty())
		{
			if (const TSharedPtr<const FVoxelModel> TrailerModel = Lib->FindModel(FName(*Trailer)))
			{
				Value += TrailerModel->Value;
			}
		}

		const float Speed = Spawn.Speed > 0.0f ? Spawn.Speed : (Spawn.Speed == 0.0f ? 0.0f : Lane->SpeedLimit);
		float S;
		if (Spawn.Time > 0.0f)
		{
			if (CrashTime < Spawn.Time)
			{
				continue;
			}
			S = Speed * (CrashTime - Spawn.Time);
		}
		else
		{
			S = Spawn.S + Speed * CrashTime;
		}
		if (S < 0.0f || S > Lane->Length)
		{
			continue;
		}
		const FVector P = Lane->Eval(S);
		const float Dist = (float)FVector2D::Distance(FVector2D(P.X, P.Y), Def.Focus);
		if (Dist > ZoneRadius)
		{
			continue;
		}
		const float Score = Value * (1.6f - Dist / ZoneRadius);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = i;
		}
	}
	UE_LOG(LogTotalled, Display, TEXT("Jackpot vehicle for %s: traffic entry %d (%s), picked by value and closeness to the crash zone"),
		*Def.Id, Best, Best >= 0 ? *Def.Traffic[Best].Model.ToString() : TEXT("none"));
	return Best;
}

// -------------------------------------------------------------------------------------------------
// Setup

void FTotalledScoring::Init(UWorld* InWorld, const TSharedPtr<FTotalledHudState>& InHud)
{
	World = InWorld;
	Hud = InHud;
	bDebug = DebugOn();
	FParse::Value(FCommandLine::Get(), TEXT("TotalledWreckGive="), ForceWreckArg);
	LoadRecords();
}

int32 FTotalledScoring::Scaled(int32 Base) const
{
	return (int32)RoundTo((double)Base * Scale, 100);
}

FString FTotalledScoring::Money(int64 Value, bool bPlus) const
{
	const FString Digits = FString::Printf(TEXT("%lld"), FMath::Abs(Value));
	FString Grouped;
	for (int32 Index = 0; Index < Digits.Len(); ++Index)
	{
		if (Index > 0 && (Digits.Len() - Index) % 3 == 0)
		{
			Grouped.AppendChar(TEXT(','));
		}
		Grouped.AppendChar(Digits[Index]);
	}
	return FString::Printf(TEXT("%s\u00A3%s"), bPlus ? TEXT("+") : TEXT(""), *Grouped);
}

void FTotalledScoring::Sound(FName Name, float Volume, float Pitch) const
{
	if (UTotalledAudio* Audio = UTotalledAudio::Get(World))
	{
		Audio->Play2D(Name, Volume, Pitch);
	}
}

void FTotalledScoring::SetLevel(ATotalledLevel* InLevel)
{
	for (FPickupState& P : Pickups)
	{
		if (ATotalledPickup* A = P.Actor.Get())
		{
			A->Destroy();
		}
	}
	Pickups.Reset();
	if (ATotalledPickup* M = JackpotMarker.Get())
	{
		M->Destroy();
	}
	JackpotMarker = nullptr;
	Wreck.Clear();

	Level = InLevel;
	if (!InLevel)
	{
		return;
	}
	Wreck.SetLevel(World, InLevel);
	if (ATotalledBoostPads* Pads = InLevel->GetBoostPads())
	{
		Pads->OnHit.RemoveAll(this);
		Pads->OnHit.AddSP(this, &FTotalledScoring::OnBoostPad);
	}
	const FLevelDef& Def = InLevel->GetDef();
	Scale = FMath::Clamp(FMath::Sqrt((float)FMath::Max(Def.Silver, 1) / 600000.0f), 1.0f, 3.0f);
	RiskNeed = FMath::Max(4, FMath::RoundToInt((float)Def.DetonateAt * 0.6f));

	BuildLaneIndex();

	TArray<FLevelPickup> Defs = Def.Pickups;
	if (Defs.Num() == 0)
	{
		BuildDefaultPickups(Defs);
	}
	for (const FLevelPickup& D : Defs)
	{
		FPickupState State;
		State.Def = D;
		Pickups.Add(State);
	}
	SpawnPickupActors();
	BuildSkillShots();
	ResetState();
	UE_LOG(LogTotalled, Display, TEXT("Scoring: level %s, %d pickups (%s), %d skill shots (%s), bonus scale %.2f, risk needs %d vehicles"),
		*Def.Id, Pickups.Num(), Def.Pickups.Num() > 0 ? TEXT("from level") : TEXT("default trail"),
		Skill.Num(), Def.Bonuses.Num() > 0 ? TEXT("from level") : TEXT("default"), Scale, RiskNeed);
}

void FTotalledScoring::ResetState()
{
	Near.Reset();
	Touched.Reset();
	SpeedHistory.Reset();
	GameClock = 0.0f;
	RunAge = 0.0f;
	PileupAge = 0.0f;
	ToastScanTimer = 0.0f;
	bPileupStarted = false;
	bTallyBuilt = false;
	bCommitted = false;
	bHavePrev = false;

	NearCount = 0;
	Chain = 0;
	BestNearChain = 0;
	ChainTimer = 0.0f;
	NearTotal = 0;
	WrongTime = 0.0f;
	WrongRun = 0.0f;
	WrongRunPay = 0.0;
	WrongPayAcc = 0.0;
	WrongTickTimer = 0.0f;
	WrongTotal = 0;
	bWrongNow = false;
	bImpactDone = false;
	ImpactMph = 0;
	ImpactMphRaw = 0;
	ImpactName.Reset();
	ImpactAmount = 0;
	CashTokens = 0;
	CashTotal = 0;
	MultTokens = 0;
	ChargeTokens = 0;
	TokensTaken = 0;
	bHavePrevWreck = false;
	ForcedWreck = 0;

	for (int32 i = 0; i < 6; ++i)
	{
		ClassCount[i] = 0;
		SetsEarned[i] = 0;
	}
	bFullSet = false;
	InvolveTimes.Reset();
	LastExplosion = -100.0f;
	ChainLen = 0;
	BestChainLen = 0;
	ChainTotal = 0;
	BlastCaught = 0;
	JackpotState = 0;
	JackpotName.Reset();
	JackpotBase = 0;
	JackpotPlace = FVector::ZeroVector;
	bRiskPaid = false;
	bRiskAnnounced = false;
	PaidMultTokens = 0;
	ScanSeconds = 0.0;
	ScanFrames = 0;
	ScanWorst = 0.0;
	PendingRecords.Reset();
	PendingFirsts.Reset();
	for (FSkillState& S : Skill)
	{
		S.bDone = false;
		S.bAnnounced = false;
	}
}

void FTotalledScoring::BeginAttempt()
{
	ResetState();
	Wreck.Reset();
	for (FPickupState& P : Pickups)
	{
		P.bTaken = false;
		if (ATotalledPickup* A = P.Actor.Get())
		{
			A->SetShown(true);
		}
	}
	if (Hud.IsValid())
	{
		Hud->Bonus = FHudBonusState();
	}
	BindPlayer();
	RefreshHudChips();
}

void FTotalledScoring::BindPlayer()
{
	ATotalledLevel* L = Level.Get();
	AVoxelVehicle* P = L ? L->GetPlayer() : nullptr;
	if (P && P->Body)
	{
		P->Body->OnImpact.AddSP(this, &FTotalledScoring::HandlePlayerImpact);
	}
}

// -------------------------------------------------------------------------------------------------
// Lane index (wrong-side test)

void FTotalledScoring::BuildLaneIndex()
{
	LaneSegs.Reset();
	LaneCells.Reset();
	ATotalledLevel* L = Level.Get();
	if (!L)
	{
		return;
	}
	const float Step = 150.0f;
	for (const TSharedPtr<FRailPath>& Lane : L->GetDef().Lanes)
	{
		if (!Lane.IsValid() || Lane->Length < 100.0f)
		{
			continue;
		}
		const int32 Count = FMath::Max(1, FMath::CeilToInt(Lane->Length / Step));
		FVector Prev = Lane->Eval(0.0f);
		for (int32 i = 1; i <= Count; ++i)
		{
			const FVector Next = Lane->Eval(FMath::Min(Lane->Length, i * Step));
			const FVector2D A(Prev.X, Prev.Y);
			const FVector2D B(Next.X, Next.Y);
			const float Len = (float)FVector2D::Distance(A, B);
			Prev = Next;
			if (Len < 1.0f)
			{
				continue;
			}
			FLaneSeg Seg;
			Seg.A = A;
			Seg.Dir = (B - A) / Len;
			Seg.Len = Len;
			const int32 Index = LaneSegs.Add(Seg);
			const FIntPoint Lo(FMath::FloorToInt(FMath::Min(A.X, B.X) / 400.0), FMath::FloorToInt(FMath::Min(A.Y, B.Y) / 400.0));
			const FIntPoint Hi(FMath::FloorToInt(FMath::Max(A.X, B.X) / 400.0), FMath::FloorToInt(FMath::Max(A.Y, B.Y) / 400.0));
			for (int32 Y = Lo.Y; Y <= Hi.Y; ++Y)
			{
				for (int32 X = Lo.X; X <= Hi.X; ++X)
				{
					LaneCells.FindOrAdd(FIntPoint(X, Y)).Add(Index);
				}
			}
		}
	}
}

bool FTotalledScoring::IsWrongSide(const FVector2D& Pos, const FVector2D& Dir) const
{
	const int32 Cx = FMath::FloorToInt(Pos.X / 400.0);
	const int32 Cy = FMath::FloorToInt(Pos.Y / 400.0);
	double Best = (double)WrongLaneReach * WrongLaneReach;
	bool bWrong = false;
	for (int32 Y = Cy - 1; Y <= Cy + 1; ++Y)
	{
		for (int32 X = Cx - 1; X <= Cx + 1; ++X)
		{
			const TArray<int32>* Cell = LaneCells.Find(FIntPoint(X, Y));
			if (!Cell)
			{
				continue;
			}
			for (const int32 Index : *Cell)
			{
				const FLaneSeg& Seg = LaneSegs[Index];
				const double T = FMath::Clamp(FVector2D::DotProduct(Pos - Seg.A, Seg.Dir), 0.0, (double)Seg.Len);
				const double D2 = FVector2D::DistSquared(Pos, Seg.A + Seg.Dir * T);
				if (D2 >= Best)
				{
					continue;
				}
				const double Along = FVector2D::DotProduct(Seg.Dir, Dir);
				// Crossing lanes (a junction) say nothing about which side you are on.
				if (FMath::Abs(Along) < 0.5)
				{
					continue;
				}
				Best = D2;
				bWrong = Along < 0.0;
			}
		}
	}
	return bWrong;
}

// -------------------------------------------------------------------------------------------------
// Default pickup trail

void FTotalledScoring::BuildDefaultPickups(TArray<FLevelPickup>& Out)
{
	ATotalledLevel* L = Level.Get();
	if (!L)
	{
		return;
	}
	const FLevelDef& Def = L->GetDef();
	const FVector2D Start = Def.PlayerPos;
	const FVector2D Focus = Def.Focus;
	const float YawRad = FMath::DegreesToRadians(Def.PlayerYaw);
	const FVector2D Heading(FMath::Cos(YawRad), FMath::Sin(YawRad));

	// The route: along the lane the player starts in (so a bend is followed), else a straight line to the focus.
	TArray<FVector2D> Route;
	TSharedPtr<FRailPath> BestLane;
	float BestS0 = 0.0f;
	double BestD = TNumericLimits<double>::Max();
	for (const TSharedPtr<FRailPath>& Lane : Def.Lanes)
	{
		for (float S = 0.0f; S <= Lane->Length; S += 100.0f)
		{
			FVector Tangent;
			const FVector P = Lane->Eval(S, &Tangent);
			const double D = FVector2D::DistSquared(FVector2D(P.X, P.Y), Start);
			if (D < BestD && FVector2D::DotProduct(FVector2D(Tangent.X, Tangent.Y), Heading) > 0.5)
			{
				BestD = D;
				BestLane = Lane;
				BestS0 = S;
			}
		}
	}
	if (BestLane.IsValid() && BestD < 600.0 * 600.0)
	{
		float BestS1 = BestS0;
		double ToFocus = TNumericLimits<double>::Max();
		for (float S = BestS0; S <= BestLane->Length; S += 100.0f)
		{
			const FVector P = BestLane->Eval(S);
			const double D = FVector2D::DistSquared(FVector2D(P.X, P.Y), Focus);
			if (D < ToFocus)
			{
				ToFocus = D;
				BestS1 = S;
			}
		}
		if (BestS1 - BestS0 > 3000.0f)
		{
			for (float S = BestS0; S <= BestS1; S += 100.0f)
			{
				const FVector P = BestLane->Eval(S);
				Route.Add(FVector2D(P.X, P.Y));
			}
		}
	}
	if (Route.Num() < 2)
	{
		Route.Reset();
		Route.Add(Start);
		Route.Add(Focus);
	}

	TArray<float> Cum;
	Cum.Add(0.0f);
	for (int32 i = 1; i < Route.Num(); ++i)
	{
		Cum.Add(Cum.Last() + (float)FVector2D::Distance(Route[i - 1], Route[i]));
	}
	const float RouteLen = Cum.Last();
	if (RouteLen < 1500.0f)
	{
		return;
	}
	auto RouteAt = [&](float Dist, FVector2D& OutTangent)
	{
		Dist = FMath::Clamp(Dist, 0.0f, RouteLen);
		int32 Hi = 1;
		while (Hi < Route.Num() - 1 && Cum[Hi] < Dist)
		{
			++Hi;
		}
		const float Seg = FMath::Max(Cum[Hi] - Cum[Hi - 1], 1.0f);
		OutTangent = (Route[Hi] - Route[Hi - 1]).GetSafeNormal();
		return FMath::Lerp(Route[Hi - 1], Route[Hi], FMath::Clamp((Dist - Cum[Hi - 1]) / Seg, 0.0f, 1.0f));
	};

	// Stationary vehicles (queues) the tokens can sit tight against.
	TArray<FVector2D> Parked;
	for (const FLevelTrafficSpawn& Spawn : Def.Traffic)
	{
		if (Spawn.Speed == 0.0f && Spawn.Time <= 0.0f)
		{
			if (const TSharedPtr<FRailPath> Lane = Def.FindLane(Spawn.Lane))
			{
				const FVector P = Lane->Eval(Spawn.S);
				Parked.Add(FVector2D(P.X, P.Y));
			}
		}
	}

	const int32 Count = FMath::Clamp(FMath::FloorToInt(RouteLen / 1700.0f), 6, 14);
	const int32 MultIndex = FMath::RoundToInt(Count * 0.7f);
	const int32 ChargeIndex = FMath::RoundToInt(Count * 0.4f);
	const float Offsets[] = { -340.0f, -170.0f, 0.0f, 170.0f, 340.0f, 510.0f };

	for (int32 i = 0; i < Count; ++i)
	{
		const float Frac = 0.10f + 0.82f * (Count > 1 ? (float)i / (Count - 1) : 0.5f);
		FVector2D Tangent;
		const FVector2D Centre = RouteAt(RouteLen * Frac, Tangent);
		FVector2D TangentAhead, TangentBack;
		RouteAt(RouteLen * Frac + 1500.0f, TangentAhead);
		RouteAt(RouteLen * Frac - 1500.0f, TangentBack);
		const FVector2D Right(-Tangent.Y, Tangent.X);
		// Positive when the road bends to the right here: the far side of the bend is then the left.
		const double Bend = Cross2(TangentBack, TangentAhead);
		const bool bBend = FMath::Abs(Bend) > 0.35;

		float BestScore = -1.0e9f;
		FVector2D BestPos = Centre;
		for (int32 k = 0; k < UE_ARRAY_COUNT(Offsets); ++k)
		{
			const FVector2D P = Centre + Right * Offsets[k];
			// On the tarmac only: inside any lane's reach.
			double Nearest = 1.0e18;
			bool bOpposed = false;
			const int32 Cx = FMath::FloorToInt(P.X / 400.0);
			const int32 Cy = FMath::FloorToInt(P.Y / 400.0);
			for (int32 Y = Cy - 1; Y <= Cy + 1; ++Y)
			{
				for (int32 X = Cx - 1; X <= Cx + 1; ++X)
				{
					if (const TArray<int32>* Cell = LaneCells.Find(FIntPoint(X, Y)))
					{
						for (const int32 Index : *Cell)
						{
							const FLaneSeg& Seg = LaneSegs[Index];
							const double T = FMath::Clamp(FVector2D::DotProduct(P - Seg.A, Seg.Dir), 0.0, (double)Seg.Len);
							const double D2 = FVector2D::DistSquared(P, Seg.A + Seg.Dir * T);
							Nearest = FMath::Min(Nearest, D2);
							if (D2 < 260.0 * 260.0 && FVector2D::DotProduct(Seg.Dir, Tangent) < -0.5)
							{
								bOpposed = true;
							}
						}
					}
				}
			}
			if (Nearest > 330.0 * 330.0)
			{
				continue;
			}
			float Score = bOpposed ? 3.0f : 0.0f;
			for (const FVector2D& Q : Parked)
			{
				const double D = FVector2D::Distance(P, Q);
				if (D < 250.0)
				{
					Score -= 6.0f;
				}
				else if (D < 420.0)
				{
					Score += 2.0f;
				}
			}
			if (bBend)
			{
				// Far side of the bend: opposite the way the road turns.
				const float Outside = Bend > 0.0 ? -1.0f : 1.0f;
				Score += 2.0f * FMath::Sign(Offsets[k]) * Outside * (Offsets[k] != 0.0f ? 1.0f : 0.0f);
			}
			Score += 0.3f * FMath::Frac(FMath::Sin(i * 12.9898f + Offsets[k] * 0.013f) * 43758.5453f);
			if (Score > BestScore)
			{
				BestScore = Score;
				BestPos = P;
			}
		}

		FLevelPickup Pick;
		Pick.Type = i == MultIndex ? TEXT("mult") : (i == ChargeIndex ? TEXT("charge") : TEXT("cash"));
		Pick.Pos = FVector(BestPos.X, BestPos.Y, 115.0);
		Out.Add(Pick);
	}
}

void FTotalledScoring::SpawnPickupActors()
{
	ATotalledLevel* L = Level.Get();
	if (!L || !World)
	{
		return;
	}
	int32 Index = 0;
	for (FPickupState& P : Pickups)
	{
		ATotalledPickup* A = World->SpawnActor<ATotalledPickup>(ATotalledPickup::StaticClass(), FTransform::Identity);
		if (!A)
		{
			continue;
		}
		const EPickupKind Kind = P.Def.Type == TEXT("mult") ? EPickupKind::Mult : (P.Def.Type == TEXT("charge") ? EPickupKind::Charge : EPickupKind::Cash);
		A->Init(Kind);
		const float Ground = L->GetGround() ? L->GetGround()->GetHeightAt(FVector2D(P.Def.Pos.X, P.Def.Pos.Y)) : 0.0f;
		A->BasePos = FVector(P.Def.Pos.X, P.Def.Pos.Y, Ground + P.Def.Pos.Z);
		A->Phase = Index * 0.9f;
		A->Animate(0.0);
		P.Actor = A;
		++Index;
	}
}

// -------------------------------------------------------------------------------------------------
// Skill shots

void FTotalledScoring::BuildSkillShots()
{
	Skill.Reset();
	ATotalledLevel* L = Level.Get();
	if (!L)
	{
		return;
	}
	const FLevelDef& Def = L->GetDef();

	TArray<FLevelBonus> Source = Def.Bonuses;
	if (Source.Num() == 0)
	{
		auto Add = [&](const TCHAR* Type, const TCHAR* Label, int32 Value, int32 Count, float Seconds, float Mph)
		{
			FLevelBonus B;
			B.Type = Type;
			B.Label = Label;
			B.Value = Scaled(Value);
			B.Count = Count;
			B.Seconds = Seconds;
			B.Threshold = Mph;
			Source.Add(B);
		};
		Add(TEXT("involve_within"), TEXT("CHAIN REACTION"), 30000, FMath::Max(6, Def.DetonateAt), 8.0f, 0.0f);
		Add(TEXT("impact_mph"), TEXT("FULL TILT"), 25000, 1, 0.0f, 90.0f);
		Add(TEXT("near_misses"), TEXT("CLOSE CALLS"), 20000, 3, 0.0f, 0.0f);
		Add(TEXT("explosions"), TEXT("FIREWORKS"), 30000, 3, 0.0f, 0.0f);
		if (Pickups.Num() > 0)
		{
			Add(TEXT("collect_all"), TEXT("TOKEN HOARDER"), 40000, 1, 0.0f, 0.0f);
		}
	}

	for (const FLevelBonus& B : Source)
	{
		FSkillState S;
		S.Def = B;
		const FString Type = B.Type.ToString();
		if (Type == TEXT("destroy_structure"))
		{
			S.Detail = FString::Printf(TEXT("WRECK %d%% OF THE %s"), FMath::RoundToInt(B.Fraction * 100.0f), *MakeScoreName(B.Model));
		}
		else if (Type == TEXT("wreck_vehicle"))
		{
			S.Detail = B.Count > 1 ? FString::Printf(TEXT("WRECK %d x %s"), B.Count, *ModelWords(B.Model)) : FString::Printf(TEXT("WRECK A %s"), *ModelWords(B.Model));
		}
		else if (Type == TEXT("involve_within"))
		{
			S.Detail = FString::Printf(TEXT("%d VEHICLES IN %.0f SECONDS"), B.Count, B.Seconds);
		}
		else if (Type == TEXT("hit_all"))
		{
			S.Detail = FString::Printf(TEXT("HIT ALL %d TARGETS"), B.Targets.Num());
		}
		else if (Type == TEXT("explosions"))
		{
			S.Detail = FString::Printf(TEXT("%d EXPLOSIONS"), B.Count);
		}
		else if (Type == TEXT("chain"))
		{
			S.Detail = FString::Printf(TEXT("CHAIN %d EXPLOSIONS"), B.Count);
		}
		else if (Type == TEXT("near_misses"))
		{
			S.Detail = FString::Printf(TEXT("%d NEAR MISSES"), B.Count);
		}
		else if (Type == TEXT("impact_mph"))
		{
			S.Detail = TEXT("HIT AT ") + FTotalledSettings::SpeedText(B.Threshold);
		}
		else if (Type == TEXT("collect_all"))
		{
			S.Detail = TEXT("COLLECT EVERY TOKEN");
		}
		else
		{
			UE_LOG(LogTotalled, Warning, TEXT("Level %s: unknown bonus type '%s'"), *Def.Id, *Type);
			continue;
		}
		Skill.Add(S);
	}
}

bool FTotalledScoring::EvaluateSkill(const FSkillState& S) const
{
	ATotalledLevel* L = Level.Get();
	if (!L)
	{
		return false;
	}
	const FLevelBonus& B = S.Def;
	const FString Type = B.Type.ToString();

	if (Type == TEXT("destroy_structure"))
	{
		for (const AVoxelStructure* Str : L->GetStructures())
		{
			if (IsValid(Str) && Str->ModelName == B.Model && Str->GetDamageFraction() >= B.Fraction)
			{
				return true;
			}
		}
		return false;
	}
	if (Type == TEXT("wreck_vehicle"))
	{
		int32 Found = 0;
		for (const AVoxelVehicle* V : L->GetVehicles())
		{
			if (IsValid(V) && V->GetModelName() == B.Model && JackpotWrecked(V))
			{
				++Found;
			}
		}
		return Found >= B.Count;
	}
	if (Type == TEXT("involve_within"))
	{
		int32 Lo = 0;
		for (int32 Hi = 0; Hi < InvolveTimes.Num(); ++Hi)
		{
			while (InvolveTimes[Hi] - InvolveTimes[Lo] > B.Seconds)
			{
				++Lo;
			}
			if (Hi - Lo + 1 >= B.Count)
			{
				return true;
			}
		}
		return false;
	}
	if (Type == TEXT("hit_all"))
	{
		if (B.Targets.Num() == 0)
		{
			return false;
		}
		for (const FName& Target : B.Targets)
		{
			bool bHit = false;
			for (const AVoxelVehicle* V : L->GetVehicles())
			{
				if (IsValid(V) && V->GetModelName() == Target && V->IsInvolved())
				{
					bHit = true;
					break;
				}
			}
			for (int32 i = 0; !bHit && i < L->GetStructures().Num(); ++i)
			{
				const AVoxelStructure* Str = L->GetStructures()[i];
				bHit = IsValid(Str) && Str->ModelName == Target && Str->IsDamaged();
			}
			for (int32 i = 0; !bHit && i < L->GetProps().Num(); ++i)
			{
				const AVoxelProp* Prop = L->GetProps()[i];
				bHit = IsValid(Prop) && Prop->ModelName == Target && Prop->IsDisturbed();
			}
			if (!bHit)
			{
				return false;
			}
		}
		return true;
	}
	if (Type == TEXT("explosions"))
	{
		return L->GetExplosions() >= B.Count;
	}
	if (Type == TEXT("chain"))
	{
		return BestChainLen >= B.Count;
	}
	if (Type == TEXT("near_misses"))
	{
		return NearCount >= B.Count;
	}
	if (Type == TEXT("impact_mph"))
	{
		return (float)ImpactMphRaw >= B.Threshold;
	}
	if (Type == TEXT("collect_all"))
	{
		return Pickups.Num() > 0 && TokensTaken >= Pickups.Num();
	}
	return false;
}

// -------------------------------------------------------------------------------------------------
// Toasts and chips

void FTotalledScoring::Toast(const FString& Label, const FString& Amount, EBonusStyle Style, int32 Side, const TCHAR* EventType, int32 LogAmount)
{
	if (bDebug)
	{
		UE_LOG(LogTotalled, Display, TEXT("BONUS %s amount=%d t=%.2f phase=%d label=%s"), EventType, LogAmount, GameClock, (int32)Phase, *Label);
	}
	if (!Hud.IsValid())
	{
		return;
	}
	TArray<FHudToast>& List = Hud->Bonus.Toasts;
	int32 OnSide = 0;
	for (const FHudToast& T : List)
	{
		OnSide += (T.Side == Side) ? 1 : 0;
	}
	while (OnSide >= 4)
	{
		for (int32 i = 0; i < List.Num(); ++i)
		{
			if (List[i].Side == Side)
			{
				List.RemoveAt(i);
				--OnSide;
				break;
			}
		}
	}
	FHudToast T;
	T.Label = Label;
	T.Amount = Amount;
	T.Style = Style;
	T.Side = Side;
	List.Add(T);
}

void FTotalledScoring::RefreshHudChips()
{
	if (!Hud.IsValid())
	{
		return;
	}
	FHudBonusState& B = Hud->Bonus;
	const bool bLive = (Phase == ETotalledPhase::Run || Phase == ETotalledPhase::Pileup);
	ATotalledLevel* L = Level.Get();
	B.bShowRisk = bLive && (RiskBank() > 0 || MultTokens > 0);
	B.RiskBank = RiskBank();
	B.RiskNeed = RiskNeed;
	B.RiskHave = L ? L->GetVehiclesInvolved() : 0;
	B.RiskState = B.RiskBank == 0 ? 0 : (B.RiskHave >= RiskNeed ? 2 : 1);
	B.Tokens = TokensTaken;
	B.WreckTotal = Wreck.Total();
	B.WreckHave = WreckTokensTaken();
	B.NearChain = bLive ? Chain : 0;
	B.NearChainLeft = (bLive && Chain > 0) ? FMath::Clamp(ChainTimer / NearChainWindow, 0.0f, 1.0f) : 0.0f;
	B.bWrongSide = bLive && bWrongNow;
	B.WrongSideSeconds = WrongRun;
}

// -------------------------------------------------------------------------------------------------
// Tick

void FTotalledScoring::Tick(float GameDt, float RealDt, ETotalledPhase InPhase)
{
	Phase = InPhase;
	GameClock += GameDt;
	TickVisuals(RealDt);
	if (Phase == ETotalledPhase::Run)
	{
		TickRun(GameDt, RealDt);
	}
	else if (Phase == ETotalledPhase::Pileup)
	{
		TickPileup(GameDt, RealDt);
	}
	RefreshHudChips();
}

void FTotalledScoring::TickVisuals(float RealDt)
{
	Wreck.TickVisuals(Phase);
	if (World)
	{
		const double Now = World->GetRealTimeSeconds();
		const bool bShowTokens = Phase == ETotalledPhase::Menu || Phase == ETotalledPhase::Intro || Phase == ETotalledPhase::Run;
		for (FPickupState& P : Pickups)
		{
			ATotalledPickup* A = P.Actor.Get();
			if (A && !P.bTaken && bShowTokens)
			{
				A->Animate(Now);
			}
		}
	}
	UpdateJackpotMarker();

	if (Hud.IsValid())
	{
		TArray<FHudToast>& List = Hud->Bonus.Toasts;
		for (int32 i = List.Num() - 1; i >= 0; --i)
		{
			List[i].Age += RealDt;
			if (List[i].Age >= List[i].Life)
			{
				List.RemoveAt(i);
			}
		}
	}
}

void FTotalledScoring::UpdateJackpotMarker()
{
	ATotalledLevel* L = Level.Get();
	if (!L || !World)
	{
		return;
	}
	AVoxelVehicle* V = L->GetJackpotVehicle();
	if (V && !JackpotMarker.IsValid())
	{
		ATotalledPickup* M = World->SpawnActor<ATotalledPickup>(ATotalledPickup::StaticClass(), FTransform::Identity);
		if (M)
		{
			M->Init(EPickupKind::Jackpot);
			JackpotMarker = M;
		}
	}
	ATotalledPickup* M = JackpotMarker.Get();
	if (!M)
	{
		return;
	}
	if (!V || V->HasExploded())
	{
		M->SetShown(false);
		return;
	}
	M->SetShown(true);
	const FBoxSphereBounds& Bounds = V->Body->Bounds;
	M->BasePos = FVector(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z + Bounds.BoxExtent.Z + 120.0);
	M->Animate(World->GetRealTimeSeconds());
	JackpotName = V->GetDisplayName();
	JackpotBase = FMath::RoundToInt(V->GetBaseValue());
	JackpotPlace = Bounds.Origin;
}

void FTotalledScoring::TickRun(float GameDt, float RealDt)
{
	const double T0 = FPlatformTime::Seconds();
	ATotalledLevel* L = Level.Get();
	AVoxelVehicle* Player = L ? L->GetPlayer() : nullptr;
	RunAge += GameDt;
	ChainTimer -= GameDt;
	if (ChainTimer <= 0.0f && Chain > 0)
	{
		Chain = 0;
	}
	if (!Player || Player->GetMode() != EVehicleMode::Driven)
	{
		return;
	}

	const FVector Pos = Player->Body->Bounds.Origin;
	const float Forward = Player->GetForwardSpeed();
	const float Mph = FMath::Abs(Forward) * CmsToMph;

	FSpeedSample Sample;
	Sample.Time = GameClock;
	Sample.Speed = FMath::Abs(Forward);
	SpeedHistory.Add(Sample);
	while (SpeedHistory.Num() > 0 && GameClock - SpeedHistory[0].Time > 0.6f)
	{
		SpeedHistory.RemoveAt(0, 1, EAllowShrinking::No);
	}

	if (bHavePrev)
	{
		ScanPickups(PrevPlayerPos, Pos);
	}
	PrevPlayerPos = Pos;
	bHavePrev = true;
	// A ramp can throw the car straight through a wreck token before it is a wreck: that counts.
	ScanWreckTokens();

	// Wrong side: at speed, inside a lane that runs the other way.
	const FVector Fwd = Player->GetActorForwardVector();
	const bool bNow = Mph >= WrongMinMph && Forward > 0.0f && IsWrongSide(FVector2D(Pos.X, Pos.Y), FVector2D(Fwd.X, Fwd.Y).GetSafeNormal());
	if (bNow && WrongTime < WrongMaxSeconds)
	{
		if (!bWrongNow)
		{
			bWrongNow = true;
			WrongRun = 0.0f;
			WrongRunPay = 0.0;
			WrongTickTimer = 0.0f;
		}
		const double Rate = (double)Scaled(WrongPerSecond) * FMath::Clamp(Mph / 60.0f, 0.5f, 2.0f);
		WrongRun += GameDt;
		WrongTime += GameDt;
		WrongRunPay += Rate * GameDt;
		WrongPayAcc += Rate * GameDt;
		WrongTotal = RoundTo(WrongPayAcc, 50);
		WrongTickTimer -= GameDt;
		if (WrongTickTimer <= 0.0f)
		{
			WrongTickTimer = 0.5f;
			Sound(TEXT("tally_tick"), 0.35f, 0.7f + FMath::Min(WrongRun * 0.1f, 0.5f));
		}
	}
	else if (bWrongNow)
	{
		EndWrongSide();
	}

	ScanNearMisses(Player, GameDt, Mph);

	const double Spent = FPlatformTime::Seconds() - T0;
	ScanSeconds += Spent;
	ScanWorst = FMath::Max(ScanWorst, Spent);
	++ScanFrames;
}

void FTotalledScoring::EndWrongSide()
{
	if (!bWrongNow)
	{
		return;
	}
	bWrongNow = false;
	if (WrongRun >= 0.8f)
	{
		const int64 Pay = RoundTo(WrongRunPay, 50);
		Toast(FString::Printf(TEXT("WRONG SIDE %.1fS"), WrongRun), Money(Pay, true), EBonusStyle::Risk, 0, TEXT("wrong_side"), (int32)Pay);
		Sound(TEXT("bonus_small"), 0.6f, 0.85f);
	}
}

void FTotalledScoring::ScanPickups(const FVector& From, const FVector& To)
{
	for (FPickupState& P : Pickups)
	{
		if (P.bTaken)
		{
			continue;
		}
		ATotalledPickup* A = P.Actor.Get();
		if (!A)
		{
			continue;
		}
		if (FMath::PointDistToSegment(A->BasePos, From, To) <= PickupReach)
		{
			CollectPickup(P);
		}
	}
}

void FTotalledScoring::CollectPickup(FPickupState& P)
{
	P.bTaken = true;
	++TokensTaken;
	if (ATotalledPickup* A = P.Actor.Get())
	{
		A->SetShown(false);
	}
	if (P.Def.Type == TEXT("mult"))
	{
		const int32 Steps = FMath::Max(1, P.Def.Value);
		MultTokens += Steps;
		Toast(TEXT("MULTIPLIER TOKEN"), FString::Printf(TEXT("+%d"), Steps), EBonusStyle::Gold, 0, TEXT("pickup_mult"), Steps);
		Sound(TEXT("multiplier_up"), 0.55f, 1.2f);
	}
	else if (P.Def.Type == TEXT("charge"))
	{
		const int32 Charges = FMath::Max(1, P.Def.Value);
		ChargeTokens += Charges;
		Toast(TEXT("DETONATOR CHARGE"), TEXT("ARMS SOONER"), EBonusStyle::Crash, 0, TEXT("pickup_charge"), Charges);
		Sound(TEXT("reel_stop"), 0.7f, 1.0f);
	}
	else
	{
		const int32 Value = P.Def.Value > 0 ? P.Def.Value : Scaled(CashDefault);
		++CashTokens;
		CashTotal += Value;
		Toast(TEXT("CASH"), Money(Value, true), EBonusStyle::Risk, 0, TEXT("pickup_cash"), Value);
		Sound(TEXT("pickup"), 0.8f, 1.0f + 0.05f * FMath::Min(CashTokens - 1, 8));
	}
}

void FTotalledScoring::ScanWreckTokens()
{
	ATotalledLevel* L = Level.Get();
	AVoxelVehicle* Player = L ? L->GetPlayer() : nullptr;
	if (!Player || !Player->Body || Wreck.Total() == 0 || Wreck.Taken() >= Wreck.Total())
	{
		return;
	}
	const bool bDriven = Player->GetMode() == EVehicleMode::Driven;
	if ((!bDriven && Player->GetMode() != EVehicleMode::Wreck) || Player->HasExploded())
	{
		bHavePrevWreck = false;
		return;
	}
	const FVector Pos = Player->Body->Bounds.Origin;
	if (bHavePrevWreck)
	{
		// Generous: wrecks tumble, and a bus is far bigger than a coupe. A car under control has to come closer.
		const float Reach = (bDriven ? 230.0f : 420.0f) + Player->Body->Bounds.SphereRadius * 0.5f;
		TArray<FVector> Got;
		if (Wreck.Scan(PrevWreckPos, Pos, Reach, Got) > 0)
		{
			for (const FVector& At : Got)
			{
				const int32 Have = WreckTokensTaken();
				Toast(TEXT("WRECK TOKEN: MULTIPLIER +1"), FString(), EBonusStyle::Gold, 0, TEXT("wreck_token"), 1);
				Sound(TEXT("bonus_big"), 0.9f, 1.0f + 0.12f * (Have - 1));
				Sound(TEXT("multiplier_up"), 0.8f, 1.1f + 0.12f * (Have - 1));
				if (PopupCallback)
				{
					PopupCallback(At, TEXT("MULTIPLIER +1"), 0, 2);
				}
				UE_LOG(LogTotalled, Display, TEXT("WRECKTOKEN collected %d/%d at pileup_t=%.2f, %s %.1f m from the token"),
					Have, Wreck.Total(), PileupAge, bDriven ? TEXT("still driving,") : TEXT("wreck"), FVector::Dist(Pos, At) / 100.0f);
			}
		}
	}
	PrevWreckPos = Pos;
	bHavePrevWreck = true;
}

void FTotalledScoring::OnBoostPad(int32 PadIndex, float MphBefore, float MphAfter)
{
	Toast(TEXT("BOOST PAD"), FString::Printf(TEXT("+%d MPH"), FMath::Max(0, FMath::RoundToInt(MphAfter - MphBefore))), EBonusStyle::Gold, 0, TEXT("boost_pad"), PadIndex);
	Sound(TEXT("boost"), 0.9f, 1.1f);
}

void FTotalledScoring::ScanNearMisses(AVoxelVehicle* Player, float GameDt, float Mph)
{
	ATotalledLevel* L = Level.Get();
	if (!L)
	{
		return;
	}
	if (Mph < NearMinMph)
	{
		// Too slow for a near miss to mean anything: forget any pass in progress.
		Near.Reset();
		return;
	}
	const FVector PC = Player->Body->Bounds.Origin;
	const FCapsule PlayerCap = MakeCapsule(Player);
	const FVector PlayerVel = Player->Body->GetPhysicsLinearVelocity();
	const FVector2D PlayerVel2(PlayerVel.X, PlayerVel.Y);
	const FName TrailerCat(TEXT("trailer"));

	for (AVoxelVehicle* V : L->GetVehicles())
	{
		if (!IsValid(V) || V == Player || V->bIsPlayer)
		{
			continue;
		}
		FNearState* St = Near.Find(V);
		// Only scripted traffic that is still on its lane: parked cars, queues of wrecks and the pile-up never count.
		if (V->GetMode() != EVehicleMode::Rail || V->IsInvolved() || V->GetCategory() == TrailerCat)
		{
			if (St)
			{
				Near.Remove(V);
			}
			continue;
		}
		const double D2 = FVector::DistSquared2D(V->Body->Bounds.Origin, PC);
		if (D2 > 1600.0 * 1600.0)
		{
			if (St)
			{
				FinishNearMiss(V, *St);
				Near.Remove(V);
			}
			continue;
		}
		const float Gap = CapsuleGap(PlayerCap, MakeCapsule(V));
		if (Gap < 300.0f)
		{
			if (!St)
			{
				St = &Near.Add(V);
			}
			if (Gap < St->MinGap)
			{
				const FVector VV = V->Body->GetPhysicsLinearVelocity();
				const FVector2D V2(VV.X, VV.Y);
				St->MinGap = Gap;
				St->RelSpeed = (float)(PlayerVel2 - V2).Size();
				St->OtherSpeed = (float)V2.Size();
				St->PlayerMph = Mph;
			}
		}
		else if (St && Gap >= 330.0f)
		{
			FinishNearMiss(V, *St);
			Near.Remove(V);
		}
	}

	// Vehicles that left the level (rail finished) mid-pass.
	for (auto It = Near.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
}

void FTotalledScoring::FinishNearMiss(AVoxelVehicle* V, const FNearState& St)
{
	if (Touched.Contains(V) || St.MinGap <= 4.0f || St.MinGap > NearGapCm)
	{
		return;
	}
	if (St.RelSpeed < NearRelSpeed || St.OtherSpeed < 250.0f || St.PlayerMph < NearMinMph)
	{
		return;
	}
	AwardNearMiss(St.MinGap, St.PlayerMph);
}

void FTotalledScoring::AwardNearMiss(float MinGap, float PlayerMph)
{
	++NearCount;
	Chain = (ChainTimer > 0.0f && Chain > 0) ? Chain + 1 : 1;
	ChainTimer = NearChainWindow;
	BestNearChain = FMath::Max(BestNearChain, Chain);
	const bool bClose = MinGap <= CloseShaveGapCm;
	const float ChainMult = FMath::Min(1.0f + 0.5f * (Chain - 1), 4.0f);
	const float SpeedMult = FMath::Clamp(PlayerMph / 60.0f, 0.75f, 1.5f);
	const int64 Pay = RoundTo((double)Scaled(bClose ? CloseShaveBase : NearBase) * ChainMult * SpeedMult, 50);
	NearTotal += Pay;
	const FString Label = Chain > 1 ? FString::Printf(TEXT("%s x%d"), bClose ? TEXT("CLOSE SHAVE") : TEXT("NEAR MISS"), Chain) : FString(bClose ? TEXT("CLOSE SHAVE") : TEXT("NEAR MISS"));
	Toast(Label, Money(Pay, true), EBonusStyle::Risk, 0, TEXT("near_miss"), (int32)Pay);
	Sound(TEXT("tally_coin"), 0.7f, FMath::Pow(2.0f, FMath::Min(Chain - 1, 12) / 12.0f));
	Sound(TEXT("whoosh_pass"), 0.25f, 1.0f);
}

void FTotalledScoring::HandlePlayerImpact(UVoxelBodyComponent* Body, AActor* Other, UPrimitiveComponent* OtherComp, const FVector& Point, float Impulse)
{
	if (Other)
	{
		Touched.Add(Other);
	}
	const bool bWindow = Phase == ETotalledPhase::Run || (Phase == ETotalledPhase::Pileup && PileupAge < 0.6f);
	if (bImpactDone || !bWindow || !Body || !Other || Other->ActorHasTag(FName(TEXT("Ground"))))
	{
		return;
	}
	const float DeltaV = Impulse / FMath::Max(Body->GetMass(), 1.0f);
	if (DeltaV < 300.0f)
	{
		return;
	}
	bImpactDone = true;
	float Speed = 0.0f;
	for (const FSpeedSample& S : SpeedHistory)
	{
		Speed = FMath::Max(Speed, S.Speed);
	}
	const int32 Mph = FMath::RoundToInt(Speed * CmsToMph);
	ImpactMphRaw = Mph;
	const FImpactTier* Tier = nullptr;
	for (const FImpactTier& T : ImpactTiers)
	{
		if (Mph >= T.Mph)
		{
			Tier = &T;
		}
	}
	if (!Tier)
	{
		return;
	}
	ImpactMph = Mph;
	ImpactName = Tier->Name;
	ImpactAmount = Scaled(Tier->Pay);
	Toast(FString::Printf(TEXT("%s %s"), Tier->Name, *FTotalledSettings::SpeedText((float)Mph)), Money(ImpactAmount, true), EBonusStyle::Risk, 0, TEXT("impact_speed"), (int32)ImpactAmount);
	Sound(TEXT("bonus_small"), 0.7f, 0.8f + 0.08f * (float)(Tier - ImpactTiers));
}

// -------------------------------------------------------------------------------------------------
// Pile-up

bool FTotalledScoring::JackpotWrecked(const AVoxelVehicle* V) const
{
	return V->HasExploded() || (V->IsInvolved() && V->GetDamageValue() >= 0.5f * V->GetBaseValue());
}

void FTotalledScoring::TickPileup(float GameDt, float RealDt)
{
	if (!bPileupStarted)
	{
		bPileupStarted = true;
		PileupAge = 0.0f;
		EndWrongSide();
		Near.Reset();
		bHavePrevWreck = false;
		if (ForceWreckArg > 0)
		{
			ForcedWreck = ForceWreckArg;
			UE_LOG(LogTotalled, Display, TEXT("WRECKTOKEN test flag: counting %d extra wreck tokens"), ForcedWreck);
		}
		for (FPickupState& P : Pickups)
		{
			if (ATotalledPickup* A = P.Actor.Get())
			{
				A->SetShown(false);
			}
		}
		if (bDebug)
		{
			UE_LOG(LogTotalled, Display, TEXT("SCORING perf: run scan avg=%.1f us worst=%.1f us over %d frames"),
				ScanFrames > 0 ? ScanSeconds / ScanFrames * 1.0e6 : 0.0, ScanWorst * 1.0e6, ScanFrames);
			UE_LOG(LogTotalled, Display, TEXT("SCORING drive in: nearMisses=%d bestChain=%d wrongSide=%.1fs impact=%d mph tokens=%d (cash %lld) bank=%lld"),
				NearCount, BestNearChain, WrongTime, ImpactMphRaw, TokensTaken, CashTotal, RiskBank());
		}
	}
	PileupAge += GameDt;
	ScanWreckTokens();

	ToastScanTimer -= RealDt;
	if (ToastScanTimer > 0.0f)
	{
		return;
	}
	ToastScanTimer = 0.25f;
	ATotalledLevel* L = Level.Get();
	if (!L)
	{
		return;
	}

	// Risk bank is safe once enough vehicles are in.
	if (!bRiskAnnounced && RiskBank() > 0 && L->GetVehiclesInvolved() >= RiskNeed)
	{
		bRiskAnnounced = true;
		Toast(TEXT("RISK BANK SAFE"), Money(RiskBank(), true), EBonusStyle::Risk, 0, TEXT("risk_safe"), (int32)RiskBank());
		Sound(TEXT("bonus_small"), 0.6f, 1.25f);
	}

	// Jackpot vehicle.
	if (const AVoxelVehicle* J = L->GetJackpotVehicle())
	{
		if (JackpotState < 2 && J->HasExploded())
		{
			JackpotState = 2;
			const int32 Pay = FMath::Clamp(JackpotBase * 5, 25000, 250000);
			Toast(TEXT("JACKPOT EXPLODED!"), Money(Pay, true), EBonusStyle::Gold, 1, TEXT("jackpot_exploded"), Pay);
			Sound(TEXT("jackpot"), 0.7f, 1.0f);
		}
		else if (JackpotState < 1 && JackpotWrecked(J))
		{
			JackpotState = 1;
			const int32 Pay = FMath::Clamp(JackpotBase * 3, 25000, 250000);
			Toast(TEXT("JACKPOT WRECKED!"), Money(Pay, true), EBonusStyle::Gold, 1, TEXT("jackpot_wrecked"), Pay);
			Sound(TEXT("bonus_big"), 0.7f, 1.0f);
		}
	}

	// Skill shots.
	for (FSkillState& S : Skill)
	{
		if (!S.bDone && EvaluateSkill(S))
		{
			S.bDone = true;
			if (!S.bAnnounced)
			{
				S.bAnnounced = true;
				Toast(S.Def.Label, Money(S.Def.Value, true), EBonusStyle::Gold, 1, TEXT("skill_shot"), S.Def.Value);
				Sound(TEXT("bonus_small"), 0.7f, 1.1f);
			}
		}
	}
}

void FTotalledScoring::OnVehicleInvolved(AVoxelVehicle* Vehicle)
{
	if (!Vehicle || Vehicle->bIsPlayer || (Phase != ETotalledPhase::Run && Phase != ETotalledPhase::Pileup))
	{
		return;
	}
	InvolveTimes.Add(GameClock);
	const int32 C = ClassOf(Vehicle->GetCategory());
	if (C < 0)
	{
		return;
	}
	++ClassCount[C];
	const FClassDef& Def = Classes[C];
	if (ClassCount[C] % Def.Need == 0 && SetsEarned[C] < 3)
	{
		++SetsEarned[C];
		const int32 Pay = Scaled(Def.Pay);
		Toast(FString::Printf(TEXT("%s x%d"), Def.SetName, Def.Need), Money(Pay, true), EBonusStyle::Crash, 1, TEXT("set"), Pay);
		Sound(TEXT("bonus_big"), 0.7f, 0.9f + 0.07f * C);
	}
	if (!bFullSet)
	{
		bool bAll = true;
		for (int32 i = 0; i < 6; ++i)
		{
			bAll = bAll && ClassCount[i] > 0;
		}
		if (bAll)
		{
			bFullSet = true;
			const int32 Pay = Scaled(FullSetPay);
			Toast(TEXT("FULL SET!"), Money(Pay, true), EBonusStyle::Gold, 1, TEXT("full_set"), Pay);
			Sound(TEXT("new_best"), 0.7f, 1.0f);
		}
	}
}

void FTotalledScoring::OnExplosion(const FVector& Location, float Radius, AActor* Source)
{
	// Scenery blasts on the drive in are not earned: only the pile-up counts.
	if (Phase != ETotalledPhase::Pileup)
	{
		return;
	}
	// Chain: each blast within two seconds of the last grows the combo.
	if (ChainLen > 0 && GameClock - LastExplosion <= ChainWindow)
	{
		++ChainLen;
	}
	else
	{
		ChainLen = 1;
	}
	LastExplosion = GameClock;
	BestChainLen = FMath::Max(BestChainLen, ChainLen);
	if (ChainLen >= 2)
	{
		const int64 Cap = Scaled(ChainCap);
		const int64 Step = FMath::Min<int64>(Scaled(ChainStep) * (ChainLen - 1), FMath::Max<int64>(0, Cap - ChainTotal));
		ChainTotal += Step;
		if (Step > 0)
		{
			Toast(FString::Printf(TEXT("EXPLOSION CHAIN x%d"), ChainLen), Money(Step, true), EBonusStyle::Crash, 1, TEXT("explosion_chain"), (int32)Step);
			Sound(TEXT("tally_coin"), 0.7f, FMath::Pow(2.0f, FMath::Min(ChainLen - 2, 12) / 12.0f));
		}
	}

	// Blast catch: the player's own detonation.
	ATotalledLevel* L = Level.Get();
	if (L && Source && Source == L->GetPlayer() && Phase == ETotalledPhase::Pileup)
	{
		int32 Caught = 0;
		for (const AVoxelVehicle* V : L->GetVehicles())
		{
			if (!IsValid(V) || V->bIsPlayer || V->GetCategory() == FName(TEXT("trailer")))
			{
				continue;
			}
			if (FVector::Dist(V->Body->Bounds.Origin, Location) <= Radius + V->GetHalfLength() * 0.5f)
			{
				++Caught;
			}
		}
		BlastCaught = Caught;
		if (Caught > 0)
		{
			const int32 Pay = FMath::Min(Caught, BlastMax) * Scaled(BlastEach);
			Toast(FString::Printf(TEXT("BLAST CATCH x%d"), Caught), Money(Pay, true), EBonusStyle::Crash, 1, TEXT("blast_catch"), Pay);
			Sound(TEXT("reel_stop"), 0.7f, 1.0f);
		}
	}
}

int32 FTotalledScoring::DetonateAt(int32 Base) const
{
	return FMath::Max(3, Base - 2 * ChargeTokens);
}

float FTotalledScoring::BlastScale() const
{
	return FMath::Min(1.0f + 0.2f * ChargeTokens, 1.6f);
}

// -------------------------------------------------------------------------------------------------
// Tally

void FTotalledScoring::BuildTally(int32 Involved, int32 DetonateBase, TArray<FTallyLine>& Out)
{
	Out.Reset();
	PendingRecords.Reset();
	PendingFirsts.Reset();
	bTallyBuilt = true;
	ATotalledLevel* L = Level.Get();
	if (!L || !Hud.IsValid())
	{
		return;
	}
	RiskNeed = FMath::Max(4, FMath::RoundToInt((float)DetonateBase * 0.6f));
	const FString LevelId = L->GetDef().Id;
	const TMap<FString, int32>* Best = BestByLevel.Find(LevelId);

	const bool bHasRisk = RiskBank() > 0 || MultTokens > 0;
	bRiskPaid = bHasRisk && Involved >= RiskNeed;
	PaidMultTokens = bRiskPaid ? MultTokens : 0;

	Hud->Bonus.Records.Reset();
	auto Add = [&](const FString& Key, const FString& Label, int32 Count, int64 Amount, FName SoundName, float Pitch, EBonusStyle Style) -> FTallyLine&
	{
		FTallyLine Line;
		Line.Label = Label;
		Line.Count = Count;
		Line.Amount = (int32)FMath::Min<int64>(Amount, MAX_int32 / 4);
		Line.Sound = SoundName;
		Line.Pitch = Pitch;
		Line.Style = Style;
		if (Style != EBonusStyle::Lost && Line.Amount > 0)
		{
			Line.bFirst = !SeenBonuses.Contains(Key);
			FHudBonusRecord Rec;
			Rec.Label = Key;
			Rec.Amount = Line.Amount;
			Rec.bFirst = Line.bFirst;
			const int32* Prev = Best ? Best->Find(Key) : nullptr;
			Rec.bRecord = !Line.bFirst && (!Prev || Line.Amount > *Prev);
			Hud->Bonus.Records.Add(Rec);
			PendingRecords.Emplace(Key, Line.Amount);
		}
		Out.Add(Line);
		return Out.Last();
	};

	// Drive in: all of it rides on the crash being big enough.
	if (bHasRisk && !bRiskPaid && RiskBank() > 0)
	{
		Add(TEXT("RISK"), FString::Printf(TEXT("%s RISK LOST"), *Money(RiskBank(), false)), 1, 0, TEXT("ui_back"), 0.8f, EBonusStyle::Lost);
	}
	else if (bRiskPaid)
	{
		if (NearTotal > 0)
		{
			Add(TEXT("NEAR MISSES"), TEXT("NEAR MISSES"), NearCount, NearTotal, TEXT("bonus_small"), 1.0f, EBonusStyle::Risk);
		}
		if (WrongTotal > 0)
		{
			Add(TEXT("WRONG SIDE"), FString::Printf(TEXT("WRONG SIDE %.1fS"), WrongTime), 1, WrongTotal, TEXT("multiplier_up"), 0.85f, EBonusStyle::Risk);
		}
		if (ImpactAmount > 0)
		{
			Add(TEXT("IMPACT SPEED"), FString::Printf(TEXT("%s %s"), *ImpactName, *FTotalledSettings::SpeedText((float)ImpactMph)), 1, ImpactAmount, TEXT("tally_item_big"), 0.9f, EBonusStyle::Risk);
		}
		if (CashTotal > 0)
		{
			Add(TEXT("CASH TOKENS"), TEXT("CASH TOKENS"), CashTokens, CashTotal, TEXT("pickup"), 1.0f, EBonusStyle::Risk);
		}
	}

	// Crash.
	if (JackpotState > 0)
	{
		const int32 Pay = FMath::Clamp(JackpotBase * (JackpotState == 2 ? 5 : 3), 25000, 250000);
		FTallyLine& Line = Add(TEXT("JACKPOT"), FString::Printf(TEXT("JACKPOT %s"), *JackpotName), 1, Pay, TEXT("jackpot"), 1.0f, EBonusStyle::Gold);
		Line.Volume = 0.9f;
		Line.bHasFocus = true;
		Line.Focus = JackpotPlace;
		Line.FocusRadius = 500.0f;
	}
	else if (!JackpotName.IsEmpty())
	{
		FTallyLine& Line = Add(TEXT("JACKPOT"), TEXT("JACKPOT GOT AWAY"), 1, 0, TEXT("ui_back"), 0.7f, EBonusStyle::Lost);
		Line.bHasFocus = true;
		Line.Focus = JackpotPlace;
		Line.FocusRadius = 500.0f;
	}
	for (int32 i = 0; i < 6; ++i)
	{
		if (SetsEarned[i] > 0)
		{
			Add(Classes[i].SetName, Classes[i].SetName, SetsEarned[i] * Classes[i].Need, (int64)SetsEarned[i] * Scaled(Classes[i].Pay), TEXT("bonus_big"), 0.9f + 0.07f * i, EBonusStyle::Crash);
		}
	}
	if (bFullSet)
	{
		Add(TEXT("FULL SET"), TEXT("FULL SET"), 6, Scaled(FullSetPay), TEXT("new_best"), 1.0f, EBonusStyle::Gold);
	}
	if (BestChainLen >= 2 && ChainTotal > 0)
	{
		Add(TEXT("EXPLOSION CHAIN"), TEXT("EXPLOSION CHAIN"), BestChainLen, ChainTotal, TEXT("detonate_ready"), 1.0f, EBonusStyle::Crash).Volume = 0.8f;
	}
	if (BlastCaught > 0)
	{
		Add(TEXT("BLAST CATCH"), TEXT("BLAST CATCH"), BlastCaught, (int64)FMath::Min(BlastCaught, BlastMax) * Scaled(BlastEach), TEXT("reel_stop"), 1.0f, EBonusStyle::Crash);
	}

	// Skill shots: settle every one now, and list them all on the results screen.
	Hud->Bonus.Skill.Reset();
	for (FSkillState& S : Skill)
	{
		S.bDone = S.bDone || EvaluateSkill(S);
		FHudSkillShot Shot;
		Shot.Label = S.Def.Label;
		Shot.Detail = S.Detail;
		Shot.Value = S.Def.Value;
		Shot.bDone = S.bDone;
		Hud->Bonus.Skill.Add(Shot);
		if (S.bDone)
		{
			Add(TEXT("SKILL: ") + S.Def.Label, TEXT("SKILL: ") + S.Def.Label, 1, S.Def.Value, TEXT("medal_bronze"), 1.0f, EBonusStyle::Gold);
		}
	}
	Hud->Bonus.TryNext.Reset();
	for (const FSkillState& S : Skill)
	{
		if (!S.bDone)
		{
			Hud->Bonus.TryNext = FString::Printf(TEXT("TRY NEXT: %s"), *S.Def.Label);
			break;
		}
	}
	Hud->Bonus.RiskState = bHasRisk ? (bRiskPaid ? 2 : 3) : 0;

	if (bDebug)
	{
		int64 Sum = 0;
		for (const FTallyLine& Line : Out)
		{
			Sum += Line.Amount;
			UE_LOG(LogTotalled, Display, TEXT("BONUS tally line '%s' x%d amount=%d style=%d first=%d"), *Line.Label, Line.Count, Line.Amount, (int32)Line.Style, Line.bFirst ? 1 : 0);
		}
		UE_LOG(LogTotalled, Display, TEXT("BONUS tally total=%lld riskBank=%lld paid=%d involved=%d need=%d"), Sum, RiskBank(), bRiskPaid ? 1 : 0, Involved, RiskNeed);
	}
}

int32 FTotalledScoring::ComputeMultiplier(int32 Involved, FString& OutReason) const
{
	const int32 Base = 1 + Involved / 6;
	// Wreck tokens always pay, and each one also lifts the ceiling by one.
	const int32 WreckPaid = WreckTokensTaken();
	// The reel has faces up to x8.
	const int32 Total = FMath::Clamp(Base + PaidMultTokens + WreckPaid, 1, FMath::Min(6 + WreckPaid, 8));
	OutReason = WreckPaid > 0 ? FString::Printf(TEXT("%d VEHICLES"), Involved) : FString::Printf(TEXT("%d VEHICLES INVOLVED"), Involved);
	if (PaidMultTokens > 0)
	{
		OutReason += FString::Printf(TEXT(" +%d TOKEN"), PaidMultTokens);
	}
	else if (MultTokens > 0)
	{
		OutReason += TEXT(" (TOKEN LOST)");
	}
	if (WreckPaid > 0)
	{
		OutReason += WreckPaid == 1 ? FString(TEXT(" +1 WRECK TOKEN")) : FString::Printf(TEXT(" +%d WRECK TOKENS"), WreckPaid);
	}
	return Total;
}

// -------------------------------------------------------------------------------------------------
// Saved records

namespace
{
	FString RecordsPath()
	{
		return TotalledSave::PathFor(TEXT("TotalledBonuses.json"));
	}
}

void FTotalledScoring::LoadRecords()
{
	SeenBonuses.Reset();
	BestByLevel.Reset();
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *RecordsPath()))
	{
		return;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>* Seen = nullptr;
	if (Root->TryGetArrayField(TEXT("seen"), Seen))
	{
		for (const TSharedPtr<FJsonValue>& V : *Seen)
		{
			SeenBonuses.Add(V->AsString());
		}
	}
	const TSharedPtr<FJsonObject>* Best = nullptr;
	if (Root->TryGetObjectField(TEXT("best"), Best))
	{
		for (const auto& LevelPair : (*Best)->Values)
		{
			const TSharedPtr<FJsonObject> Levels = LevelPair.Value.IsValid() ? LevelPair.Value->AsObject() : nullptr;
			if (!Levels.IsValid())
			{
				continue;
			}
			TMap<FString, int32>& Map = BestByLevel.FindOrAdd(FString(LevelPair.Key));
			for (const auto& Cat : Levels->Values)
			{
				Map.Add(FString(Cat.Key), (int32)Cat.Value->AsNumber());
			}
		}
	}
}

void FTotalledScoring::SaveRecords() const
{
	// Unattended test runs must not leave scores behind for the player to beat (see TotalledSave.h).
	if (!TotalledSave::MayWrite())
	{
		return;
	}
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Seen;
	for (const FString& S : SeenBonuses)
	{
		Seen.Add(MakeShared<FJsonValueString>(S));
	}
	Root->SetArrayField(TEXT("seen"), Seen);
	const TSharedRef<FJsonObject> Best = MakeShared<FJsonObject>();
	for (const auto& LevelPair : BestByLevel)
	{
		const TSharedRef<FJsonObject> Cats = MakeShared<FJsonObject>();
		for (const auto& Cat : LevelPair.Value)
		{
			Cats->SetNumberField(Cat.Key, Cat.Value);
		}
		Best->SetObjectField(LevelPair.Key, Cats);
	}
	Root->SetObjectField(TEXT("best"), Best);
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Root, Writer);
	FFileHelper::SaveStringToFile(Text, *RecordsPath());
}

void FTotalledScoring::CommitRecords()
{
	ATotalledLevel* L = Level.Get();
	if (bCommitted || !bTallyBuilt || !L)
	{
		return;
	}
	bCommitted = true;
	TMap<FString, int32>& Map = BestByLevel.FindOrAdd(L->GetDef().Id);
	for (const TPair<FString, int32>& Rec : PendingRecords)
	{
		int32& Best = Map.FindOrAdd(Rec.Key);
		Best = FMath::Max(Best, Rec.Value);
		SeenBonuses.Add(Rec.Key);
	}
	if (PendingRecords.Num() > 0)
	{
		SaveRecords();
	}
}
