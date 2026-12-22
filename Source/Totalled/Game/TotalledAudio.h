#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TotalledAudio.generated.h"

class USoundBase;
class USoundAttenuation;
class UAudioComponent;

/** A world sound as it was asked for: name, location, volume and pitch before any slow-motion drop. */
DECLARE_MULTICAST_DELEGATE_FourParams(FTotalledWorldSoundDelegate, FName, const FVector&, float, float);
/** The soundtrack or the sound set has changed: loops that are playing should start again from the new one. */
DECLARE_MULTICAST_DELEGATE(FTotalledAudioStyleDelegate);

/**
 * Plays sounds by name from /Game/Totalled/Audio. Missing sounds are skipped silently,
 * so gameplay code never has to care whether the audio assets have been imported yet.
 */
UCLASS()
class TOTALLED_API UTotalledAudio : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UTotalledAudio* Get(const UObject* WorldContext);

	USoundBase* Find(FName Name);

	void Play2D(FName Name, float Volume = 1.0f, float Pitch = 1.0f);
	void PlayAt(FName Name, const FVector& Location, float Volume = 1.0f, float Pitch = 1.0f);
	/** Plays Base_1..Base_Count at random. */
	void PlayVariantAt(const TCHAR* Base, int32 Count, const FVector& Location, float Volume = 1.0f, float Pitch = 1.0f);

	UAudioComponent* StartLoop2D(FName Name, float Volume = 1.0f, float Pitch = 1.0f);
	UAudioComponent* StartLoopAttached(FName Name, USceneComponent* Attach, float Volume = 1.0f, float Pitch = 1.0f);

	/** Replay playback: a world sound at an exact pitch, ignoring the live slow motion, and not reported to OnWorldSound. */
	void PlayReplayAt(FName Name, const FVector& Location, float Volume, float Pitch);

	/** Fired for every world sound that actually plays (the replay recorder listens). */
	FTotalledWorldSoundDelegate OnWorldSound;

	/**
	 * Options volumes, 0..1. Music and effects each have a sound class that a sound mix scales, so a change is heard at once,
	 * on sounds already playing too. Master is the audio device's own volume.
	 */
	void SetVolumes(float Master, float Music, float Effects);

	/**
	 * Which soundtrack (names starting music_) and which sound set (everything else) plays: 0 is the original in
	 * /Game/Totalled/Audio, 1 and 2 are the folders B and C under it. A sound the chosen folder does not hold comes
	 * from the original, so a set only has to replace what it wants to.
	 * -TotalledMusicStyle=<n> and -TotalledSoundStyle=<n> override both for a test run.
	 */
	void SetStyles(int32 Music, int32 Sounds);
	int32 GetMusicStyle() const { return MusicStyle; }
	int32 GetSoundStyle() const { return SoundStyle; }
	FTotalledAudioStyleDelegate OnStylesChanged;

	/** For the options self-test: the volume the audio device has worked out for each class right now. */
	FString DescribeVolumes() const;

private:
	USoundAttenuation* GetAttenuation();
	/** Creates the two sound classes and pushes the mix that scales them, once. */
	void EnsureMix();

	UPROPERTY()
	TObjectPtr<class USoundClass> MusicClass;

	UPROPERTY()
	TObjectPtr<class USoundClass> EffectsClass;

	UPROPERTY()
	TObjectPtr<class USoundMix> VolumeMix;

	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Cache;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> Attenuation;

	TMap<FName, double> LastPlayed;

	int32 MusicStyle = 0;
	int32 SoundStyle = 0;
};
