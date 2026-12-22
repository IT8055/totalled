// The high score layer of the HUD: typing initials on the results screen, and the tables.
// Included from STotalledHud.cpp inside its anonymous namespace, after FPainter and the helpers it uses.
// State comes from FHudHighScores (Game/TotalledHighScoreHud.h).

FString RankLabel(int32 Rank)
{
	const int32 Last = Rank % 10;
	const bool bTeen = Rank % 100 >= 11 && Rank % 100 <= 13;
	return FString::Printf(TEXT("%d%s"), Rank, bTeen ? TEXT("TH") : Last == 1 ? TEXT("ST") : Last == 2 ? TEXT("ND") : Last == 3 ? TEXT("RD") : TEXT("TH"));
}

/** Light on dark text of a table or entry screen: outlined display type. */
FTextStyle ScoreTextStyle(bool bDisplay, float Align, float MaxWidth)
{
	FTextStyle Style;
	Style.bDisplay = bDisplay;
	Style.Align = Align;
	Style.MaxWidth = MaxWidth;
	return Style;
}

/** Dark text on a light chip: no outline and no shadow, or the letters fill in. */
FTextStyle ScoreDarkStyle(bool bDisplay, float Align, float MaxWidth)
{
	FTextStyle Style = ScoreTextStyle(bDisplay, Align, MaxWidth);
	Style.bOutline = false;
	Style.bShadow = false;
	return Style;
}

/** A chunky chevron made of two bars. Angle 0 points up, 90 right, 180 down, 270 left. */
void DrawChevron(FPainter& P, const FVector2f& Centre, float Size, float Angle, const FLinearColor& Colour)
{
	const float Bar = Size;
	const float Thick = Size * 0.3f;
	const float Rad = FMath::DegreesToRadians(Angle);
	const float C = FMath::Cos(Rad);
	const float S = FMath::Sin(Rad);
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const FVector2f Local(Side * Bar * 0.3f, Bar * 0.1f);
		const FVector2f Offset(Local.X * C - Local.Y * S, Local.X * S + Local.Y * C);
		const FVector2f BarCentre = Centre + Offset;
		P.Rect(BarCentre - FVector2f(Bar * 0.5f, Thick * 0.5f) - FVector2f(3.0f, 3.0f), FVector2f(Bar, Thick) + FVector2f(6.0f, 6.0f), Ink(Colour.A), 1.0f, Angle + Side * 40.0f);
	}
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const FVector2f Local(Side * Bar * 0.3f, Bar * 0.1f);
		const FVector2f Offset(Local.X * C - Local.Y * S, Local.X * S + Local.Y * C);
		const FVector2f BarCentre = Centre + Offset;
		P.Rect(BarCentre - FVector2f(Bar * 0.5f, Thick * 0.5f), FVector2f(Bar, Thick), Colour, 1.0f, Angle + Side * 40.0f);
	}
}

/** The medal marker of a table row: a medal coloured disc with its first letter, or a small grey dot for no medal. */
void DrawRowMedal(FPainter& P, const FVector2f& Centre, const FString& Medal, const FLinearColor& Dark)
{
	if (Medal.IsEmpty())
	{
		P.Disc(Centre, 8.0f, Rgb(110, 100, 160));
		return;
	}
	P.Disc(Centre, 24.0f, Dark);
	P.Disc(Centre, 21.0f, MedalColour(Medal));
	P.Plain(Medal.Left(1), Centre, 26.0f, Ink());
}

void DrawScoreBackdrop(FPainter& P, float Age)
{
	// Almost opaque: it has to hide the results panels and the menu behind it.
	const float A = Sat(Age * 5.0f);
	P.Gradient(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(A), Rgb(30, 16, 78, A), true);
}

