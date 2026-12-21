#include "Game/TotalledAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Engine/Engine.h"
#include "Sound/AudioSettings.h"
#include "Totalled.h"

UTotalledAudio* UTotalledAudio::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UTotalledAudio>() : nullptr;
}

USoundBase* UTotalledAudio::Find(FName Name)
{
	if (const TObjectPtr<USoundBase>* Found = Cache.Find(Name))
	{
		return *Found;
	}
	const FString Path = FString::Printf(TEXT("/Game/Totalled/Audio/%s.%s"), *Name.ToString(), *Name.ToString());
	USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Sound && VolumeMix)
	{
		// Every sound goes through here, so this is where each one learns whether the music or the effects volume scales it.
		Sound->SoundClassObject = Name.ToString().StartsWith(TEXT("music_")) ? MusicClass : EffectsClass;
	}
	Cache.Add(Name, Sound);
	return Sound;
}

void UTotalledAudio::EnsureMix()
{
	if (VolumeMix)
	{
		return;
	}
	// Only made once a volume setting exists, so without a settings file every sound plays exactly as it always did.
	// The two classes start as copies of the class the sounds had, so only the volume ever differs.
	const USoundClass* Original = nullptr;
	for (const TPair<FName, TObjectPtr<USoundBase>>& Pair : Cache)
	{
		if (Pair.Value && !Original)
		{
			Original = Pair.Value->GetSoundClass();
		}
	}
	if (!Original)
	{
		Original = GetDefault<UAudioSettings>()->GetDefaultSoundClass();
	}
	MusicClass = NewObject<USoundClass>(this, TEXT("TotalledMusic"));
	EffectsClass = NewObject<USoundClass>(this, TEXT("TotalledEffects"));
	if (Original)
	{
		MusicClass->Properties = Original->Properties;
		EffectsClass->Properties = Original->Properties;
	}
	// A loaded class registers itself with the audio devices in PostLoad; one made at run time has to be registered
	// by hand, or the devices never see it and a mix cannot change its volume.
	if (FAudioDeviceManager* Manager = GEngine ? GEngine->GetAudioDeviceManager() : nullptr)
	{
		Manager->RegisterSoundClass(MusicClass);
		Manager->RegisterSoundClass(EffectsClass);
	}
	for (const TPair<FName, TObjectPtr<USoundBase>>& Pair : Cache)
	{
		if (Pair.Value)
		{
			Pair.Value->SoundClassObject = Pair.Key.ToString().StartsWith(TEXT("music_")) ? MusicClass : EffectsClass;
		}
	}
	UE_LOG(LogTotalled, Display, TEXT("Audio: volume classes made from %s, %d sounds so far"), Original ? *Original->GetName() : TEXT("nothing"), Cache.Num());
	VolumeMix = NewObject<USoundMix>(this, TEXT("TotalledVolumes"));
	UGameplayStatics::SetSoundMixClassOverride(this, VolumeMix, MusicClass, 1.0f, 1.0f, 0.0f, false);
	UGameplayStatics::SetSoundMixClassOverride(this, VolumeMix, EffectsClass, 1.0f, 1.0f, 0.0f, false);
	UGameplayStatics::PushSoundMixModifier(this, VolumeMix);
}

void UTotalledAudio::SetVolumes(float Master, float Music, float Effects)
{
	EnsureMix();
	UGameplayStatics::SetSoundMixClassOverride(this, VolumeMix, MusicClass, FMath::Clamp(Music, 0.0f, 1.0f), 1.0f, 0.0f, false);
	UGameplayStatics::SetSoundMixClassOverride(this, VolumeMix, EffectsClass, FMath::Clamp(Effects, 0.0f, 1.0f), 1.0f, 0.0f, false);
	if (UWorld* World = GetWorld())
	{
		if (FAudioDeviceHandle Device = World->GetAudioDevice())
		{
			Device->SetTransientPrimaryVolume(FMath::Clamp(Master, 0.0f, 1.0f));
		}
	}
}

