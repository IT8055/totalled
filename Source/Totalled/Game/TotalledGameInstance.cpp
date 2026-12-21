#include "Game/TotalledGameInstance.h"
#include "Game/TotalledSave.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

void UTotalledGameInstance::Init()
{
	Super::Init();
	LoadScores();
	Garage.Load(BestScores);
	HighScores.Load();
	// Read now, applied by the game mode once the world and window exist (ATotalledGameMode::StartOptions).
	Settings.Load();
	FTotalledSettings::SetActive(&Settings);
}

void UTotalledGameInstance::Shutdown()
{
	FTotalledSettings::SetActive(nullptr);
	// The engine has just saved its own settings file; undo what the options changed in it (see TotalledSettings.h).
	TotalledSettingsApply::RestoreEngineSaves();
	Super::Shutdown();
}

FString UTotalledGameInstance::GetScoresPath()
{
	return TotalledSave::PathFor(TEXT("TotalledScores.json"));
}

void UTotalledGameInstance::LoadScores()
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *GetScoresPath()))
	{
		return;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
	{
		for (const auto& Pair : Root->Values)
		{
			if (Pair.Value.IsValid())
			{
				BestScores.Add(FString(Pair.Key), (int32)Pair.Value->AsNumber());
			}
		}
	}
}

void UTotalledGameInstance::SaveScores() const
{
	// Unattended test runs must not leave scores behind for the player to beat (see TotalledSave.h).
	if (!TotalledSave::MayWrite())
	{
		return;
	}
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	for (const auto& Pair : BestScores)
	{
		Root->SetNumberField(Pair.Key, Pair.Value);
	}
	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Root, Writer);
	FFileHelper::SaveStringToFile(Text, *GetScoresPath());
}

int32 UTotalledGameInstance::GetBestScore(const FString& LevelId) const
{
	const int32* Found = BestScores.Find(LevelId);
	return Found ? *Found : 0;
}

bool UTotalledGameInstance::SubmitScore(const FString& LevelId, int32 Score)
{
	if (Score > GetBestScore(LevelId))
	{
		BestScores.Add(LevelId, Score);
		SaveScores();
		return true;
	}
	return false;
}
