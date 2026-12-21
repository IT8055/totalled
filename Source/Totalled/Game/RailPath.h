#pragma once

#include "CoreMinimal.h"

/** Traffic signal on a lane: vehicles stop at StopS unless the light is green. */
struct FLaneSignal
{
	bool bEnabled = false;
	float StopS = 0.0f;
	float Cycle = 30.0f;
	/** Green windows within one cycle, as start and end seconds. */
	TArray<FVector2f> Green;

	bool IsGreen(float Time) const
	{
		if (!bEnabled)
		{
			return true;
		}
		const float T = FMath::Fmod(FMath::Max(Time, 0.0f), FMath::Max(Cycle, 0.1f));
		for (const FVector2f& W : Green)
		{
			if (T >= W.X && T < W.Y)
			{
				return true;
			}
		}
		return false;
	}
};

/** A lane centre line: a polyline with arc-length lookup. World units (cm). */
struct FRailPath
{
	FName Id;
	TArray<FVector> Points;
	TArray<float> CumLen;
	float Length = 0.0f;
	float SpeedLimit = 1300.0f;
	FLaneSignal Signal;

	void Build()
	{
		CumLen.Reset();
		CumLen.Add(0.0f);
		Length = 0.0f;
		for (int32 i = 1; i < Points.Num(); ++i)
		{
			Length += (float)FVector::Dist(Points[i - 1], Points[i]);
			CumLen.Add(Length);
		}
	}

	/** Round corners by inserting arc points so vehicles do not snap their heading. */
	void Smooth(float Radius)
	{
		if (Points.Num() < 3)
		{
			return;
		}
		TArray<FVector> Out;
		Out.Add(Points[0]);
		for (int32 i = 1; i < Points.Num() - 1; ++i)
		{
			const FVector A = Points[i - 1];
			const FVector B = Points[i];
			const FVector C = Points[i + 1];
			const float LenIn = (float)FVector::Dist(A, B);
			const float LenOut = (float)FVector::Dist(B, C);
			const float R = FMath::Min3(Radius, LenIn * 0.45f, LenOut * 0.45f);
			const FVector P0 = B + (A - B).GetSafeNormal() * R;
			const FVector P1 = B + (C - B).GetSafeNormal() * R;
			const int32 Steps = 8;
			for (int32 s = 0; s <= Steps; ++s)
			{
				const float T = (float)s / (float)Steps;
				// Quadratic Bezier through the corner.
				Out.Add(FMath::Lerp(FMath::Lerp(P0, B, T), FMath::Lerp(B, P1, T), T));
			}
		}
		Out.Add(Points.Last());
		Points = MoveTemp(Out);
		Build();
	}

	FVector Eval(float S, FVector* OutTangent = nullptr) const
	{
		if (Points.Num() == 0)
		{
			return FVector::ZeroVector;
		}
		if (Points.Num() == 1)
		{
			if (OutTangent)
			{
				*OutTangent = FVector::ForwardVector;
			}
			return Points[0];
		}
		S = FMath::Clamp(S, 0.0f, Length);
		int32 Lo = 0;
		int32 Hi = CumLen.Num() - 1;
		while (Hi - Lo > 1)
		{
			const int32 Mid = (Lo + Hi) / 2;
			if (CumLen[Mid] <= S)
			{
				Lo = Mid;
			}
			else
			{
				Hi = Mid;
			}
		}
		const float SegLen = CumLen[Hi] - CumLen[Lo];
		const float T = SegLen > KINDA_SMALL_NUMBER ? (S - CumLen[Lo]) / SegLen : 0.0f;
		if (OutTangent)
		{
			*OutTangent = (Points[Hi] - Points[Lo]).GetSafeNormal();
		}
		return FMath::Lerp(Points[Lo], Points[Hi], T);
	}
};
