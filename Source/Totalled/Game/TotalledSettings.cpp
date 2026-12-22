#include "Game/TotalledSettings.h"
#include "Game/TotalledSave.h"
#include "Game/TotalledAudio.h"
#include "Voxel/VoxelWorldSubsystem.h"
#include "Totalled.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Scalability.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UnrealEngine.h"

namespace
{
	FTotalledSettings* GActiveSettings = nullptr;

	const TCHAR* WindowModeIds[] = { TEXT("windowed"), TEXT("borderless"), TEXT("fullscreen") };
	const TCHAR* ShakeIds[] = { TEXT("off"), TEXT("low"), TEXT("full") };

	int32 ReadInt(const FJsonObject& Obj, const TCHAR* Field, int32 Fallback, int32 Min, int32 Max)
	{
		double V = 0.0;
		return Obj.TryGetNumberField(Field, V) ? FMath::Clamp(FMath::RoundToInt32(V), Min, Max) : Fallback;
	}

	bool ReadBool(const FJsonObject& Obj, const TCHAR* Field, bool Fallback)
	{
		bool V = false;
		return Obj.TryGetBoolField(Field, V) ? V : Fallback;
	}

	int32 ReadName(const FJsonObject& Obj, const TCHAR* Field, const TCHAR* const* Names, int32 Count, int32 Fallback)
	{
		FString V;
		if (Obj.TryGetStringField(Field, V))
		{
			for (int32 i = 0; i < Count; ++i)
			{
				if (V.Equals(Names[i], ESearchCase::IgnoreCase))
				{
					return i;
				}
			}
		}
		return Fallback;
	}

	EWindowMode::Type ToWindowMode(int32 Mode)
	{
		return Mode == 2 ? EWindowMode::Fullscreen : (Mode == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
	}

	float CVarFloat(const TCHAR* Name)
	{
		const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name);
		return V ? V->GetFloat() : -1.0f;
	}
}

FTotalledSettings& FTotalledSettings::Get()
{
	static FTotalledSettings Defaults;
	return GActiveSettings ? *GActiveSettings : Defaults;
}

void FTotalledSettings::SetActive(FTotalledSettings* InSettings)
{
	GActiveSettings = InSettings;
}

FString FTotalledSettings::FilePath()
{
	return TotalledSave::PathFor(TEXT("TotalledSettings.json"));
}

bool FTotalledSettings::Load()
{
	return LoadFrom(FilePath());
}

bool FTotalledSettings::LoadFrom(const FString& Path)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogTotalled, Warning, TEXT("Settings: %s could not be read, using the defaults"), *Path);
		return false;
	}
	FromJson(*Root);
	bFromFile = true;
	return true;
}

bool FTotalledSettings::Save()
{
	// Unattended runs never write the player's own files (see TotalledSave.h); a test profile is fine.
	if (!TotalledSave::MayWrite())
	{
		return false;
	}
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	ToJson(*Root);
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Root, Writer);
	const bool bOk = FFileHelper::SaveStringToFile(Text, *FilePath());
	bFromFile = bFromFile || bOk;
	UE_LOG(LogTotalled, Display, TEXT("Settings: %s %s"), bOk ? TEXT("saved") : TEXT("could not save"), *FilePath());
	return bOk;
}

