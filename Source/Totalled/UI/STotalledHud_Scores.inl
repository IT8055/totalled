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

	// Which board: a chip with its name, and for the session when it began.
	{
		const FString Board = H.bSession ? FString(TEXT("SESSION")) : FString(TEXT("ALL TIME"));
		const FString Sub = (H.bSession && !H.SessionStarted.IsEmpty()) ? FString(TEXT("STARTED ")) + H.SessionStarted : FString();
		const float ChipW = P.TextWidth(Board, 34.0f, false) + 56.0f;
		const float SubW = Sub.IsEmpty() ? 0.0f : FMath::Min(P.TextWidth(Sub, 32.0f, false), 760.0f);
		const float Total = ChipW + (Sub.IsEmpty() ? 0.0f : 24.0f + SubW);
		const float Left = P.W * 0.5f - Total * 0.5f;
		const float Alpha = Sat(T * 5.0f);
		const FVector2f ChipPos(Left, 240.0f - 24.0f);
		P.PillRect(ChipPos - FVector2f(3.0f, 3.0f), FVector2f(ChipW + 6.0f, 54.0f), Ink(Alpha));
		P.PillRect(ChipPos, FVector2f(ChipW, 48.0f), (H.bSession ? Yellow() : Cyan()) * FLinearColor(1, 1, 1, Alpha));
		P.Plain(Board, ChipPos + FVector2f(ChipW * 0.5f, 24.0f), 34.0f, Ink(Alpha));
		if (!Sub.IsEmpty())
		{
			P.Body(Sub, FVector2f(Left + ChipW + 24.0f, 240.0f), 32.0f, Cream(Alpha), 0.0f, 760.0f);
		}
	}

	const float PanelW = 1700.0f;
	const float PanelX = (P.W - PanelW) * 0.5f;
	const float PanelY = 282.0f;
	const float RowH = 58.0f;
	const float RowsY = PanelY + 52.0f;
	const float PanelH = 52.0f + RowH * 10.0f + 16.0f;
	P.Panel(FVector2f(PanelX, PanelY), FVector2f(PanelW, PanelH), Navy(0.97f), Cyan());

	// Columns, from the left: rank, name, score (right aligned), vehicle, date (time on the session board), medal.
	const float ColRank = PanelX + 95.0f;
	const float ColName = PanelX + 205.0f;
	const float ColScore = PanelX + 840.0f;
	const float ColVehicle = PanelX + 895.0f;
	const float ColWhen = PanelX + 1248.0f;
	const float ColMedalDisc = PanelX + 1528.0f;
	const float ColMedalText = PanelX + 1560.0f;
	const FLinearColor Lilac = Rgb(190, 180, 240);
	P.Body(TEXT("RANK"), FVector2f(ColRank, PanelY + 28.0f), 24.0f, Lilac);
	P.Body(TEXT("NAME"), FVector2f(ColName, PanelY + 28.0f), 24.0f, Lilac, 0.0f);
	P.Body(TEXT("SCORE"), FVector2f(ColScore, PanelY + 28.0f), 24.0f, Lilac, 1.0f);
	P.Body(TEXT("VEHICLE"), FVector2f(ColVehicle, PanelY + 28.0f), 24.0f, Lilac, 0.0f);
	P.Body(H.bSession ? TEXT("TIME") : TEXT("DATE"), FVector2f(ColWhen, PanelY + 28.0f), 24.0f, Lilac, 0.0f);
	P.Body(TEXT("MEDAL"), FVector2f(PanelX + 1603.0f, PanelY + 28.0f), 24.0f, Lilac);

	for (int32 Index = 0; Index < 10; ++Index)
	{
		const bool bBlank = !H.Rows.IsValidIndex(Index);
		const FHudScoreRow Row = bBlank ? FHudScoreRow() : H.Rows[Index];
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
		if (bBlank)
		{
			// An empty place keeps its number so the board never looks broken.
			P.Display(RankText, FVector2f(ColRank, Y), 38.0f, Fade(RankColour, 0.45f));
			continue;
		}
		if (Row.bMine)
		{
			const FLinearColor Dark = Ink();
			P.Text(RankText, FVector2f(ColRank, Y), 38.0f, Dark, ScoreDarkStyle(true, 0.5f, 0.0f));
			P.Text(Row.Initials, FVector2f(ColName, Y), 46.0f, Dark, ScoreDarkStyle(true, 0.0f, 0.0f));
			P.Text(Money(Row.Score), FVector2f(ColScore, Y), 42.0f, Dark, ScoreDarkStyle(true, 1.0f, 440.0f));
			P.Text(Row.Vehicle.IsEmpty() ? FString(TEXT("-")) : Row.Vehicle, FVector2f(ColVehicle, Y), 30.0f, Dark, ScoreDarkStyle(false, 0.0f, 330.0f));
			if (!Row.When.IsEmpty())
			{
				P.Text(Row.When, FVector2f(ColWhen, Y), 30.0f, Dark, ScoreDarkStyle(false, 0.0f, 224.0f));
			}
			DrawRowMedal(P, FVector2f(ColMedalDisc, Y), Row.Medal, Ink());
			if (!Row.Medal.IsEmpty())
			{
				P.Text(Row.Medal, FVector2f(ColMedalText, Y), 24.0f, Dark, ScoreDarkStyle(false, 0.0f, 118.0f));
			}
		}
		else
		{
			P.Display(RankText, FVector2f(ColRank, Y), 38.0f, RankColour);
			P.Display(Row.Initials, FVector2f(ColName, Y), 46.0f, Index < 3 ? Yellow() : Cream(), 0.0f);
			P.Display(Money(Row.Score), FVector2f(ColScore, Y), 42.0f, FLinearColor::White, 1.0f, 440.0f);
			P.Body(Row.Vehicle.IsEmpty() ? FString(TEXT("-")) : Row.Vehicle, FVector2f(ColVehicle, Y), 30.0f, Cream(), 0.0f, 330.0f);
			if (!Row.When.IsEmpty())
			{
				P.Body(Row.When, FVector2f(ColWhen, Y), 30.0f, Cream(), 0.0f, 224.0f);
			}
			DrawRowMedal(P, FVector2f(ColMedalDisc, Y), Row.Medal, Ink());
			if (!Row.Medal.IsEmpty())
			{
				P.Body(Row.Medal, FVector2f(ColMedalText, Y), 24.0f, MedalColour(Row.Medal), 0.0f, 118.0f);
			}
		}

		if (Row.bMine)
		{
			// A tag outside the table so nothing inside it is covered.
			const FVector2f TagPos(PanelX - 102.0f, Y - 22.0f);
			P.PillRect(TagPos - FVector2f(4.0f, 4.0f), FVector2f(96.0f, 52.0f), Ink());
			P.PillRect(TagPos, FVector2f(88.0f, 44.0f), Pink());
			P.Text(TEXT("NEW"), TagPos + FVector2f(44.0f, 22.0f), 28.0f, FLinearColor::White, ScoreTextStyle(true, 0.5f, 76.0f));
		}
	}

	if (H.bSession && H.Rows.IsEmpty())
	{
		const FString Note = TEXT("NO SCORES YET THIS SESSION");
		const float NoteW = FMath::Min(P.TextWidth(Note, 44.0f), 1100.0f);
		const FVector2f Centre(PanelX + PanelW * 0.5f, RowsY + RowH * 4.5f);
		P.PillRect(Centre - FVector2f(NoteW * 0.5f + 40.0f, 38.0f), FVector2f(NoteW + 80.0f, 76.0f), Ink(0.86f * Sat(T * 4.0f)));
		P.Display(Note, Centre, 44.0f, Cream(Sat(T * 4.0f)), 0.5f, 1100.0f);
	}
}

