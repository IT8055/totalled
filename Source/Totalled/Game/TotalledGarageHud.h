#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UTexture;

/** One vehicle as the select screen shows it. */
struct FHudMenuVehicle
{
	FString Name;
	FString Blurb;
	bool bLocked = false;
	/** For example "PLATINUM ON PIER HEAD". Empty when unlocked. */
	FString Requirement;
	/** "GOLD" or "PLATINUM", picks the colour of the requirement. */
	FString RequirementMedal;
	float Speed = 0.0f;
	float Handling = 0.0f;
	float Smash = 0.0f;
	float Tough = 0.0f;
};

/** The vehicle choice: the picker on the menu, the noun the HUD uses, and the unlock news on the results screen. */
struct FHudGarageState
{
	TArray<FHudMenuVehicle> Vehicles;
	int32 Index = 0;
	/** Real seconds since the selection changed, and since a start was refused. */
	float MoveAge = 10.0f;
	float DenyAge = 10.0f;
	/** The picture of the selected vehicle on its turntable, filmed by the game mode every frame the menu is up. */
	TWeakObjectPtr<UTexture> ShowcaseTexture;
	/** "CAR", "BUS", "BIKE": used in "BUS HEALTH". */
	FString Noun = TEXT("CAR");

	// Results
	/** Set when this run opened something. */
	FString UnlockedName;
	/** What the next unlock needs, for the results corner. */
	FString NextName;
	FString NextRequirement;
	FString NextMedal;
};
