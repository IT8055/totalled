// The vehicle choice layer of the HUD: the picker on the menu and the unlock news on the results screen.
// Included from STotalledHud.cpp inside its anonymous namespace, after FPainter and the helpers it uses.
// The real 3D model of the selected vehicle is drawn by the world behind the empty window this code frames.

/** A padlock: shackle behind a chunky body with a keyhole. */
void DrawPadlock(FPainter& P, const FVector2f& Centre, float Size, const FLinearColor& Colour, const FLinearColor& Back)
{
	const float R = Size * 0.3f;
	P.Disc(Centre + FVector2f(0.0f, -Size * 0.16f), R + 5.0f, Ink());
	P.Disc(Centre + FVector2f(0.0f, -Size * 0.16f), R, Colour);
	P.Disc(Centre + FVector2f(0.0f, -Size * 0.16f), R - Size * 0.12f, Back);
	const FVector2f BodyPos = Centre + FVector2f(-Size * 0.46f, -Size * 0.02f);
	const FVector2f BodySize(Size * 0.92f, Size * 0.66f);
	P.RoundRect(BodyPos - FVector2f(4.0f, 4.0f), BodySize + FVector2f(8.0f, 8.0f), Ink());
	P.RoundRect(BodyPos, BodySize, Colour);
	P.Disc(Centre + FVector2f(0.0f, Size * 0.24f), Size * 0.09f, Ink());
	P.Rect(Centre + FVector2f(-Size * 0.035f, Size * 0.24f), FVector2f(Size * 0.07f, Size * 0.18f), Ink());
}

/** A labelled stat bar of the vehicle picker. */
void DrawVehicleStat(FPainter& P, const FVector2f& Pos, float Width, const TCHAR* Label, float Value, const FLinearColor& Colour, float Alpha)
{
	const float LabelW = 150.0f;
	P.Body(Label, Pos, 21.0f, Fade(Cream(), Alpha), 0.0f, LabelW - 14.0f);
	P.Bar(Pos + FVector2f(LabelW, -9.0f), FVector2f(Width - LabelW, 18.0f), Value, Fade(Colour, Alpha));
}

/** The picker is a column down the right hand side of the menu. The level cards use what is left of the width. */
const float GaragePanelW = 470.0f;

float GaragePanelX(const FPainter& P)
{
	return P.W - GaragePanelW - 50.0f;
}

void DrawGarageMenu(FPainter& P, const FTotalledHudState& St)
{
	const FHudGarageState& G = St.Garage;
	if (G.Vehicles.Num() == 0)
	{
		return;
	}
	const FHudMenuVehicle& V = G.Vehicles[FMath::Clamp(G.Index, 0, G.Vehicles.Num() - 1)];
	const float T = St.PhaseTime;
	const float Appear = FMath::Max(0.0f, Pop(T - 0.7f, 0.4f));
	if (Appear <= 0.0f)
	{
		return;
	}
	const float Deny = Decay(G.DenyAge, 0.5f);
	const float Shake = FMath::Sin(G.DenyAge * 70.0f) * 9.0f * Deny;
	const float PW = GaragePanelW;
	const FVector2f PanelPos(GaragePanelX(P) + Shake, 340.0f);
	const FVector2f PanelSize(PW, 614.0f);
	const FLinearColor Frame = V.bLocked ? FMath::Lerp(Rgb(150, 140, 190), Red(), Deny) : Yellow();

	FGroupScope Scope(P, PanelPos + PanelSize * 0.5f, Appear);
	P.Panel(PanelPos, PanelSize, Navy(0.96f), V.bLocked ? Rgb(120, 112, 170) : Cyan());

	// The picture: the real model turning in its studio, filmed by the game.
	const FVector2f PicPos = PanelPos + FVector2f(14.0f, 14.0f);
	const FVector2f PicSize(PW - 28.0f, 230.0f);
	P.Rect(PicPos - FVector2f(4.0f, 4.0f), PicSize + FVector2f(8.0f, 8.0f), Frame);
	P.Rect(PicPos, PicSize, Rgb(30, 22, 70));
	P.Image(P.Picture, PicPos, PicSize);
	P.PillRect(PicPos + FVector2f(10.0f, 10.0f), FVector2f(150.0f, 34.0f), Ink(0.8f));
	P.Body(TEXT("YOUR RIDE"), PicPos + FVector2f(85.0f, 27.0f), 20.0f, Frame);
	if (V.bLocked)
	{
		DrawPadlock(P, PicPos + FVector2f(PicSize.X - 44.0f, PicSize.Y - 46.0f), 52.0f, Frame, Navy());
	}

	// Name and blurb.
	const float NameK = 1.0f + 0.18f * Decay(G.MoveAge, 0.3f);
	{
		FTextStyle Style;
		Style.MaxWidth = PW - 48.0f;
		Style.K = NameK;
		P.Text(V.Name, PanelPos + FVector2f(PW * 0.5f, 288.0f), 40.0f, V.bLocked ? Rgb(190, 182, 230) : FLinearColor::White, Style);
	}
	P.Body(V.Blurb, PanelPos + FVector2f(PW * 0.5f, 332.0f), 20.0f, Cream(0.9f), 0.5f, PW - 44.0f);

	// Stats.
	const float BarW = PW - 60.0f;
	const float Alpha = V.bLocked ? 0.7f : 1.0f;
	DrawVehicleStat(P, PanelPos + FVector2f(30.0f, 378.0f), BarW, TEXT("SPEED"), V.Speed, Orange(), Alpha);
	DrawVehicleStat(P, PanelPos + FVector2f(30.0f, 414.0f), BarW, TEXT("HANDLING"), V.Handling, Cyan(), Alpha);
	DrawVehicleStat(P, PanelPos + FVector2f(30.0f, 450.0f), BarW, TEXT("SMASH"), V.Smash, Pink(), Alpha);
	DrawVehicleStat(P, PanelPos + FVector2f(30.0f, 486.0f), BarW, TEXT("TOUGH"), V.Tough, Green(), Alpha);

	// Status: ready, or exactly what opens it.
	const FVector2f BoxPos = PanelPos + FVector2f(18.0f, 512.0f);
	const FVector2f BoxSize(PW - 36.0f, 68.0f);
	if (V.bLocked)
	{
		const FLinearColor Medal = MedalColour(V.RequirementMedal);
		P.RoundRect(BoxPos, BoxSize, FMath::Lerp(Rgb(40, 26, 84), Rgb(120, 24, 44), Deny));
		DrawPadlock(P, BoxPos + FVector2f(40.0f, 36.0f), 40.0f, Medal, Rgb(40, 26, 84));
		// The medal it needs, in that medal's colour and as large as the box allows.
		P.Display(TEXT("LOCKED"), BoxPos + FVector2f(78.0f, 19.0f), 24.0f, FLinearColor::White, 0.0f);
		P.Body(V.Requirement, BoxPos + FVector2f(78.0f, 47.0f), 25.0f, Medal, 0.0f, BoxSize.X - 92.0f);
	}
	else
	{
		P.RoundRect(BoxPos, BoxSize, Rgb(22, 70, 60));
		// How to start is in the prompt row along the bottom, so this only has to say it can be driven.
		P.Display(TEXT("READY TO DRIVE"), BoxPos + FVector2f(BoxSize.X * 0.5f, 34.0f), 36.0f, Green(), 0.5f, BoxSize.X - 40.0f);
	}

	// One pip per vehicle.
	{
		const int32 Count = G.Vehicles.Num();
		const float Gap = 34.0f;
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector2f C(PanelPos.X + PW * 0.5f + (i - (Count - 1) * 0.5f) * Gap, PanelPos.Y + 596.0f);
			const bool bSel = i == G.Index;
			P.Disc(C, bSel ? 11.0f : 8.0f, Ink());
			P.Disc(C, bSel ? 8.0f : 5.0f, bSel ? Yellow() : (G.Vehicles[i].bLocked ? Rgb(90, 80, 140) : Cream()));
		}
	}
}

