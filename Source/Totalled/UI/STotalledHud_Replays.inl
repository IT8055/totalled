// The REPLAYS screen of the main menu: saved replays newest first, the empty state, the DELETE REPLAY? step and LOADING.
// Included from STotalledHud.cpp inside its anonymous namespace, after STotalledHud_Scores.inl (it reuses DrawScoreBackdrop,
// ScoreTextStyle, ScoreDarkStyle, DrawChevron and DrawRowMedal). State comes from FHudReplays (Game/TotalledReplaysHud.h).

void DrawReplays(FPainter& P, const FTotalledHudState& St)
{
	const FHudReplays& R = St.Replays;
	const bool bPad = P.bGamepad;
	const float T = R.OpenAge;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 7.0f);
	const FLinearColor Lilac = Rgb(190, 180, 240);
	// Rows in view at once (Game/TotalledGameMode_Replays.cpp scrolls by the same number).
	constexpr int32 VisibleRows = 6;

	DrawScoreBackdrop(P, T);
	{
		FTextStyle Style = ScoreTextStyle(true, 0.5f, P.W - 200.0f);
		Style.K = FMath::Max(0.0f, Pop(T, 0.4f));
		P.Text(TEXT("REPLAYS"), FVector2f(P.W * 0.5f, 84.0f), 100.0f, Yellow(), Style);
	}
	P.Body(TEXT("SAVED REPLAYS, NEWEST FIRST"), FVector2f(P.W * 0.5f, 168.0f), 30.0f, Lilac, 0.5f, 1000.0f);

	const float PanelW = 1560.0f;
	const float PanelX = (P.W - PanelW) * 0.5f;
	const float PanelY = 214.0f;
	const float RowH = 96.0f;
	const float RowsY = PanelY + 50.0f;
	const float PanelH = 50.0f + RowH * VisibleRows + 18.0f;
	P.Panel(FVector2f(PanelX, PanelY), FVector2f(PanelW, PanelH), Navy(0.97f), Cyan());

	// Columns.
	const float LevelX = PanelX + 44.0f;
	const float LevelW = 370.0f;
	const float ScoreRight = PanelX + 760.0f;
	const float ScoreW = 310.0f;
	const float MedalX = PanelX + 798.0f;
	const float VehicleX = PanelX + 840.0f;
	const float VehicleW = 230.0f;
	const float DateX = PanelX + 1090.0f;
	const float DateW = 260.0f;
	const float LengthRight = PanelX + PanelW - 44.0f;
	const float LengthW = 100.0f;

	TArray<FPromptItem> Items;
	if (R.Rows.Num() == 0)
	{
		const float Appear = Sat(T * 4.0f);
		const FVector2f Centre(P.W * 0.5f, PanelY + PanelH * 0.5f);
		P.Display(TEXT("NO SAVED REPLAYS YET."), Centre - FVector2f(0.0f, 60.0f), 60.0f, Fade(FLinearColor::White, Appear), 0.5f, PanelW - 160.0f);
		const FString Key = St.Options.Label(ETotalledAction::ReplaySave, bPad);
		P.Body(FString::Printf(TEXT("WATCH A REPLAY AFTER A CRASH AND PRESS %s TO SAVE IT."), *Key), Centre + FVector2f(0.0f, 30.0f), 36.0f, Fade(Cream(), Appear), 0.5f, PanelW - 160.0f);
		P.Body(TEXT("SAVED REPLAYS ARE KEPT UNTIL YOU DELETE THEM."), Centre + FVector2f(0.0f, 92.0f), 28.0f, Fade(Lilac, Appear), 0.5f, PanelW - 160.0f);
		Items.Add({bPad ? TEXT("B") : TEXT("ESC"), TEXT("BACK")});
	}
	else
	{
		P.Body(TEXT("LEVEL"), FVector2f(LevelX, PanelY + 32.0f), 24.0f, Lilac, 0.0f);
		P.Body(TEXT("SCORE"), FVector2f(ScoreRight, PanelY + 32.0f), 24.0f, Lilac, 1.0f);
		P.Body(TEXT("VEHICLE"), FVector2f(VehicleX, PanelY + 32.0f), 24.0f, Lilac, 0.0f);
		P.Body(TEXT("SAVED"), FVector2f(DateX, PanelY + 32.0f), 24.0f, Lilac, 0.0f);
		P.Body(TEXT("LENGTH"), FVector2f(LengthRight, PanelY + 32.0f), 24.0f, Lilac, 1.0f);

		const int32 First = FMath::Clamp(R.Scroll, 0, FMath::Max(0, R.Rows.Num() - 1));
		for (int32 Index = First; Index < R.Rows.Num() && Index < First + VisibleRows; ++Index)
		{
			const FHudReplayRow& Row = R.Rows[Index];
			const int32 Slot = Index - First;
			const bool bSelected = Index == R.Selected && !R.bConfirm;
			const float Y = RowsY + Slot * RowH + RowH * 0.5f;
			const float Enter = FMath::Max(0.0f, Pop(T - 0.1f - Slot * 0.04f, 0.3f));
			FGroupScope Scope(P, FVector2f(PanelX + PanelW * 0.5f, Y), Enter);

			const FVector2f RowPos(PanelX + 18.0f, Y - (RowH - 10.0f) * 0.5f);
			const FVector2f RowSize(PanelW - 36.0f, RowH - 10.0f);
			const bool bLit = Index == R.Selected;
			if (bLit)
			{
				P.RoundRect(RowPos - FVector2f(8.0f, 8.0f), RowSize + FVector2f(16.0f, 16.0f), Yellow(bSelected ? 0.3f + 0.4f * Pulse : 0.25f));
				P.RoundRect(RowPos, RowSize, Yellow());
			}
			else
			{
				P.RoundRect(RowPos, RowSize, Slot % 2 == 0 ? Rgb(42, 30, 108) : Rgb(34, 24, 92));
			}

			if (bLit)
			{
				const FLinearColor Dark = Ink();
				P.Text(Row.Level, FVector2f(LevelX, Y), 38.0f, Dark, ScoreDarkStyle(true, 0.0f, LevelW));
				if (Row.State == 0)
				{
					P.Text(Row.Score, FVector2f(ScoreRight, Y), 36.0f, Dark, ScoreDarkStyle(true, 1.0f, ScoreW));
					DrawRowMedal(P, FVector2f(MedalX, Y), Row.Medal, Ink());
				}
				P.Text(Row.Vehicle, FVector2f(VehicleX, Y), 28.0f, Dark, ScoreDarkStyle(false, 0.0f, VehicleW));
				P.Text(Row.Date, FVector2f(DateX, Y), 28.0f, Dark, ScoreDarkStyle(false, 0.0f, DateW));
				P.Text(Row.Length, FVector2f(LengthRight, Y), 32.0f, Dark, ScoreDarkStyle(true, 1.0f, LengthW));
			}
			else
			{
				P.Display(Row.Level, FVector2f(LevelX, Y), 38.0f, Row.State == 0 ? FLinearColor::White : Lilac, 0.0f, LevelW);
				if (Row.State == 0)
				{
					P.Display(Row.Score, FVector2f(ScoreRight, Y), 36.0f, Yellow(), 1.0f, ScoreW);
					DrawRowMedal(P, FVector2f(MedalX, Y), Row.Medal, Ink());
				}
				P.Body(Row.Vehicle, FVector2f(VehicleX, Y), 28.0f, Cream(), 0.0f, VehicleW);
				P.Body(Row.Date, FVector2f(DateX, Y), 28.0f, Cream(), 0.0f, DateW);
				P.Display(Row.Length, FVector2f(LengthRight, Y), 32.0f, FLinearColor::White, 1.0f, LengthW);
			}
			if (Row.State != 0)
			{
				// Where the score would be: why this one cannot be watched.
				const FString Tag = Row.State == 1 ? TEXT("OLD VERSION") : TEXT("UNREADABLE");
				const FLinearColor TagColour = Row.State == 1 ? Orange() : Red();
				const float TagW = 250.0f;
				const FVector2f TagPos(ScoreRight - TagW, Y - 24.0f);
				P.PillRect(TagPos - FVector2f(4.0f, 4.0f), FVector2f(TagW + 8.0f, 56.0f), Ink());
				P.PillRect(TagPos, FVector2f(TagW, 48.0f), TagColour);
				if (Row.State == 1)
				{
					P.Plain(Tag, TagPos + FVector2f(TagW * 0.5f, 24.0f), 28.0f, Ink(), 0.5f, TagW - 30.0f);
				}
				else
				{
					P.Body(Tag, TagPos + FVector2f(TagW * 0.5f, 24.0f), 28.0f, FLinearColor::White, 0.5f, TagW - 30.0f);
				}
			}
		}

		// More above or below: chevrons at the right hand end, and where the cursor is.
		const float Nudge = FMath::Sin(static_cast<float>(P.Now) * 6.0f) * 4.0f;
		if (First > 0)
		{
			DrawChevron(P, FVector2f(PanelX + PanelW + 46.0f, RowsY + 30.0f - Nudge), 30.0f, 0.0f, Yellow());
		}
		if (First + VisibleRows < R.Rows.Num())
		{
			DrawChevron(P, FVector2f(PanelX + PanelW + 46.0f, RowsY + VisibleRows * RowH - 30.0f + Nudge), 30.0f, 180.0f, Yellow());
		}
		P.Body(FString::Printf(TEXT("%d OF %d"), R.Selected + 1, R.Rows.Num()), FVector2f(PanelX + PanelW - 30.0f, 168.0f), 28.0f, Lilac, 1.0f, 300.0f);

		Items.Add({bPad ? TEXT("A") : TEXT("ENTER"), TEXT("WATCH")});
		Items.Add({bPad ? TEXT("D-PAD") : TEXT("W / S"), TEXT("MOVE")});
		Items.Add({bPad ? TEXT("X") : TEXT("DEL"), TEXT("DELETE")});
		Items.Add({bPad ? TEXT("B") : TEXT("ESC"), TEXT("BACK")});
	}

	// News under the list: a refusal or a deletion.
	if (!R.Message.IsEmpty() && R.MessageAge < 5.0f && !R.bConfirm)
	{
		const float A = Sat(R.MessageAge * 6.0f) * Sat((5.0f - R.MessageAge) * 2.0f);
		const float MsgY = PanelY + PanelH + 52.0f;
		const float MsgW = FMath::Min(P.TextWidth(R.Message, 32.0f, false) + 80.0f, PanelW);
		P.PillRect(FVector2f(P.W * 0.5f - MsgW * 0.5f, MsgY - 32.0f), FVector2f(MsgW, 64.0f), R.bMessageBad ? Rgb(150, 26, 36, 0.95f * A) : Rgb(20, 110, 70, 0.95f * A));
		P.Body(R.Message, FVector2f(P.W * 0.5f, MsgY), 32.0f, Fade(FLinearColor::White, A), 0.5f, MsgW - 60.0f);
	}

	if (R.bConfirm && R.Rows.IsValidIndex(R.Selected))
	{
		const FHudReplayRow& Row = R.Rows[R.Selected];
		const float Appear = Sat(R.StepAge * 6.0f);
		P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.7f * Appear));
		const float BoxW = 900.0f;
		const float BoxH = 430.0f;
		const float CentreX = P.W * 0.5f;
		const float BoxY = 500.0f - BoxH * 0.5f;
		FGroupScope Scope(P, FVector2f(CentreX, BoxY + BoxH * 0.5f), FMath::Max(0.0f, Pop(R.StepAge, 0.3f)));
		P.Panel(FVector2f(CentreX - BoxW * 0.5f, BoxY), FVector2f(BoxW, BoxH), Navy(0.98f), Red(), Appear);
		P.Display(TEXT("DELETE REPLAY?"), FVector2f(CentreX, BoxY + 90.0f), 70.0f, FLinearColor::White, 0.5f, BoxW - 100.0f);
		const FString What = Row.State == 0 ? Row.Level + TEXT("   ") + Row.Score + TEXT("   ") + Row.Date : Row.Level + TEXT("   ") + Row.Date;
		P.Body(What, FVector2f(CentreX, BoxY + 168.0f), 30.0f, Cream(), 0.5f, BoxW - 100.0f);
		P.Body(TEXT("IT CANNOT BE BROUGHT BACK"), FVector2f(CentreX, BoxY + 212.0f), 28.0f, Lilac, 0.5f, BoxW - 100.0f);

		const TCHAR* Labels[] = {TEXT("CANCEL"), TEXT("DELETE")};
		const float ButtonW = 340.0f;
		const float ButtonH = 104.0f;
		const float Gap = 40.0f;
		const float ButtonsY = BoxY + 280.0f;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const bool bSel = Index == R.Choice;
			const bool bDelete = Index == 1;
			const FVector2f Pos(CentreX - ButtonW - Gap * 0.5f + Index * (ButtonW + Gap), ButtonsY);
			const FVector2f Centre = Pos + FVector2f(ButtonW, ButtonH) * 0.5f;
			if (bSel)
			{
				const FLinearColor Fill = bDelete ? Red() : Yellow();
				P.RoundRect(Pos - FVector2f(10.0f, 10.0f), FVector2f(ButtonW, ButtonH) + FVector2f(20.0f, 20.0f), Fade(Fill, 0.3f + 0.35f * Pulse));
				P.RoundRect(Pos, FVector2f(ButtonW, ButtonH), Fill);
				P.Text(Labels[Index], Centre, 56.0f, bDelete ? FLinearColor::White : Ink(), bDelete ? ScoreTextStyle(true, 0.5f, ButtonW - 60.0f) : ScoreDarkStyle(true, 0.5f, ButtonW - 60.0f));
			}
			else
			{
				P.RoundRect(Pos, FVector2f(ButtonW, ButtonH), Rgb(46, 34, 112));
				P.Display(Labels[Index], Centre, 52.0f, FLinearColor::White, 0.5f, ButtonW - 60.0f);
			}
		}
		Items.Reset();
		Items.Add({bPad ? TEXT("A") : TEXT("ENTER"), TEXT("CONFIRM")});
		Items.Add({bPad ? TEXT("D-PAD") : TEXT("A / D"), TEXT("CHOOSE")});
		Items.Add({bPad ? TEXT("B") : TEXT("ESC"), TEXT("CANCEL")});
	}

	if (R.bLoading)
	{
		P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.6f));
		const FVector2f Size(520.0f, 120.0f);
		const FVector2f Centre(P.W * 0.5f, 520.0f);
		P.PillRect(Centre - Size * 0.5f - FVector2f(5.0f, 5.0f), Size + FVector2f(10.0f, 10.0f), Ink());
		P.PillRect(Centre - Size * 0.5f, Size, Cyan());
		P.Text(TEXT("LOADING"), Centre, 64.0f, Ink(), ScoreDarkStyle(true, 0.5f, Size.X - 60.0f));
		Items.Reset();
	}

	P.Prompts(FVector2f(P.W * 0.5f, 990.0f), Items, Sat(T * 4.0f));
}
