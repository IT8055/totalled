// The options screen layer of the HUD: GRAPHICS, AUDIO, GAMEPLAY and CONTROLS over the live street.
// Included from STotalledHud.cpp inside its anonymous namespace, after FPainter and the helpers it uses.
// Light text on dark panels uses Body / Display (they outline the letters); dark text on light chips uses Plain.

/** A button disc (A, B, X, Y on a controller) or a key cap, centred at Centre, Height tall. Returns its width. */
float DrawOptionsKey(FPainter& P, const FString& Key, const FVector2f& Centre, float Height, bool bPadStyle, float Alpha = 1.0f)
{
	const bool bDisc = bPadStyle && Key.Len() == 1 && FString(TEXT("ABXY")).Contains(Key);
	if (bDisc)
	{
		const float Radius = Height * 0.5f;
		P.Disc(Centre, Radius + 3.0f, Ink(Alpha));
		P.Disc(Centre, Radius, Fade(FPainter::ButtonColour(Key), Alpha));
		if (Key == TEXT("Y"))
		{
			P.Plain(Key, Centre, Height * 0.62f, Ink(Alpha));
		}
		else
		{
			P.Body(Key, Centre, Height * 0.6f, Fade(FLinearColor::White, Alpha));
		}
		return Radius * 2.0f;
	}
	const float TextSize = FMath::Max(24.0f, Height * 0.56f);
	const float Width = P.TextWidth(Key, TextSize, false) + 30.0f;
	const FVector2f Size(Width, Height);
	P.RoundRect(Centre - Size * 0.5f - FVector2f(3.0f, 3.0f), Size + FVector2f(6.0f, 6.0f), Ink(Alpha));
	P.RoundRect(Centre - Size * 0.5f, Size, Cream(Alpha));
	P.Plain(Key, Centre, TextSize, Ink(Alpha));
	return Width;
}

/**
 * A two button confirm step over a dimmed screen: title, one line, CANCEL and a red button. Opens on CANCEL.
 * Used by NEW SESSION on the options screen and on the high scores screen. Choice 0 is CANCEL, 1 the red button.
 */
void DrawChoiceConfirm(FPainter& P, bool bPad, const TCHAR* Title, const TCHAR* Line, const TCHAR* ActionLabel, int32 Choice)
{
	const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 7.0f);
	P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.88f));
	const FVector2f Size(1560.0f, 430.0f);
	const FVector2f Pos(P.W * 0.5f - Size.X * 0.5f, 300.0f);
	P.Panel(Pos, Size, Navy(0.98f), Red());
	P.Display(Title, FVector2f(P.W * 0.5f, Pos.Y + 86.0f), 70.0f, FLinearColor::White, 0.5f, Size.X - 100.0f);
	P.Body(Line, FVector2f(P.W * 0.5f, Pos.Y + 176.0f), 30.0f, Rgb(190, 180, 240), 0.5f, Size.X - 80.0f);
	const TCHAR* Labels[] = { TEXT("CANCEL"), ActionLabel };
	const float ButtonW = 440.0f;
	const float ButtonH = 112.0f;
	const float Gap = 40.0f;
	const float ButtonsY = Pos.Y + 250.0f;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const bool bChosen = Index == Choice;
		const bool bDanger = Index == 1;
		const FVector2f ButtonPos(P.W * 0.5f - ButtonW - Gap * 0.5f + Index * (ButtonW + Gap), ButtonsY);
		const FVector2f Centre = ButtonPos + FVector2f(ButtonW, ButtonH) * 0.5f;
		if (bChosen)
		{
			const FLinearColor Fill = bDanger ? Red() : Yellow();
			P.RoundRect(ButtonPos - FVector2f(10.0f, 10.0f), FVector2f(ButtonW, ButtonH) + FVector2f(20.0f, 20.0f), Fade(Fill, 0.3f + 0.35f * Pulse));
			P.RoundRect(ButtonPos, FVector2f(ButtonW, ButtonH), Fill);
			FTextStyle Style;
			Style.Align = 0.5f;
			Style.MaxWidth = ButtonW - 60.0f;
			if (!bDanger)
			{
				// Dark on the yellow chip: no outline or shadow, or the letters fill in.
				Style.bOutline = false;
				Style.bShadow = false;
			}
			P.Text(Labels[Index], Centre, 60.0f, bDanger ? FLinearColor::White : Ink(), Style);
		}
		else
		{
			P.RoundRect(ButtonPos, FVector2f(ButtonW, ButtonH), Rgb(46, 34, 112));
			P.Display(Labels[Index], Centre, 56.0f, FLinearColor::White, 0.5f, ButtonW - 60.0f);
		}
	}
	TArray<FPromptItem> ConfirmItems;
	ConfirmItems.Add({ bPad ? TEXT("A") : TEXT("ENTER"), TEXT("CONFIRM") });
	ConfirmItems.Add({ bPad ? TEXT("D-PAD") : TEXT("A / D"), TEXT("CHOOSE") });
	ConfirmItems.Add({ bPad ? TEXT("B") : TEXT("ESC"), TEXT("CANCEL") });
	P.Prompts(FVector2f(P.W * 0.5f, 1012.0f), ConfirmItems);
}

