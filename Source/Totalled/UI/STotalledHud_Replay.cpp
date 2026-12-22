#include "UI/STotalledHud.h"
#include "Game/TotalledReplayHud.h"

#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

// The replay overlay is kept small and at the edges of the screen so it never hides the wreckage.

namespace
{
	FLinearColor ReplayRgb(int32 R, int32 G, int32 B, float A = 1.0f)
	{
		FLinearColor Out = FLinearColor::FromSRGBColor(FColor(R, G, B));
		Out.A = A;
		return Out;
	}

	FLinearColor RInk(float A = 1.0f) { return ReplayRgb(16, 8, 44, A); }
	FLinearColor RCream(float A = 1.0f) { return ReplayRgb(255, 246, 214, A); }
	FLinearColor RYellow(float A = 1.0f) { return ReplayRgb(255, 214, 20, A); }
	FLinearColor ROrange(float A = 1.0f) { return ReplayRgb(255, 122, 20, A); }
	FLinearColor RRed(float A = 1.0f) { return ReplayRgb(255, 50, 70, A); }
	FLinearColor RCyan(float A = 1.0f) { return ReplayRgb(30, 222, 255, A); }

	struct FReplayKeyItem
	{
		FString Key;
		FString Label;
	};

	/** A cut-down copy of the main HUD painter: same 1920x1080 design units, fonts and text treatment. */
	struct FReplayPainter
	{
		FSlateWindowElementList& Out;
		const FGeometry& Geo;
		int32 Layer;
		float S;
		float W;
		float H;
		double Now;
		bool bGamepad;
		const FSlateBrush* Solid;
		const FSlateBrush* Round;
		const FSlateBrush* Pill;
		TSharedPtr<const FCompositeFont> DisplayFont;
		TSharedPtr<const FCompositeFont> BodyFont;
		TSharedRef<FSlateFontMeasure> Measure;

		FReplayPainter(FSlateWindowElementList& InOut, const FGeometry& InGeo, int32 InLayer, const FSlateBrush* InSolid, const FSlateBrush* InRound, const FSlateBrush* InPill,
			const TSharedPtr<const FCompositeFont>& InDisplay, const TSharedPtr<const FCompositeFont>& InBody, bool bInGamepad)
			: Out(InOut)
			, Geo(InGeo)
			, Layer(InLayer)
			, S(InGeo.GetLocalSize().Y / 1080.0f)
			, W(InGeo.GetLocalSize().X / (InGeo.GetLocalSize().Y / 1080.0f))
			, H(1080.0f)
			, Now(FPlatformTime::Seconds())
			, bGamepad(bInGamepad)
			, Solid(InSolid)
			, Round(InRound)
			, Pill(InPill)
			, DisplayFont(InDisplay)
			, BodyFont(InBody)
			, Measure(FSlateApplication::Get().GetRenderer()->GetFontMeasureService())
		{
		}

		FPaintGeometry MakeGeo(const FVector2f& Pos, const FVector2f& Size) const
		{
			return Geo.ToPaintGeometry(Size, FSlateLayoutTransform(S, Pos * S));
		}

		void Box(const FSlateBrush* Brush, const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour)
		{
			if (Colour.A > 0.003f)
			{
				FSlateDrawElement::MakeBox(Out, Layer++, MakeGeo(Pos, Size), Brush, ESlateDrawEffect::None, Colour);
			}
		}

		void Rect(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour) { Box(Solid, Pos, Size, Colour); }
		void RoundRect(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour) { Box(Round, Pos, Size, Colour); }
		void PillRect(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour) { Box(Pill, Pos, Size, Colour); }
		void Disc(const FVector2f& Centre, float Radius, const FLinearColor& Colour) { PillRect(Centre - FVector2f(Radius, Radius), FVector2f(Radius * 2.0f, Radius * 2.0f), Colour); }

		FSlateFontInfo MakeFont(bool bDisplay, float Size, int32 Outline, float Alpha) const
		{
			return FSlateFontInfo(bDisplay ? DisplayFont : BodyFont, Size, NAME_None, FFontOutlineSettings(Outline, FLinearColor(0.0f, 0.0f, 0.0f, Alpha)));
		}

