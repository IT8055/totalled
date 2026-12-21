#include "Game/TotalledEnvironment.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"

ATotalledEnvironment::ATotalledEnvironment()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-48.0f, 35.0f, 0.0f));
	Sun->Intensity = 7.0f;
	Sun->LightColor = FColor(255, 244, 226);
	Sun->bAtmosphereSunLight = true;
	Sun->DynamicShadowDistanceMovableLight = 14000.0f;
	Sun->DynamicShadowCascades = 3;
	Sun->CascadeDistributionExponent = 2.6f;
	Sun->ShadowBias = 0.4f;
	Sun->ShadowSlopeBias = 0.6f;
	Sun->ShadowSharpen = 0.3f;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->Intensity = 1.15f;
	SkyLight->bLowerHemisphereIsBlack = false;
	SkyLight->SetCastShadows(false);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->FogDensity = 0.012f;
	Fog->FogHeightFalloff = 0.12f;
	Fog->SetFogInscatteringColor(FLinearColor(0.42f, 0.55f, 0.72f));
	Fog->StartDistance = 3000.0f;

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	FPostProcessSettings& S = PostProcess->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = 0.0f;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 0.55f;
	S.bOverride_BloomThreshold = true;
	S.BloomThreshold = 1.0f;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.28f;
	S.bOverride_AmbientOcclusionIntensity = true;
	S.AmbientOcclusionIntensity = 0.45f;
	S.bOverride_AmbientOcclusionRadius = true;
	S.AmbientOcclusionRadius = 60.0f;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.0f;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.12f, 1.12f, 1.12f, 1.0f);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.05f, 1.05f, 1.05f, 1.0f);
}

void ATotalledEnvironment::BeginPlay()
{
	Super::BeginPlay();
	SkyLight->RecaptureSky();
}

void ATotalledEnvironment::Configure(float SunPitch, float SunYaw, const FLinearColor& SunColor, float SunIntensity, float SkyIntensity, const FLinearColor& FogColor)
{
	Sun->SetWorldRotation(FRotator(SunPitch, SunYaw, 0.0f));
	Sun->SetLightColor(SunColor);
	Sun->SetIntensity(SunIntensity);
	SkyLight->SetIntensity(SkyIntensity);
	Fog->SetFogInscatteringColor(FogColor);
	SkyLight->RecaptureSky();
}