/** The table itself. Used after an entry (the new row lit) and from the main menu. */
void DrawScoreTable(FPainter& P, const FHudHighScores& H)
{
	const float T = H.Age;
	DrawScoreBackdrop(P, T);

	{
		FTextStyle Style = ScoreTextStyle(true, 0.5f, P.W - 200.0f);
		Style.K = FMath::Max(0.0f, Pop(T, 0.4f));
		P.Text(TEXT("HIGH SCORES"), FVector2f(P.W * 0.5f, 84.0f), 100.0f, Yellow(), Style);
	}
	{
		const float NameW = FMath::Min(P.TextWidth(H.LevelName, 54.0f), 700.0f);
		P.Display(H.LevelName, FVector2f(P.W * 0.5f, 176.0f), 54.0f, Cyan(), 0.5f, 700.0f);
		if (H.bCanChangeLevel)
		{
			const float Nudge = FMath::Sin(static_cast<float>(P.Now) * 6.0f) * 5.0f;
			DrawChevron(P, FVector2f(P.W * 0.5f - NameW * 0.5f - 64.0f + Nudge, 176.0f), 34.0f, 270.0f, Yellow());
			DrawChevron(P, FVector2f(P.W * 0.5f + NameW * 0.5f + 64.0f - Nudge, 176.0f), 34.0f, 90.0f, Yellow());
		}
	}

	const float PanelW = 1500.0f;
	const float PanelX = (P.W - PanelW) * 0.5f;
	const float PanelY = 222.0f;
	const float RowH = 62.0f;
	const float RowsY = PanelY + 44.0f;
	const float PanelH = 44.0f + RowH * 10.0f + 18.0f;
	P.Panel(FVector2f(PanelX, PanelY), FVector2f(PanelW, PanelH), Navy(0.97f), Cyan());

	const FLinearColor Lilac = Rgb(190, 180, 240);
	P.Body(TEXT("RANK"), FVector2f(PanelX + 95.0f, PanelY + 30.0f), 24.0f, Lilac);
	P.Body(TEXT("NAME"), FVector2f(PanelX + 205.0f, PanelY + 30.0f), 24.0f, Lilac, 0.0f);
	P.Body(TEXT("SCORE"), FVector2f(PanelX + 860.0f, PanelY + 30.0f), 24.0f, Lilac, 1.0f);
	P.Body(TEXT("VEHICLE"), FVector2f(PanelX + 920.0f, PanelY + 30.0f), 24.0f, Lilac, 0.0f);
	P.Body(TEXT("MEDAL"), FVector2f(PanelX + 1395.0f, PanelY + 30.0f), 24.0f, Lilac);

	for (int32 Index = 0; Index < H.Rows.Num() && Index < 10; ++Index)
	{
		const FHudScoreRow& Row = H.Rows[Index];
		const float Y = RowsY + Index * RowH + RowH * 0.5f;
		const FVector2f RowCentre(PanelX + PanelW * 0.5f, Y);
		const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 7.0f);
		const float Enter = FMath::Max(0.0f, Pop(T - 0.15f - Index * 0.05f, 0.3f));
		const float K = Row.bMine ? Enter * (1.0f + 0.02f * Pulse) : Enter;
		FGroupScope Scope(P, RowCentre, K);

		const float RowX = PanelX + 22.0f;
		const FVector2f RowPos(RowX, Y - (RowH - 6.0f) * 0.5f);
		const FVector2f RowSize(PanelW - 44.0f, RowH - 6.0f);
		if (Row.bMine)
		{
			P.RoundRect(RowPos - FVector2f(8.0f, 8.0f), RowSize + FVector2f(16.0f, 16.0f), Yellow(0.35f + 0.4f * Pulse));
			P.RoundRect(RowPos, RowSize, FMath::Lerp(Yellow(), Cream(), Pulse * 0.6f));
		}
		else
		{
			P.RoundRect(RowPos, RowSize, Index % 2 == 0 ? Rgb(42, 30, 108) : Rgb(34, 24, 92));
		}

		const FString RankText = RankLabel(Index + 1);
		const FLinearColor RankColour = Index == 0 ? MedalColour(TEXT("GOLD")) : Index == 1 ? MedalColour(TEXT("SILVER")) : Index == 2 ? MedalColour(TEXT("BRONZE")) : FLinearColor::White;
		if (Row.bMine)
		{
			const FLinearColor Dark = Ink();
			P.Text(RankText, FVector2f(PanelX + 95.0f, Y), 38.0f, Dark, ScoreDarkStyle(true, 0.5f, 0.0f));
			P.Text(Row.Initials, FVector2f(PanelX + 205.0f, Y), 46.0f, Dark, ScoreDarkStyle(true, 0.0f, 0.0f));
			P.Text(Money(Row.Score), FVector2f(PanelX + 860.0f, Y), 42.0f, Dark, ScoreDarkStyle(true, 1.0f, 560.0f));
			P.Text(Row.Vehicle.IsEmpty() ? FString(TEXT("-")) : Row.Vehicle, FVector2f(PanelX + 920.0f, Y), 30.0f, Dark, ScoreDarkStyle(false, 0.0f, 330.0f));
			DrawRowMedal(P, FVector2f(PanelX + 1320.0f, Y), Row.Medal, Ink());
			if (!Row.Medal.IsEmpty())
			{
				P.Text(Row.Medal, FVector2f(PanelX + 1354.0f, Y), 24.0f, Dark, ScoreDarkStyle(false, 0.0f, 118.0f));
			}
		}
		else
		{
			P.Display(RankText, FVector2f(PanelX + 95.0f, Y), 38.0f, RankColour);
			P.Display(Row.Initials, FVector2f(PanelX + 205.0f, Y), 46.0f, Index < 3 ? Yellow() : Cream(), 0.0f);
			P.Display(Money(Row.Score), FVector2f(PanelX + 860.0f, Y), 42.0f, FLinearColor::White, 1.0f, 560.0f);
			P.Body(Row.Vehicle.IsEmpty() ? FString(TEXT("-")) : Row.Vehicle, FVector2f(PanelX + 920.0f, Y), 30.0f, Cream(), 0.0f, 330.0f);
			DrawRowMedal(P, FVector2f(PanelX + 1320.0f, Y), Row.Medal, Ink());
			if (!Row.Medal.IsEmpty())
			{
				P.Body(Row.Medal, FVector2f(PanelX + 1354.0f, Y), 24.0f, MedalColour(Row.Medal), 0.0f, 118.0f);
			}
		}

		if (Row.bMine)
		{
			// A tag outside the table so nothing inside it is covered.
			const FVector2f TagPos(PanelX - 150.0f, Y - 24.0f);
			P.PillRect(TagPos - FVector2f(4.0f, 4.0f), FVector2f(128.0f, 56.0f), Ink());
			P.PillRect(TagPos, FVector2f(120.0f, 48.0f), Pink());
			P.Text(TEXT("NEW"), TagPos + FVector2f(60.0f, 24.0f), 32.0f, FLinearColor::White, ScoreTextStyle(true, 0.5f, 100.0f));
		}
	}
}