FString UTotalledAudio::DescribeVolumes() const
{
	const UWorld* World = GetWorld();
	FAudioDeviceHandle Device = World ? World->GetAudioDevice() : FAudioDeviceHandle();
	if (!Device || !MusicClass || !EffectsClass)
	{
		return TEXT("no volume classes");
	}
	// The worked-out class volumes live on the audio thread, so they are logged from there.
	FAudioDevice* Raw = Device.GetAudioDevice();
	USoundClass* MusicPtr = MusicClass;
	USoundClass* EffectsPtr = EffectsClass;
	FAudioThread::RunCommandOnAudioThread([Raw, MusicPtr, EffectsPtr]()
	{
		const FSoundClassProperties* Music = Raw->GetSoundClassCurrentProperties(MusicPtr);
		const FSoundClassProperties* Effects = Raw->GetSoundClassCurrentProperties(EffectsPtr);
		UE_LOG(LogTotalled, Display, TEXT("Audio: device sees music class %.2f, effects class %.2f, master %.2f"), Music ? Music->Volume : -1.0f, Effects ? Effects->Volume : -1.0f,
			Raw->GetTransientPrimaryVolume());
	});
	FString Out = TEXT("sounds");
	for (const TPair<FName, TObjectPtr<USoundBase>>& Pair : Cache)
	{
		if (Pair.Value)
		{
			const USoundClass* Class = Pair.Value->GetSoundClass();
			Out += FString::Printf(TEXT(", %s in %s (%s)"), *Pair.Key.ToString(), Class ? *Class->GetName() : TEXT("none"), *Pair.Value->GetClass()->GetName());
		}
	}
	return Out;
}

USoundAttenuation* UTotalledAudio::GetAttenuation()
{
	if (!Attenuation)
	{
		Attenuation = NewObject<USoundAttenuation>(this);
		Attenuation->Attenuation.bAttenuate = true;
		Attenuation->Attenuation.bSpatialize = true;
		Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Attenuation->Attenuation.AttenuationShapeExtents = FVector(900.0f);
		Attenuation->Attenuation.FalloffDistance = 9000.0f;
	}
	return Attenuation;
}

void UTotalledAudio::Play2D(FName Name, float Volume, float Pitch)
{
	if (USoundBase* Sound = Find(Name))
	{
		UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch);
	}
}

void UTotalledAudio::PlayAt(FName Name, const FVector& Location, float Volume, float Pitch)
{
	UWorld* World = GetWorld();
	USoundBase* Sound = Find(Name);
	if (!World || !Sound)
	{
		return;
	}
	// Stop the same sound stacking up dozens of times in one pile-up frame.
	const double Now = World->GetRealTimeSeconds();
	double& Last = LastPlayed.FindOrAdd(Name);
	if (Now - Last < 0.045)
	{
		return;
	}
	Last = Now;
	// World sounds drop in pitch during slow motion.
	const float Dilation = UGameplayStatics::GetGlobalTimeDilation(this);
	const float SlowPitch = FMath::Lerp(0.55f, 1.0f, FMath::Clamp(Dilation, 0.0f, 1.0f));
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Volume, Pitch * SlowPitch, 0.0f, GetAttenuation());
	OnWorldSound.Broadcast(Name, Location, Volume, Pitch);
}

void UTotalledAudio::PlayReplayAt(FName Name, const FVector& Location, float Volume, float Pitch)
{
	USoundBase* Sound = Find(Name);
	if (!Sound || !GetWorld())
	{
		return;
	}
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Volume, FMath::Clamp(Pitch, 0.2f, 4.0f), 0.0f, GetAttenuation());
}

void UTotalledAudio::PlayVariantAt(const TCHAR* Base, int32 Count, const FVector& Location, float Volume, float Pitch)
{
	const int32 Pick = FMath::RandRange(1, FMath::Max(1, Count));
	PlayAt(FName(*FString::Printf(TEXT("%s_%d"), Base, Pick)), Location, Volume, Pitch);
}

UAudioComponent* UTotalledAudio::StartLoop2D(FName Name, float Volume, float Pitch)
{
	USoundBase* Sound = Find(Name);
	if (!Sound)
	{
		return nullptr;
	}
	return UGameplayStatics::SpawnSound2D(this, Sound, Volume, Pitch, 0.0f, nullptr, false, false);
}

UAudioComponent* UTotalledAudio::StartLoopAttached(FName Name, USceneComponent* Attach, float Volume, float Pitch)
{
	USoundBase* Sound = Find(Name);
	if (!Sound || !Attach)
	{
		return nullptr;
	}
	return UGameplayStatics::SpawnSoundAttached(Sound, Attach, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
		false, Volume, Pitch, 0.0f, GetAttenuation(), nullptr, false);
}