void DrawGarageResults(FPainter& P, const FTotalledHudState& St)
{
	const FHudGarageState& G = St.Garage;
	if (St.Medal.IsEmpty())
	{
		return;
	}
	const float Age = St.MedalAge;

	// News of an unlock: a slim banner along the very top, clear of the total.
	if (!G.UnlockedName.IsEmpty() && Age > 0.5f)
	{
		const float A = Age - 0.5f;
		const FVector2f Centre(P.W * 0.5f, 36.0f);
		const FString Head = TEXT("NEW VEHICLE UNLOCKED");
		const float HeadW = P.TextWidth(Head, 28.0f);
		const float NameW = FMath::Min(P.TextWidth(G.UnlockedName, 32.0f), 620.0f);
		const float Total = HeadW + 26.0f + NameW;
		const float Flash = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 11.0f);
		FGroupScope Scope(P, Centre, FMath::Max(0.0f, Pop(A, 0.45f)), FMath::Sin(A * 24.0f) * 2.5f * Decay(A, 0.6f));
		P.PillRect(Centre - FVector2f(Total * 0.5f + 40.0f, 30.0f), FVector2f(Total + 80.0f, 60.0f), Ink(0.9f));
		P.PillRect(Centre - FVector2f(Total * 0.5f + 35.0f, 25.0f), FVector2f(Total + 70.0f, 50.0f), FMath::Lerp(Pink(), Orange(), Flash));
		P.Display(Head, Centre + FVector2f(-Total * 0.5f, 0.0f), 28.0f, FLinearColor::White, 0.0f);
		P.Display(G.UnlockedName, Centre + FVector2f(-Total * 0.5f + HeadW + 26.0f, 0.0f), 32.0f, Yellow(), 0.0f, 620.0f);
	}

	// What to aim for next: bottom left, under the skill shots, where nothing else is drawn.
	if (!G.NextName.IsEmpty() && Age > 0.9f)
	{
		const float Appear = FMath::Max(0.0f, Pop(Age - 0.9f, 0.4f));
		// Narrow enough to stay clear of the prompt row beside it.
		const FVector2f Size(372.0f, 136.0f);
		const FVector2f Pos(50.0f, P.H - 40.0f - Size.Y);
		FGroupScope Scope(P, Pos + Size * 0.5f, Appear);
		P.Panel(Pos, Size, Navy(0.92f), MedalColour(G.NextMedal));
		DrawPadlock(P, Pos + FVector2f(44.0f, 42.0f), 36.0f, MedalColour(G.NextMedal), Navy());
		P.Body(TEXT("NEXT VEHICLE"), Pos + FVector2f(78.0f, 32.0f), 20.0f, Cream(), 0.0f);
		P.Display(G.NextName, Pos + FVector2f(24.0f, 74.0f), 30.0f, FLinearColor::White, 0.0f, Size.X - 48.0f);
		P.Body(G.NextRequirement, Pos + FVector2f(24.0f, 108.0f), 21.0f, MedalColour(G.NextMedal), 0.0f, Size.X - 48.0f);
	}
}