/** Typing initials. */
void DrawScoreEntry(FPainter& P, const FHudHighScores& H)
{
	const float T = H.Age;
	DrawScoreBackdrop(P, T);

	const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 6.0f);
	{
		FTextStyle Style = ScoreTextStyle(true, 0.5f, 1500.0f);
		Style.K = FMath::Max(0.0f, Pop(T, 0.45f)) * (1.0f + 0.03f * Pulse);
		Style.Angle = FMath::Sin(static_cast<float>(P.Now) * 3.0f) * 1.5f;
		P.Text(TEXT("NEW HIGH SCORE"), FVector2f(P.W * 0.5f, 98.0f), 104.0f, FMath::Lerp(Yellow(), Pink(), Pulse), Style);
	}
	{
		FTextStyle Style = ScoreTextStyle(true, 0.5f, 900.0f);
		Style.K = FMath::Max(0.0f, Pop(T - 0.15f, 0.4f));
		P.Text(H.RankText + TEXT(" PLACE"), FVector2f(P.W * 0.5f, 208.0f), 72.0f, Cyan(), Style);
	}
	{
		FTextStyle Style = ScoreTextStyle(true, 0.5f, P.W - 300.0f);
		Style.K = FMath::Max(0.0f, Pop(T - 0.3f, 0.4f));
		P.Text(Money(H.Score), FVector2f(P.W * 0.5f, 322.0f), 108.0f, Yellow(), Style);
	}
	if (!H.Medal.IsEmpty())
	{
		P.Body(H.Medal + TEXT(" MEDAL ON ") + H.LevelName, FVector2f(P.W * 0.5f, 418.0f), 34.0f, MedalColour(H.Medal), 0.5f, 1200.0f);
	}
	else
	{
		P.Body(H.LevelName, FVector2f(P.W * 0.5f, 418.0f), 34.0f, Cream(), 0.5f, 1200.0f);
	}
	P.Body(TEXT("ENTER YOUR INITIALS"), FVector2f(P.W * 0.5f, 484.0f), 40.0f, Cream());

	const float SlotW = 214.0f;
	const float SlotH = 220.0f;
	const float SlotGap = 44.0f;
	const float SlotsX = (P.W - (3.0f * SlotW + 2.0f * SlotGap)) * 0.5f;
	const float SlotsY = 590.0f;
	const float Shake = FMath::Sin(H.DenyAge * 70.0f) * 12.0f * Decay(H.DenyAge, 0.4f);
	FVector2f ActiveCentre(-1.0f, -1.0f);
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		const bool bActive = Slot == H.Slot && !H.bAutoTyping;
		const bool bTyping = H.bAutoTyping && Slot == H.Slot;
		const FVector2f Pos(SlotsX + Slot * (SlotW + SlotGap) + Shake, SlotsY);
		const FVector2f Centre = Pos + FVector2f(SlotW, SlotH) * 0.5f;
		const float Enter = FMath::Max(0.0f, Pop(T - 0.4f - Slot * 0.08f, 0.35f));
		FGroupScope Scope(P, Centre, Enter);

		if (bActive || bTyping)
		{
			P.RoundRect(Pos - FVector2f(14.0f, 14.0f), FVector2f(SlotW, SlotH) + FVector2f(28.0f, 28.0f), Yellow(0.3f + 0.4f * Pulse));
		}
		P.Panel(Pos, FVector2f(SlotW, SlotH), Navy(), (bActive || bTyping) ? Yellow() : Rgb(80, 150, 200));

		const TCHAR Letter = Slot < H.Letters.Len() ? H.Letters[Slot] : TEXT(' ');
		const bool bJustChanged = Slot == H.Slot && H.ChangeAge < 0.25f;
		const float Pop01 = bJustChanged ? EaseOutBack(H.ChangeAge / 0.22f) : 1.0f;
		if (Letter == TEXT(' '))
		{
			const float BarA = (bActive || bTyping) ? 0.5f + 0.5f * Pulse : 0.6f;
			P.Rect(Centre + FVector2f(-48.0f, 52.0f), FVector2f(96.0f, 12.0f), Fade((bActive || bTyping) ? Yellow() : Cyan(), BarA));
		}
		else
		{
			// Sized to sit inside the box: the display face is wide, and a W at full size would spill into its neighbours.
			FTextStyle Style = ScoreTextStyle(true, 0.5f, SlotW - 56.0f);
			Style.K = Pop01;
			P.Text(FString(1, &Letter), Centre + FVector2f(0.0f, 6.0f), 104.0f, (bActive || bTyping) ? Yellow() : FLinearColor::White, Style);
		}
		if (bActive)
		{
			ActiveCentre = Centre;
		}
	}
	if (ActiveCentre.X > 0.0f && T > 0.8f)
	{
		// Outside the pop-in group: a group overrides the rotation of everything drawn inside it.
		const float Bob = FMath::Sin(static_cast<float>(P.Now) * 9.0f) * 4.0f;
		DrawChevron(P, ActiveCentre + FVector2f(0.0f, -SlotH * 0.5f - 36.0f - Bob), 42.0f, 0.0f, Yellow());
		DrawChevron(P, ActiveCentre + FVector2f(0.0f, SlotH * 0.5f + 36.0f + Bob), 42.0f, 180.0f, Yellow());
	}

	if (H.DenyAge < 1.5f)
	{
		P.Body(TEXT("ENTER AT LEAST ONE LETTER"), FVector2f(P.W * 0.5f, 860.0f), 34.0f, Red(Decay(H.DenyAge, 1.5f) * 2.0f > 1.0f ? 1.0f : Decay(H.DenyAge, 1.5f) * 2.0f));
	}

	if (!H.bAutoTyping)
	{
		TArray<FPromptItem> Items;
		if (P.bGamepad)
		{
			Items.Add({TEXT("UP / DOWN"), TEXT("LETTER")});
			Items.Add({TEXT("LEFT / RIGHT"), TEXT("SLOT")});
			Items.Add({TEXT("A"), H.bLastSlot ? TEXT("CONFIRM") : TEXT("NEXT")});
			Items.Add({TEXT("B"), TEXT("BACK")});
		}
		else
		{
			Items.Add({TEXT("A - Z"), TEXT("TYPE")});
			Items.Add({TEXT("BKSP"), TEXT("DELETE")});
			Items.Add({TEXT("ARROWS"), TEXT("MOVE")});
			Items.Add({TEXT("ENTER"), TEXT("CONFIRM")});
		}
		P.Prompts(FVector2f(P.W * 0.5f, 975.0f), Items, Sat(T * 2.0f));
	}
}

