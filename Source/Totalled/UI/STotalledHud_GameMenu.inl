// The GAME MENU overlay of the main menu: RESUME, REPLAYS, OPTIONS, HIGH SCORES, EXIT GAME, and the EXIT TO DESKTOP? step.
// Included from STotalledHud.cpp inside its anonymous namespace, after STotalledHud_Scores.inl (it reuses ScoreDarkStyle and DrawChevron).
// State comes from FHudGameMenu (Game/TotalledGameMenuHud.h).

void DrawGameMenu(FPainter& P, const FTotalledHudState& St)
{
	const FHudGameMenu& G = St.GameMenu;
	const bool bPad = P.bGamepad;
	const float Appear = Sat(G.OpenAge * 6.0f);
	const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 7.0f);

	// The menu stays visible underneath, dimmed.
	P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.8f * Appear));

	const float PanelW = 860.0f;
	const float CentreX = P.W * 0.5f;
	const int32 NumRows = static_cast<int32>(EGameMenuRow::Count);
	const float RowH = 88.0f;
	const float RowGap = 12.0f;
	const float ListH = NumRows * RowH + (NumRows - 1) * RowGap;
	const float PanelH = G.bConfirm ? 410.0f : 150.0f + ListH + 48.0f;
	const float PanelY = 470.0f - PanelH * 0.5f - 20.0f;
	const FVector2f PanelPos(CentreX - PanelW * 0.5f, PanelY);
	const float Pop01 = FMath::Max(0.0f, Pop(G.OpenAge, 0.3f));
	TArray<FPromptItem> Items;
	{
	FGroupScope Scope(P, FVector2f(CentreX, PanelY + PanelH * 0.5f), Pop01);

	P.Panel(PanelPos, FVector2f(PanelW, PanelH), Navy(0.98f), G.bConfirm ? Red() : Cyan(), Appear);

	if (!G.bConfirm)
	{
		P.Display(TEXT("GAME MENU"), FVector2f(CentreX, PanelY + 82.0f), 78.0f, Yellow(), 0.5f, PanelW - 100.0f);

		const TCHAR* Labels[] = {TEXT("RESUME"), TEXT("REPLAYS"), TEXT("OPTIONS"), TEXT("HIGH SCORES"), TEXT("EXIT GAME")};
		static_assert(UE_ARRAY_COUNT(Labels) == static_cast<int32>(EGameMenuRow::Count), "one label per row");
		const float RowW = PanelW - 120.0f;
		const float RowX = CentreX - RowW * 0.5f;
		const float RowsY = PanelY + 150.0f;
		for (int32 Index = 0; Index < NumRows; ++Index)
		{
			const bool bSelected = Index == G.Row;
			const bool bExit = Index == static_cast<int32>(EGameMenuRow::ExitGame);
			const FVector2f Pos(RowX, RowsY + Index * (RowH + RowGap));
			const FVector2f Centre = Pos + FVector2f(RowW, RowH) * 0.5f;
			if (bSelected)
			{
				const FLinearColor Fill = bExit ? Red() : Yellow();
				P.RoundRect(Pos - FVector2f(10.0f, 10.0f), FVector2f(RowW, RowH) + FVector2f(20.0f, 20.0f), Fade(Fill, 0.3f + 0.35f * Pulse));
				P.RoundRect(Pos, FVector2f(RowW, RowH), Fill);
				P.Text(Labels[Index], Centre, 56.0f, bExit ? FLinearColor::White : Ink(), bExit ? ScoreTextStyle(true, 0.5f, RowW - 200.0f) : ScoreDarkStyle(true, 0.5f, RowW - 200.0f));
			}
			else
			{
				P.RoundRect(Pos, FVector2f(RowW, RowH), Rgb(46, 34, 112));
				P.Display(Labels[Index], Centre, 52.0f, FLinearColor::White, 0.5f, RowW - 200.0f);
			}
		}

		Items.Add({bPad ? TEXT("A") : TEXT("ENTER"), TEXT("SELECT")});
		Items.Add({bPad ? TEXT("D-PAD") : TEXT("W / S"), TEXT("MOVE")});
		Items.Add({bPad ? TEXT("B") : TEXT("ESC"), TEXT("BACK")});
	}
	else
	{
		P.Display(TEXT("EXIT TO DESKTOP?"), FVector2f(CentreX, PanelY + 100.0f), 70.0f, FLinearColor::White, 0.5f, PanelW - 100.0f);
		P.Body(TEXT("THE GAME WILL CLOSE"), FVector2f(CentreX, PanelY + 184.0f), 32.0f, Rgb(190, 180, 240), 0.5f, PanelW - 100.0f);

		const TCHAR* Labels[] = {TEXT("CANCEL"), TEXT("EXIT")};
		const float ButtonW = 360.0f;
		const float ButtonH = 112.0f;
		const float Gap = 40.0f;
		const float ButtonsY = PanelY + 250.0f;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const bool bSelected = Index == G.Choice;
			const bool bExit = Index == 1;
			const FVector2f Pos(CentreX - ButtonW - Gap * 0.5f + Index * (ButtonW + Gap), ButtonsY);
			const FVector2f Centre = Pos + FVector2f(ButtonW, ButtonH) * 0.5f;
			if (bSelected)
			{
				const FLinearColor Fill = bExit ? Red() : Yellow();
				P.RoundRect(Pos - FVector2f(10.0f, 10.0f), FVector2f(ButtonW, ButtonH) + FVector2f(20.0f, 20.0f), Fade(Fill, 0.3f + 0.35f * Pulse));
				P.RoundRect(Pos, FVector2f(ButtonW, ButtonH), Fill);
				P.Text(Labels[Index], Centre, 60.0f, bExit ? FLinearColor::White : Ink(), bExit ? ScoreTextStyle(true, 0.5f, ButtonW - 60.0f) : ScoreDarkStyle(true, 0.5f, ButtonW - 60.0f));
			}
			else
			{
				P.RoundRect(Pos, FVector2f(ButtonW, ButtonH), Rgb(46, 34, 112));
				P.Display(Labels[Index], Centre, 56.0f, FLinearColor::White, 0.5f, ButtonW - 60.0f);
			}
		}

		Items.Add({bPad ? TEXT("A") : TEXT("ENTER"), TEXT("CONFIRM")});
		Items.Add({bPad ? TEXT("D-PAD") : TEXT("A / D"), TEXT("CHOOSE")});
		Items.Add({bPad ? TEXT("B") : TEXT("ESC"), TEXT("CANCEL")});
	}

	}

	// Outside the pop-in group so the prompt row is not scaled with the panel.
	P.Prompts(FVector2f(CentreX, 990.0f), Items, Appear);
}
