#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TotalledAudio.generated.h"

class USoundBase;
class USoundAttenuation;
class UAudioComponent;

/** A world sound as it was asked for: name, location, volume and pitch before any slow-motion drop. */
DECLARE_MULTICAST_DELEGATE_FourParams(FTotalledWorldSoundDelegate, FName, const FVector&, float, float);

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

private:
	USoundAttenuation* GetAttenuation();

	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Cache;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> Attenuation;

	TMap<FName, double> LastPlayed;
};
