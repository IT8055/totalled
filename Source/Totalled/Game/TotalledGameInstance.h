#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Game/TotalledGarage.h"
#include "Game/TotalledSettings.h"
#include "Game/TotalledHighScores.h"
#include "TotalledGameInstance.generated.h"

/** Holds what must survive between attempts: the selected level and best scores. */
UCLASS()
class TOTALLED_API UTotalledGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	int32 GetBestScore(const FString& LevelId) const;
	/** Returns true if this is a new best. */
	bool SubmitScore(const FString& LevelId, int32 Score);

	FString CurrentLevelId = TEXT("downtown");

	/** Vehicles unlocked, medals earned and the last vehicle chosen. Saved beside the best scores. */
	FGarageSave Garage;

	/** The options screen's settings and control bindings (TotalledSettings.json). FTotalledSettings::Get() reaches them. */
	FTotalledSettings Settings;
	virtual void Shutdown() override;
	/** Top ten per level with initials, see TotalledHighScores.h. */
	FTotalledHighScores HighScores;

private:
	void LoadScores();
	void SaveScores() const;
	static FString GetScoresPath();

	TMap<FString, int32> BestScores;
};
