#include "UI/STotalledHud.h"
#include "Engine/Texture.h"

#include "Game/TotalledReplayHud.h"

#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

namespace
{
	constexpr float DesignHeight = 1080.0f;
	constexpr int32 MaxVisibleTallyLines = 8;

	// ---------------------------------------------------------------- colours

	FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1.0f)
	{
		FLinearColor Out = FLinearColor::FromSRGBColor(FColor(R, G, B));
		Out.A = A;
		return Out;
	}

	FLinearColor Fade(FLinearColor Colour, float Alpha)
	{
		Colour.A *= Alpha;
		return Colour;
	}

	FLinearColor Ink(float A = 1.0f) { return Rgb(16, 8, 44, A); }
	FLinearColor Cream(float A = 1.0f) { return Rgb(255, 246, 214, A); }
	FLinearColor Yellow(float A = 1.0f) { return Rgb(255, 214, 20, A); }
	FLinearColor Orange(float A = 1.0f) { return Rgb(255, 122, 20, A); }
	FLinearColor Red(float A = 1.0f) { return Rgb(255, 50, 70, A); }
	FLinearColor Pink(float A = 1.0f) { return Rgb(255, 64, 176, A); }
	FLinearColor Cyan(float A = 1.0f) { return Rgb(30, 222, 255, A); }
	FLinearColor Green(float A = 1.0f) { return Rgb(72, 236, 104, A); }
	FLinearColor Purple(float A = 1.0f) { return Rgb(120, 60, 230, A); }
	FLinearColor Navy(float A = 1.0f) { return Rgb(30, 20, 84, A); }

	FLinearColor MedalColour(const FString& Medal)
	{
		if (Medal == TEXT("BRONZE")) { return Rgb(214, 128, 52); }
		if (Medal == TEXT("SILVER")) { return Rgb(206, 212, 226); }
		if (Medal == TEXT("GOLD")) { return Rgb(255, 202, 32); }
		if (Medal == TEXT("PLATINUM")) { return Rgb(140, 238, 255); }
		return Rgb(120, 120, 140);
	}

	// ---------------------------------------------------------------- animation curves

	float Sat(float X) { return FMath::Clamp(X, 0.0f, 1.0f); }

	float EaseOutCubic(float T)
	{
		const float U = 1.0f - Sat(T);
		return 1.0f - U * U * U;
	}

	float EaseInCubic(float T)
	{
		T = Sat(T);
		return T * T * T;
	}

	/** Overshoots 1 then settles: the classic arcade pop. */
	float EaseOutBack(float T)
	{
		const float C1 = 1.70158f;
		const float U = Sat(T) - 1.0f;
		return 1.0f + (C1 + 1.0f) * U * U * U + C1 * U * U;
	}

	float EaseOutElastic(float T)
	{
		T = Sat(T);
		if (T <= 0.0f || T >= 1.0f)
		{
			return T;
		}
		return FMath::Pow(2.0f, -10.0f * T) * FMath::Sin((T * 10.0f - 0.75f) * (2.0f * PI / 3.0f)) + 1.0f;
	}

	/** 0 at age 0, overshoots, settles at 1. Negative age gives 0. */
	float Pop(float Age, float Duration)
	{
		return Age <= 0.0f ? 0.0f : EaseOutBack(Age / Duration);
	}

	/** 1 at age 0 falling to 0 at Duration. */
	float Decay(float Age, float Duration)
	{
		return 1.0f - Sat(Age / Duration);
	}

	// ---------------------------------------------------------------- text helpers

	FString Money(int64 Value, bool bPlus = false)
	{
		const FString Digits = FString::Printf(TEXT("%lld"), FMath::Abs(Value));
		FString Grouped;
		for (int32 Index = 0; Index < Digits.Len(); ++Index)
		{
			if (Index > 0 && (Digits.Len() - Index) % 3 == 0)
			{
				Grouped.AppendChar(TEXT(','));
			}
			Grouped.AppendChar(Digits[Index]);
		}
		const TCHAR* Sign = Value < 0 ? TEXT("-") : (bPlus ? TEXT("+") : TEXT(""));
		return FString::Printf(TEXT("%s\u00A3%s"), Sign, *Grouped);
	}

	/** Transform that scales and rotates everything drawn while it is active (card pops, badge slams). */
	struct FGroup
	{
		bool bActive = false;
		FVector2f Pivot = FVector2f::ZeroVector;
		float K = 1.0f;
		float Angle = 0.0f;
	};

	struct FTextStyle
	{
		float Align = 0.5f;
		bool bDisplay = true;
		/** Shrinks the font size so the text fits this width. 0 means no limit. */
		float MaxWidth = 0.0f;
		bool bShadow = true;
		/** Black outline round every letter. Dark text on a light chip needs it off, or the letters close up. */
		bool bOutline = true;
		float K = 1.0f;
		float Angle = 0.0f;
	};

	struct FPromptItem
	{
		FString Key;
		FString Label;
	};

	/** Immediate-mode drawing in 1920x1080 design units; everything is scaled to the viewport. */
	struct FPainter
	{
		FSlateWindowElementList& Out;
		const FGeometry& Geo;
		int32 Layer;
		float S;
		FVector2f View;
		float W;
		float H;
		double Now;
		bool bGamepad;
		const FSlateBrush* Solid;
		const FSlateBrush* Round;
		const FSlateBrush* Pill;
		/** The vehicle preview picture, or null when there is none to show. */
		const FSlateBrush* Picture = nullptr;
		TSharedPtr<const FCompositeFont> DisplayFont;
		TSharedPtr<const FCompositeFont> BodyFont;
		TSharedRef<FSlateFontMeasure> Measure;
		FGroup Group;

		FPainter(FSlateWindowElementList& InOut, const FGeometry& InGeo, int32 InLayer, const FSlateBrush* InSolid, const FSlateBrush* InRound, const FSlateBrush* InPill,
			const TSharedPtr<const FCompositeFont>& InDisplayFont, const TSharedPtr<const FCompositeFont>& InBodyFont, bool bInGamepad)
			: Out(InOut)
			, Geo(InGeo)
			, Layer(InLayer)
			, S(InGeo.GetLocalSize().Y / DesignHeight)
			, View(InGeo.GetLocalSize() / (InGeo.GetLocalSize().Y / DesignHeight))
			, W(View.X)
			, H(View.Y)
			, Now(FPlatformTime::Seconds())
			, bGamepad(bInGamepad)
			, Solid(InSolid)
			, Round(InRound)
			, Pill(InPill)
			, DisplayFont(InDisplayFont)
			, BodyFont(InBodyFont)
			, Measure(FSlateApplication::Get().GetRenderer()->GetFontMeasureService())
		{
		}

		// ------------------------------------------------------------ geometry

		FPaintGeometry MakeGeo(const FVector2f& Pos, const FVector2f& Size, FVector2f Pivot, float K, float Angle) const
		{
			const FSlateLayoutTransform Layout(S, Pos * S);
			if (Group.bActive)
			{
				Pivot = Group.Pivot;
				K = Group.K;
				Angle = Group.Angle;
			}
			if (K == 1.0f && Angle == 0.0f)
			{
				return Geo.ToPaintGeometry(Size, Layout);
			}
			const FVector2f SafeSize(FMath::Max(Size.X, 1.0f), FMath::Max(Size.Y, 1.0f));
			const FVector2f PivotNormalized((Pivot.X - Pos.X) / SafeSize.X, (Pivot.Y - Pos.Y) / SafeSize.Y);
			const FSlateRenderTransform Render(Concatenate(FScale2f(K), FQuat2f(FMath::DegreesToRadians(Angle))));
			return Geo.ToPaintGeometry(Size, Layout, Render, PivotNormalized);
		}

		// ------------------------------------------------------------ shapes

		void Box(const FSlateBrush* Brush, const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour, float K = 1.0f, float Angle = 0.0f)
		{
			if (Colour.A <= 0.003f)
			{
				return;
			}
			FSlateDrawElement::MakeBox(Out, Layer++, MakeGeo(Pos, Size, Pos + Size * 0.5f, K, Angle), Brush, ESlateDrawEffect::None, Colour);
		}

		/** A texture drawn as a solid picture: its alpha channel is ignored. */
		void Image(const FSlateBrush* Brush, const FVector2f& Pos, const FVector2f& Size)
		{
			if (Brush)
			{
				FSlateDrawElement::MakeBox(Out, Layer++, MakeGeo(Pos, Size, Pos + Size * 0.5f, 1.0f, 0.0f), Brush, ESlateDrawEffect::IgnoreTextureAlpha, FLinearColor::White);
			}
		}

		void Rect(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour, float K = 1.0f, float Angle = 0.0f) { Box(Solid, Pos, Size, Colour, K, Angle); }
		void RoundRect(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour, float K = 1.0f, float Angle = 0.0f) { Box(Round, Pos, Size, Colour, K, Angle); }
		void PillRect(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Colour, float K = 1.0f, float Angle = 0.0f) { Box(Pill, Pos, Size, Colour, K, Angle); }

		void Disc(const FVector2f& Centre, float Radius, const FLinearColor& Colour, float K = 1.0f)
		{
			Box(Pill, Centre - FVector2f(Radius, Radius), FVector2f(Radius * 2.0f, Radius * 2.0f), Colour, K);
		}

		/** Chunky panel: drop shadow, border colour, then fill. */
		void Panel(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Fill, const FLinearColor& Border, float Alpha = 1.0f, float K = 1.0f, float Angle = 0.0f)
		{
			RoundRect(Pos + FVector2f(6.0f, 10.0f), Size, Ink(0.45f * Alpha), K, Angle);
			RoundRect(Pos - FVector2f(3.0f, 3.0f), Size + FVector2f(6.0f, 6.0f), Fade(Ink(), Alpha), K, Angle);
			RoundRect(Pos, Size, Fade(Border, Alpha), K, Angle);
			RoundRect(Pos + FVector2f(7.0f, 7.0f), Size - FVector2f(14.0f, 14.0f), Fade(Fill, Alpha), K, Angle);
		}

		/** A gradient from A to B, top to bottom or left to right. */
		void Gradient(const FVector2f& Pos, const FVector2f& Size, const FLinearColor& A, const FLinearColor& B, bool bTopToBottom)
		{
			TArray<FSlateGradientStop> Stops;
			Stops.Emplace(FVector2f::ZeroVector, A);
			Stops.Emplace(bTopToBottom ? FVector2f(0.0f, Size.Y) : FVector2f(Size.X, 0.0f), B);
			// Slate names the axis the other way round: Orient_Vertical lays its stops out left to right.
			FSlateDrawElement::MakeGradient(Out, Layer++, MakeGeo(Pos, Size, Pos + Size * 0.5f, 1.0f, 0.0f), MoveTemp(Stops), bTopToBottom ? Orient_Horizontal : Orient_Vertical);
		}

		void Bar(const FVector2f& Pos, const FVector2f& Size, float Fraction, const FLinearColor& Fill, float Glow = 0.0f)
		{
			Fraction = Sat(Fraction);
			PillRect(Pos - FVector2f(5.0f, 5.0f), Size + FVector2f(10.0f, 10.0f), Ink(0.9f));
			PillRect(Pos, Size, Rgb(52, 40, 110, 0.95f));
			if (Fraction > 0.001f)
			{
				const float FillWidth = FMath::Max(Size.Y, Size.X * Fraction);
				if (Glow > 0.0f)
				{
					PillRect(Pos - FVector2f(9.0f, 9.0f), FVector2f(FillWidth + 18.0f, Size.Y + 18.0f), Fade(Fill, 0.35f * Glow));
				}
				PillRect(Pos, FVector2f(FillWidth, Size.Y), Fill);
				PillRect(Pos + FVector2f(Size.Y * 0.18f, Size.Y * 0.12f), FVector2f(FMath::Max(0.0f, FillWidth - Size.Y * 0.36f), Size.Y * 0.28f), FLinearColor(1.0f, 1.0f, 1.0f, 0.4f));
			}
		}

		// ------------------------------------------------------------ text

		FSlateFontInfo MakeFont(bool bDisplay, float Size, int32 Outline, float Alpha) const
		{
			return FSlateFontInfo(bDisplay ? DisplayFont : BodyFont, Size, NAME_None, FFontOutlineSettings(Outline, FLinearColor(0.0f, 0.0f, 0.0f, Alpha)));
		}

		static int32 OutlineFor(float Size, bool bDisplay)
		{
			return FMath::Max(2, FMath::RoundToInt(Size * (bDisplay ? 0.09f : 0.12f)));
		}

		/** Width in design units of the text at the given font size. */
		float TextWidth(const FString& Text, float Size, bool bDisplay = true) const
		{
			const FVector2D Measured = Measure->Measure(Text, MakeFont(bDisplay, FMath::Max(8.0f, FMath::RoundToFloat(Size)), 0, 1.0f), 1.0f);
			return static_cast<float>(Measured.X);
		}

		/** Draws text with its vertical centre at Anchor.Y and the Align fraction of its width at Anchor.X. Returns the drawn width. */
		float Text(const FString& Text, const FVector2f& Anchor, float Size, const FLinearColor& Colour, const FTextStyle& Style = FTextStyle())
		{
			if (Text.IsEmpty() || Colour.A <= 0.003f)
			{
				return 0.0f;
			}
			float FontSize = Size;
			if (Style.MaxWidth > 0.0f)
			{
				const float Natural = TextWidth(Text, Size, Style.bDisplay);
				if (Natural > Style.MaxWidth)
				{
					FontSize = Size * Style.MaxWidth / Natural;
				}
			}
			FontSize = FMath::Max(8.0f, FMath::RoundToFloat(FontSize));

			const FSlateFontInfo Font = MakeFont(Style.bDisplay, FontSize, Style.bOutline ? OutlineFor(FontSize, Style.bDisplay) : 0, Colour.A);
			const FVector2D Measured = Measure->Measure(Text, Font, 1.0f);
			const FVector2f Dim(static_cast<float>(Measured.X), static_cast<float>(Measured.Y));
			const FVector2f TopLeft = Anchor - FVector2f(Dim.X * Style.Align, Dim.Y * 0.5f);

			if (Style.bShadow)
			{
				const FVector2f Offset(FontSize * 0.03f + 2.0f, FontSize * 0.07f + 2.0f);
				FSlateDrawElement::MakeText(Out, Layer++, MakeGeo(TopLeft + Offset, Dim, Anchor + Offset, Style.K, Style.Angle), Text, Font, ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, 0.45f * Colour.A));
			}
			FSlateDrawElement::MakeText(Out, Layer++, MakeGeo(TopLeft, Dim, Anchor, Style.K, Style.Angle), Text, Font, ESlateDrawEffect::None, Colour);
			return Dim.X;
		}

		float Body(const FString& Str, const FVector2f& Anchor, float Size, const FLinearColor& Colour, float Align = 0.5f, float MaxWidth = 0.0f)
		{
			FTextStyle Style;
			Style.Align = Align;
			Style.bDisplay = false;
			Style.MaxWidth = MaxWidth;
			return Text(Str, Anchor, Size, Colour, Style);
		}

		/** Dark lettering for light chips: body font with no outline and no shadow. */
		float Plain(const FString& Str, const FVector2f& Anchor, float Size, const FLinearColor& Colour, float Align = 0.5f, float MaxWidth = 0.0f)
		{
			FTextStyle Style;
			Style.Align = Align;
			Style.bDisplay = false;
			Style.MaxWidth = MaxWidth;
			Style.bOutline = false;
			Style.bShadow = false;
			return Text(Str, Anchor, Size, Colour, Style);
		}

		float Display(const FString& Str, const FVector2f& Anchor, float Size, const FLinearColor& Colour, float Align = 0.5f, float MaxWidth = 0.0f)
		{
			FTextStyle Style;
			Style.Align = Align;
			Style.MaxWidth = MaxWidth;
			return Text(Str, Anchor, Size, Colour, Style);
		}

		// ------------------------------------------------------------ prompts

		static FLinearColor ButtonColour(const FString& Key)
		{
			if (Key == TEXT("A")) { return Rgb(60, 196, 84); }
			if (Key == TEXT("B")) { return Rgb(236, 58, 58); }
			if (Key == TEXT("X")) { return Rgb(58, 122, 238); }
			return Rgb(250, 202, 28);
		}

		bool IsFaceButton(const FString& Key) const
		{
			return bGamepad && Key.Len() == 1 && FString(TEXT("ABXY")).Contains(Key);
		}

		/** A centred row of "[key] label" items on a dark pill. */
		void Prompts(const FVector2f& Centre, const TArray<FPromptItem>& Items, float Alpha = 1.0f, float U = 1.0f)
		{
			if (Items.IsEmpty() || Alpha <= 0.003f)
			{
				return;
			}
			const float Radius = 23.0f * U;
			const float LabelSize = 32.0f * U;
			const float CapSize = 24.0f * U;
			const float Gap = 12.0f * U;
			const float ItemGap = 40.0f * U;

			TArray<float> KeyWidths;
			TArray<float> LabelWidths;
			float Total = 0.0f;
			for (const FPromptItem& Item : Items)
			{
				const float KeyWidth = IsFaceButton(Item.Key) ? Radius * 2.0f : TextWidth(Item.Key, CapSize, false) + 28.0f * U;
				const float LabelWidth = TextWidth(Item.Label, LabelSize, false);
				KeyWidths.Add(KeyWidth);
				LabelWidths.Add(LabelWidth);
				Total += KeyWidth + Gap + LabelWidth;
			}
			Total += ItemGap * (Items.Num() - 1);

			// A row too long for the screen is drawn smaller, so the ends are never cut off.
			const float Room = W - 110.0f;
			if (Total + 68.0f * U > Room && U > 0.55f)
			{
				Prompts(Centre, Items, Alpha, FMath::Max(0.55f, U * 0.985f * Room / (Total + 68.0f * U)));
				return;
			}

			PillRect(Centre - FVector2f(Total * 0.5f + 34.0f * U, 36.0f * U), FVector2f(Total + 68.0f * U, 72.0f * U), Ink(0.62f * Alpha));

			float X = Centre.X - Total * 0.5f;
			for (int32 Index = 0; Index < Items.Num(); ++Index)
			{
				const FPromptItem& Item = Items[Index];
				const float KeyWidth = KeyWidths[Index];
				const FVector2f KeyCentre(X + KeyWidth * 0.5f, Centre.Y);
				if (IsFaceButton(Item.Key))
				{
					Disc(KeyCentre, Radius + 3.0f * U, Fade(Ink(), Alpha));
					Disc(KeyCentre, Radius, Fade(ButtonColour(Item.Key), Alpha));
					if (Item.Key == TEXT("Y"))
					{
						Plain(Item.Key, KeyCentre, 32.0f * U, Fade(Ink(), Alpha));
					}
					else
					{
						Body(Item.Key, KeyCentre, 30.0f * U, Fade(FLinearColor::White, Alpha));
					}
				}
				else
				{
					const FVector2f CapSizeVec(KeyWidth, 44.0f * U);
					RoundRect(KeyCentre - CapSizeVec * 0.5f - FVector2f(3.0f, 3.0f), CapSizeVec + FVector2f(6.0f, 6.0f), Fade(Ink(), Alpha));
					RoundRect(KeyCentre - CapSizeVec * 0.5f, CapSizeVec, Fade(Cream(), Alpha));
					Plain(Item.Key, KeyCentre, CapSize + 2.0f * U, Fade(Ink(), Alpha));
				}
				X += KeyWidth + Gap;
				Body(Item.Label, FVector2f(X, Centre.Y), LabelSize, Fade(FLinearColor::White, Alpha), 0.0f);
				X += LabelWidths[Index] + ItemGap;
			}
		}
	};

	/** Applies a scale/rotate about a pivot to everything drawn in its lifetime. */
	struct FGroupScope
	{
		FPainter& P;
		FGroup Previous;

		FGroupScope(FPainter& InPainter, const FVector2f& Pivot, float K, float Angle = 0.0f, bool bEnabled = true)
			: P(InPainter)
			, Previous(InPainter.Group)
		{
			if (bEnabled)
			{
				P.Group.bActive = true;
				P.Group.Pivot = Pivot;
				P.Group.K = K;
				P.Group.Angle = Angle;
			}
		}

		~FGroupScope() { P.Group = Previous; }
	};

	// ---------------------------------------------------------------- shared pieces

	/** Dark wash behind menu and results screens. */
	void DrawBackdrop(FPainter& P, float Alpha)
	{
		P.Gradient(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.78f * Alpha), Ink(0.5f * Alpha), true);
	}

	/** The yellow LOADING pill, centred on a point. */
	void DrawLoadingPill(FPainter& P, const FTotalledHudState& St, const FVector2f& Centre)
	{
		const FString Text = St.LoadingText.IsEmpty() ? FString(TEXT("LOADING...")) : St.LoadingText;
		const float TextSize = 56.0f;
		const FVector2f Size(FMath::Clamp(P.TextWidth(Text, TextSize) + 130.0f, 440.0f, P.W - 200.0f), 100.0f);
		P.PillRect(Centre - Size * 0.5f - FVector2f(6.0f, 6.0f), Size + FVector2f(12.0f, 12.0f), Ink(0.95f));
		P.PillRect(Centre - Size * 0.5f, Size, Yellow());
		FTextStyle Style;
		Style.bOutline = false;
		Style.bShadow = false;
		Style.MaxWidth = Size.X - 90.0f;
		P.Text(Text, Centre, TextSize, Ink(), Style);
	}

	/** Start-up: the whole screen, before there is a level to show. Nothing here moves, as the frame is held while the level builds. */
	void DrawLoadingCard(FPainter& P, const FTotalledHudState& St)
	{
		P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink());
		P.Gradient(FVector2f::ZeroVector, FVector2f(P.W, P.H), Purple(0.5f), Purple(0.0f), true);

		const FString Logo = TEXT("TOTALLED");
		const FLinearColor Colours[] = {Yellow(), Orange(), Pink(), Cyan(), Green(), Yellow(), Orange(), Pink()};
		const float LogoSize = 214.0f;
		const float Tilt = -3.0f;
		const float TiltRad = FMath::DegreesToRadians(Tilt);
		const FVector2f Dir(FMath::Cos(TiltRad), FMath::Sin(TiltRad));
		TArray<float> Widths;
		float Total = 0.0f;
		for (int32 Index = 0; Index < Logo.Len(); ++Index)
		{
			Widths.Add(P.TextWidth(FString(1, &Logo[Index]), LogoSize));
			Total += Widths.Last();
		}
		const FVector2f LogoCentre(P.W * 0.5f, P.H * 0.33f);
		float X = -Total * 0.5f;
		for (int32 Index = 0; Index < Logo.Len(); ++Index)
		{
			FTextStyle Style;
			Style.Angle = Tilt + FMath::Sin(Index * 1.3f) * 2.0f;
			P.Text(FString(1, &Logo[Index]), LogoCentre + Dir * (X + Widths[Index] * 0.5f) + FVector2f(0.0f, FMath::Sin(Index * 0.7f) * 7.0f), LogoSize, Colours[Index % 8], Style);
			X += Widths[Index];
		}
		{
			const FVector2f Centre(P.W * 0.5f, LogoCentre.Y + 172.0f);
			const FVector2f Size(760.0f, 64.0f);
			P.PillRect(Centre - Size * 0.5f - FVector2f(4.0f, 4.0f), Size + FVector2f(8.0f, 8.0f), Ink(0.9f), 1.0f, -3.0f);
			P.PillRect(Centre - Size * 0.5f, Size, Pink(), 1.0f, -3.0f);
			FTextStyle Style;
			Style.bDisplay = false;
			Style.Angle = -3.0f;
			P.Text(TEXT("CRASH. CHAIN. CASH IN."), Centre, 40.0f, FLinearColor::White, Style);
		}
		DrawLoadingPill(P, St, FVector2f(P.W * 0.5f, P.H - 250.0f));
		P.Body(TEXT("BUILDING THE STREETS. THIS TAKES A FEW SECONDS."), FVector2f(P.W * 0.5f, P.H - 150.0f), 26.0f, Cream(0.85f));
	}

	/** Over the frozen frame while a level is built or reset: a wash and the pill, so the pause reads as loading and not as a hang. */
	void DrawLoadingNotice(FPainter& P, const FTotalledHudState& St)
	{
		P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), Ink(0.5f));
		DrawLoadingPill(P, St, FVector2f(P.W * 0.5f, P.H * 0.5f));
	}

	/** Gamepad or keyboard prompt row for retry / next level / menu. */
	TArray<FPromptItem> ResultPrompts(const FTotalledHudState& St, bool bAllowNext)
	{
		TArray<FPromptItem> Items;
		const bool bReplay = St.Phase == ETotalledPhase::Results && St.Replay.IsValid() && St.Replay->bAvailable;
		if (St.bGamepad)
		{
			Items.Add({TEXT("A"), TEXT("RETRY")});
			if (bReplay)
			{
				Items.Add({TEXT("X"), TEXT("REPLAY")});
			}
			if (bAllowNext)
			{
				Items.Add({TEXT("Y"), TEXT("NEXT LEVEL")});
			}
			Items.Add({TEXT("B"), TEXT("MENU")});
		}
		else
		{
			Items.Add({TEXT("ENTER"), TEXT("RETRY")});
			if (bReplay)
			{
				Items.Add({TEXT("R"), TEXT("REPLAY")});
			}
			if (bAllowNext)
			{
				Items.Add({TEXT("N"), TEXT("NEXT LEVEL")});
			}
			Items.Add({TEXT("ESC"), TEXT("MENU")});
		}
		return Items;
	}

	/** A medal disc with ribbon, centred at Centre. The caller wraps it in a FGroupScope for the slam. */
	void DrawMedalBadge(FPainter& P, const FVector2f& Centre, float Radius, const FString& Medal, float Alpha)
	{
		const FLinearColor Base = MedalColour(Medal);
		const FLinearColor Dark = FLinearColor(Base.R * 0.55f, Base.G * 0.55f, Base.B * 0.55f, 1.0f);

		P.Rect(Centre + FVector2f(-Radius * 0.62f, 0.0f), FVector2f(Radius * 0.5f, Radius * 1.7f), Fade(Red(), Alpha), 1.0f, 14.0f);
		P.Rect(Centre + FVector2f(Radius * 0.12f, 0.0f), FVector2f(Radius * 0.5f, Radius * 1.7f), Fade(Cyan(), Alpha), 1.0f, -14.0f);

		P.Disc(Centre + FVector2f(6.0f, 10.0f), Radius + 8.0f, Ink(0.45f * Alpha));
		P.Disc(Centre, Radius + 8.0f, Fade(Ink(), Alpha));
		P.Disc(Centre, Radius, Fade(Base, Alpha));
		P.Disc(Centre, Radius * 0.8f, Fade(Dark, Alpha));
		P.Disc(Centre, Radius * 0.72f, Fade(Base, Alpha));
		P.Disc(Centre + FVector2f(-Radius * 0.28f, -Radius * 0.3f), Radius * 0.26f, FLinearColor(1.0f, 1.0f, 1.0f, 0.3f * Alpha));

		// Dark lettering straight onto the metal: no outline and no shadow, which would close the letters up.
		FTextStyle Style;
		Style.bShadow = false;
		Style.bOutline = false;
		Style.MaxWidth = Radius * 1.3f;
		P.Text(Medal, Centre + FVector2f(0.0f, -Radius * 0.1f), Radius * 0.46f, Fade(Ink(), Alpha), Style);
		P.Plain(TEXT("MEDAL"), Centre + FVector2f(0.0f, Radius * 0.36f), Radius * 0.24f, Fade(Ink(), Alpha));
	}

	// ---------------------------------------------------------------- Scoring bonus layer

