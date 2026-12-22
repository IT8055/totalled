#pragma once

#include "CoreMinimal.h"
#include "Game/TotalledInput.h"

class UWorld;
class FJsonObject;

/**
 * The player's options: graphics, audio, gameplay and the control bindings. Owned by UTotalledGameInstance,
 * saved as TotalledSettings.json through TotalledSave. Until that file exists nothing here is applied, so a
 * fresh install looks, sounds and plays exactly as the game always has.
 */
struct FTotalledSettings
{
	// ---------------------------------------------------------------- graphics
	/** 0 windowed, 1 borderless (the desktop resolution), 2 full screen. */
	int32 WindowMode = 0;
	FIntPoint Resolution = FIntPoint(1920, 1080);
	bool bVSync = false;
	/** Frames per second, 0 for no limit. */
	int32 FrameLimit = 0;
	/** Percent of the output resolution the 3D view is rendered at, 50..100. */
	int32 ResolutionScale = 100;
	/** 0 LOW, 1 MEDIUM, 2 HIGH, 3 ULTRA, 4 CUSTOM (the groups below no longer match one level). */
	int32 Preset = 3;
	/** The last level picked as a preset. The engine's other groups (view distance, textures, shading...) stay on it under CUSTOM. */
	int32 PresetBase = 3;
	int32 Shadows = 3;
	int32 Effects = 3;
	int32 PostProcess = 3;
	int32 AntiAliasing = 3;
	/** Caps the frame-time governor's loose debris detail: 0 LOW, 1 MEDIUM, 2 HIGH (no cap). */
	int32 Debris = 2;

	// ---------------------------------------------------------------- audio, 0..100
	int32 MasterVolume = 100;
	int32 MusicVolume = 100;
	int32 EffectsVolume = 100;
	/** Which soundtrack plays: 0 the original, 1 and 2 the alternatives (see UTotalledAudio::SetStyles). */
	int32 MusicStyle = 0;
	/** Which set of scoring, menu and engine sounds plays: 0 the original, 1 and 2 the alternatives. */
	int32 SoundStyle = 0;

	// ---------------------------------------------------------------- gameplay
	bool bKmh = false;
	bool bVibration = true;
	/** 0 OFF, 1 LOW, 2 FULL. */
	int32 CameraShake = 2;
	/** 0..4, 2 is the original linear response. */
	int32 Steering = 2;
	/** Stick dead zone in percent; the game always used 18. */
	int32 DeadZone = 18;
	bool bInvertReplayLookY = false;

	FTotalledBindings Bindings;

	/** True when this was read from TotalledSettings.json (or has since been saved there). */
	bool bFromFile = false;

	/** The live settings: the game instance's, or plain defaults before it exists. */
	static FTotalledSettings& Get();
	static void SetActive(FTotalledSettings* InSettings);

	static FString FilePath();
	/** Reads FilePath(). Returns false, leaving the defaults, if there is no file or it cannot be read. */
	bool Load();
	bool LoadFrom(const FString& Path);
	/** Writes FilePath() when TotalledSave allows it. */
	bool Save();

	void ToJson(FJsonObject& Root) const;
	void FromJson(const FJsonObject& Root);
	/** Every value, for the self-test and the start-up log. */
	FString Describe() const;
	bool SameAs(const FTotalledSettings& Other) const;

	void ResetGraphics();
	void ResetAudio();
	void ResetGameplay();
	void ResetControls() { Bindings.Reset(); }

	/** Sets the four groups (and the rest of the engine's groups) to one level. */
	void SetPreset(int32 Level);
	/** CUSTOM unless all four groups match one level. */
	void UpdatePreset();

	float ShakeScale() const;
	float SteerExponent() const;
	/** Highest detail the debris governor may run at. */
	float DebrisCap() const;

	/** "60 MPH" or "97 KM/H" from a speed in mph. */
	static FString SpeedText(float Mph);
	static FString SpeedUnit();
	static float SpeedValue(float Mph);

	static const TArray<int32>& FrameLimits();
	static const TArray<FString>& LevelNames();
	/** What the options screen calls the three soundtracks and the three sound sets. */
	static const TCHAR* MusicStyleName(int32 Style);
	static const TCHAR* SoundStyleName(int32 Style);
	static constexpr int32 NumAudioStyles = 3;
};

/** Pushing the settings into the engine. Each call logs what it set. */
namespace TotalledSettingsApply
{
	/** Scalability groups, resolution scale, V-sync and the frame rate limit. */
	void Graphics(const FTotalledSettings& S);
	/**
	 * Window mode and resolution. Skipped (and logged) when the run asked for its own size with -RenderOffScreen or
	 * -TotalledShots= unless -TotalledApplyDisplay is also given. Returns true if it was applied.
	 */
	bool Display(const FTotalledSettings& S);
	bool DisplayAllowed();
	/** Volumes (through UTotalledAudio) and the debris cap (UVoxelWorldSubsystem). */
	void World(const FTotalledSettings& S, UWorld* InWorld);
	/** Resolutions to offer, smallest first, never empty. */
	TArray<FIntPoint> Resolutions();
	/** Window mode and resolution the game is running at now. */
	void CurrentDisplay(int32& OutMode, FIntPoint& OutResolution);
	/** One line with the engine values that matter, for the log. */
	FString EngineState();
	/**
	 * Called as the game shuts down, after the engine has written GameUserSettings.ini: writes back the scalability groups
	 * and window the engine started with, so these options live only in TotalledSettings.json.
	 */
	void RestoreEngineSaves();
}