		float TextWidth(const FString& Str, float Size, bool bDisplay) const
		{
			return static_cast<float>(Measure->Measure(Str, MakeFont(bDisplay, FMath::Max(8.0f, FMath::RoundToFloat(Size)), 0, 1.0f), 1.0f).X);
		}

		/** Vertical centre at Anchor.Y, the Align fraction of the width at Anchor.X. Returns the width drawn. */
		float Text(const FString& Str, const FVector2f& Anchor, float Size, const FLinearColor& Colour, float Align, bool bDisplay, bool bOutline = true)
		{
			if (Str.IsEmpty() || Colour.A <= 0.003f)
			{
				return 0.0f;
			}
			const float FontSize = FMath::Max(8.0f, FMath::RoundToFloat(Size));
			const int32 Outline = bOutline ? FMath::Max(2, FMath::RoundToInt(FontSize * (bDisplay ? 0.09f : 0.12f))) : 0;
			const FSlateFontInfo Font = MakeFont(bDisplay, FontSize, Outline, Colour.A);
			const FVector2D Measured = Measure->Measure(Str, Font, 1.0f);
			const FVector2f Dim(static_cast<float>(Measured.X), static_cast<float>(Measured.Y));
			const FVector2f TopLeft = Anchor - FVector2f(Dim.X * Align, Dim.Y * 0.5f);
			if (bOutline)
			{
				const FVector2f Offset(FontSize * 0.03f + 2.0f, FontSize * 0.07f + 2.0f);
				FSlateDrawElement::MakeText(Out, Layer++, MakeGeo(TopLeft + Offset, Dim), Str, Font, ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, 0.45f * Colour.A));
			}
			FSlateDrawElement::MakeText(Out, Layer++, MakeGeo(TopLeft, Dim), Str, Font, ESlateDrawEffect::None, Colour);
			return Dim.X;
		}

		float Body(const FString& Str, const FVector2f& Anchor, float Size, const FLinearColor& Colour, float Align = 0.0f) { return Text(Str, Anchor, Size, Colour, Align, false); }
		float Display(const FString& Str, const FVector2f& Anchor, float Size, const FLinearColor& Colour, float Align = 0.0f) { return Text(Str, Anchor, Size, Colour, Align, true); }
		/** Dark lettering for light chips: no outline and no shadow, which would close the letters up. */
		float Plain(const FString& Str, const FVector2f& Anchor, float Size, const FLinearColor& Colour, float Align = 0.5f, bool bDisplay = false) { return Text(Str, Anchor, Size, Colour, Align, bDisplay, false); }

		static FLinearColor ButtonColour(const FString& Key)
		{
			if (Key == TEXT("A")) { return ReplayRgb(60, 196, 84); }
			if (Key == TEXT("B")) { return ReplayRgb(236, 58, 58); }
			if (Key == TEXT("X")) { return ReplayRgb(58, 122, 238); }
			return ReplayRgb(250, 202, 28);
		}

		bool IsFaceButton(const FString& Key) const
		{
			return bGamepad && Key.Len() == 1 && FString(TEXT("ABXY")).Contains(Key);
		}

		float KeyWidth(const FString& Key, float U) const
		{
			return IsFaceButton(Key) ? 36.0f * U : TextWidth(Key, 21.0f * U, false) + 22.0f * U;
		}

		/** A button disc or key cap, centred at Centre. */
		void KeyCap(const FString& Key, const FVector2f& Centre, float U, float Alpha)
		{
			const FLinearColor InkA = RInk(Alpha);
			if (IsFaceButton(Key))
			{
				Disc(Centre, 20.0f * U, InkA);
				Disc(Centre, 18.0f * U, ButtonColour(Key) * FLinearColor(1, 1, 1, Alpha));
				if (Key == TEXT("Y"))
				{
					Plain(Key, Centre, 23.0f * U, InkA);
				}
				else
				{
					Body(Key, Centre, 22.0f * U, FLinearColor(1, 1, 1, Alpha), 0.5f);
				}
				return;
			}
			const FVector2f Size(KeyWidth(Key, U), 34.0f * U);
			RoundRect(Centre - Size * 0.5f - FVector2f(2.0f, 2.0f), Size + FVector2f(4.0f, 4.0f), InkA);
			RoundRect(Centre - Size * 0.5f, Size, RCream(Alpha));
			Plain(Key, Centre, 21.0f * U, InkA);
		}

