#include "Game/TotalledWreckToken.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledGround.h"
#include "Game/TotalledPickup.h"
#include "Engine/World.h"

void FWreckTokens::Clear()
{
	for (FToken& T : Tokens)
	{
		if (ATotalledPickup* A = T.Actor.Get())
		{
			A->Destroy();
		}
	}
	Tokens.Reset();
	NumTaken = 0;
}

void FWreckTokens::SetLevel(UWorld* InWorld, ATotalledLevel* InLevel)
{
	Clear();
	World = InWorld;
	if (!World || !InLevel)
	{
		return;
	}
	int32 Index = 0;
	for (const FLevelWreckToken& Def : InLevel->GetDef().WreckTokens)
	{
		ATotalledPickup* A = World->SpawnActor<ATotalledPickup>(ATotalledPickup::StaticClass(), FTransform::Identity);
		if (!A)
		{
			continue;
		}
		A->Init(EPickupKind::Wreck);
		const float Ground = InLevel->GetGround() ? InLevel->GetGround()->GetHeightAt(FVector2D(Def.Pos.X, Def.Pos.Y)) : 0.0f;
		A->BasePos = FVector(Def.Pos.X, Def.Pos.Y, Ground + Def.Pos.Z);
		A->Phase = Index * 2.1f;
		A->Animate(0.0);
		FToken T;
		T.Actor = A;
		T.Pos = A->BasePos;
		Tokens.Add(T);
		++Index;
	}
}

void FWreckTokens::Reset()
{
	NumTaken = 0;
	for (FToken& T : Tokens)
	{
		T.bTaken = false;
		if (ATotalledPickup* A = T.Actor.Get())
		{
			A->SetShown(true);
		}
	}
}

void FWreckTokens::TickVisuals(ETotalledPhase Phase)
{
	if (!World)
	{
		return;
	}
	const bool bShow = Phase == ETotalledPhase::Menu || Phase == ETotalledPhase::Intro || Phase == ETotalledPhase::Run || Phase == ETotalledPhase::Pileup;
	const double Now = World->GetRealTimeSeconds();
	for (FToken& T : Tokens)
	{
		ATotalledPickup* A = T.Actor.Get();
		if (!A)
		{
			continue;
		}
		const bool bVisible = bShow && !T.bTaken;
		if (A->IsHidden() == bVisible)
		{
			A->SetShown(bVisible);
		}
		if (bVisible)
		{
			A->Animate(Now);
		}
	}
}

int32 FWreckTokens::Scan(const FVector& From, const FVector& To, float Reach, TArray<FVector>& OutCollected)
{
	int32 Count = 0;
	for (FToken& T : Tokens)
	{
		if (T.bTaken)
		{
			continue;
		}
		if (FMath::PointDistToSegment(T.Pos, From, To) <= Reach)
		{
			T.bTaken = true;
			++NumTaken;
			++Count;
			OutCollected.Add(T.Pos);
			if (ATotalledPickup* A = T.Actor.Get())
			{
				A->SetShown(false);
			}
		}
	}
	return Count;
}

bool FWreckTokens::NearestUntaken(const FVector& From, FVector& Out) const
{
	double Best = TNumericLimits<double>::Max();
	bool bFound = false;
	for (const FToken& T : Tokens)
	{
		if (T.bTaken)
		{
			continue;
		}
		const double D = FVector::DistSquared(T.Pos, From);
		if (D < Best)
		{
			Best = D;
			Out = T.Pos;
			bFound = true;
		}
	}
	return bFound;
}
