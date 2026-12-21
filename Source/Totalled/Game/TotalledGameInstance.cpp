#include "Game/TotalledGameInstance.h"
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
}

FString UTotalledGameInstance::GetScoresPath()
{
	return FPaths::ProjectSavedDir() / TEXT("TotalledScores.json");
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
	// Unattended test runs must not leave scores behind for the player to beat. -TotalledNoSave does the same for a hand-driven test.
	if (FParse::Param(FCommandLine::Get(), TEXT("TotalledAuto")) || FParse::Param(FCommandLine::Get(), TEXT("TotalledIdle")) || FParse::Param(FCommandLine::Get(), TEXT("TotalledNoSave")))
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