		/** Width of a row of "[key] label" items. */
		float RowWidth(const TArray<FReplayKeyItem>& Items, float U) const
		{
			float Total = 0.0f;
			for (const FReplayKeyItem& Item : Items)
			{
				Total += KeyWidth(Item.Key, U) + 8.0f * U + TextWidth(Item.Label, 22.0f * U, false) + 22.0f * U;
			}
			return FMath::Max(0.0f, Total - 22.0f * U);
		}

		/** Draws the row starting at Left with its vertical centre at Y. */
		void Row(const TArray<FReplayKeyItem>& Items, float Left, float Y, float U, float Alpha)
		{
			float X = Left;
			for (const FReplayKeyItem& Item : Items)
			{
				const float KW = KeyWidth(Item.Key, U);
				KeyCap(Item.Key, FVector2f(X + KW * 0.5f, Y), U, Alpha);
				X += KW + 8.0f * U;
				X += Body(Item.Label, FVector2f(X, Y), 22.0f * U, FLinearColor(1, 1, 1, Alpha)) + 22.0f * U;
			}
		}

		/** Play triangle drawn from thin slices, so it needs no glyph from the font. */
		void PlayIcon(const FVector2f& Centre, float Size, const FLinearColor& Colour)
		{
			const int32 Slices = 7;
			const float SliceH = Size / Slices;
			for (int32 i = 0; i < Slices; ++i)
			{
				const float Mid = (i + 0.5f) / Slices;
				const float Len = Size * 0.9f * (1.0f - FMath::Abs(Mid - 0.5f) * 2.0f);
				Rect(FVector2f(Centre.X - Size * 0.4f, Centre.Y - Size * 0.5f + i * SliceH), FVector2f(FMath::Max(Len, 1.0f), SliceH + 0.5f), Colour);
			}
		}

		void PauseIcon(const FVector2f& Centre, float Size, const FLinearColor& Colour)
		{
			Rect(FVector2f(Centre.X - Size * 0.38f, Centre.Y - Size * 0.5f), FVector2f(Size * 0.27f, Size), Colour);
			Rect(FVector2f(Centre.X + Size * 0.11f, Centre.Y - Size * 0.5f), FVector2f(Size * 0.27f, Size), Colour);
		}
	};

	FString SpeedText(float Speed)
	{
		if (Speed < 0.2f)
		{
			return TEXT("0.1x");
		}
		if (Speed < 0.3f)
		{
			return TEXT("0.25x");
		}
		if (Speed < 0.7f)
		{
			return TEXT("0.5x");
		}
		return Speed < 1.5f ? TEXT("1x") : TEXT("2x");
	}
}

