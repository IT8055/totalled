#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/CompositeFont.h"
#include "Widgets/SLeafWidget.h"
#include "Game/TotalledHudState.h"

/**
 * The whole TOTALLED HUD, custom painted. It fills the viewport, takes no input and is driven only by
 * the state struct that the game mode updates every frame. Layout is designed for 1920x1080 and
 * scaled by viewport height.
 */
class TOTALLED_API STotalledHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STotalledHud) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** The game mode owns the state and updates it every frame; the widget only reads it. */
	void SetState(const TSharedPtr<const FTotalledHudState>& InState);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override;

private:
	/** Replay viewer overlay and the results screen replay prompt (STotalledHud_Replay.cpp). Returns the next free layer. */
	int32 PaintReplay(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId) const;

	TSharedPtr<const FTotalledHudState> State;

	/** Fonts loaded from TTF files: the project display font if present, otherwise Roboto from the engine. */
	TSharedPtr<const FCompositeFont> DisplayFont;
	TSharedPtr<const FCompositeFont> BodyFont;

	FSlateColorBrush SolidBrush{FLinearColor::White};
	FSlateRoundedBoxBrush RoundBrush{FLinearColor::White, 18.0f};
	/** Corner radius follows half the height, so a square is a disc. */
	FSlateRoundedBoxBrush PillBrush{FLinearColor::White};
	/** Points at the vehicle preview picture while there is one. */
	mutable FSlateBrush ShowcaseBrush;
};