/** Typing initials. */
void DrawScoreEntry(FPainter& P, const FHudHighScores& H)
{
	const float T = H.Age;
	DrawScoreBackdrop(P, T);

	const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 6.0f);
	{
		// A session-only entry is quieter: plain yellow, no wobble.
		FTextStyle Style = ScoreTextStyle(true, 0.5f, 1500.0f);
		Style.K = FMath::Max(0.0f, Pop(T, 0.45f)) * (H.bAllTime ? 1.0f + 0.03f * Pulse : 1.0f);
		Style.Angle = H.bAllTime ? FMath::Sin(static_cast<float>(P.Now) * 3.0f) * 1.5f : 0.0f;
		P.Text(H.bAllTime ? TEXT("NEW HIGH SCORE") : TEXT("SESSION SCORE"), FVector2f(P.W * 0.5f, 98.0f), 104.0f, H.bAllTime ? FMath::Lerp(Yellow(), Pink(), Pulse) : Yellow(), Style);
	}
	{
		// Where it placed on each board, or plainly that it missed.
		FTextStyle Style = ScoreTextStyle(true, 0.5f, 1400.0f);
		Style.K = FMath::Max(0.0f, Pop(T - 0.15f, 0.4f));
		const bool bSessionIn = !H.SessionText.Contains(TEXT("NOT IN"));
		const bool bAllIn = !H.AllTimeText.Contains(TEXT("NOT IN"));
		P.Text(H.SessionText, FVector2f(P.W * 0.5f, 196.0f), 48.0f, bSessionIn ? Cyan() : Rgb(150, 140, 204), Style);
		P.Text(H.AllTimeText, FVector2f(P.W * 0.5f, 252.0f), 48.0f, bAllIn ? Cyan() : Rgb(150, 140, 204), Style);
	}
	{
		FTextStyle Style = ScoreTextStyle(true, 0.5f, P.W - 300.0f);
		Style.K = FMath::Max(0.0f, Pop(T - 0.3f, 0.4f));
		P.Text(Money(H.Score), FVector2f(P.W * 0.5f, 364.0f), 100.0f, Yellow(), Style);
	}
	if (!H.Medal.IsEmpty())
	{
		P.Body(H.Medal + TEXT(" MEDAL ON ") + H.LevelName, FVector2f(P.W * 0.5f, 442.0f), 34.0f, MedalColour(H.Medal), 0.5f, 1200.0f);
	}
	else
	{
		P.Body(H.LevelName, FVector2f(P.W * 0.5f, 442.0f), 34.0f, Cream(), 0.5f, 1200.0f);
	}
	P.Body(TEXT("ENTER YOUR INITIALS"), FVector2f(P.W * 0.5f, 508.0f), 40.0f, Cream());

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

