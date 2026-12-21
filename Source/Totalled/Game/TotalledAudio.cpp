#include "Game/TotalledAudio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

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
	Cache.Add(Name, Sound);
	return Sound;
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
