// The scoring bonus layer of the HUD: corner chips, edge toasts, tally line colours and the results checklist.
// Included from STotalledHud.cpp inside its anonymous namespace, after FPainter and the helpers it uses.
// Nothing here is ever drawn over the middle of the screen during the run or the pile-up.

FLinearColor BonusColour(EBonusStyle Style)
{
	switch (Style)
	{
	case EBonusStyle::Crash: return Orange();
	case EBonusStyle::Gold: return Yellow();
	case EBonusStyle::Lost: return Rgb(255, 120, 132);
	default: return Cyan();
	}
}

FLinearColor BonusPill(EBonusStyle Style, float Alpha)
{
	switch (Style)
	{
	case EBonusStyle::Crash: return Rgb(112, 50, 14, 0.82f * Alpha);
	case EBonusStyle::Gold: return Rgb(104, 78, 10, 0.86f * Alpha);
	case EBonusStyle::Lost: return Rgb(92, 22, 42, 0.82f * Alpha);
	default: return Rgb(56, 34, 140, 0.78f * Alpha);
	}
}

/** One compact toast on a screen edge: a pill with a label and an amount. */
void DrawBonusToast(FPainter& P, const FHudToast& T, float Y)
{
	const float Slide = 1.0f - EaseOutCubic(T.Age / 0.22f);
	const float Alpha = Sat(T.Age / 0.08f) * (1.0f - Sat((T.Age - (T.Life - 0.45f)) / 0.45f));
	if (Alpha <= 0.0f)
	{
		return;
	}
	const float LabelSize = 21.0f;
	const float AmountSize = 24.0f;
	const float Pad = 16.0f;
	const float Gap = 12.0f;
	const float AmountW = T.Amount.IsEmpty() ? 0.0f : P.TextWidth(T.Amount, AmountSize);
	const float LabelW = P.TextWidth(T.Label, LabelSize, false);
	const float W = FMath::Min(Pad * 2.0f + LabelW + (AmountW > 0.0f ? Gap + AmountW : 0.0f), 440.0f);
	const float H = 38.0f;
	const bool bRight = T.Side == 1;
	const float Edge = 20.0f;
	const float X = bRight ? P.W - Edge - W + Slide * (W + 40.0f) : Edge - Slide * (W + 40.0f);

	P.PillRect(FVector2f(X - 3.0f, Y - 3.0f), FVector2f(W + 6.0f, H + 6.0f), Ink(0.8f * Alpha));
	P.PillRect(FVector2f(X, Y), FVector2f(W, H), BonusPill(T.Style, Alpha));
	P.PillRect(FVector2f(X + 6.0f, Y + 6.0f), FVector2f(5.0f, H - 12.0f), Fade(BonusColour(T.Style), Alpha));
	const float LabelMax = W - Pad * 2.0f - (AmountW > 0.0f ? Gap + AmountW : 0.0f);
	P.Body(T.Label, FVector2f(X + Pad + 6.0f, Y + H * 0.5f), LabelSize, Fade(Cream(), Alpha), 0.0f, LabelMax - 6.0f);
	if (AmountW > 0.0f)
	{
		P.Display(T.Amount, FVector2f(X + W - Pad, Y + H * 0.5f), AmountSize, Fade(BonusColour(T.Style), Alpha), 1.0f);
	}
}

