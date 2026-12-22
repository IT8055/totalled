#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TotalledPickup.generated.h"

class UDynamicMeshComponent;

enum class EPickupKind : uint8
{
	/** Gold coin: pounds, banked as risk bonus. */
	Cash,
	/** Magenta diamond: one more step on the multiplier. */
	Mult,
	/** Red bomb: the detonator arms sooner and the blast is bigger. */
	Charge,
	/** Gold gem that floats over the jackpot vehicle. */
	Jackpot,
	/** Big lime ring with a plus: only the player's wreck can collect it, in the pile-up. */
	Wreck
};

/**
 * A small spinning voxel token (or the jackpot marker). Purely visual: no collision, no tick.
 * The scoring system collects tokens with a swept distance test and animates them.
 */
UCLASS()
class TOTALLED_API ATotalledPickup : public AActor
{
	GENERATED_BODY()

public:
	ATotalledPickup();

	/** Builds the little voxel model for this kind (once per kind, shared) and shows it. */
	void Init(EPickupKind InKind);

	/** Spin about the vertical axis and bob a little. Time is in real seconds. */
	void Animate(double Time);

	void SetShown(bool bShown);

	EPickupKind Kind = EPickupKind::Cash;
	FVector BasePos = FVector::ZeroVector;
	float Phase = 0.0f;
	/** Bob amplitude in cm. */
	float Bob = 14.0f;

private:
	UPROPERTY()
	TObjectPtr<UDynamicMeshComponent> Mesh;
};