void FTotalledSettings::ToJson(FJsonObject& Root) const
{
	Root.SetNumberField(TEXT("version"), 1);

	const TSharedRef<FJsonObject> G = MakeShared<FJsonObject>();
	G->SetStringField(TEXT("display_mode"), WindowModeIds[FMath::Clamp(WindowMode, 0, 2)]);
	G->SetNumberField(TEXT("resolution_x"), Resolution.X);
	G->SetNumberField(TEXT("resolution_y"), Resolution.Y);
	G->SetBoolField(TEXT("vsync"), bVSync);
	G->SetNumberField(TEXT("frame_limit"), FrameLimit);
	G->SetNumberField(TEXT("resolution_scale"), ResolutionScale);
	G->SetStringField(TEXT("preset"), LevelNames()[FMath::Clamp(Preset, 0, 4)]);
	G->SetNumberField(TEXT("preset_base"), PresetBase);
	G->SetNumberField(TEXT("shadows"), Shadows);
	G->SetNumberField(TEXT("effects"), Effects);
	G->SetNumberField(TEXT("post_processing"), PostProcess);
	G->SetNumberField(TEXT("anti_aliasing"), AntiAliasing);
	G->SetNumberField(TEXT("debris_detail"), Debris);
	Root.SetObjectField(TEXT("graphics"), G);

	const TSharedRef<FJsonObject> A = MakeShared<FJsonObject>();
	A->SetNumberField(TEXT("master"), MasterVolume);
	A->SetNumberField(TEXT("music"), MusicVolume);
	A->SetNumberField(TEXT("effects"), EffectsVolume);
	A->SetNumberField(TEXT("music_style"), MusicStyle);
	A->SetNumberField(TEXT("sound_style"), SoundStyle);
	Root.SetObjectField(TEXT("audio"), A);

	const TSharedRef<FJsonObject> P = MakeShared<FJsonObject>();
	P->SetStringField(TEXT("speed_units"), bKmh ? TEXT("kmh") : TEXT("mph"));
	P->SetBoolField(TEXT("vibration"), bVibration);
	P->SetStringField(TEXT("camera_shake"), ShakeIds[FMath::Clamp(CameraShake, 0, 2)]);
	P->SetNumberField(TEXT("steering"), Steering);
	P->SetNumberField(TEXT("dead_zone"), DeadZone);
	P->SetBoolField(TEXT("invert_replay_look_y"), bInvertReplayLookY);
	Root.SetObjectField(TEXT("gameplay"), P);

	const TSharedRef<FJsonObject> C = MakeShared<FJsonObject>();
	Bindings.Save(*C);
	Root.SetObjectField(TEXT("controls"), C);
}

void FTotalledSettings::FromJson(const FJsonObject& Root)
{
	*this = FTotalledSettings();
	const TSharedPtr<FJsonObject>* Obj = nullptr;
	if (Root.TryGetObjectField(TEXT("graphics"), Obj) && Obj && Obj->IsValid())
	{
		const FJsonObject& G = **Obj;
		WindowMode = ReadName(G, TEXT("display_mode"), WindowModeIds, 3, WindowMode);
		Resolution.X = ReadInt(G, TEXT("resolution_x"), Resolution.X, 640, 16384);
		Resolution.Y = ReadInt(G, TEXT("resolution_y"), Resolution.Y, 360, 16384);
		bVSync = ReadBool(G, TEXT("vsync"), bVSync);
		FrameLimit = ReadInt(G, TEXT("frame_limit"), FrameLimit, 0, 1000);
		if (!FrameLimits().Contains(FrameLimit))
		{
			FrameLimit = 0;
		}
		ResolutionScale = ReadInt(G, TEXT("resolution_scale"), ResolutionScale, 50, 100);
		TArray<const TCHAR*> Levels;
		for (const FString& L : LevelNames())
		{
			Levels.Add(*L);
		}
		Preset = ReadName(G, TEXT("preset"), Levels.GetData(), Levels.Num(), Preset);
		PresetBase = ReadInt(G, TEXT("preset_base"), Preset < 4 ? Preset : PresetBase, 0, 3);
		Shadows = ReadInt(G, TEXT("shadows"), Shadows, 0, 3);
		Effects = ReadInt(G, TEXT("effects"), Effects, 0, 3);
		PostProcess = ReadInt(G, TEXT("post_processing"), PostProcess, 0, 3);
		AntiAliasing = ReadInt(G, TEXT("anti_aliasing"), AntiAliasing, 0, 3);
		Debris = ReadInt(G, TEXT("debris_detail"), Debris, 0, 2);
		UpdatePreset();
	}
	if (Root.TryGetObjectField(TEXT("audio"), Obj) && Obj && Obj->IsValid())
	{
		MasterVolume = ReadInt(**Obj, TEXT("master"), MasterVolume, 0, 100);
		MusicVolume = ReadInt(**Obj, TEXT("music"), MusicVolume, 0, 100);
		EffectsVolume = ReadInt(**Obj, TEXT("effects"), EffectsVolume, 0, 100);
		MusicStyle = ReadInt(**Obj, TEXT("music_style"), MusicStyle, 0, NumAudioStyles - 1);
		SoundStyle = ReadInt(**Obj, TEXT("sound_style"), SoundStyle, 0, NumAudioStyles - 1);
	}
	if (Root.TryGetObjectField(TEXT("gameplay"), Obj) && Obj && Obj->IsValid())
	{
		const FJsonObject& P = **Obj;
		FString Units;
		bKmh = P.TryGetStringField(TEXT("speed_units"), Units) ? Units.Equals(TEXT("kmh"), ESearchCase::IgnoreCase) : bKmh;
		bVibration = ReadBool(P, TEXT("vibration"), bVibration);
		CameraShake = ReadName(P, TEXT("camera_shake"), ShakeIds, 3, CameraShake);
		Steering = ReadInt(P, TEXT("steering"), Steering, 0, 4);
		DeadZone = ReadInt(P, TEXT("dead_zone"), DeadZone, 5, 40);
		bInvertReplayLookY = ReadBool(P, TEXT("invert_replay_look_y"), bInvertReplayLookY);
	}
	if (Root.TryGetObjectField(TEXT("controls"), Obj) && Obj && Obj->IsValid())
	{
		Bindings.Load(**Obj);
	}
}

