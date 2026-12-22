#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TotalledBackdrop.generated.h"

class UDynamicMeshComponent;
class UMaterialInterface;
class ATotalledLevel;

/**
 * The scenery around a level's route: plain flat-shaded blocks (not voxel, not destructible) that make the route part of
 * a bigger place. Built once from the level file's "backdrop" section; the format is documented at the top of
 * TotalledBackdropDef.h. Everything comes from seeds, so every build of a level gives exactly the same backdrop.
 *
 * The pieces are merged into a few dozen mesh components by area: small groups near the route (so fading one does not
 * clear a whole district), bigger ones further out. Buildings near the playable ground have one static box each for
 * collision. The only work per frame is the fade check, an analytic line-against-box test per camera target.
 *
 * Command line: -TotalledNoBackdrop leaves it out (for before/after comparisons); -TotalledFadeLog also lists the faded
 * backdrop groups whenever that set changes.
 */
UCLASS()
class TOTALLED_API ATotalledBackdrop : public AActor
{
	GENERATED_BODY()

public:
	ATotalledBackdrop();

	/** Build from the level's definition, keeping clear of everything the level has already placed. */
	void Build(const ATotalledLevel* Level);

	/**
	 * Fade backdrop pieces that stand between the camera and what it is looking at, by the same rule as the voxel
	 * buildings: a piece fades only if a sight line from Eye to a target enters it on the camera's side of the subject
	 * (measured along DepthDir, nearer than SubjectDepth less 2.5 m), and it does not hold the subject itself.
	 */
	void UpdateFade(const FVector& Eye, TArrayView<const FVector> Targets, const FVector& DepthDir, double SubjectDepth, const FVector& Subject, float Dt);

	/** True if the segment runs through a building-sized backdrop piece (for placing replay cameras). */
	bool LineBlocked(const FVector& A, const FVector& B) const;
	/** True if the point is inside a building-sized backdrop piece, grown by Margin. */
	bool IsInside(const FVector& P, double Margin) const;

	int32 GetNumPieces() const { return NumPieces; }

private:
	/** A building-sized box, turned by a yaw about Z. */
	struct FViewBox
	{
		FVector Centre = FVector::ZeroVector;
		FVector Half = FVector::ZeroVector;
		double Cos = 1.0;
		double Sin = 0.0;

		/** Distance along A->B where the segment enters the box grown by Margin; false if it misses. */
		bool Segment(const FVector& A, const FVector& B, double Margin, double& OutEnter) const;
		bool Holds(const FVector& P, double Margin) const;
	};

	struct FCluster
	{
		TObjectPtr<UDynamicMeshComponent> Comp;
		TArray<FViewBox> Boxes;
		FBox Bounds = FBox(ForceInit);
		bool bFade = false;
		float Fade = 0.0f;
		float FadeApplied = 0.0f;
		float FadeHold = 0.0f;
		float FadeHeld = 0.0f;
		/** Drawn with the see-through material only while it is fading (the solid one is cheaper to draw). */
		bool bFadeMaterial = false;
	};

	UPROPERTY()
	TArray<TObjectPtr<UDynamicMeshComponent>> Components;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SolidMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FadeMaterial;

	TArray<FCluster> Clusters;
	int32 NumPieces = 0;
	FString LastFadeLog;
};