/** Risk bank, near miss chain and wrong side chips (top left), then the toast columns at both edges. */
void DrawBonusLive(FPainter& P, const FTotalledHudState& St, bool bPileup)
{
	const FHudBonusState& B = St.Bonus;
	const float Blink = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 12.0f);
	const float X = 24.0f;
	float Y = bPileup ? 150.0f : 26.0f;

	if (B.bShowRisk)
	{
		const FString Amount = Money(B.RiskBank);
		const bool bSafe = B.RiskState == 2;
		const FString Status = bSafe ? FString(TEXT("SAFE")) : FString::Printf(TEXT("%d/%d CARS"), FMath::Min(B.RiskHave, B.RiskNeed), B.RiskNeed);
		const float LabelW = P.TextWidth(TEXT("RISK BANK"), 17.0f, false);
		const float AmountW = P.TextWidth(Amount, 28.0f);
		const float StatusW = P.TextWidth(Status, 17.0f, false);
		const float W = 20.0f + LabelW + 12.0f + AmountW + 14.0f + StatusW + 20.0f;
		P.PillRect(FVector2f(X, Y), FVector2f(W, 46.0f), Ink(0.55f));
		P.Body(TEXT("RISK BANK"), FVector2f(X + 20.0f, Y + 23.0f), 17.0f, Cream(), 0.0f);
		P.Display(Amount, FVector2f(X + 32.0f + LabelW, Y + 24.0f), 28.0f, Cyan(), 0.0f);
		P.Body(Status, FVector2f(X + W - 20.0f, Y + 23.0f), 17.0f, bSafe ? Green() : FMath::Lerp(Orange(), Yellow(), Blink), 1.0f);
		Y += 54.0f;
	}
	if (bPileup && B.WreckTotal > 0)
	{
		// Wreck tokens: how many this level has and how many the wreck has collected.
		const FString Count = FString::Printf(TEXT("%d/%d"), B.WreckHave, B.WreckTotal);
		const bool bAll = B.WreckHave >= B.WreckTotal;
		const float LabelW = P.TextWidth(TEXT("WRECK TOKENS"), 22.0f, false);
		const float CountW = P.TextWidth(Count, 34.0f);
		const float W = 22.0f + LabelW + 14.0f + CountW + 22.0f;
		P.PillRect(FVector2f(X - 3.0f, Y - 3.0f), FVector2f(W + 6.0f, 58.0f), Ink(0.8f));
		P.PillRect(FVector2f(X, Y), FVector2f(W, 52.0f), Rgb(14, 92, 52, 0.88f));
		P.Body(TEXT("WRECK TOKENS"), FVector2f(X + 22.0f, Y + 26.0f), 22.0f, Cream(), 0.0f);
		P.Display(Count, FVector2f(X + W - 22.0f, Y + 27.0f), 34.0f, bAll ? Green() : Yellow(), 1.0f);
		Y += 62.0f;
	}
	if (B.NearChain >= 1 && B.NearChainLeft > 0.0f)
	{
		const FString Text = FString::Printf(TEXT("NEAR MISS CHAIN x%d"), B.NearChain);
		const float W = P.TextWidth(Text, 19.0f, false) + 40.0f;
		P.PillRect(FVector2f(X, Y), FVector2f(W, 34.0f), Ink(0.5f));
		P.Body(Text, FVector2f(X + 20.0f, Y + 16.0f), 19.0f, Cyan(), 0.0f);
		P.Rect(FVector2f(X + 18.0f, Y + 28.0f), FVector2f((W - 36.0f) * B.NearChainLeft, 3.0f), Cyan(0.9f));
		Y += 42.0f;
	}
	if (B.bWrongSide)
	{
		const FString Text = FString::Printf(TEXT("WRONG SIDE %.1fS"), B.WrongSideSeconds);
		const float W = P.TextWidth(Text, 19.0f, false) + 40.0f;
		P.PillRect(FVector2f(X, Y), FVector2f(W, 34.0f), Ink(0.5f));
		P.Body(Text, FVector2f(X + 20.0f, Y + 17.0f), 19.0f, FMath::Lerp(Orange(), Yellow(), Blink), 0.0f);
		Y += 42.0f;
	}

	float LeftY = Y + 10.0f;
	float RightY = bPileup ? 236.0f : 190.0f;
	for (const FHudToast& T : B.Toasts)
	{
		float& Slot = T.Side == 1 ? RightY : LeftY;
		DrawBonusToast(P, T, Slot);
		Slot += 46.0f;
	}
}

// ---------------------------------------------------------------- tally lines

FLinearColor BonusLineColour(const FHudTallyLine& Line)
{
	return Line.Style == EBonusStyle::None ? Cyan() : BonusColour(Line.Style);
}

FLinearColor BonusLinePill(const FHudTallyLine& Line, float Alpha)
{
	return Line.Style == EBonusStyle::None ? Fade(Purple(), 0.7f * Alpha) : BonusPill(Line.Style, Alpha);
}

/** A small tilted "NEW!" sticker on a tally line that is the first of its kind ever earned. */
void DrawNewSticker(FPainter& P, const FVector2f& Pos, float Alpha)
{
	P.PillRect(Pos, FVector2f(62.0f, 24.0f), Fade(Pink(), Alpha), 1.0f, 6.0f);
	P.Display(TEXT("NEW!"), Pos + FVector2f(31.0f, 12.0f), 18.0f, Fade(FLinearColor::White, Alpha), 0.5f);
}