FString FTotalledSettings::Describe() const
{
	FString Out = FString::Printf(TEXT("mode=%s res=%dx%d vsync=%d fps=%d scale=%d preset=%s base=%d shadows=%d effects=%d post=%d aa=%d debris=%d master=%d music=%d sfx=%d units=%s vibration=%d shake=%d steering=%d deadzone=%d invertY=%d"),
		WindowModeIds[FMath::Clamp(WindowMode, 0, 2)], Resolution.X, Resolution.Y, bVSync ? 1 : 0, FrameLimit, ResolutionScale, *LevelNames()[FMath::Clamp(Preset, 0, 4)], PresetBase,
		Shadows, Effects, PostProcess, AntiAliasing, Debris, MasterVolume, MusicVolume, EffectsVolume, bKmh ? TEXT("kmh") : TEXT("mph"),
		bVibration ? 1 : 0, CameraShake, Steering, DeadZone, bInvertReplayLookY ? 1 : 0);
	Out += Bindings == FTotalledBindings() ? TEXT(" controls=default") : TEXT(" controls=custom");
	Out += FString::Printf(TEXT(" music_style=%d sound_style=%d"), MusicStyle, SoundStyle);
	return Out;
}

const TCHAR* FTotalledSettings::MusicStyleName(int32 Style)
{
	static const TCHAR* Names[NumAudioStyles] = { TEXT("BREAKBEAT"), TEXT("SYNTHWAVE"), TEXT("LO-FI") };
	return Names[FMath::Clamp(Style, 0, NumAudioStyles - 1)];
}

const TCHAR* FTotalledSettings::SoundStyleName(int32 Style)
{
	static const TCHAR* Names[NumAudioStyles] = { TEXT("ARCADE"), TEXT("MELLOW"), TEXT("RETRO") };
	return Names[FMath::Clamp(Style, 0, NumAudioStyles - 1)];
}

bool FTotalledSettings::SameAs(const FTotalledSettings& O) const
{
	return WindowMode == O.WindowMode && Resolution == O.Resolution && bVSync == O.bVSync && FrameLimit == O.FrameLimit && ResolutionScale == O.ResolutionScale
		&& Preset == O.Preset && PresetBase == O.PresetBase && Shadows == O.Shadows && Effects == O.Effects && PostProcess == O.PostProcess && AntiAliasing == O.AntiAliasing
		&& Debris == O.Debris && MasterVolume == O.MasterVolume && MusicVolume == O.MusicVolume && EffectsVolume == O.EffectsVolume && bKmh == O.bKmh
		&& bVibration == O.bVibration && CameraShake == O.CameraShake && Steering == O.Steering && DeadZone == O.DeadZone
		&& bInvertReplayLookY == O.bInvertReplayLookY && Bindings == O.Bindings && MusicStyle == O.MusicStyle && SoundStyle == O.SoundStyle;
}

void FTotalledSettings::ResetGraphics()
{
	const FTotalledSettings D;
	// The window stays as it is: the display rows are reset through APPLY and its KEEP THESE SETTINGS check.
	bVSync = D.bVSync;
	FrameLimit = D.FrameLimit;
	ResolutionScale = D.ResolutionScale;
	SetPreset(D.Preset);
	Debris = D.Debris;
}

