#pragma once

#include "CoreMinimal.h"

/** What the replay viewer overlay draws. Written by UTotalledReplay every frame, read by the HUD widget. */
struct FTotalledReplayHud
{
	/** A recording of the last attempt is ready (the results screen offers it). */
	bool bAvailable = false;
	/** The viewer is open. */
	bool bOpen = false;
	/** Clean screen for filming: nothing is drawn. */
	bool bClean = false;
	/** Real seconds since the clean screen was switched on, for a brief "how to undo" hint. */
	float CleanAge = 10.0f;
	/** Real seconds since the viewer opened. */
	float OpenAge = 0.0f;

	bool bPlaying = false;
	bool bAtEnd = false;
	/** Some wrecks are still being rebuilt after a jump in time. */
	bool bCatchingUp = false;
	/** Chosen playback speed (0.1 .. 2) and the rate actually applied this frame (negative while rewinding). */
	float Speed = 1.0f;
	float Rate = 0.0f;
	/** Real seconds since the speed last changed. */
	float SpeedAge = 10.0f;

	/** Playhead and length of the recording, in seconds of game time from its start. */
	float Time = 0.0f;
	float Length = 1.0f;
	/** First impact and explosions as 0..1 positions along the timeline. Negative for none. */
	float Impact01 = -1.0f;
	TArray<float> Blasts01;

	FString CameraName;
	int32 CameraIndex = 0;
	int32 CameraCount = 1;
	/** Real seconds since the camera last changed. */
	float CameraAge = 10.0f;
	/** Extra controls for the current camera, already worded for the device in use. */
	FString CameraHint;

	// Saving and saved replays (Game/TotalledReplayFile.h)
	/** A replay loaded from disk: SAVE is left off the legend and whose replay it is shows at the top right. */
	bool bFromFile = false;
	/** For a loaded replay: "DOWNTOWN", "£1,234,567  GOLD", "22 DEC 2026  14:05". */
	FString FileLevel;
	FString FileScore;
	FString FileDate;
	/** "SAVING", "REPLAY SAVED", "ALREADY SAVED", "SAVE FAILED". Empty for none. */
	FString SaveMessage;
	/** The message is a failure (drawn red) rather than news. */
	bool bSaveMessageBad = false;
	/** Real seconds since the message changed. */
	float SaveMessageAge = 10.0f;
	/** A save is being written in the background. */
	bool bSaving = false;
};