int32 STotalledHud::PaintReplay(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
{
	if (!State.IsValid() || !State->Replay.IsValid())
	{
		return LayerId;
	}
	const FTotalledHudState& St = *State;
	const FTotalledReplayHud& R = *St.Replay;
	FReplayPainter P(OutDrawElements, AllottedGeometry, LayerId, &SolidBrush, &RoundBrush, &PillBrush, DisplayFont, BodyFont, St.bGamepad);

	// ------------------------------------------------------------ results screen: offer the replay
	if (St.Phase == ETotalledPhase::Results && St.bShowResultPrompts && R.bAvailable && !R.bOpen)
	{
		// The replay button sits in the main prompt row with retry and menu (see ResultPrompts in STotalledHud.cpp).
		return P.Layer;
	}

	if (St.Phase != ETotalledPhase::Replay || !R.bOpen)
	{
		return P.Layer;
	}

	const float FadeIn = FMath::Clamp(R.OpenAge * 4.0f, 0.0f, 1.0f);

	// ------------------------------------------------------------ saving: a short note at the top, even on a clean screen
	if (!R.SaveMessage.IsEmpty() && (R.bSaving || R.SaveMessageAge < 2.6f))
	{
		const float Alpha = R.bSaving ? 1.0f : FMath::Clamp((2.6f - R.SaveMessageAge) * 3.0f, 0.0f, 1.0f) * FMath::Clamp(R.SaveMessageAge * 8.0f, 0.0f, 1.0f);
		const FString Note = R.bSaving ? FString(TEXT("SAVING")) + FString::ChrN(1 + FMath::FloorToInt32(static_cast<float>(FMath::Fmod(P.Now, 0.9)) / 0.3f), TEXT('.')) : R.SaveMessage;
		const bool bGood = R.SaveMessage == TEXT("REPLAY SAVED");
		const FLinearColor Fill = R.bSaving ? RCyan(Alpha) : (R.bSaveMessageBad ? RRed(Alpha) : (bGood ? ReplayRgb(40, 190, 90, Alpha) : RCream(Alpha)));
		const float TW = P.TextWidth(R.bSaving ? FString(TEXT("SAVING...")) : Note, 30.0f, true);
		const FVector2f Size(TW + 64.0f, 62.0f);
		const FVector2f Centre(P.W * 0.5f, 126.0f);
		P.PillRect(Centre - Size * 0.5f - FVector2f(4.0f, 4.0f), Size + FVector2f(8.0f, 8.0f), RInk(Alpha));
		P.PillRect(Centre - Size * 0.5f, Size, Fill);
		if (R.bSaveMessageBad)
		{
			P.Display(Note, Centre, 30.0f, FLinearColor(1, 1, 1, Alpha), 0.5f);
		}
		else
		{
			P.Plain(Note, Centre, 30.0f, RInk(Alpha), 0.5f, true);
		}
	}

	// ------------------------------------------------------------ clean screen: only a brief reminder of how to undo it
	if (R.bClean)
	{
		const float Alpha = FMath::Clamp(2.5f - R.CleanAge, 0.0f, 1.0f);
		if (Alpha > 0.0f)
		{
			const TArray<FReplayKeyItem> Items = { { St.Options.Label(ETotalledAction::ReplayHideHud, St.bGamepad), TEXT("SHOW HUD") } };
			const float RW = P.RowWidth(Items, 1.0f);
			P.PillRect(FVector2f(P.W - 40.0f - RW - 28.0f, 1030.0f - 24.0f), FVector2f(RW + 28.0f, 48.0f), RInk(0.62f * Alpha));
			P.Row(Items, P.W - 40.0f - RW - 14.0f, 1030.0f, 1.0f, Alpha);
		}
		return P.Layer;
	}

	// ------------------------------------------------------------ top left: what this is and which camera
	{
		const float Y = 50.0f;
		const float Blink = R.bPlaying ? (FMath::Fmod(static_cast<float>(P.Now), 1.0f) < 0.6f ? 1.0f : 0.25f) : 1.0f;
		const FString Cam = R.CameraName;
		const float TitleW = P.TextWidth(TEXT("REPLAY"), 28.0f, true);
		const float CamW = P.TextWidth(Cam, 24.0f, false);
		const float Width = 22.0f + 16.0f + 12.0f + TitleW + 16.0f + CamW + 22.0f;
		P.PillRect(FVector2f(36.0f, Y - 25.0f), FVector2f(Width, 50.0f), RInk(0.6f * FadeIn));
		P.Disc(FVector2f(36.0f + 22.0f + 8.0f, Y), 8.0f, RRed(Blink * FadeIn));
		float X = 36.0f + 22.0f + 16.0f + 12.0f;
		X += P.Display(TEXT("REPLAY"), FVector2f(X, Y), 28.0f, RCream(FadeIn)) + 16.0f;
		const float CamPop = FMath::Clamp(R.CameraAge * 5.0f, 0.0f, 1.0f);
		P.Body(Cam, FVector2f(X, Y), 24.0f, FMath::Lerp(FLinearColor::White, RYellow(), CamPop) * FLinearColor(1, 1, 1, FadeIn));
		// Camera dots: which of the set is in use.
		for (int32 i = 0; i < R.CameraCount; ++i)
		{
			const bool bOn = i == R.CameraIndex;
			P.Disc(FVector2f(36.0f + 26.0f + i * 16.0f, Y + 38.0f), bOn ? 5.0f : 3.5f, bOn ? RYellow(FadeIn) : RCream(0.45f * FadeIn));
		}
		if (!R.CameraHint.IsEmpty())
		{
			const float HintAlpha = FadeIn * (0.55f + 0.45f * FMath::Clamp(3.0f - R.CameraAge, 0.0f, 1.0f));
			P.Body(R.CameraHint, FVector2f(36.0f + 26.0f + R.CameraCount * 16.0f + 8.0f, Y + 38.0f), 18.0f, RCream(HintAlpha));
		}
	}

	// ------------------------------------------------------------ top right: whose replay this is, for one opened from the REPLAYS screen
	if (R.bFromFile)
	{
		const float Y = 50.0f;
		const FString Score = R.FileScore;
		const float LevelW = P.TextWidth(R.FileLevel, 26.0f, true);
		const float ScoreW = P.TextWidth(Score, 24.0f, false);
		const float DateW = P.TextWidth(R.FileDate, 20.0f, false);
		const float Width = 24.0f + LevelW + 18.0f + ScoreW + 18.0f + DateW + 24.0f;
		const float Left = P.W - 36.0f - Width;
		P.PillRect(FVector2f(Left, Y - 25.0f), FVector2f(Width, 50.0f), RInk(0.6f * FadeIn));
		float X = Left + 24.0f;
		X += P.Display(R.FileLevel, FVector2f(X, Y), 26.0f, RCyan(FadeIn)) + 18.0f;
		X += P.Body(Score, FVector2f(X, Y), 24.0f, RYellow(FadeIn)) + 18.0f;
		P.Body(R.FileDate, FVector2f(X, Y), 20.0f, RCream(0.85f * FadeIn));
		P.Body(TEXT("SAVED REPLAY"), FVector2f(P.W - 36.0f - 20.0f, Y + 38.0f), 18.0f, RCream(0.7f * FadeIn), 1.0f);
	}

	// ------------------------------------------------------------ bottom: timeline, play state, time and speed
	const float BarY = 1052.0f;
	const float BarL = 40.0f;
	const float BarR = P.W - 40.0f;
	const float BarW = BarR - BarL;
	const float T01 = FMath::Clamp(R.Time / FMath::Max(R.Length, 0.01f), 0.0f, 1.0f);
	{
		P.PillRect(FVector2f(BarL - 3.0f, BarY - 6.0f), FVector2f(BarW + 6.0f, 12.0f), RInk(0.7f * FadeIn));
		P.PillRect(FVector2f(BarL, BarY - 3.0f), FVector2f(BarW, 6.0f), RCream(0.28f * FadeIn));
		P.PillRect(FVector2f(BarL, BarY - 3.0f), FVector2f(FMath::Max(6.0f, BarW * T01), 6.0f), RYellow(FadeIn));
		if (R.Impact01 >= 0.0f)
		{
			P.Rect(FVector2f(BarL + BarW * R.Impact01 - 2.0f, BarY - 11.0f), FVector2f(4.0f, 22.0f), ROrange(FadeIn));
		}
		for (const float B : R.Blasts01)
		{
			P.Disc(FVector2f(BarL + BarW * FMath::Clamp(B, 0.0f, 1.0f), BarY), 5.0f, RRed(FadeIn));
		}
		P.Disc(FVector2f(BarL + BarW * T01, BarY), 10.0f, RInk(FadeIn));
		P.Disc(FVector2f(BarL + BarW * T01, BarY), 7.0f, FLinearColor(1, 1, 1, FadeIn));
	}

	const float RowY = 1012.0f;
	{
		float X = BarL;
		const float IconSize = 22.0f;
		const FVector2f IconCentre(X + 22.0f, RowY);
		P.Disc(IconCentre, 20.0f, RInk(0.6f * FadeIn));
		if (R.Rate < 0.0f)
		{
			P.Body(TEXT("<<"), IconCentre, 22.0f, RCyan(FadeIn), 0.5f);
		}
		else if (R.bPlaying)
		{
			P.PlayIcon(IconCentre + FVector2f(2.0f, 0.0f), IconSize * 0.8f, FLinearColor(1, 1, 1, FadeIn));
		}
		else
		{
			P.PauseIcon(IconCentre, IconSize * 0.7f, FLinearColor(1, 1, 1, FadeIn));
		}
		X += 52.0f;

		const FString Time = FString::Printf(TEXT("%.1f / %.1fs"), R.Time, R.Length);
		X += P.Body(Time, FVector2f(X, RowY), 22.0f, RCream(FadeIn)) + 16.0f;

		const float SpeedPop = 1.0f + 0.25f * FMath::Clamp(1.0f - R.SpeedAge * 4.0f, 0.0f, 1.0f);
		const FString Speed = SpeedText(R.Speed);
		const float SW = P.TextWidth(Speed, 22.0f * SpeedPop, true);
		const bool bSlow = R.Speed < 0.99f;
		P.PillRect(FVector2f(X, RowY - 17.0f * SpeedPop), FVector2f(SW + 24.0f, 34.0f * SpeedPop), (bSlow ? RYellow() : RCream()) * FLinearColor(1, 1, 1, FadeIn));
		P.Plain(Speed, FVector2f(X + 12.0f, RowY), 22.0f * SpeedPop, RInk(FadeIn), 0.0f, true);
		X += SW + 24.0f + 14.0f;

		FString StateText;
		if (R.Rate < 0.0f)
		{
			StateText = TEXT("REWIND");
		}
		else if (R.Rate > R.Speed + 0.01f && R.bPlaying)
		{
			StateText = TEXT("FAST FORWARD");
		}
		else if (R.bAtEnd && !R.bPlaying)
		{
			StateText = TEXT("END");
		}
		else if (!R.bPlaying)
		{
			StateText = TEXT("PAUSED");
		}
		P.Body(StateText, FVector2f(X, RowY), 20.0f, RCyan(FadeIn));
	}

	// ------------------------------------------------------------ bottom right: compact legend
	{
		// Every key comes from the player's bindings (St.Options), so a rebound button is named correctly here.
		const bool bPad = St.bGamepad;
		auto Key = [&St, bPad](ETotalledAction Action) { return St.Options.Label(Action, bPad); };
		auto IsDefault = [&St, bPad](ETotalledAction Action)
		{
			const TotalledInput::FActionInfo& Info = TotalledInput::Info(Action);
			return St.Options.Label(Action, bPad) == TotalledInput::KeyLabel(bPad ? Info.DefaultPad : Info.DefaultKey);
		};
		TArray<FReplayKeyItem> Items;
		Items.Add({ Key(ETotalledAction::ReplayPlay), R.bAtEnd && !R.bPlaying ? TEXT("AGAIN") : (R.bPlaying ? TEXT("PAUSE") : TEXT("PLAY")) });
		FString CameraKeys = bPad ? Key(ETotalledAction::ReplayPrevCamera) + TEXT("/") + Key(ETotalledAction::ReplayNextCamera) : Key(ETotalledAction::ReplayNextCamera);
		if (!bPad)
		{
			CameraKeys += TEXT(" / 1-7");
		}
		Items.Add({ CameraKeys, TEXT("CAMERA") });
		const bool bDefaultCross = IsDefault(ETotalledAction::ReplayFaster) && IsDefault(ETotalledAction::ReplaySlower) && IsDefault(ETotalledAction::ReplayRewind) && IsDefault(ETotalledAction::ReplayForward);
		if (bDefaultCross)
		{
			Items.Add({ bPad ? TEXT("D-PAD") : TEXT("ARROWS"), TEXT("SPEED / REWIND") });
		}
		else
		{
			Items.Add({ Key(ETotalledAction::ReplaySlower) + TEXT("/") + Key(ETotalledAction::ReplayFaster), TEXT("SPEED") });
			Items.Add({ Key(ETotalledAction::ReplayRewind) + TEXT("/") + Key(ETotalledAction::ReplayForward), TEXT("REWIND") });
		}
		Items.Add({ Key(ETotalledAction::ReplayRestart), TEXT("RESTART") });
		Items.Add({ Key(ETotalledAction::ReplayHideHud), TEXT("CLEAN") });
		if (!R.bFromFile)
		{
			// A replay opened from the REPLAYS screen is on disk already.
			Items.Add({ Key(ETotalledAction::ReplaySave), TEXT("SAVE") });
		}
		Items.Add({ Key(ETotalledAction::ReplayExit), TEXT("BACK") });
		// As large as fits beside the time read-out on the left.
		const float Room = BarW - 470.0f;
		const float U = FMath::Clamp(Room / FMath::Max(P.RowWidth(Items, 1.0f) + 32.0f, 1.0f), 0.7f, 1.0f);
		const float RW = P.RowWidth(Items, U);
		const float Left = BarR - RW;
		P.PillRect(FVector2f(Left - 16.0f, RowY - 24.0f), FVector2f(RW + 32.0f, 48.0f), RInk(0.62f * FadeIn));
		P.Row(Items, Left, RowY, U, FadeIn);
	}

	return P.Layer;
}
