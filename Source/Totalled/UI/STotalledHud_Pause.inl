// The pause menu of an attempt (PAUSED: RESUME, RESTART, OPTIONS, MAIN MENU) and the HOLD TO RESTART bar.
// Included from STotalledHud.cpp inside its anonymous namespace, after STotalledHud_GameMenu.inl.
// State comes from FHudPause (Game/TotalledGameMenuHud.h) and FTotalledHudState::RestartHold.

void DrawPauseMenu(FPainter& P, const FTotalledHudState& St)
{
	const FHudPause& G = St.Pause;
	const bool bPad = P.bGamepad;
	const float Appear = Sat(G.OpenAge * 6.0f);
	const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 7.0f);

	// The frozen attempt stays visible underneath, dimmed.
	P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.72f * Appear));

	const float PanelW = 860.0f;
	const float CentreX = P.W * 0.5f;
	const int32 NumRows = static_cast<int32>(EPauseRow::Count);
	const float RowH = 88.0f;
	const float RowGap = 12.0f;
	const float ListH = NumRows * RowH + (NumRows - 1) * RowGap;
	const float PanelH = 150.0f + ListH + 48.0f;
	const float PanelY = 470.0f - PanelH * 0.5f - 20.0f;
	const FVector2f PanelPos(CentreX - PanelW * 0.5f, PanelY);
	const float Pop01 = FMath::Max(0.0f, Pop(G.OpenAge, 0.3f));
	{
		FGroupScope Scope(P, FVector2f(CentreX, PanelY + PanelH * 0.5f), Pop01);

		P.Panel(PanelPos, FVector2f(PanelW, PanelH), Navy(0.98f), Yellow(), Appear);
		P.Display(TEXT("PAUSED"), FVector2f(CentreX, PanelY + 82.0f), 78.0f, Yellow(), 0.5f, PanelW - 100.0f);

		const TCHAR* Labels[] = {TEXT("RESUME"), TEXT("RESTART"), TEXT("OPTIONS"), TEXT("MAIN MENU")};
		static_assert(UE_ARRAY_COUNT(Labels) == static_cast<int32>(EPauseRow::Count), "one label per row");
		const float RowW = PanelW - 120.0f;
		const float RowX = CentreX - RowW * 0.5f;
		const float RowsY = PanelY + 150.0f;
		for (int32 Index = 0; Index < NumRows; ++Index)
		{
			const bool bSelected = Index == G.Row;
			// Leaving for the main menu gives the run up, so it is the red one.
			const bool bLeave = Index == static_cast<int32>(EPauseRow::MainMenu);
			const FVector2f Pos(RowX, RowsY + Index * (RowH + RowGap));
			const FVector2f Centre = Pos + FVector2f(RowW, RowH) * 0.5f;
			if (bSelected)
			{
				const FLinearColor Fill = bLeave ? Red() : Yellow();
				P.RoundRect(Pos - FVector2f(10.0f, 10.0f), FVector2f(RowW, RowH) + FVector2f(20.0f, 20.0f), Fade(Fill, 0.3f + 0.35f * Pulse));
				P.RoundRect(Pos, FVector2f(RowW, RowH), Fill);
				P.Text(Labels[Index], Centre, 56.0f, bLeave ? FLinearColor::White : Ink(), bLeave ? ScoreTextStyle(true, 0.5f, RowW - 200.0f) : ScoreDarkStyle(true, 0.5f, RowW - 200.0f));
			}
			else
			{
				P.RoundRect(Pos, FVector2f(RowW, RowH), Rgb(46, 34, 112));
				P.Display(Labels[Index], Centre, 52.0f, FLinearColor::White, 0.5f, RowW - 200.0f);
			}
		}
	}

	// Outside the pop-in group so the prompt row is not scaled with the panel.
	TArray<FPromptItem> Items;
	Items.Add({bPad ? TEXT("A") : TEXT("ENTER"), TEXT("SELECT")});
	Items.Add({bPad ? TEXT("D-PAD") : TEXT("W / S"), TEXT("MOVE")});
	Items.Add({bPad ? TEXT("B") : TEXT("ESC"), TEXT("RESUME")});
	P.Prompts(FVector2f(CentreX, 990.0f), Items, Appear);
}

/** The bar that fills while RESTART is held: nothing restarts until it is full. */
void DrawRestartHold(FPainter& P, const FTotalledHudState& St)
{
	const float Fill = Sat(St.RestartHold);
	const FVector2f Size(520.0f, 84.0f);
	const FVector2f Pos(P.W * 0.5f - Size.X * 0.5f, 300.0f);
	P.PillRect(Pos - FVector2f(6.0f, 6.0f), Size + FVector2f(12.0f, 12.0f), Ink(0.92f));
	P.PillRect(Pos, Size, Rgb(46, 34, 112));
	// The fill is clipped to the pill by never being drawn narrower than its own height.
	const float FillW = FMath::Max(Size.Y, Size.X * Fill);
	P.PillRect(Pos, FVector2f(FillW, Size.Y), Yellow());
	// White with its outline reads on the yellow and on the dark half alike.
	FTextStyle Style;
	Style.bShadow = false;
	Style.MaxWidth = Size.X - 70.0f;
	P.Text(TEXT("HOLD TO RESTART"), Pos + Size * 0.5f, 44.0f, FLinearColor::White, Style);
}