/** The board switch prompt: names the board it goes to. */
void AddBoardPrompt(TArray<FPromptItem>& Items, bool bPad, bool bSessionNow)
{
	Items.Add({ bPad ? TEXT("Y") : TEXT("TAB"), bSessionNow ? TEXT("ALL TIME") : TEXT("SESSION") });
}

/** A short note under the table (NEW SESSION STARTED.). */
void DrawScoreNote(FPainter& P, const FHudHighScores& H)
{
	if (H.Note.IsEmpty() || H.NoteAge > 2.8f)
	{
		return;
	}
	const float Width = FMath::Min(P.TextWidth(H.Note, 32.0f, false), 900.0f);
	const FVector2f Centre(P.W * 0.5f, 952.0f);
	P.PillRect(Centre - FVector2f(Width * 0.5f + 34.0f, 24.0f), FVector2f(Width + 68.0f, 48.0f), Ink(0.7f));
	P.Body(H.Note, Centre, 32.0f, Yellow(), 0.5f, 900.0f);
}

/** The tables as the main menu shows them: the whole screen, change level with left and right, switch board. */
void DrawScoreBrowse(FPainter& P, const FHudHighScores& H)
{
	DrawScoreTable(P, H);
	if (H.bConfirm)
	{
		DrawChoiceConfirm(P, P.bGamepad, TEXT("START A NEW SESSION?"), TEXT("THE SESSION BOARD IS WIPED CLEAN FOR EVERY LEVEL. ALL-TIME SCORES ARE KEPT."), TEXT("NEW SESSION"), H.ConfirmChoice);
		return;
	}
	DrawScoreNote(P, H);
	TArray<FPromptItem> Items;
	if (P.bGamepad)
	{
		Items.Add({TEXT("D-PAD"), TEXT("LEVEL")});
	}
	else
	{
		Items.Add({TEXT("A / D"), TEXT("LEVEL")});
	}
	AddBoardPrompt(Items, P.bGamepad, H.bSession);
	if (H.bSession)
	{
		Items.Add({P.bGamepad ? TEXT("RB") : TEXT("N"), TEXT("NEW SESSION")});
	}
	Items.Add({P.bGamepad ? TEXT("B") : TEXT("ESC"), TEXT("BACK")});
	P.Prompts(FVector2f(P.W * 0.5f, 1026.0f), Items, Sat(H.Age * 2.0f));
}

/** After an entry: the table, where the score placed on each board, and how to carry on. */
void DrawScoreAfterEntry(FPainter& P, const FHudHighScores& H)
{
	DrawScoreTable(P, H);
	{
		// One chip per board, the one on show lit.
		const FString Texts[2] = { H.SessionText, H.AllTimeText };
		const bool bOn[2] = { H.bSession, !H.bSession };
		float Width[2];
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Width[Index] = FMath::Min(P.TextWidth(Texts[Index], 30.0f, false), 560.0f) + 48.0f;
		}
		const float Total = Width[0] + Width[1] + 28.0f;
		float X = P.W * 0.5f - Total * 0.5f;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FVector2f Pos(X, 962.0f - 22.0f);
			P.PillRect(Pos - FVector2f(3.0f, 3.0f), FVector2f(Width[Index] + 6.0f, 50.0f), Ink(0.8f));
			if (bOn[Index])
			{
				P.PillRect(Pos, FVector2f(Width[Index], 44.0f), Index == 0 ? Yellow() : Cyan());
				P.Plain(Texts[Index], Pos + FVector2f(Width[Index] * 0.5f, 22.0f), 30.0f, Ink());
			}
			else
			{
				P.PillRect(Pos, FVector2f(Width[Index], 44.0f), Navy(0.96f));
				P.Body(Texts[Index], Pos + FVector2f(Width[Index] * 0.5f, 22.0f), 30.0f, Cream(), 0.5f, Width[Index] - 36.0f);
			}
			X += Width[Index] + 28.0f;
		}
	}
	if (H.Age > 0.8f)
	{
		TArray<FPromptItem> Items;
		AddBoardPrompt(Items, P.bGamepad, H.bSession);
		Items.Add({P.bGamepad ? TEXT("A") : TEXT("ENTER"), TEXT("CONTINUE")});
		const float Pulse = 1.0f + 0.025f * FMath::Sin(static_cast<float>(P.Now) * 5.0f);
		FGroupScope Scope(P, FVector2f(P.W * 0.5f, 1026.0f), Pulse);
		P.Prompts(FVector2f(P.W * 0.5f, 1026.0f), Items, Sat((H.Age - 0.8f) * 3.0f));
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