void FTotalledSettings::ResetAudio()
{
	const FTotalledSettings D;
	MasterVolume = D.MasterVolume;
	MusicVolume = D.MusicVolume;
	EffectsVolume = D.EffectsVolume;
	MusicStyle = D.MusicStyle;
	SoundStyle = D.SoundStyle;
}

void FTotalledSettings::ResetGameplay()
{
	const FTotalledSettings D;
	bKmh = D.bKmh;
	bVibration = D.bVibration;
	CameraShake = D.CameraShake;
	Steering = D.Steering;
	DeadZone = D.DeadZone;
	bInvertReplayLookY = D.bInvertReplayLookY;
}

void FTotalledSettings::SetPreset(int32 Level)
{
	Level = FMath::Clamp(Level, 0, 3);
	Preset = Level;
	PresetBase = Level;
	Shadows = Effects = PostProcess = AntiAliasing = Level;
}

void FTotalledSettings::UpdatePreset()
{
	const bool bAllSame = Shadows == Effects && Effects == PostProcess && PostProcess == AntiAliasing && Shadows == PresetBase;
	Preset = bAllSame ? Shadows : 4;
}

float FTotalledSettings::ShakeScale() const
{
	return CameraShake <= 0 ? 0.0f : (CameraShake == 1 ? 0.4f : 1.0f);
}

float FTotalledSettings::SteerExponent() const
{
	// Above 1 is gentler round the centre, below 1 quicker. Full lock is always full stick.
	static const float Exponents[] = { 1.7f, 1.3f, 1.0f, 0.8f, 0.62f };
	return Exponents[FMath::Clamp(Steering, 0, 4)];
}

float FTotalledSettings::DebrisCap() const
{
	return Debris <= 0 ? 0.5f : (Debris == 1 ? 0.75f : 1.0f);
}

float FTotalledSettings::SpeedValue(float Mph)
{
	return Get().bKmh ? Mph * 1.609344f : Mph;
}

FString FTotalledSettings::SpeedUnit()
{
	return Get().bKmh ? TEXT("KM/H") : TEXT("MPH");
}

FString FTotalledSettings::SpeedText(float Mph)
{
	return FString::Printf(TEXT("%d %s"), FMath::RoundToInt(SpeedValue(Mph)), *SpeedUnit());
}

const TArray<int32>& FTotalledSettings::FrameLimits()
{
	static const TArray<int32> Limits = { 30, 60, 90, 120, 144, 0 };
	return Limits;
}

const TArray<FString>& FTotalledSettings::LevelNames()
{
	static const TArray<FString> Names = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("ULTRA"), TEXT("CUSTOM") };
	return Names;
}

// ---------------------------------------------------------------------------------------------
// Applying

namespace
{
	/** What the engine had before the options first changed it, so its own save files can be put back (RestoreEngineSaves). */
	struct FEngineAsLaunched
	{
		bool bScalability = false;
		Scalability::FQualityLevels Levels;
		float ScreenPercentage = 0.0f;
		bool bDisplay = false;
		EWindowMode::Type Mode = EWindowMode::Windowed;
		FIntPoint Resolution = FIntPoint::ZeroValue;
		EWindowMode::Type ConfirmedMode = EWindowMode::Windowed;
		FIntPoint ConfirmedResolution = FIntPoint::ZeroValue;
	};
	FEngineAsLaunched GTouched;
}

