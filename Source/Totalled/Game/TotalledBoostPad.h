#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/LevelDef.h"
#include "TotalledBoostPad.generated.h"

class ATotalledLevel;
class UDynamicMeshComponent;

/** Pad index, speed before and speed after the kick, both in mph. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FBoostPadHit, int32, float, float);

/**
 * All the painted boost pads of a level: flat chevron paint just above the road, a lit chase that runs
 * along them, and the test that gives the player's car its kick. Purely visual apart from that kick:
 * no collision, scripted traffic is never touched.
 */
UCLASS()
class TOTALLED_API ATotalledBoostPads : public AActor
{
	GENERATED_BODY()

public:
	ATotalledBoostPads();

	virtual void Tick(float DeltaSeconds) override;

	void Build(ATotalledLevel* InLevel);

	int32 NumPads() const { return Pads.Num(); }

	/** A new attempt: every pad is ready again. The level clock restarts with it, so an old hit time means nothing. */
	void ResetAttempt();

	/** Fired when the player's car crosses a pad. */
	FBoostPadHit OnHit;

private:
	struct FPad
	{
		FLevelBoostPad Def;
		float Z = 0.0f;
		FVector2D Fwd = FVector2D(1.0, 0.0);
		FVector2D Right = FVector2D(0.0, 1.0);
		float LastHitTime = -100.0f;
		/** Three chase layers, shown in turn. */
		TWeakObjectPtr<UDynamicMeshComponent> Lit[3];
	};

	bool Crosses(const FPad& Pad, const FVector& From, const FVector& To) const;

	UPROPERTY()
	TArray<TObjectPtr<UDynamicMeshComponent>> Comps;

	TArray<FPad> Pads;
	TWeakObjectPtr<ATotalledLevel> Level;
	FVector PrevPos = FVector::ZeroVector;
	bool bHavePrev = false;
	int32 LastStep = -1;
};