#include "UI/STotalledHud_Bonus.inl"

	// ---------------------------------------------------------------- Vehicle choice layer

#include "UI/STotalledHud_Garage.inl"
#include "UI/STotalledHud_Options.inl"

	// ---------------------------------------------------------------- High scores layer

#include "UI/STotalledHud_Scores.inl"

	// ---------------------------------------------------------------- Game menu overlay

#include "UI/STotalledHud_GameMenu.inl"
#include "UI/STotalledHud_Pause.inl"

	// ---------------------------------------------------------------- Saved replays

#include "UI/STotalledHud_Replays.inl"

	// ---------------------------------------------------------------- Menu

	void DrawMenu(FPainter& P, const FTotalledHudState& St)
	{
		if (St.Options.bOpen)
		{
			DrawOptions(P, St);
			return;
		}
		const float T = St.PhaseTime;
		DrawBackdrop(P, Sat(T * 4.0f));

		// Logo: each letter bobs on its own phase along a tilted baseline.
		{
			const FString Logo = TEXT("TOTALLED");
			const FLinearColor Colours[] = {Yellow(), Orange(), Pink(), Cyan(), Green(), Yellow(), Orange(), Pink()};
			const float LogoSize = 176.0f;
			const float Tilt = -3.0f;
			const float TiltRad = FMath::DegreesToRadians(Tilt);
			const FVector2f Dir(FMath::Cos(TiltRad), FMath::Sin(TiltRad));

			TArray<float> Widths;
			float Total = 0.0f;
			for (int32 Index = 0; Index < Logo.Len(); ++Index)
			{
				Widths.Add(P.TextWidth(FString(1, &Logo[Index]), LogoSize));
				Total += Widths.Last();
			}
			const FVector2f Centre(P.W * 0.5f, 150.0f);
			const float Slide = (1.0f - EaseOutCubic(T / 0.5f)) * -400.0f;
			float X = -Total * 0.5f;
			for (int32 Index = 0; Index < Logo.Len(); ++Index)
			{
				const float Appear = Pop(T - Index * 0.05f, 0.45f);
				const float Bob = FMath::Sin(static_cast<float>(P.Now) * 3.2f + Index * 0.7f) * 7.0f;
				const FVector2f Pos = Centre + Dir * (X + Widths[Index] * 0.5f) + FVector2f(0.0f, Bob + Slide * (1.0f - Appear));
				FTextStyle Style;
				Style.K = FMath::Max(0.0f, Appear);
				Style.Angle = Tilt + FMath::Sin(static_cast<float>(P.Now) * 2.0f + Index) * 2.0f;
				P.Text(FString(1, &Logo[Index]), Pos, LogoSize, Colours[Index % 8], Style);
				X += Widths[Index];
			}
		}

		// Subline on a tilted ribbon.
		{
			const float Appear = Pop(T - 0.5f, 0.4f);
			const FVector2f Centre(P.W * 0.5f, 290.0f);
			const FVector2f Size(760.0f, 64.0f);
			P.PillRect(Centre - Size * 0.5f - FVector2f(4.0f, 4.0f), Size + FVector2f(8.0f, 8.0f), Ink(0.9f * Sat(Appear)), Appear, -3.0f);
			P.PillRect(Centre - Size * 0.5f, Size, Pink(Sat(Appear)), Appear, -3.0f);
			FTextStyle Style;
			Style.bDisplay = false;
			Style.K = Appear;
			Style.Angle = -3.0f;
			P.Text(TEXT("CRASH. CHAIN. CASH IN."), Centre, 40.0f, FLinearColor::White, Style);
		}

		// Level cards.
		const int32 Count = St.MenuLevels.Num();
		if (Count > 0)
		{
			const FLinearColor Accents[] = {Cyan(), Pink(), Orange(), Green(), Purple(), Yellow()};
			const float CardW = 330.0f;
			const float CardH = 340.0f;
			// The right hand side belongs to the vehicle picker: the levels share what is left of it.
			const float ColumnW = St.Garage.Vehicles.Num() > 0 ? GaragePanelX(P) - 30.0f : P.W;
			const float ColumnX = ColumnW * 0.5f;
			const float RowY = 580.0f;
			const int32 Selected = FMath::Clamp(St.MenuIndex, 0, Count - 1);
			// A sliding strip: the chosen level large in the middle, one neighbour either side at nearly full size,
			// the rest off the strip. Nothing is shrunk to make room, however many levels there are.
			const float SideK = 0.95f;
			const float Slot = FMath::Min(410.0f, (ColumnW * 0.5f - CardW * SideK * 0.5f - 20.0f));
			const float Slide = St.MenuMoveStep * (1.0f - EaseOutCubic(St.MenuMoveAge / 0.3f));
			// Where each card sits on the strip, in slots from the middle (wrapping round, as the selection does).
			auto StripPos = [&](int32 Index)
			{
				float Pos = (float)(Index - Selected) + Slide;
				if (Count > 2)
				{
					const float Half = Count * 0.5f;
					while (Pos >= Half) { Pos -= Count; }
					while (Pos < -Half) { Pos += Count; }
				}
				return Pos;
			};

			// Where the strip is: a dot per level above the cards.
			if (Count > 1)
			{
				const float DotGap = 30.0f;
				const float Appear = Pop(T - 0.3f, 0.4f);
				for (int32 Index = 0; Index < Count; ++Index)
				{
					const FVector2f Dot(ColumnX + (Index - (Count - 1) * 0.5f) * DotGap, 360.0f);
					const bool bOn = Index == Selected;
					P.Disc(Dot, bOn ? 11.0f : 8.0f, Ink(0.9f), Appear);
					P.Disc(Dot, bOn ? 8.0f : 5.0f, bOn ? Yellow() : Rgb(150, 140, 200), Appear);
				}
			}

			auto DrawCard = [&](int32 Index)
			{
				const FHudMenuLevel& Level = St.MenuLevels[Index];
				const bool bSelected = Index == Selected;
				const FLinearColor Accent = Accents[Index % 6];
				const float Pos = StripPos(Index);
				const float Away = FMath::Abs(Pos);
				if (Away >= 1.6f)
				{
					return;
				}
				const float Entrance = Pop(T - 0.3f - FMath::RoundToInt(Away) * 0.08f, 0.4f);
				const float StripK = FMath::Lerp(1.0f, SideK, Sat(Away)) * Sat((1.6f - Away) / 0.6f);
				const float SelectK = bSelected ? 1.0f + 0.18f * EaseOutBack(St.MenuMoveAge / 0.35f) : 1.0f;
				const float Wobble = bSelected ? FMath::Sin(St.MenuMoveAge * 28.0f) * 3.0f * Decay(St.MenuMoveAge, 0.4f) : 0.0f;
				const FVector2f Centre(ColumnX + Pos * Slot, RowY);
				const FVector2f Top = Centre - FVector2f(CardW * 0.5f, CardH * 0.5f);

				FGroupScope Scope(P, Centre, StripK * SelectK * FMath::Max(0.0f, Entrance), Wobble);

				const float Glow = bSelected ? 0.6f + 0.4f * FMath::Sin(static_cast<float>(P.Now) * 6.0f) : 0.0f;
				if (bSelected)
				{
					P.RoundRect(Top - FVector2f(14.0f, 14.0f), FVector2f(CardW + 28.0f, CardH + 28.0f), Yellow(0.5f * Glow));
				}
				P.Panel(Top, FVector2f(CardW, CardH), bSelected ? Navy() : Rgb(22, 14, 60), bSelected ? Yellow() : Fade(Accent, 0.8f));
				P.RoundRect(Top + FVector2f(7.0f, 7.0f), FVector2f(CardW - 14.0f, 96.0f), Accent);

				P.Display(Level.Name, Top + FVector2f(CardW * 0.5f, 56.0f), 36.0f, FLinearColor::White, 0.5f, CardW - 44.0f);
				// A long subtitle goes on two lines at its comma, not shrunk until it cannot be read.
				const float SubtitleMax = CardW - 36.0f;
				FString First;
				FString Second;
				if (P.TextWidth(Level.Subtitle, 25.0f, false) > SubtitleMax && Level.Subtitle.Split(TEXT(", "), &First, &Second))
				{
					P.Body(First, Top + FVector2f(CardW * 0.5f, 121.0f), 23.0f, Cream(), 0.5f, SubtitleMax);
					P.Body(Second, Top + FVector2f(CardW * 0.5f, 151.0f), 23.0f, Cream(), 0.5f, SubtitleMax);
				}
				else
				{
					P.Body(Level.Subtitle, Top + FVector2f(CardW * 0.5f, 132.0f), 25.0f, Cream(), 0.5f, SubtitleMax);
				}

				P.Body(TEXT("BEST"), Top + FVector2f(CardW * 0.5f, 188.0f), 22.0f, Rgb(170, 160, 220));
				P.Display(Level.Best > 0 ? Money(Level.Best) : TEXT("NOT YET"), Top + FVector2f(CardW * 0.5f, 232.0f), 40.0f, Yellow(), 0.5f, CardW - 56.0f);

				const FVector2f MedalCentre = Top + FVector2f(CardW * 0.5f - 64.0f, 292.0f);
				if (Level.BestMedal.IsEmpty())
				{
					P.Disc(MedalCentre, 26.0f, Rgb(90, 80, 140));
					P.Disc(MedalCentre, 19.0f, Navy());
					P.Body(TEXT("NO MEDAL"), MedalCentre + FVector2f(40.0f, 0.0f), 24.0f, Rgb(170, 160, 220), 0.0f);
				}
				else
				{
					P.Disc(MedalCentre, 28.0f, Ink());
					P.Disc(MedalCentre, 24.0f, MedalColour(Level.BestMedal));
					P.Plain(Level.BestMedal.Left(1), MedalCentre, 30.0f, Ink());
					P.Body(Level.BestMedal, MedalCentre + FVector2f(40.0f, 0.0f), 26.0f, MedalColour(Level.BestMedal), 0.0f);
				}
			};

			for (int32 Index = 0; Index < Count; ++Index)
			{
				if (Index != Selected)
				{
					DrawCard(Index);
				}
			}
			DrawCard(Selected);

			// Medal targets for the selected level.
			const FHudMenuLevel& Level = St.MenuLevels[Selected];
			const FString Names[] = {TEXT("BRONZE"), TEXT("SILVER"), TEXT("GOLD"), TEXT("PLATINUM")};
			const int32 Targets[] = {Level.Bronze, Level.Silver, Level.Gold, Level.Platinum};
			const float ChipW = 290.0f;
			const float ChipGap = 24.0f;
			const float ChipY = 884.0f;
			const float Appear = Pop(T - 0.6f, 0.4f);
			const float ChipFit = FMath::Min(1.0f, (ColumnW - 60.0f) / (4.0f * (ChipW + ChipGap)));
			P.Body(TEXT("MEDAL TARGETS"), FVector2f(ColumnX, ChipY - 72.0f), 24.0f, Rgb(190, 180, 240, Sat(Appear)));
			for (int32 Chip = 0; Chip < 4; ++Chip)
			{
				const FVector2f Centre(ColumnX + (Chip - 1.5f) * (ChipW + ChipGap) * ChipFit, ChipY);
				const FLinearColor Colour = MedalColour(Names[Chip]);
				FGroupScope Scope(P, Centre, ChipFit * FMath::Max(0.0f, Pop(T - 0.65f - Chip * 0.06f, 0.4f)));
				P.Panel(Centre - FVector2f(ChipW * 0.5f, 44.0f), FVector2f(ChipW, 88.0f), Navy(), Colour);
				P.Body(Names[Chip], Centre + FVector2f(0.0f, -19.0f), 26.0f, Colour);
				P.Display(Money(Targets[Chip]), Centre + FVector2f(0.0f, 17.0f), 30.0f, FLinearColor::White, 0.5f, ChipW - 48.0f);
			}
		}

		DrawGarageMenu(P, St);

		// Two rows: playing on top, the other screens underneath.
		TArray<FPromptItem> Items;
		TArray<FPromptItem> Screens;
		if (St.bGamepad)
		{
			Items.Add({TEXT("A"), TEXT("START")});
			Items.Add({TEXT("D-PAD"), TEXT("LEVEL")});
			Items.Add({TEXT("LB / RB"), TEXT("VEHICLE")});
			Screens.Add({TEXT("VIEW"), TEXT("REPLAYS")});
			Screens.Add({TEXT("X"), TEXT("HIGH SCORES")});
			Screens.Add({TEXT("Y"), TEXT("OPTIONS")});
			Screens.Add({TEXT("B"), TEXT("EXIT GAME")});
		}
		else
		{
			Items.Add({TEXT("ENTER"), TEXT("START")});
			Items.Add({TEXT("A / D"), TEXT("LEVEL")});
			Items.Add({TEXT("W / S"), TEXT("VEHICLE")});
			Screens.Add({TEXT("R"), TEXT("REPLAYS")});
			Screens.Add({TEXT("H"), TEXT("HIGH SCORES")});
			Screens.Add({TEXT("O"), TEXT("OPTIONS")});
			Screens.Add({TEXT("ESC"), TEXT("EXIT GAME")});
		}
		const float PromptAlpha = St.HighScores.Active() || St.GameMenu.bOpen || St.Replays.bOpen ? 0.0f : Sat(T * 2.0f - 0.8f);
		const float PromptPulse = 1.0f + 0.03f * FMath::Sin(static_cast<float>(P.Now) * 5.0f);
		{
			FGroupScope Scope(P, FVector2f(P.W * 0.5f, 966.0f), PromptPulse);
			P.Prompts(FVector2f(P.W * 0.5f, 966.0f), Items, PromptAlpha, 0.84f);
		}
		P.Prompts(FVector2f(P.W * 0.5f, 1036.0f), Screens, PromptAlpha, 0.84f);
	}

	// ---------------------------------------------------------------- Intro

	void DrawIntro(FPainter& P, const FTotalledHudState& St)
	{
		const float T = St.PhaseTime;

		// Level banner slides in from the left.
		{
			const float Slide = (1.0f - EaseOutCubic(T / 0.6f));
			const float X = -Slide * 900.0f;
			const FVector2f Pos(X + 0.0f, 150.0f);
			P.Gradient(Pos, FVector2f(P.W * 0.62f, 190.0f), Ink(0.88f), Ink(0.0f), false);
			P.Rect(Pos, FVector2f(P.W * 0.62f * 0.5f, 10.0f), Yellow());
			P.Rect(Pos + FVector2f(0.0f, 180.0f), FVector2f(P.W * 0.62f * 0.5f, 10.0f), Pink());
			P.Display(St.LevelName, Pos + FVector2f(90.0f, 78.0f), 92.0f, FLinearColor::White, 0.0f, P.W * 0.55f);
			P.Body(St.LevelSubtitle, Pos + FVector2f(94.0f, 146.0f), 38.0f, Yellow(), 0.0f, P.W * 0.55f);
		}

		if (!St.Hint.IsEmpty())
		{
			const float Appear = Pop(T - 0.5f, 0.4f);
			const float Width = P.TextWidth(St.Hint, 38.0f, false);
			const FVector2f Centre(P.W * 0.5f, 900.0f);
			FGroupScope Scope(P, Centre, Appear);
			P.PillRect(Centre - FVector2f(Width * 0.5f + 40.0f, 38.0f), FVector2f(Width + 80.0f, 76.0f), Ink(0.7f));
			P.Body(St.Hint, Centre, 38.0f, Cream());
		}

		{
			// The two buttons that are not under a thumb, shown before every run. Named from the bindings.
			TArray<FPromptItem> Items;
			Items.Add({St.Options.Label(ETotalledAction::Restart, St.bGamepad), TEXT("HOLD TO RESTART")});
			Items.Add({St.Options.Label(ETotalledAction::Quit, St.bGamepad), TEXT("PAUSE")});
			P.Prompts(FVector2f(P.W * 0.5f, 996.0f), Items, Sat(T * 2.0f - 1.0f));
		}


		if (St.Countdown >= 0)
		{
			const float Age = St.CountdownAge;
			const bool bGo = St.Countdown == 0;
			const FString Label = bGo ? FString(TEXT("GO!")) : FString::FromInt(St.Countdown);
			const FLinearColor Colours[] = {Green(), Yellow(), Orange(), Red()};
			const FLinearColor Colour = Colours[FMath::Clamp(St.Countdown, 0, 3)];
			const float Alpha = 1.0f - Sat((Age - (bGo ? 0.9f : 0.72f)) / 0.25f);
			const FVector2f Centre(P.W * 0.5f, 520.0f);

			P.Disc(Centre, 150.0f + Age * 380.0f, Fade(Colour, 0.22f * Decay(Age, 0.8f) * Alpha));
			FTextStyle Style;
			Style.K = FMath::Lerp(2.4f, 1.0f, EaseOutBack(Age / 0.35f));
			Style.Angle = FMath::Sin(Age * 22.0f) * 5.0f * Decay(Age, 0.45f);
			P.Text(Label, Centre, 250.0f, Fade(Colour, Alpha), Style);
		}
	}

	// ---------------------------------------------------------------- Run

	void DrawRun(FPainter& P, const FTotalledHudState& St)
	{
		const float T = St.PhaseTime;
		const float Blink = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 14.0f);

		// Time remaining: a draining bar across the top that turns red and flashes when low.
		{
			const float Fraction = St.RunTimeTotal > 0.0f ? Sat(St.RunTimeLeft / St.RunTimeTotal) : 0.0f;
			const bool bLow = Fraction < 0.25f;
			const FLinearColor Colour = Fraction > 0.5f ? Green() : (Fraction > 0.25f ? Yellow() : FMath::Lerp(Red(), FLinearColor::White, Blink * 0.5f));
			// Kept narrow so the bonus chips in the top left corner have room.
			const float BarW = FMath::Min(700.0f, P.W * 0.4f);
			const FVector2f BarPos(P.W * 0.5f - BarW * 0.5f + 30.0f, 46.0f);
			P.Bar(BarPos, FVector2f(BarW, 28.0f), Fraction, Colour, bLow ? Blink : 0.0f);
			P.Body(TEXT("TIME"), BarPos + FVector2f(-26.0f, 14.0f), 28.0f, Cream(), 1.0f);
			FTextStyle Style;
			Style.Align = 0.0f;
			Style.K = bLow ? 1.0f + 0.12f * Blink : 1.0f;
			P.Text(FString::Printf(TEXT("%.1f"), FMath::Max(0.0f, St.RunTimeLeft)), BarPos + FVector2f(BarW + 26.0f, 14.0f), 46.0f, Colour, Style);
		}

		// Speed, bottom right.
		{
			const FVector2f Centre(P.W - 250.0f, P.H - 170.0f);
			P.Panel(Centre - FVector2f(195.0f, 115.0f), FVector2f(390.0f, 230.0f), Navy(0.92f), Purple());
			const float Heat = Sat(St.SpeedMph / 120.0f);
			const float Shown = St.Options.bKmh ? St.SpeedMph * 1.609344f : St.SpeedMph;
			P.Display(FString::FromInt(FMath::RoundToInt(Shown)), Centre + FVector2f(0.0f, -22.0f), 150.0f, FMath::Lerp(FLinearColor::White, Orange(), Heat), 0.5f, 340.0f);
			P.Display(St.Options.bKmh ? TEXT("KM/H") : TEXT("MPH"), Centre + FVector2f(0.0f, 76.0f), 46.0f, Yellow());
		}

		// Car health and boost, bottom left.
		{
			const float BarW = 440.0f;
			const FVector2f HealthPos(80.0f, P.H - 185.0f);
			const FVector2f BoostPos(80.0f, P.H - 95.0f);
			const bool bCritical = St.Health01 < 0.25f;
			const FLinearColor HealthColour = St.Health01 > 0.5f ? Green() : (St.Health01 > 0.25f ? Yellow() : FMath::Lerp(Red(), FLinearColor::White, Blink * 0.4f));
			P.Body(St.Garage.Noun + TEXT(" HEALTH"), HealthPos + FVector2f(2.0f, -26.0f), 27.0f, Cream(), 0.0f);
			P.Bar(HealthPos, FVector2f(BarW, 34.0f), St.Health01, HealthColour, bCritical ? Blink : 0.0f);

			const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 18.0f);
			P.Body(TEXT("BOOST"), BoostPos + FVector2f(2.0f, -26.0f), 27.0f, Cream(), 0.0f);
			if (St.bBoosting)
			{
				FTextStyle Style;
				Style.Align = 0.0f;
				Style.K = 1.0f + 0.1f * Pulse;
				P.Text(TEXT("BOOSTING!"), BoostPos + FVector2f(140.0f, -26.0f), 30.0f, FMath::Lerp(Yellow(), Orange(), Pulse), Style);
			}
			P.Bar(BoostPos, FVector2f(BarW, 34.0f), St.Boost01, St.bBoosting ? FMath::Lerp(Yellow(), Orange(), Pulse) : Cyan(), St.bBoosting ? 0.6f + 0.4f * Pulse : 0.0f);
		}

		// Opening hint.
		if (T < 6.0f)
		{
			const float Alpha = Sat(T / 0.4f) * (1.0f - Sat((T - 5.0f) / 1.0f));
			const FString Hint = FString::Printf(TEXT("TOTAL YOUR %s TO START THE CRASH"), *St.Garage.Noun);
			const float Width = P.TextWidth(Hint, 40.0f, false);
			const FVector2f Centre(P.W * 0.5f, 170.0f);
			FGroupScope Scope(P, Centre, FMath::Max(0.0f, Pop(T, 0.4f)));
			P.PillRect(Centre - FVector2f(Width * 0.5f + 40.0f, 40.0f), FVector2f(Width + 80.0f, 80.0f), Ink(0.7f * Alpha));
			P.Body(Hint, Centre, 40.0f, Fade(Yellow(), Alpha));
		}

		DrawBonusLive(P, St, false);
	}

	// ---------------------------------------------------------------- Pileup

	void DrawPopups(FPainter& P, const FTotalledHudState& St)
	{
		for (const FHudPopup& Popup : St.Popups)
		{
			if (!Popup.bOnScreen || Popup.Life <= 0.0f)
			{
				continue;
			}
			const float Life = Popup.Age / Popup.Life;
			if (Life >= 1.0f)
			{
				continue;
			}
			const int32 Tier = FMath::Clamp(Popup.Tier, 0, 2);
			const float Rise = EaseOutCubic(Life) * (46.0f + 14.0f * Tier);
			FVector2f Pos(FMath::Clamp(static_cast<float>(Popup.Screen01.X) * P.W, 130.0f, P.W - 130.0f), FMath::Clamp(static_cast<float>(Popup.Screen01.Y) * P.H - Rise, 90.0f, P.H - 90.0f));
			// Never on top of the score block (top left), the vehicle count and bonus list (top right) or the prompt
			// (bottom centre): a popup that lands on one is moved out by the shortest way.
			if (Pos.X < 700.0f && Pos.Y < 420.0f)
			{
				if (700.0f - Pos.X < 420.0f - Pos.Y) { Pos.X = 700.0f; } else { Pos.Y = 420.0f; }
			}
			else if (Pos.X > P.W - 610.0f && Pos.Y < 470.0f)
			{
				if (Pos.X - (P.W - 610.0f) < 470.0f - Pos.Y) { Pos.X = P.W - 610.0f; } else { Pos.Y = 470.0f; }
			}
			else if (Pos.Y > 890.0f && FMath::Abs(Pos.X - P.W * 0.5f) < 430.0f)
			{
				Pos.Y = 890.0f;
			}
			const float Alpha = 0.92f * (1.0f - Sat((Life - 0.55f) / 0.45f));
			const float AmountSize = Tier == 0 ? 20.0f : (Tier == 1 ? 25.0f : 32.0f);
			FLinearColor Colour = Tier == 0 ? FLinearColor::White : (Tier == 1 ? Yellow() : FMath::Lerp(Orange(), Red(), 0.5f + 0.5f * FMath::Sin(Popup.Age * 18.0f)));
			Colour.A = Alpha;
			const float Wobble = Tier == 2 ? FMath::Sin(Popup.Age * 26.0f) * 2.5f * Decay(Popup.Age, 0.9f) : 0.0f;

			FGroupScope Scope(P, Pos, FMath::Max(0.0f, Pop(Popup.Age, 0.22f)), Wobble);
			if (Popup.Amount > 0)
			{
				P.Display(Money(Popup.Amount, true), Pos, AmountSize, Colour, 0.5f, 520.0f);
			}
			if (!Popup.Label.IsEmpty())
			{
				const float LabelY = Popup.Amount > 0 ? Pos.Y - AmountSize * 0.85f : Pos.Y;
				P.Body(Popup.Label, FVector2f(Pos.X, LabelY), FMath::Max(14.0f, AmountSize * 0.58f), Fade(Cream(), Alpha), 0.5f, 360.0f);
			}
		}
	}

	/** A "YOU" tag that floats over the player's own wreck, so it can be found in the pile-up. */
	void DrawWreckMarker(FPainter& P, const FTotalledHudState& St)
	{
		if (!St.bWreckOnScreen)
		{
			return;
		}
		// Held inside the picture: if the wreck is out of shot the tag sits on the edge it went off.
		const float Bob = FMath::Sin(static_cast<float>(P.Now) * 5.0f) * 4.0f;
		const FVector2f Tip(FMath::Clamp(static_cast<float>(St.WreckScreen01.X) * P.W, 70.0f, P.W - 70.0f),
			FMath::Clamp(static_cast<float>(St.WreckScreen01.Y) * P.H, 190.0f, P.H - 150.0f) + Bob);
		const FVector2f Size(92.0f, 40.0f);
		const FVector2f Pos(Tip.X - Size.X * 0.5f, Tip.Y - 20.0f - Size.Y);
		// Pointer first, so the tag sits over the top half of it.
		P.Rect(FVector2f(Tip.X - 13.0f, Tip.Y - 36.0f), FVector2f(26.0f, 26.0f), Ink(0.95f), 1.0f, 45.0f);
		P.Rect(FVector2f(Tip.X - 9.0f, Tip.Y - 34.0f), FVector2f(18.0f, 18.0f), Yellow(), 1.0f, 45.0f);
		P.PillRect(Pos - FVector2f(4.0f, 4.0f), Size + FVector2f(8.0f, 8.0f), Ink(0.95f));
		P.PillRect(Pos, Size, Yellow());
		P.Plain(TEXT("YOU"), FVector2f(Tip.X, Pos.Y + Size.Y * 0.5f), 25.0f, Ink(), 0.5f, Size.X - 22.0f);
	}

	/** A "+1" tag over each wreck token still to collect. Out of shot, it sits on the edge of the picture on the token's side. */
	void DrawWreckTokenMarks(FPainter& P, const FTotalledHudState& St)
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 6.0f);
		for (const FVector2D& Mark : St.WreckTokenScreen01)
		{
			const FVector2f Want(static_cast<float>(Mark.X) * P.W, static_cast<float>(Mark.Y) * P.H);
			// Kept clear of the score at the top, the prompts at the bottom and the chips down the sides.
			const FVector2f At(FMath::Clamp(Want.X, 90.0f, P.W - 90.0f), FMath::Clamp(Want.Y, 230.0f, P.H - 190.0f));
			const bool bOutOfShot = !Want.Equals(At, 1.0f);
			const FVector2f Size(bOutOfShot ? 118.0f : 78.0f, 40.0f);
			const FVector2f Pos = At - Size * 0.5f - FVector2f(0.0f, bOutOfShot ? 0.0f : 96.0f);
			if (bOutOfShot)
			{
				// A pointer on the side the token lies.
				FVector2f Dir = Want - At;
				Dir.Normalize();
				const FVector2f Tip = At + FVector2f(Dir.X * (Size.X * 0.5f + 6.0f), Dir.Y * (Size.Y * 0.5f + 6.0f));
				P.Rect(Tip - FVector2f(13.0f, 13.0f), FVector2f(26.0f, 26.0f), Ink(0.95f), 1.0f, 45.0f);
				P.Rect(Tip - FVector2f(9.0f, 9.0f), FVector2f(18.0f, 18.0f), Green(), 1.0f, 45.0f);
			}
			P.PillRect(Pos - FVector2f(4.0f, 4.0f), Size + FVector2f(8.0f, 8.0f), Ink(0.95f));
			P.PillRect(Pos, Size, FMath::Lerp(Green(), Cream(), Pulse * 0.35f));
			P.Plain(bOutOfShot ? TEXT("TOKEN") : TEXT("+1"), Pos + Size * 0.5f, 25.0f, Ink(), 0.5f, Size.X - 22.0f);
		}
	}

	void DrawPileup(FPainter& P, const FTotalledHudState& St)
	{
		const float T = St.PhaseTime;
		const float Blink = 0.5f + 0.5f * FMath::Sin(static_cast<float>(P.Now) * 14.0f);

		// Cinematic framing that deepens with the slow motion.
		if (St.SlowMo > 0.01f)
		{
			const float Bar = 46.0f * St.SlowMo;
			P.Gradient(FVector2f::ZeroVector, FVector2f(P.W, Bar + 60.0f), Ink(0.9f * St.SlowMo), Ink(0.0f), true);
			P.Rect(FVector2f::ZeroVector, FVector2f(P.W, Bar), Ink(0.95f));
			P.Gradient(FVector2f(0.0f, P.H - Bar - 60.0f), FVector2f(P.W, Bar + 60.0f), Ink(0.0f), Ink(0.9f * St.SlowMo), true);
			P.Rect(FVector2f(0.0f, P.H - Bar), FVector2f(P.W, Bar), Ink(0.95f));
			P.Gradient(FVector2f::ZeroVector, FVector2f(320.0f, P.H), Ink(0.5f * St.SlowMo), Ink(0.0f), false);
			P.Gradient(FVector2f(P.W - 320.0f, 0.0f), FVector2f(320.0f, P.H), Ink(0.0f), Ink(0.5f * St.SlowMo), false);
		}

		// Time left in the pile-up: a thin bar across the very top. The total is inferred from time spent plus time left.
		{
			const float Fraction = Sat(St.PileupTimeLeft / FMath::Max(0.001f, T + St.PileupTimeLeft));
			const bool bLow = St.PileupTimeLeft < 3.0f;
			P.Rect(FVector2f::ZeroVector, FVector2f(P.W, 12.0f), Ink(0.7f));
			P.Rect(FVector2f::ZeroVector, FVector2f(P.W * Fraction, 12.0f), bLow ? FMath::Lerp(Red(), Orange(), Blink) : Cyan());
		}

		// Rolling damage total, top left.
		{
			const float Beat = FMath::Sin(Sat(St.LiveTotalPulseAge / 0.3f) * PI);
			P.PillRect(FVector2f(24.0f, 26.0f), FVector2f(FMath::Max(300.0f, P.TextWidth(Money(St.LiveTotal), 54.0f) + 60.0f), 112.0f), Ink(0.5f));
			P.Body(TEXT("DAMAGE"), FVector2f(50.0f, 52.0f), 22.0f, Cream(), 0.0f);
			P.Display(Money(St.LiveTotal), FVector2f(50.0f, 100.0f), 54.0f + 5.0f * Beat, FMath::Lerp(FLinearColor::White, Yellow(), Beat), 0.0f, 640.0f);
		}

		// Vehicles counter, top right.
		{
			const FString Number = FString::FromInt(St.VehiclesInvolved);
			P.PillRect(FVector2f(P.W - 264.0f, 26.0f), FVector2f(240.0f, 112.0f), Ink(0.5f));
			P.Body(TEXT("VEHICLES"), FVector2f(P.W - 50.0f, 52.0f), 22.0f, Cream(), 1.0f);
			P.Display(Number, FVector2f(P.W - 50.0f, 100.0f), 54.0f, Yellow(), 1.0f);
		}

		// Detonation meter, under the vehicle counter. It fills as the pile-up grows and flashes once armed.
		if (!St.bDetonated)
		{
			const float BarW = 240.0f;
			const FVector2f Pos(P.W - 264.0f, 178.0f);
			const float Fraction = St.DetonateAt > 0 ? Sat(static_cast<float>(St.VehiclesInvolved) / St.DetonateAt) : 1.0f;
			const FLinearColor Colour = St.bDetonateReady ? FMath::Lerp(Yellow(), Red(), Blink) : FMath::Lerp(Orange(), Red(), Fraction);
			P.Bar(Pos, FVector2f(BarW, 18.0f), St.bDetonateReady ? 1.0f : Fraction, Colour, St.bDetonateReady ? Blink : 0.0f);
			P.Body(St.bDetonateReady ? TEXT("DETONATOR ARMED") : TEXT("DETONATOR"), Pos + FVector2f(0.0f, -18.0f), 18.0f, St.bDetonateReady ? Yellow() : Cream(), 0.0f);
			P.Body(FString::Printf(TEXT("%d / %d"), FMath::Min(St.VehiclesInvolved, St.DetonateAt), St.DetonateAt), Pos + FVector2f(BarW, -18.0f), 18.0f, Cream(), 1.0f);
		}

		DrawBonusLive(P, St, true);
		DrawWreckTokenMarks(P, St);
		DrawWreckMarker(P, St);
		DrawPopups(P, St);

		if (St.bDetonateReady && !St.bDetonated)
		{
			const FVector2f Centre(P.W * 0.5f, 960.0f);
			const float Pulse = 0.56f * (1.0f + 0.07f * FMath::Sin(static_cast<float>(P.Now) * 13.0f));
			const FLinearColor Colour = FMath::Lerp(Yellow(), Red(), Blink);
			const FString Key = St.Options.Label(ETotalledAction::Detonate, St.bGamepad);
			const bool bDisc = P.IsFaceButton(Key);
			const FString Label = TEXT("DETONATE!");
			const float LabelW = P.TextWidth(Label, 96.0f);
			const float KeyW = bDisc ? 92.0f : P.TextWidth(Key, 40.0f, false) + 40.0f;
			const float Total = KeyW + 24.0f + LabelW;
			const float X = Centre.X - Total * 0.5f;

			FGroupScope Scope(P, Centre, Pulse, FMath::Sin(static_cast<float>(P.Now) * 9.0f) * 1.5f);
			P.PillRect(Centre - FVector2f(Total * 0.5f + 50.0f, 80.0f), FVector2f(Total + 100.0f, 160.0f), Ink(0.7f));
			const FVector2f KeyCentre(X + KeyW * 0.5f, Centre.Y);
			if (bDisc)
			{
				P.Disc(KeyCentre, 50.0f, Ink());
				P.Disc(KeyCentre, 44.0f, FPainter::ButtonColour(Key));
				if (Key == TEXT("Y"))
				{
					P.Plain(Key, KeyCentre, 58.0f, Ink());
				}
				else
				{
					P.Body(Key, KeyCentre, 56.0f, FLinearColor::White);
				}
			}
			else
			{
				P.RoundRect(KeyCentre - FVector2f(KeyW * 0.5f + 4.0f, 34.0f), FVector2f(KeyW + 8.0f, 68.0f), Ink());
				P.RoundRect(KeyCentre - FVector2f(KeyW * 0.5f, 30.0f), FVector2f(KeyW, 60.0f), Cream());
				P.Plain(Key, KeyCentre, 40.0f, Ink());
			}
			P.Display(Label, FVector2f(X + KeyW + 24.0f, Centre.Y), 96.0f, Colour, 0.0f);
		}

		// Steering reminder for the first few seconds.
		if (T < 6.0f)
		{
			const float Alpha = Sat(T / 0.4f) * (1.0f - Sat((T - 5.0f) / 1.0f));
			TArray<FPromptItem> Items;
			FString Keys = TEXT("L-STICK");
			if (!St.bGamepad)
			{
				const FString Parts[] = {St.Options.Label(ETotalledAction::Accelerate, false), St.Options.Label(ETotalledAction::SteerLeft, false),
					St.Options.Label(ETotalledAction::Brake, false), St.Options.Label(ETotalledAction::SteerRight, false)};
				const bool bSingle = Parts[0].Len() == 1 && Parts[1].Len() == 1 && Parts[2].Len() == 1 && Parts[3].Len() == 1;
				Keys = bSingle ? Parts[0] + Parts[1] + Parts[2] + Parts[3] : FString::Join(TArray<FString>(Parts, 4), TEXT(" "));
			}
			Items.Add({Keys, TEXT("STEER THE WRECK")});
			P.Prompts(FVector2f(P.W * 0.5f, 990.0f), Items, Alpha);
		}
	}

	// ---------------------------------------------------------------- Tally

	/** The fruit-machine multiplier window: spinning blur, then a bouncy landing. */
	void DrawReel(FPainter& P, const FTotalledHudState& St, float CentreX)
	{
		const float Age = St.ReelAge;
		const bool bLanded = St.ReelState == 2;
		const FVector2f Centre(CentreX, 350.0f);
		const FVector2f Frame(440.0f, 300.0f);
		const FVector2f FrameTop = Centre - Frame * 0.5f;

		FGroupScope Scope(P, Centre, bLanded ? 1.0f : FMath::Max(0.0f, Pop(Age, 0.35f)), 0.0f, !bLanded);

		// Header ribbon.
		P.PillRect(FVector2f(Centre.X - 200.0f, FrameTop.Y - 78.0f), FVector2f(400.0f, 62.0f), Ink());
		P.PillRect(FVector2f(Centre.X - 195.0f, FrameTop.Y - 73.0f), FVector2f(390.0f, 52.0f), Pink());
		P.Display(TEXT("MULTIPLIER"), FVector2f(Centre.X, FrameTop.Y - 47.0f), 36.0f, FLinearColor::White);

		// Gold cabinet and dark window.
		P.RoundRect(FrameTop + FVector2f(6.0f, 10.0f), Frame, Ink(0.45f));
		P.RoundRect(FrameTop - FVector2f(4.0f, 4.0f), Frame + FVector2f(8.0f, 8.0f), Ink());
		P.RoundRect(FrameTop, Frame, Orange());
		P.RoundRect(FrameTop, FVector2f(Frame.X, Frame.Y * 0.55f), Yellow());
		const FVector2f WindowTop = FrameTop + FVector2f(30.0f, 30.0f);
		const FVector2f WindowSize = Frame - FVector2f(60.0f, 60.0f);
		P.RoundRect(WindowTop - FVector2f(4.0f, 4.0f), WindowSize + FVector2f(8.0f, 8.0f), Ink());
		P.RoundRect(WindowTop, WindowSize, Rgb(240, 236, 255));

		// Marquee bulbs chase around the frame, faster once landed.
		{
			int32 BulbIndex = 0;
			const int32 Step = FMath::FloorToInt(static_cast<float>(P.Now) * (bLanded ? 14.0f : 7.0f));
			auto Bulb = [&](const FVector2f& Pos)
			{
				const bool bOn = ((BulbIndex++ + Step) & 1) == 0;
				const FLinearColor On = bLanded ? ((Step & 1) ? Pink() : Cyan()) : FLinearColor::White;
				P.Disc(Pos, 8.0f, bOn ? On : Rgb(150, 70, 20));
			};
			const float X0 = FrameTop.X + 15.0f;
			const float X1 = FrameTop.X + Frame.X - 15.0f;
			const float Y0 = FrameTop.Y + 15.0f;
			const float Y1 = FrameTop.Y + Frame.Y - 15.0f;
			const int32 NumX = FMath::RoundToInt((X1 - X0) / 36.0f);
			const int32 NumY = FMath::RoundToInt((Y1 - Y0) / 36.0f);
			for (int32 Index = 0; Index <= NumX; ++Index) { Bulb(FVector2f(X0 + (X1 - X0) * Index / NumX, Y0)); }
			for (int32 Index = 1; Index <= NumY; ++Index) { Bulb(FVector2f(X1, Y0 + (Y1 - Y0) * Index / NumY)); }
			for (int32 Index = NumX - 1; Index >= 0; --Index) { Bulb(FVector2f(X0 + (X1 - X0) * Index / NumX, Y1)); }
			for (int32 Index = NumY - 1; Index >= 1; --Index) { Bulb(FVector2f(X0, Y0 + (Y1 - Y0) * Index / NumY)); }
		}

		const FLinearColor DigitInk = Ink();
		if (!bLanded)
		{
			// Digits scroll past; fading with distance from the centre line stands in for clipping.
			const float RowH = 170.0f;
			const float Phase = static_cast<float>(P.Now) * 13.0f;
			const int32 Base = FMath::FloorToInt(Phase);
			const float Frac = Phase - Base;
			for (int32 Offset = -2; Offset <= 2; ++Offset)
			{
				const int32 Value = (((Base + Offset) % 8) + 8) % 8 + 1;
				const float Y = Centre.Y + (Offset - Frac) * RowH;
				const float Alpha = Sat(1.0f - FMath::Abs(Y - Centre.Y) / (RowH * 0.85f));
				if (Alpha <= 0.0f)
				{
					continue;
				}
				const FString Label = FString::Printf(TEXT("x%d"), Value);
				FTextStyle Style;
				Style.bShadow = false;
				P.Text(Label, FVector2f(Centre.X, Y - 14.0f), 150.0f, Fade(Purple(), 0.3f * Alpha), Style);
				P.Text(Label, FVector2f(Centre.X, Y + 14.0f), 150.0f, Fade(Pink(), 0.3f * Alpha), Style);
				P.Text(Label, FVector2f(Centre.X, Y), 150.0f, Fade(DigitInk, 0.6f * Alpha), Style);
			}
		}
		else
		{
			const FLinearColor Colour = St.Multiplier >= 4 ? Red() : (St.Multiplier >= 2 ? Orange() : Purple());
			FTextStyle Style;
			Style.K = FMath::Lerp(1.9f, 1.0f, EaseOutBack(Age / 0.4f));
			const float Drop = -(1.0f - EaseOutElastic(Age / 0.7f)) * 90.0f;
			P.Text(FString::Printf(TEXT("x%d"), St.Multiplier), Centre + FVector2f(0.0f, Drop - 6.0f), 200.0f, Colour, Style);
			P.Rect(WindowTop, WindowSize, FLinearColor(1.0f, 1.0f, 1.0f, 0.85f * Decay(Age, 0.5f)));
		}

		// Window shading gives the reel its barrel look.
		P.Gradient(WindowTop, FVector2f(WindowSize.X, 70.0f), Rgb(60, 30, 120, 0.85f), Rgb(60, 30, 120, 0.0f), true);
		P.Gradient(WindowTop + FVector2f(0.0f, WindowSize.Y - 70.0f), FVector2f(WindowSize.X, 70.0f), Rgb(60, 30, 120, 0.0f), Rgb(60, 30, 120, 0.85f), true);

		if (bLanded && !St.MultiplierReason.IsEmpty())
		{
			const float Appear = FMath::Max(0.0f, Pop(Age - 0.25f, 0.35f));
			const FVector2f ReasonCentre(Centre.X, FrameTop.Y + Frame.Y + 56.0f);
			FGroupScope ReasonScope(P, ReasonCentre, Appear);
			const float Width = FMath::Min(P.TextWidth(St.MultiplierReason, 38.0f, false), 760.0f);
			P.PillRect(ReasonCentre - FVector2f(Width * 0.5f + 34.0f, 36.0f), FVector2f(Width + 68.0f, 72.0f), Ink(0.8f));
			P.Body(St.MultiplierReason, ReasonCentre, 38.0f, Yellow(), 0.5f, 760.0f);
		}
	}

	void DrawTally(FPainter& P, const FTotalledHudState& St)
	{
		const float T = St.PhaseTime;
		const float PanelW = 660.0f;
		const float PanelH = 740.0f;
		const float PanelY = 110.0f;
		const float PanelX = P.W - 60.0f - PanelW + (1.0f - EaseOutCubic(T / 0.5f)) * (PanelW + 80.0f);
		const float RowH = 58.0f;
		const float RowsTop = PanelY + 100.0f;

		P.Panel(FVector2f(PanelX, PanelY), FVector2f(PanelW, PanelH), Navy(0.94f), Pink());
		P.Display(TEXT("DAMAGE REPORT"), FVector2f(PanelX + PanelW * 0.5f, PanelY + 50.0f), 42.0f, Yellow());
		P.Rect(FVector2f(PanelX + 30.0f, PanelY + 84.0f), FVector2f(PanelW - 60.0f, 4.0f), Fade(Cream(), 0.5f));

		// Newest lines pop in at the bottom; beyond eight lines the older ones scroll off the top.
		const int32 Num = St.TallyLines.Num();
		const bool bScroll = Num > MaxVisibleTallyLines;
		const float ScrollFraction = Num > 0 ? 1.0f - EaseOutCubic(St.TallyLines.Last().Age / 0.25f) : 0.0f;
		for (int32 Index = FMath::Max(0, Num - (MaxVisibleTallyLines + 1)); Index < Num; ++Index)
		{
			const FHudTallyLine& Line = St.TallyLines[Index];
			const int32 FromNewest = Num - 1 - Index;
			float Slot = static_cast<float>(Index);
			if (bScroll)
			{
				Slot = FromNewest == 0 ? MaxVisibleTallyLines - 1.0f : (MaxVisibleTallyLines - 1.0f) - FromNewest + ScrollFraction;
			}
			const float Alpha = Sat(Line.Age / 0.08f) * Sat(Slot + 1.0f);
			if (Alpha <= 0.0f)
			{
				continue;
			}
			const float X = PanelX + 18.0f + (1.0f - EaseOutCubic(Line.Age / 0.25f)) * 90.0f;
			const float Y = RowsTop + Slot * RowH + RowH * 0.5f;
			const FLinearColor Text = Line.bBonus ? BonusLineColour(Line) : Cream();
			const FLinearColor Amount = Line.bBonus ? BonusLineColour(Line) : Yellow();

			FGroupScope Scope(P, FVector2f(X, Y), FMath::Max(0.0f, Pop(Line.Age, 0.3f)));
			P.PillRect(FVector2f(X, Y - 24.0f), FVector2f(PanelW - 36.0f, 48.0f), Line.bBonus ? BonusLinePill(Line, Alpha) : Fade(Ink(), 0.45f * Alpha));
			if (Line.bBonus)
			{
				P.Disc(FVector2f(X + 24.0f, Y), 9.0f, Fade(Pink(), Alpha));
			}
			const float LabelMax = Line.Count > 1 ? 250.0f : 330.0f;
			const float LabelW = P.Body(Line.Label, FVector2f(X + 44.0f, Y), 28.0f, Fade(Text, Alpha), 0.0f, LabelMax);
			if (Line.Count > 1)
			{
				P.Display(FString::Printf(TEXT("x%d"), Line.Count), FVector2f(X + 44.0f + LabelW + 14.0f, Y), 26.0f, Fade(Orange(), Alpha), 0.0f);
			}
			P.Display(Line.Style == EBonusStyle::Lost ? FString(TEXT("LOST")) : Money(Line.Amount, Line.bBonus), FVector2f(X + PanelW - 60.0f, Y), 30.0f, Fade(Amount, Alpha), 1.0f, 200.0f);
			if (Line.bFirst)
			{
				DrawNewSticker(P, FVector2f(X - 36.0f, Y - 12.0f), Alpha);
			}
		}

		// Running subtotal.
		{
			const float Age = Num > 0 ? St.TallyLines.Last().Age : 10.0f;
			const float Beat = FMath::Sin(Sat(Age / 0.25f) * PI);
			P.Rect(FVector2f(PanelX + 30.0f, PanelY + PanelH - 168.0f), FVector2f(PanelW - 60.0f, 4.0f), Fade(Cream(), 0.5f));
			P.Body(TEXT("SUBTOTAL"), FVector2f(PanelX + 36.0f, PanelY + PanelH - 134.0f), 30.0f, Cream(), 0.0f);
			FTextStyle Style;
			Style.Align = 1.0f;
			Style.MaxWidth = PanelW - 72.0f;
			Style.K = 1.0f + 0.14f * Beat;
			P.Text(Money(St.TallyTotal), FVector2f(PanelX + PanelW - 36.0f, PanelY + PanelH - 68.0f), 92.0f, FMath::Lerp(FLinearColor::White, Yellow(), Beat), Style);
		}

		// The left part of the screen belongs to the camera, the caption and the reel.
		const float CentreX = FMath::Max(300.0f, (P.W - 60.0f - PanelW - 20.0f) * 0.5f);

		if (St.ReelState > 0)
		{
			DrawReel(P, St, CentreX);
		}

		if (!St.FocusLabel.IsEmpty())
		{
			const float Age = St.FocusAge;
			const FVector2f Centre(CentreX, 940.0f);
			const float Alpha = Sat(Age / 0.08f);
			// Pops in a little oversized; any bigger and a long name runs off the left edge for a few frames.
			FGroupScope Scope(P, Centre, FMath::Lerp(1.3f, 1.0f, EaseOutBack(Age / 0.3f)));
			P.Display(St.FocusLabel, Centre + FVector2f(0.0f, -34.0f), 62.0f, Fade(FLinearColor::White, Alpha), 0.5f, FMath::Max(300.0f, P.W - PanelW - 200.0f));
			if (St.FocusAmount > 0)
			{
				P.Display(Money(St.FocusAmount, true), Centre + FVector2f(0.0f, 42.0f), 70.0f, Fade(Yellow(), Alpha), 0.5f, 600.0f);
			}
		}
	}

	// ---------------------------------------------------------------- Results

	void DrawResults(FPainter& P, const FTotalledHudState& St)
	{
		const float T = St.PhaseTime;
		DrawBackdrop(P, Sat(T * 3.0f));

		FTextStyle TitleStyle;
		TitleStyle.K = FMath::Max(0.0f, Pop(T, 0.4f));
		P.Text(TEXT("TOTAL DAMAGE"), FVector2f(P.W * 0.5f, 110.0f), 62.0f, Yellow(), TitleStyle);

		const bool bRolling = St.DisplayScore < St.FinalScore;
		{
			FTextStyle Style;
			Style.MaxWidth = P.W - 200.0f;
			Style.K = FMath::Max(0.0f, Pop(T - 0.1f, 0.5f)) * (bRolling ? 1.0f + 0.03f * FMath::Sin(static_cast<float>(P.Now) * 32.0f) : 1.0f);
			P.Text(Money(St.DisplayScore), FVector2f(P.W * 0.5f, 290.0f), 210.0f, bRolling ? FLinearColor::White : Yellow(), Style);
		}

		if (St.bNewBest && !bRolling)
		{
			FTextStyle Style;
			Style.K = 1.0f + 0.1f * FMath::Sin(static_cast<float>(P.Now) * 8.0f);
			Style.Angle = FMath::Sin(static_cast<float>(P.Now) * 5.0f) * 2.0f;
			const bool bAlt = FMath::Sin(static_cast<float>(P.Now) * 12.0f) > 0.0f;
			P.Text(TEXT("NEW BEST!"), FVector2f(P.W * 0.5f, 440.0f), 72.0f, bAlt ? Yellow() : Pink(), Style);
		}
		else
		{
			P.Body(FString::Printf(TEXT("BEST %s"), *Money(St.Best)), FVector2f(P.W * 0.5f, 440.0f), 48.0f, Cream());
		}

		// Medal slam, or an empty socket until it lands.
		{
			const FVector2f Centre(P.W * 0.5f, 660.0f);
			const float Radius = 125.0f;
			if (St.Medal.IsEmpty())
			{
				P.Disc(Centre, Radius, Cream(0.18f));
				P.Disc(Centre, Radius - 14.0f, Ink(0.5f));
			}
			else
			{
				const float Age = St.MedalAge;
				const float Landed = Age - 0.2f;
				const float K = Age < 0.2f ? FMath::Lerp(3.6f, 1.0f, EaseInCubic(Age / 0.2f)) : 1.0f + 0.14f * FMath::Sin(Landed * 30.0f) * Decay(Landed, 0.5f);
				const float Angle = FMath::Lerp(-55.0f, -8.0f, EaseOutCubic(Age / 0.3f));
				if (Landed > 0.0f)
				{
					P.Disc(Centre, Radius + 30.0f + Landed * 900.0f, Fade(MedalColour(St.Medal), 0.3f * Decay(Landed, 0.3f)));
				}
				FGroupScope Scope(P, Centre, K, Angle);
				DrawMedalBadge(P, Centre, Radius, St.Medal, Sat(Age / 0.08f));
			}
		}

		if (!St.NextMedal.IsEmpty())
		{
			const float Alpha = Sat(T - 1.0f);
			P.Body(FString::Printf(TEXT("NEXT: %s %s"), *St.NextMedal, *Money(St.NextTarget)), FVector2f(P.W * 0.5f, 878.0f), 32.0f, Fade(MedalColour(St.NextMedal), Alpha));
		}

		DrawBonusResults(P, St);
		DrawGarageResults(P, St);

		if (St.bShowResultPrompts)
		{
			const float Pulse = 1.0f + 0.025f * FMath::Sin(static_cast<float>(P.Now) * 5.0f);
			FGroupScope Scope(P, FVector2f(P.W * 0.5f, 975.0f), Pulse);
			P.Prompts(FVector2f(P.W * 0.5f, 975.0f), ResultPrompts(St, St.bHasNextLevel));
		}
	}

	// ---------------------------------------------------------------- Failed

	void DrawFailed(FPainter& P, const FTotalledHudState& St)
	{
		const float T = St.PhaseTime;
		DrawBackdrop(P, 0.8f * Sat(T * 3.0f));

		FTextStyle Style;
		Style.MaxWidth = P.W - 200.0f;
		Style.K = FMath::Max(0.0f, Pop(T, 0.5f));
		Style.Angle = -4.0f + FMath::Sin(T * 60.0f) * 3.0f * Decay(T, 0.6f);
		P.Text(St.FailText, FVector2f(P.W * 0.5f, 400.0f), 190.0f, Red(), Style);

		const float Alpha = Sat((T - 0.7f) * 3.0f);
		const float Pulse = 1.0f + 0.025f * FMath::Sin(static_cast<float>(P.Now) * 5.0f);
		FGroupScope Scope(P, FVector2f(P.W * 0.5f, 760.0f), Pulse);
		P.Prompts(FVector2f(P.W * 0.5f, 760.0f), ResultPrompts(St, false), Alpha);
	}
}