void TotalledSettingsApply::RestoreEngineSaves()
{
	// The engine writes the scalability groups and the window to GameUserSettings.ini as it shuts down (UGameEngine::PreExit),
	// before the game instance shuts down and calls this. Writing the launch values back over them means a run with no
	// TotalledSettings.json starts exactly as the game always has, whatever an earlier run with one had set.
	UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!GUS || (!GTouched.bScalability && !GTouched.bDisplay))
	{
		return;
	}
	if (GTouched.bScalability)
	{
		Scalability::SetQualityLevels(GTouched.Levels);
		if (IConsoleVariable* Pct = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
		{
			Pct->Set(GTouched.ScreenPercentage, ECVF_SetByScalability);
		}
		Scalability::SaveState(GGameUserSettingsIni);
	}
	if (GTouched.bDisplay)
	{
		GUS->SetFullscreenMode(GTouched.ConfirmedMode);
		GUS->SetScreenResolution(GTouched.ConfirmedResolution);
		GUS->ConfirmVideoMode();
		GUS->SetFullscreenMode(GTouched.Mode);
		GUS->SetScreenResolution(GTouched.Resolution);
		GUS->SaveConfig(CPF_Config, *GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
	UE_LOG(LogTotalled, Display, TEXT("Settings: engine's GameUserSettings.ini put back as launched (scalability %d, display %d)"), GTouched.bScalability ? 1 : 0, GTouched.bDisplay ? 1 : 0);
}

void TotalledSettingsApply::Graphics(const FTotalledSettings& S)
{
	if (!GEngine)
	{
		return;
	}
	// Straight to the scalability groups and console variables, not through UGameUserSettings's own fields.
	// TotalledSettings.json is the only place these are kept: RestoreEngineSaves puts the engine's copy back on the way out.
	if (!GTouched.bScalability)
	{
		GTouched.bScalability = true;
		GTouched.Levels = Scalability::GetQualityLevels();
		GTouched.ScreenPercentage = CVarFloat(TEXT("r.ScreenPercentage"));
	}
	const Scalability::FQualityLevels& Launch = GTouched.Levels;
	Scalability::FQualityLevels Q = Scalability::GetQualityLevels();
	// The groups the options screen does not show follow the preset.
	const int32 Base = FMath::Clamp(S.PresetBase, 0, 3);
	Q.ViewDistanceQuality = Base;
	Q.TextureQuality = Base;
	Q.FoliageQuality = Base;
	Q.ShadingQuality = Base;
	Q.GlobalIlluminationQuality = Base;
	Q.ReflectionQuality = Base;
	Q.ShadowQuality = FMath::Clamp(S.Shadows, 0, 3);
	Q.EffectsQuality = FMath::Clamp(S.Effects, 0, 3);
	Q.PostProcessQuality = FMath::Clamp(S.PostProcess, 0, 3);
	Q.AntiAliasingQuality = FMath::Clamp(S.AntiAliasing, 0, 3);
	// 100% is whatever the game started with (the engine's own default), so full scale changes nothing.
	Q.ResolutionQuality = S.ResolutionScale >= 100 ? Launch.ResolutionQuality : (float)FMath::Clamp(S.ResolutionScale, 50, 100);
	Scalability::SetQualityLevels(Q);
	if (S.ResolutionScale >= 100 && Launch.ResolutionQuality <= 0.0f)
	{
		// A resolution group of 0 leaves the screen percentage alone, so an earlier scale has to be undone by hand.
		if (IConsoleVariable* Pct = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
		{
			Pct->Set(GTouched.ScreenPercentage, ECVF_SetByScalability);
		}
	}
	if (IConsoleVariable* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))
	{
		VSync->Set(S.bVSync ? 1 : 0, ECVF_SetByGameSetting);
	}
	GEngine->SetMaxFPS((float)S.FrameLimit);
	UE_LOG(LogTotalled, Display, TEXT("Settings: graphics applied, now %s"), *EngineState());
}

bool TotalledSettingsApply::DisplayAllowed()
{
	const TCHAR* Cmd = FCommandLine::Get();
	FString Shots;
	const bool bTestSize = FParse::Param(Cmd, TEXT("RenderOffScreen")) || FParse::Value(Cmd, TEXT("TotalledShots="), Shots);
	return !bTestSize || FParse::Param(Cmd, TEXT("TotalledApplyDisplay"));
}

bool TotalledSettingsApply::Display(const FTotalledSettings& S)
{
	UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!GUS)
	{
		return false;
	}
	if (!DisplayAllowed())
	{
		UE_LOG(LogTotalled, Display, TEXT("Settings: display %s %dx%d not applied, this run asked for its own size (add -TotalledApplyDisplay to apply it)"),
			WindowModeIds[FMath::Clamp(S.WindowMode, 0, 2)], S.Resolution.X, S.Resolution.Y);
		return false;
	}
	if (!GTouched.bDisplay)
	{
		GTouched.bDisplay = true;
		GTouched.Mode = GUS->GetFullscreenMode();
		GTouched.Resolution = GUS->GetScreenResolution();
		GTouched.ConfirmedMode = GUS->GetLastConfirmedFullscreenMode();
		GTouched.ConfirmedResolution = GUS->GetLastConfirmedScreenResolution();
	}
	const EWindowMode::Type Mode = ToWindowMode(S.WindowMode);
	GUS->SetFullscreenMode(Mode);
	GUS->SetScreenResolution(Mode == EWindowMode::WindowedFullscreen ? GUS->GetDesktopResolution() : S.Resolution);
	// The command line (-windowed -ResX= from PlayTotalled.bat) must not override what the player chose.
	GUS->ApplyResolutionSettings(false);
	UE_LOG(LogTotalled, Display, TEXT("Settings: display applied %s %dx%d"), WindowModeIds[FMath::Clamp(S.WindowMode, 0, 2)], S.Resolution.X, S.Resolution.Y);
	return true;
}

void TotalledSettingsApply::World(const FTotalledSettings& S, UWorld* InWorld)
{
	if (!InWorld)
	{
		return;
	}
	if (UTotalledAudio* Audio = InWorld->GetSubsystem<UTotalledAudio>())
	{
		Audio->SetStyles(S.MusicStyle, S.SoundStyle);
		Audio->SetVolumes(S.MasterVolume / 100.0f, S.MusicVolume / 100.0f, S.EffectsVolume / 100.0f);
	}
	if (UVoxelWorldSubsystem* VW = InWorld->GetSubsystem<UVoxelWorldSubsystem>())
	{
		VW->MaxDetail = S.DebrisCap();
	}
	UE_LOG(LogTotalled, Display, TEXT("Settings: world applied master=%d music=%d effects=%d debris cap=%.2f"), S.MasterVolume, S.MusicVolume, S.EffectsVolume, S.DebrisCap());
}

TArray<FIntPoint> TotalledSettingsApply::Resolutions()
{
	TArray<FIntPoint> Found;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Found);
	FIntPoint Desktop(1920, 1080);
	if (GEngine && GEngine->GetGameUserSettings())
	{
		Desktop = GEngine->GetGameUserSettings()->GetDesktopResolution();
	}
	if (Found.Num() == 0)
	{
		for (const FIntPoint& P : { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160) })
		{
			if (Desktop.X <= 0 || (P.X <= Desktop.X && P.Y <= Desktop.Y))
			{
				Found.Add(P);
			}
		}
	}
	TArray<FIntPoint> Out;
	for (const FIntPoint& P : Found)
	{
		// Smaller than 720p is no use for this HUD.
		if (P.X >= 1280 && P.Y >= 720 && !Out.Contains(P))
		{
			Out.Add(P);
		}
	}
	if (Out.Num() == 0)
	{
		Out.Add(FIntPoint(1920, 1080));
	}
	Out.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X * A.Y != B.X * B.Y ? A.X * A.Y < B.X * B.Y : A.X < B.X; });
	return Out;
}

