#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TotalledEnvironment.generated.h"

class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;

/** Sun, sky, fog and global post processing, built in code so no level asset is needed. */
UCLASS()
class TOTALLED_API ATotalledEnvironment : public AActor
{
	GENERATED_BODY()

public:
	ATotalledEnvironment();

	/** Sun direction as pitch (negative is down) and yaw, plus a warmth tint. */
	void Configure(float SunPitch, float SunYaw, const FLinearColor& SunColor, float SunIntensity, float SkyIntensity, const FLinearColor& FogColor);

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY()
	TObjectPtr<UPostProcessComponent> PostProcess;

protected:
	virtual void BeginPlay() override;
};