void STotalledHud::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::HitTestInvisible);

	const FString ProjectFont = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("TotalledData/Fonts/Display.ttf"));
	const FString FontDir = FPaths::ConvertRelativePathToFull(FPaths::EngineContentDir() / TEXT("Slate/Fonts"));
	const FString DisplayPath = IFileManager::Get().FileExists(*ProjectFont) ? ProjectFont : FontDir / TEXT("Roboto-Black.ttf");
	DisplayFont = MakeShared<FStandaloneCompositeFont>(TEXT("Default"), DisplayPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	BodyFont = MakeShared<FStandaloneCompositeFont>(TEXT("Default"), FontDir / TEXT("Roboto-Bold.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
}

void STotalledHud::SetState(const TSharedPtr<const FTotalledHudState>& InState)
{
	State = InState;
}

FVector2D STotalledHud::ComputeDesiredSize(float) const
{
	return FVector2D::ZeroVector;
}

int32 STotalledHud::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	if (!State.IsValid() || AllottedGeometry.GetLocalSize().Y <= 1.0f || !FSlateApplication::IsInitialized())
	{
		return LayerId;
	}
	const FTotalledHudState& St = *State;
	FPainter P(OutDrawElements, AllottedGeometry, LayerId, &SolidBrush, &RoundBrush, &PillBrush, DisplayFont, BodyFont, St.bGamepad);

	// The vehicle preview is a texture the game mode owns: point the brush at it while it is alive, and let go when it is not.
	UTexture* Preview = St.Garage.ShowcaseTexture.Get();
	if (ShowcaseBrush.GetResourceObject() != Preview)
	{
		ShowcaseBrush.SetResourceObject(Preview);
		ShowcaseBrush.DrawAs = ESlateBrushDrawType::Image;
		ShowcaseBrush.ImageSize = FVector2D(884.0, 460.0);
	}
	P.Picture = Preview ? &ShowcaseBrush : nullptr;

	if (St.Loading == 2)
	{
		DrawLoadingCard(P, St);
		return P.Layer + 1;
	}

	// Options opened from the pause menu have the screen to themselves: the attempt's own HUD would show through them.
	const bool bPauseOptions = St.Pause.bOpen && St.Options.bOpen;
	switch (bPauseOptions ? ETotalledPhase::Replay : St.Phase)
	{
	case ETotalledPhase::Menu: DrawMenu(P, St); break;
	case ETotalledPhase::Intro: DrawIntro(P, St); break;
	case ETotalledPhase::Run: DrawRun(P, St); break;
	case ETotalledPhase::Pileup: DrawPileup(P, St); break;
	case ETotalledPhase::Tally: DrawTally(P, St); break;
	case ETotalledPhase::Results: DrawResults(P, St); break;
	case ETotalledPhase::Failed: DrawFailed(P, St); break;
	}

	if (St.HighScores.Active())
	{
		// A gap in the layers, so the last text drawn under this screen cannot show through its wash.
		P.Layer += 16;
		DrawHighScores(P, St);
	}

	if (St.GameMenu.bOpen)
	{
		P.Layer += 16;
		DrawGameMenu(P, St);
	}

	if (St.Phase == ETotalledPhase::Menu && (St.Replays.bOpen || St.Replays.bLoading))
	{
		P.Layer += 16;
		DrawReplays(P, St);
	}

	P.Layer = PaintReplay(AllottedGeometry, OutDrawElements, P.Layer);

	if (St.Pause.bOpen)
	{
		P.Layer += 16;
		if (St.Options.bOpen)
		{
			DrawOptions(P, St);
		}
		else
		{
			DrawPauseMenu(P, St);
		}
	}
	else if (St.RestartHold > 0.02f)
	{
		P.Layer += 16;
		DrawRestartHold(P, St);
	}

	if (St.Loading == 1)
	{
		P.Layer += 16;
		DrawLoadingNotice(P, St);
	}

	if (St.Flash > 0.003f)
	{
		P.Rect(FVector2f::ZeroVector, FVector2f(P.W, P.H), FLinearColor(1.0f, 1.0f, 1.0f, Sat(St.Flash)));
	}
	return P.Layer + 1;
}