/** The tables as the main menu shows them: the whole screen, change level with left and right. */
void DrawScoreBrowse(FPainter& P, const FHudHighScores& H)
{
	DrawScoreTable(P, H);
	TArray<FPromptItem> Items;
	if (P.bGamepad)
	{
		Items.Add({TEXT("D-PAD"), TEXT("LEVEL")});
		Items.Add({TEXT("B"), TEXT("BACK")});
	}
	else
	{
		Items.Add({TEXT("A / D"), TEXT("LEVEL")});
		Items.Add({TEXT("ESC"), TEXT("BACK")});
	}
	P.Prompts(FVector2f(P.W * 0.5f, 985.0f), Items, Sat(H.Age * 2.0f));
}

/** After an entry: the table, and how to carry on. */
void DrawScoreAfterEntry(FPainter& P, const FHudHighScores& H)
{
	DrawScoreTable(P, H);
	if (H.Age > 0.8f)
	{
		TArray<FPromptItem> Items;
		Items.Add({P.bGamepad ? TEXT("A") : TEXT("ENTER"), TEXT("CONTINUE")});
		const float Pulse = 1.0f + 0.025f * FMath::Sin(static_cast<float>(P.Now) * 5.0f);
		FGroupScope Scope(P, FVector2f(P.W * 0.5f, 985.0f), Pulse);
		P.Prompts(FVector2f(P.W * 0.5f, 985.0f), Items, Sat((H.Age - 0.8f) * 3.0f));
	}
}

void DrawHighScores(FPainter& P, const FTotalledHudState& St)
{
	const FHudHighScores& H = St.HighScores;
	switch (H.Mode)
	{
	case EHudScoresMode::Entry: DrawScoreEntry(P, H); break;
	case EHudScoresMode::Table: DrawScoreAfterEntry(P, H); break;
	case EHudScoresMode::Browse: DrawScoreBrowse(P, H); break;
	default: break;
	}
}