// ---------------------------------------------------------------- results

void DrawBonusResults(FPainter& P, const FTotalledHudState& St)
{
	const FHudBonusState& B = St.Bonus;
	const float T = St.PhaseTime;
	const bool bRolling = St.DisplayScore < St.FinalScore;

	// Skill shot checklist, left.
	if (B.Skill.Num() > 0)
	{
		const float Appear = FMath::Max(0.0f, Pop(T - 0.35f, 0.4f));
		const int32 Rows = FMath::Min(B.Skill.Num(), 6);
		const float RowH = 56.0f;
		const FVector2f Pos(50.0f, 440.0f);
		const FVector2f Size(600.0f, 78.0f + Rows * RowH);
		FGroupScope Scope(P, Pos + Size * 0.5f, Appear);
		P.Panel(Pos, Size, Navy(0.92f), Yellow());
		P.Display(TEXT("SKILL SHOTS"), Pos + FVector2f(Size.X * 0.5f, 34.0f), 30.0f, Yellow());
		for (int32 i = 0; i < Rows; ++i)
		{
			const FHudSkillShot& S = B.Skill[i];
			const float Y = Pos.Y + 66.0f + i * RowH + RowH * 0.5f;
			const FVector2f Tick(Pos.X + 40.0f, Y);
			P.Disc(Tick, 15.0f, Ink());
			P.Disc(Tick, 12.0f, S.bDone ? Green() : Rgb(70, 58, 130));
			if (S.bDone)
			{
				P.Plain(TEXT("OK"), Tick, 15.0f, Ink());
			}
			P.Body(S.Label, FVector2f(Pos.X + 66.0f, Y - 10.0f), 23.0f, S.bDone ? FLinearColor::White : Cream(0.85f), 0.0f, 300.0f);
			P.Body(S.Detail, FVector2f(Pos.X + 66.0f, Y + 14.0f), 16.0f, S.bDone ? Green() : Rgb(180, 170, 230), 0.0f, 320.0f);
			P.Display(Money(S.Value, S.bDone), FVector2f(Pos.X + Size.X - 26.0f, Y), 24.0f, S.bDone ? Yellow() : Rgb(150, 140, 200), 1.0f, 170.0f);
		}
	}

	// What was earned this run and where it beat the best, right.
	if (B.Records.Num() > 0 && !bRolling)
	{
		const float Appear = FMath::Max(0.0f, Pop(T - 0.35f, 0.4f));
		const int32 Rows = FMath::Min(B.Records.Num(), 8);
		const float RowH = 44.0f;
		const FVector2f Size(600.0f, 70.0f + Rows * RowH);
		const FVector2f Pos(P.W - 50.0f - Size.X, 440.0f);
		FGroupScope Scope(P, Pos + Size * 0.5f, Appear);
		P.Panel(Pos, Size, Navy(0.92f), Cyan());
		P.Display(TEXT("BONUS HAUL"), Pos + FVector2f(Size.X * 0.5f, 34.0f), 30.0f, Cyan());
		for (int32 i = 0; i < Rows; ++i)
		{
			const FHudBonusRecord& R = B.Records[i];
			const float Y = Pos.Y + 66.0f + i * RowH + RowH * 0.5f;
			// The label starts at +26 and the RECORD / NEW tag at +266, so it has to end before that.
			P.Body(R.Label, FVector2f(Pos.X + 26.0f, Y), 21.0f, Cream(), 0.0f, 230.0f);
			if (R.bFirst)
			{
				DrawNewSticker(P, FVector2f(Pos.X + 276.0f, Y - 12.0f), 1.0f);
			}
			else if (R.bRecord)
			{
				P.PillRect(FVector2f(Pos.X + 266.0f, Y - 12.0f), FVector2f(86.0f, 24.0f), Green());
				P.Display(TEXT("RECORD"), FVector2f(Pos.X + 309.0f, Y), 17.0f, FLinearColor::White, 0.5f);
			}
			P.Display(Money(R.Amount, true), FVector2f(Pos.X + Size.X - 26.0f, Y), 22.0f, Yellow(), 1.0f, 150.0f);
		}
	}

	if (!B.TryNext.IsEmpty() && !bRolling)
	{
		P.Body(B.TryNext, FVector2f(P.W * 0.5f, 918.0f), 26.0f, Fade(Yellow(), Sat(T - 1.4f)), 0.5f, 600.0f);
	}
}
