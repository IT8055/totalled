#pragma once

#include "CoreMinimal.h"
#include "Game/TotalledInput.h"

/** What one row of the options screen shows. Built by the game mode (TotalledGameMode_Options.cpp). */
struct FHudOptionsRow
{
	enum class EKind : uint8
	{
		/** LEFT / RIGHT changes the value. */
		Value,
		/** A / ENTER does something (APPLY, RESET TO DEFAULTS). */
		Button,
		/** A heading on the CONTROLS page, never selected. */
		Header,
		/** An action with a CONTROLLER cell and a KEYBOARD cell. */
		Binding
	};

	EKind Kind = EKind::Value;
	FString Label;
	FString Value;
	/** 0..1 for a slider drawn under the value, negative for none. */
	float Fill = -1.0f;
	/** Greyed out and skipped by the cursor, with the reason as its value. */
	bool bDisabled = false;
	/** A change waiting for APPLY. */
	bool bPending = false;
	/** Binding rows: the labels of the two cells, and the text shown instead of a controller binding that cannot change. */
	FString PadKey;
	FString KeyboardKey;
	FString PadFixed;
};

/** Rows shown at once. The game mode scrolls so the selected row stays inside them. */
constexpr int32 OptionsVisibleRows = 9;
constexpr int32 OptionsVisibleBindingRows = 8;

/** The options screen over the main menu, and the button names every prompt in the HUD uses. Written by the game mode. */
struct FHudOptionsState
{
	bool bOpen = false;
	/** Real seconds since it opened, since the cursor moved, and since the page changed. */
	float OpenAge = 10.0f;
	float MoveAge = 10.0f;
	float PageAge = 10.0f;

	/** GRAPHICS, AUDIO, GAMEPLAY, CONTROLS. */
	TArray<FString> Pages;
	int32 Page = 0;
	TArray<FHudOptionsRow> Rows;
	int32 Row = 0;
	/** Binding rows: 0 the controller cell, 1 the keyboard cell. */
	int32 Column = 0;
	/** First row drawn. */
	int32 Scroll = 0;
	/** What the selected row does, shown under the panel. */
	FString Help;

	/** Waiting for the new button or key of the selected cell. */
	bool bListening = false;
	bool bListenPad = false;
	float ListenLeft = 0.0f;

	/** A short note (what was swapped, what was refused), and how old it is. */
	FString Toast;
	float ToastAge = 10.0f;
	bool bToastWarn = false;

	/** KEEP THESE SETTINGS? after a display change, with the seconds left before it goes back. */
	bool bConfirm = false;
	float ConfirmLeft = 0.0f;

	/** RESET HIGH SCORES? step: open, and which button is chosen (0 CANCEL, 1 RESET). It always opens on CANCEL. */
	bool bSessionConfirm = false;
	int32 SessionChoice = 0;

	/** Speed read-outs in km/h. */
	bool bKmh = false;

	/** Current label of each action on each device, indexed by ETotalledAction. Prompts all over the HUD use these. */
	TArray<FString> PadLabels;
	TArray<FString> KeyLabels;

	/** The prompt label of an action for the device in use ("A", "RT", "SPACE", "L SHIFT"). */
	FString Label(ETotalledAction Action, bool bGamepad) const
	{
		const TArray<FString>& L = bGamepad ? PadLabels : KeyLabels;
		if (L.IsValidIndex((int32)Action))
		{
			return L[(int32)Action];
		}
		const TotalledInput::FActionInfo& Info = TotalledInput::Info(Action);
		return TotalledInput::KeyLabel(bGamepad ? Info.DefaultPad : Info.DefaultKey);
	}
};