void DrawOptions(FPainter& P, const FTotalledHudState& St)
{
	const FHudOptionsState& O = St.Options;
	const float T = O.OpenAge;
	const float Appear = Sat(T * 6.0f);
	const bool bPad = St.bGamepad;
	const float Blink = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 8.0f);
	const bool bControls = O.Page == 3;

	// The street stays alive behind a dark wash; nothing of the menu is drawn.
	P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.84f * Appear));

	// Title.
	{
		FTextStyle Style;
		Style.K = FMath::Max(0.0f, Pop(T, 0.35f));
		Style.Angle = -2.0f;
		P.Text(TEXT("OPTIONS"), FVector2f(P.W * 0.5f, 92.0f), 96.0f, Yellow(Appear), Style);
	}

	// Page tabs, with the page keys either side.
	{
		const float TabW = 290.0f;
		const float TabH = 62.0f;
		const float Gap = 18.0f;
		const int32 Count = O.Pages.Num();
		const float Total = Count * TabW + (Count - 1) * Gap;
		const float Y = 196.0f;
		const float Left = P.W * 0.5f - Total * 0.5f;
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector2f Pos(Left + i * (TabW + Gap), Y - TabH * 0.5f);
			const FVector2f Centre = Pos + FVector2f(TabW * 0.5f, TabH * 0.5f);
			if (i == O.Page)
			{
				const float K = 1.0f + 0.08f * Decay(O.PageAge, 0.3f);
				FGroupScope Scope(P, Centre, K);
				P.PillRect(Pos - FVector2f(4.0f, 4.0f), FVector2f(TabW + 8.0f, TabH + 8.0f), Ink(Appear));
				P.PillRect(Pos, FVector2f(TabW, TabH), Yellow(Appear));
				P.Plain(O.Pages[i], Centre, 30.0f, Ink(Appear));
			}
			else
			{
				P.PillRect(Pos - FVector2f(3.0f, 3.0f), FVector2f(TabW + 6.0f, TabH + 6.0f), Rgb(96, 82, 180, Appear));
				P.PillRect(Pos, FVector2f(TabW, TabH), Navy(0.96f * Appear));
				P.Body(O.Pages[i], Centre, 28.0f, Cream(Appear));
			}
		}
		const FString PrevKey = bPad ? TEXT("LB") : TEXT("Q");
		const FString NextKey = bPad ? TEXT("RB") : TEXT("E");
		const float PrevW = P.TextWidth(PrevKey, 26.0f, false) + 30.0f;
		const float NextW = P.TextWidth(NextKey, 26.0f, false) + 30.0f;
		DrawOptionsKey(P, PrevKey, FVector2f(Left - 30.0f - PrevW * 0.5f, Y), 46.0f, bPad, Appear);
		DrawOptionsKey(P, NextKey, FVector2f(Left + Total + 30.0f + NextW * 0.5f, Y), 46.0f, bPad, Appear);
	}

	// The panel and its rows.
	const float PanelW = FMath::Min(1560.0f, P.W - 120.0f);
	const FVector2f PanelPos((P.W - PanelW) * 0.5f, 250.0f);
	const FVector2f PanelSize(PanelW, 640.0f);
	P.Panel(PanelPos, PanelSize, Navy(0.96f * Appear), Fade(Cyan(), Appear), Appear);

	const float L = PanelPos.X + 40.0f;
	const float R = PanelPos.X + PanelW - 68.0f;
	const int32 Visible = bControls ? OptionsVisibleBindingRows : OptionsVisibleRows;
	const float RowH = bControls ? 60.0f : 62.0f;
	const float RowsTop = PanelPos.Y + (bControls ? 76.0f : 28.0f);
	const float PadX = R - 560.0f;
	const float KeyX = R - 200.0f;
	const float CellW = 300.0f;
	const float CellH = 48.0f;
	const float ZoneL = R - 640.0f;
	const float ZoneR = R - 20.0f;

	if (bControls)
	{
		const float HeadY = PanelPos.Y + 44.0f;
		P.Body(TEXT("ACTION"), FVector2f(L + 36.0f, HeadY), 24.0f, Rgb(176, 166, 230, Appear), 0.0f);
		P.Body(TEXT("CONTROLLER"), FVector2f(PadX, HeadY), 24.0f, Rgb(176, 166, 230, Appear));
		P.Body(TEXT("KEYBOARD"), FVector2f(KeyX, HeadY), 24.0f, Rgb(176, 166, 230, Appear));
		P.Rect(FVector2f(L, HeadY + 22.0f), FVector2f(R - L, 3.0f), Rgb(96, 82, 180, Appear));
	}

	for (int32 VisibleIndex = 0; VisibleIndex < Visible; ++VisibleIndex)
	{
		const int32 Index = O.Scroll + VisibleIndex;
		if (!O.Rows.IsValidIndex(Index))
		{
			break;
		}
		const FHudOptionsRow& Row = O.Rows[Index];
		const bool bSelected = Index == O.Row;
		const float Y = RowsTop + VisibleIndex * RowH + RowH * 0.5f;
		const FVector2f RowPos(L, Y - RowH * 0.5f + 4.0f);
		const FVector2f RowSize(R - L, RowH - 8.0f);
		const FLinearColor LabelColour = Row.bDisabled ? Rgb(128, 118, 178, Appear) : (bSelected ? FLinearColor(1.0f, 1.0f, 1.0f, Appear) : Cream(Appear));

		if (Row.Kind == FHudOptionsRow::EKind::Header)
		{
			const float TextW = P.Display(Row.Label, FVector2f(L + 16.0f, Y + 4.0f), 32.0f, Pink(Appear), 0.0f);
			P.Rect(FVector2f(L + 16.0f + TextW + 18.0f, Y + 4.0f), FVector2f(FMath::Max(0.0f, R - (L + 16.0f + TextW + 18.0f)), 3.0f), Pink(0.55f * Appear));
			continue;
		}

		if (bSelected)
		{
			const float Glow = 0.75f + 0.25f * Blink;
			P.RoundRect(RowPos, RowSize, Rgb(70, 50, 172, Appear * Glow));
			P.Rect(RowPos + FVector2f(0.0f, 6.0f), FVector2f(8.0f, RowSize.Y - 12.0f), Yellow(Appear));
		}

		if (Row.Kind == FHudOptionsRow::EKind::Binding)
		{
			P.Body(Row.Label, FVector2f(L + 36.0f, Y), 28.0f, LabelColour, 0.0f, PadX - CellW * 0.5f - (L + 36.0f) - 20.0f);
			for (int32 Column = 0; Column < 2; ++Column)
			{
				const bool bPadCell = Column == 0;
				const FVector2f Centre(bPadCell ? PadX : KeyX, Y);
				const FVector2f CellPos = Centre - FVector2f(CellW * 0.5f, CellH * 0.5f);
				const bool bCellSelected = bSelected && O.Column == Column;
				const bool bListening = bCellSelected && O.bListening;
				if (bListening)
				{
					P.RoundRect(CellPos - FVector2f(5.0f, 5.0f), FVector2f(CellW + 10.0f, CellH + 10.0f), FMath::Lerp(Yellow(), Pink(), Blink) * FLinearColor(1, 1, 1, Appear));
					P.RoundRect(CellPos, FVector2f(CellW, CellH), Ink(0.96f * Appear));
					P.Body(O.bListenPad ? TEXT("PRESS A BUTTON") : TEXT("PRESS A KEY"), Centre, 25.0f, FMath::Lerp(FLinearColor::White, Yellow(), Blink) * FLinearColor(1, 1, 1, Appear), 0.5f, CellW - 20.0f);
					continue;
				}
				if (bCellSelected)
				{
					P.RoundRect(CellPos - FVector2f(5.0f, 5.0f), FVector2f(CellW + 10.0f, CellH + 10.0f), Yellow(Appear));
				}
				P.RoundRect(CellPos, FVector2f(CellW, CellH), bCellSelected ? Rgb(58, 42, 140, Appear) : Rgb(36, 26, 92, Appear));
				if (bPadCell && !Row.PadFixed.IsEmpty())
				{
					P.Body(Row.PadFixed, Centre, 24.0f, Rgb(150, 140, 204, Appear), 0.5f, CellW - 20.0f);
				}
				else
				{
					DrawOptionsKey(P, bPadCell ? Row.PadKey : Row.KeyboardKey, Centre, 40.0f, bPadCell, Appear);
				}
			}
			continue;
		}

		P.Body(Row.Label, FVector2f(L + 36.0f, Y), 30.0f, LabelColour, 0.0f, ZoneL - (L + 36.0f) - 150.0f);

		if (Row.Kind == FHudOptionsRow::EKind::Button)
		{
			if (Row.bDisabled)
			{
				P.Body(Row.Value, FVector2f(ZoneR, Y), 26.0f, Rgb(128, 118, 178, Appear), 1.0f);
			}
			else
			{
				const float TextW = P.TextWidth(Row.Value, 28.0f, false);
				const FString Key = bPad ? TEXT("A") : TEXT("ENTER");
				const float KeyW = bPad ? 44.0f : P.TextWidth(Key, 24.0f, false) + 30.0f;
				const float X = ZoneR - TextW;
				P.Body(Row.Value, FVector2f(X, Y), 28.0f, bSelected ? Yellow(Appear) : FLinearColor(1.0f, 1.0f, 1.0f, Appear), 0.0f);
				DrawOptionsKey(P, Key, FVector2f(X - 16.0f - KeyW * 0.5f, Y), 44.0f, bPad, Appear);
			}
			continue;
		}

		// Value rows: < value > with a bar for the sliders.
		const FLinearColor ArrowColour = bSelected ? Yellow(Appear) : Rgb(110, 100, 170, Appear);
		if (!Row.bDisabled)
		{
			P.Display(TEXT("<"), FVector2f(ZoneL + 14.0f, Y), 34.0f, ArrowColour);
			P.Display(TEXT(">"), FVector2f(ZoneR - 14.0f, Y), 34.0f, ArrowColour);
		}
		const FLinearColor ValueColour = Row.bDisabled ? Rgb(128, 118, 178, Appear) : (Row.bPending ? Orange(Appear) : (bSelected ? Yellow(Appear) : FLinearColor(1.0f, 1.0f, 1.0f, Appear)));
		if (Row.Fill >= 0.0f)
		{
			const float BarL = ZoneL + 44.0f;
			const float BarW = 230.0f;
			P.Bar(FVector2f(BarL, Y - 10.0f), FVector2f(BarW, 20.0f), Row.Fill, bSelected ? Yellow(Appear) : Cyan(Appear));
			P.Body(Row.Value, FVector2f(ZoneR - 44.0f, Y), 30.0f, ValueColour, 1.0f, ZoneR - 44.0f - (BarL + BarW + 20.0f));
		}
		else
		{
			P.Body(Row.Value, FVector2f((ZoneL + ZoneR) * 0.5f, Y), 30.0f, ValueColour, 0.5f, ZoneR - ZoneL - 90.0f);
		}
		if (Row.bPending)
		{
			const FString Tag = TEXT("NOT APPLIED");
			const float TagW = P.TextWidth(Tag, 24.0f, false) + 26.0f;
			const FVector2f TagPos(ZoneL - 16.0f - TagW, Y - 18.0f);
			P.PillRect(TagPos, FVector2f(TagW, 36.0f), Orange(Appear));
			P.Plain(Tag, TagPos + FVector2f(TagW * 0.5f, 18.0f), 24.0f, Ink(Appear));
		}
	}

	// Scroll bar when the list is longer than the panel.
	if (O.Rows.Num() > Visible)
	{
		const float TrackX = PanelPos.X + PanelW - 44.0f;
		const float TrackTop = RowsTop + 6.0f;
		const float TrackH = Visible * RowH - 12.0f;
		const float Share = static_cast<float>(Visible) / O.Rows.Num();
		const float Offset = static_cast<float>(O.Scroll) / FMath::Max(1, O.Rows.Num() - Visible);
		// Round rects, not pills: the pill brush stretches badly when it is far taller than it is wide.
		P.RoundRect(FVector2f(TrackX, TrackTop), FVector2f(12.0f, TrackH), Rgb(70, 56, 150, Appear));
		const float ThumbH = FMath::Max(40.0f, TrackH * Share);
		P.RoundRect(FVector2f(TrackX, TrackTop + (TrackH - ThumbH) * Offset), FVector2f(12.0f, ThumbH), Cyan(Appear));
	}

	if (bControls)
	{
		P.Body(TEXT("MENU CONTROLS STAY FIXED: D-PAD, LEFT STICK, ARROWS, A / ENTER, B / ESC"), FVector2f(PanelPos.X + PanelW * 0.5f, PanelPos.Y + PanelSize.Y - 42.0f), 24.0f,
			Rgb(190, 180, 240, Appear), 0.5f, PanelW - 80.0f);
	}

	// Under the panel: what is being listened for, the latest note, or what the selected row does.
	{
		const FVector2f Centre(P.W * 0.5f, PanelPos.Y + PanelSize.Y + 42.0f);
		FString Line;
		FLinearColor Colour = Cream(Appear);
		float Size = 26.0f;
		if (O.bListening && O.Rows.IsValidIndex(O.Row))
		{
			Line = FString::Printf(TEXT("PRESS THE NEW %s FOR %s   %d"), O.bListenPad ? TEXT("BUTTON") : TEXT("KEY"), *O.Rows[O.Row].Label, FMath::Max(1, FMath::CeilToInt(O.ListenLeft)));
			Colour = Yellow(Appear);
			Size = 30.0f;
		}
		else if (O.ToastAge < 2.8f && !O.Toast.IsEmpty())
		{
			Line = O.Toast;
			Colour = O.bToastWarn ? Orange(Appear) : Yellow(Appear);
			Size = 30.0f;
		}
		else if (!O.bSessionConfirm)
		{
			Line = O.Help;
		}
		if (!Line.IsEmpty())
		{
			const float Width = FMath::Min(P.TextWidth(Line, Size, false), P.W - 260.0f);
			P.PillRect(Centre - FVector2f(Width * 0.5f + 34.0f, 30.0f), FVector2f(Width + 68.0f, 60.0f), Ink(0.7f * Appear));
			P.Body(Line, Centre, Size, Colour, 0.5f, P.W - 260.0f);
		}
	}

	// KEEP THESE SETTINGS? after a display change.
	if (O.bConfirm)
	{
		P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.6f));
		const FVector2f Size(1000.0f, 340.0f);
		const FVector2f Pos(P.W * 0.5f - Size.X * 0.5f, 330.0f);
		P.Panel(Pos, Size, Navy(0.98f), Yellow());
		P.Display(TEXT("KEEP THESE SETTINGS?"), FVector2f(P.W * 0.5f, Pos.Y + 84.0f), 60.0f, FLinearColor::White, 0.5f, Size.X - 80.0f);
		P.Body(FString::Printf(TEXT("GOING BACK IN %d"), FMath::Max(0, FMath::CeilToInt(O.ConfirmLeft))), FVector2f(P.W * 0.5f, Pos.Y + 164.0f), 34.0f, Yellow());
		TArray<FPromptItem> Items;
		Items.Add({ bPad ? TEXT("A") : TEXT("ENTER"), TEXT("KEEP") });
		Items.Add({ bPad ? TEXT("B") : TEXT("ESC"), TEXT("GO BACK") });
		P.Prompts(FVector2f(P.W * 0.5f, Pos.Y + 260.0f), Items);
		return;
	}

	// START A NEW SESSION? from the GAMEPLAY page. Opens on CANCEL.
	if (O.bSessionConfirm)
	{
		DrawChoiceConfirm(P, bPad, TEXT("START A NEW SESSION?"), TEXT("THE SESSION BOARD IS WIPED CLEAN FOR EVERY LEVEL. ALL-TIME SCORES ARE KEPT."), TEXT("NEW SESSION"), O.SessionChoice);
		return;
	}

	// The prompt row.
	TArray<FPromptItem> Items;
	if (O.bListening)
	{
		Items.Add({ bPad ? TEXT("MENU") : TEXT("ESC"), TEXT("CANCEL") });
	}
	else
	{
		const bool bOnRow = O.Rows.IsValidIndex(O.Row);
		const bool bButton = bOnRow && O.Rows[O.Row].Kind == FHudOptionsRow::EKind::Button;
		const bool bBinding = bOnRow && O.Rows[O.Row].Kind == FHudOptionsRow::EKind::Binding;
		Items.Add({ bPad ? TEXT("LB / RB") : TEXT("Q / E"), TEXT("PAGE") });
		Items.Add({ bPad ? TEXT("D-PAD") : TEXT("ARROWS"), bBinding ? TEXT("PICK") : TEXT("CHOOSE") });
		Items.Add({ bPad ? TEXT("A") : TEXT("ENTER"), bButton ? TEXT("SELECT") : TEXT("CHANGE") });
		Items.Add({ bPad ? TEXT("B") : TEXT("ESC"), TEXT("BACK") });
	}
	P.Prompts(FVector2f(P.W * 0.5f, 1012.0f), Items, Appear);
}