void TotalledSettingsApply::CurrentDisplay(int32& OutMode, FIntPoint& OutResolution)
{
	const EWindowMode::Type Mode = GSystemResolution.WindowMode;
	OutMode = Mode == EWindowMode::Fullscreen ? 2 : (Mode == EWindowMode::WindowedFullscreen ? 1 : 0);
	OutResolution = FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY);
}

FString TotalledSettingsApply::EngineState()
{
	return FString::Printf(TEXT("r.ScreenPercentage=%.0f sg.ShadowQuality=%.0f sg.EffectsQuality=%.0f sg.PostProcessQuality=%.0f sg.AntiAliasingQuality=%.0f sg.ViewDistanceQuality=%.0f sg.TextureQuality=%.0f r.VSync=%.0f MaxFPS=%.0f window=%dx%d mode=%d"),
		CVarFloat(TEXT("r.ScreenPercentage")), CVarFloat(TEXT("sg.ShadowQuality")), CVarFloat(TEXT("sg.EffectsQuality")), CVarFloat(TEXT("sg.PostProcessQuality")),
		CVarFloat(TEXT("sg.AntiAliasingQuality")), CVarFloat(TEXT("sg.ViewDistanceQuality")), CVarFloat(TEXT("sg.TextureQuality")), CVarFloat(TEXT("r.VSync")),
		GEngine ? GEngine->GetMaxFPS() : -1.0f, GSystemResolution.ResX, GSystemResolution.ResY, (int32)GSystemResolution.WindowMode);
}
