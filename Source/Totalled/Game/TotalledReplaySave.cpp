// Saving the replay of an attempt, and playing a saved one back from the REPLAYS screen.
// The file format lives in TotalledReplayFile.cpp; this file is the game side of it.

#include "Game/TotalledReplay.h"
#include "Game/TotalledReplayFile.h"
#include "Game/TotalledReplayHud.h"
#include "Game/TotalledGameMode.h"
#include "Game/TotalledLevel.h"
#include "Game/TotalledGarage.h"
#include "Game/TotalledPickup.h"
#include "Game/TotalledSave.h"
#include "Game/LevelActors.h"
#include "Voxel/VoxelBodyComponent.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "Algo/BinarySearch.h"
#include "Async/Async.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"

/** One save in flight: the bytes are a copy, so the recording can be thrown away while the worker writes. */
struct FReplaySaveJob
{
	FString Path;
	FReplayFileHeader Header;
	TArray<uint8> Raw;
	int64 RawBytes = 0;
	double SerialiseMs = 0.0;
	double PackMs = 0.0;
	double WriteMs = 0.0;
	int64 FileBytes = 0;
	bool bOk = false;
	FString Problem;
	std::atomic<bool> bDone { false };
	TFuture<void> Task;
};

// ---------------------------------------------------------------------------------------------
// Saving

bool UTotalledReplay::IsSaving() const
{
	return SaveJob.IsValid();
}

void UTotalledReplay::WaitForSave()
{
	if (SaveJob.IsValid() && SaveJob->Task.IsValid())
	{
		SaveJob->Task.Wait();
		TickSave();
	}
}

void UTotalledReplay::SetSaveMessage(const FString& Text, bool bBad)
{
	if (HudState.IsValid())
	{
		HudState->SaveMessage = Text;
		HudState->bSaveMessageBad = bBad;
		HudState->SaveMessageAge = 0.0f;
	}
}

void UTotalledReplay::RequestSave()
{
	if (bFromFile)
	{
		SetSaveMessage(TEXT("ALREADY SAVED"), false);
		UE_LOG(LogTotalled, Display, TEXT("ReplaySave: this replay was loaded from %s, nothing written"), *FPaths::GetCleanFilename(FilePath));
		return;
	}
	if (SaveJob.IsValid())
	{
		SetSaveMessage(TEXT("SAVING"), false);
		return;
	}
	if (bSaved)
	{
		SetSaveMessage(TEXT("ALREADY SAVED"), false);
		UE_LOG(LogTotalled, Display, TEXT("ReplaySave: already saved as %s, nothing written"), *FPaths::GetCleanFilename(SavedPath));
		return;
	}
	if (RecState != ERecState::Ready || !Mode || !Mode->Level)
	{
		return;
	}
	if (!TotalledSave::MayWrite())
	{
		SetSaveMessage(TEXT("SAVING IS OFF IN THIS TEST RUN"), true);
		UE_LOG(LogTotalled, Display, TEXT("ReplaySave: this run may not write save files"));
		return;
	}

	const double Start = FPlatformTime::Seconds();
	TSharedPtr<FReplaySaveJob> Job = MakeShared<FReplaySaveJob>();
	FReplayFileHeader& H = Job->Header;
	H.Version = TotalledReplayFile::FormatVersion;
	H.LevelId = Mode->LevelIds.IsValidIndex(Mode->LevelIndex) ? Mode->LevelIds[Mode->LevelIndex] : FString();
	H.LevelName = Mode->Hud->LevelName;
	const FName VehicleId = Mode->Level->GetPlayerVehicleId();
	H.VehicleId = VehicleId.ToString();
	const FGarageVehicle* Vehicle = TotalledGarage::Find(VehicleId);
	H.VehicleName = Vehicle ? Vehicle->Name : H.VehicleId.ToUpper();
	H.Score = Mode->FinalScore;
	H.Medal = Mode->Hud->Medal;
	H.Multiplier = Mode->Multiplier;
	H.Involved = Mode->Hud->VehiclesInvolved;
	H.Length = EndT - StartT;
	H.SavedAt = FDateTime::Now();
	H.LevelSignature = TotalledReplayFile::LevelSignature(H.LevelId);
	H.RecordingId = RecordingId;

	// The drive-in tokens and the jackpot marker as they look now: a freshly built level shows all of them.
	TArray<FReplayShownPickup> Shown;
	for (TActorIterator<ATotalledPickup> It(Mode->GetWorld()); It; ++It)
	{
		if (IsValid(*It) && !It->IsHidden())
		{
			Shown.Add({ (uint8)It->Kind, FVector3f(It->BasePos) });
		}
	}

	FReplayWriter W;
	WritePayload(W, Shown);
	Job->Raw = MoveTemp(W.Bytes);
	Job->RawBytes = Job->Raw.Num();

	const FString Folder = TotalledReplayFile::Folder();
	const FString Stem = H.SavedAt.ToString(TEXT("%Y%m%d_%H%M%S")) + TEXT("_") + H.LevelId;
	Job->Path = Folder / (Stem + TotalledReplayFile::Extension());
	for (int32 n = 2; IFileManager::Get().FileExists(*Job->Path) && n < 1000; ++n)
	{
		Job->Path = Folder / FString::Printf(TEXT("%s_%d%s"), *Stem, n, TotalledReplayFile::Extension());
	}
	Job->SerialiseMs = (FPlatformTime::Seconds() - Start) * 1000.0;

	TSharedPtr<FReplaySaveJob> Worker = Job;
	Job->Task = Async(EAsyncExecution::ThreadPool, [Worker]()
	{
		Worker->bOk = TotalledReplayFile::WriteFile(Worker->Path, Worker->Header, Worker->Raw, Worker->Problem, Worker->PackMs, Worker->WriteMs, Worker->FileBytes);
		Worker->Raw.Empty();
		Worker->bDone = true;
	});
	SaveJob = Job;
	SaveWorstFrame = 0.0;
	SaveStartTime = FPlatformTime::Seconds();
	SetSaveMessage(TEXT("SAVING"), false);
	HudState->bSaving = true;
	UE_LOG(LogTotalled, Display, TEXT("ReplaySave: saving %s, %.1f MB gathered in %.1f ms on the game thread"),
		*FPaths::GetCleanFilename(Job->Path), Job->Raw.Num() / (1024.0 * 1024.0), Job->SerialiseMs);
}

void UTotalledReplay::TickSave()
{
	if (HudState.IsValid())
	{
		HudState->SaveMessageAge += FMath::Min((float)FApp::GetDeltaTime(), 0.1f);
	}
	if (!SaveJob.IsValid())
	{
		return;
	}
	SaveWorstFrame = FMath::Max(SaveWorstFrame, FApp::GetDeltaTime());
	if (!SaveJob->bDone)
	{
		return;
	}
	TSharedPtr<FReplaySaveJob> Job = SaveJob;
	SaveJob.Reset();
	HudState->bSaving = false;
	if (Job->bOk)
	{
		if (Job->Header.RecordingId == RecordingId)
		{
			bSaved = true;
			SavedPath = Job->Path;
		}
		SetSaveMessage(TEXT("REPLAY SAVED"), false);
		UE_LOG(LogTotalled, Display, TEXT("ReplaySave: saved %s, %lld bytes on disk (%.1f MB unpacked). Game thread %.1f ms, packing %.1f ms and writing %.1f ms on a worker, %.0f ms in all, worst frame meanwhile %.1f ms"),
			*FPaths::GetCleanFilename(Job->Path), Job->FileBytes, Job->RawBytes / (1024.0 * 1024.0),
			Job->SerialiseMs, Job->PackMs, Job->WriteMs, (FPlatformTime::Seconds() - SaveStartTime) * 1000.0 + Job->SerialiseMs, SaveWorstFrame * 1000.0);
	}
	else
	{
		SetSaveMessage(TEXT("SAVE FAILED"), true);
		UE_LOG(LogTotalled, Warning, TEXT("ReplaySave: could not save %s: %s"), *Job->Path, *Job->Problem);
	}
}

// ---------------------------------------------------------------------------------------------
// Playing a saved replay

bool UTotalledReplay::OpenFromFile(const FString& Path, FString& OutProblem, int32* OutListState)
{
	int32 IgnoredState = 0;
	int32& ListState = OutListState ? *OutListState : IgnoredState;
	ListState = 0;
	if (!Mode || bOpen)
	{
		OutProblem = TEXT("THE REPLAY VIEWER IS BUSY.");
		return false;
	}
	const double Start = FPlatformTime::Seconds();
	FString Problem;
	TSharedPtr<FReplayFileData> Data = TotalledReplayFile::Load(Path, Problem);
	if (!Data.IsValid())
	{
		OutProblem = TEXT("THIS REPLAY FILE IS DAMAGED AND CANNOT BE PLAYED.");
		ListState = 2;
		UE_LOG(LogTotalled, Display, TEXT("ReplayLoad: %s cannot be played: %s"), *FPaths::GetCleanFilename(Path), *Problem);
		return false;
	}
	const double LoadMs = (FPlatformTime::Seconds() - Start) * 1000.0;
	const FReplayFileHeader& H = Data->Header;
	const int32 LevelIdx = Mode->LevelIds.IndexOfByKey(H.LevelId);
	if (LevelIdx == INDEX_NONE)
	{
		OutProblem = TEXT("THE LEVEL OF THIS REPLAY IS NOT IN THIS VERSION OF THE GAME.");
		ListState = 1;
		UE_LOG(LogTotalled, Display, TEXT("ReplayLoad: %s is of level %s, which is not available"), *FPaths::GetCleanFilename(Path), *H.LevelId);
		return false;
	}
	if (H.LevelSignature != TotalledReplayFile::LevelSignature(H.LevelId))
	{
		OutProblem = TEXT("THIS REPLAY WAS MADE BEFORE THE LEVEL CHANGED, SO IT CANNOT BE SHOWN.");
		ListState = 1;
		UE_LOG(LogTotalled, Display, TEXT("ReplayLoad: %s was made with an older %s (signature differs)"), *FPaths::GetCleanFilename(Path), *H.LevelId);
		return false;
	}

	// A fresh copy of the level: the scenery the replay leaves to the live world must look as it did at the start of the replay.
	DiscardRecording();
	Mode->DestroyShowcase();
	if (!Mode->Level || Mode->LevelIndex != LevelIdx)
	{
		if (!Mode->LoadLevel(LevelIdx))
		{
			OutProblem = TEXT("THE LEVEL OF THIS REPLAY COULD NOT BE BUILT.");
			return false;
		}
	}
	else
	{
		Mode->Level->ResetLevel();
	}
	const double LevelMs = (FPlatformTime::Seconds() - Start) * 1000.0 - LoadMs;

	AdoptFile(*Data);
	FilePath = Path;
	FileLevelName = H.LevelName.IsEmpty() ? H.LevelId.ToUpper() : H.LevelName.ToUpper();
	FileScoreText = FString::Printf(TEXT("\u00A3%s"), *FText::AsNumber(H.Score).ToString());
	if (!H.Medal.IsEmpty())
	{
		FileScoreText += TEXT("  ") + H.Medal;
	}
	FileDateText = TotalledReplayFile::DateText(H.SavedAt);
	OpenReplay();
	if (!bOpen)
	{
		EndFileMode();
		DiscardRecording();
		OutProblem = TEXT("THIS REPLAY COULD NOT BE OPENED.");
		return false;
	}
	UE_LOG(LogTotalled, Display, TEXT("ReplayLoad: opened %s (%s, %s, %.1fs). File read and unpacked in %.0f ms, level rebuilt in %.0f ms, %d of %d bodies and %d of %d pedestrians matched to the fresh level, %.0f ms in all"),
		*FPaths::GetCleanFilename(Path), *H.LevelId, *FileScoreText, H.Length, LoadMs, LevelMs, FileMatchedBodies, Bodies.Num(), FileMatchedPeds, Peds.Num(),
		(FPlatformTime::Seconds() - Start) * 1000.0);
	return true;
}

void UTotalledReplay::AdoptFile(FReplayFileData& Data)
{
	UVoxelLibrary* Lib = UVoxelLibrary::Get(Mode);
	UWorld* World = Mode->GetWorld();
	WorldT0 = World->GetTimeSeconds();
	StartT = Data.StartT;
	EndT = Data.EndT;
	CrashT = Data.CrashT;
	TallyT = Data.TallyT;
	WorldGravityZ = Data.GravityZ;
	TotalEdits = Data.TotalEdits;
	LastSampleT = EndT;
	bCapped = false;

	Bodies = MoveTemp(Data.Bodies);
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		FReplayBody& B = Bodies[i];
		B.Material = (Lib && Data.BodyMaterial.IsValidIndex(i) && Data.BodyMaterial[i] == 1) ? Lib->GetFadeMaterial() : nullptr;
		for (int32 w = 0; w < B.Wheels.Num(); ++w)
		{
			const FName Name = Data.WheelModels.IsValidIndex(i) && Data.WheelModels[i].IsValidIndex(w) ? Data.WheelModels[i][w] : NAME_None;
			B.Wheels[w].Model = (Lib && !Name.IsNone()) ? Lib->FindModel(Name) : nullptr;
		}
	}
	Peds = MoveTemp(Data.Peds);
	CamKeys = MoveTemp(Data.CamKeys);
	Impacts = MoveTemp(Data.Impacts);
	Blasts = MoveTemp(Data.Blasts);
	Sounds = MoveTemp(Data.Sounds);
	Crumbs = MoveTemp(Data.Crumbs);
	Fxs = MoveTemp(Data.Fxs);
	for (TArray<int32>& L : CrumbSlots)
	{
		L.Reset();
	}
	for (TArray<int32>& L : FxSlots)
	{
		L.Reset();
	}
	for (int32 i = 0; i < Crumbs.Num(); ++i)
	{
		const int32 Slot = Data.CrumbSlot.IsValidIndex(i) ? Data.CrumbSlot[i] : INDEX_NONE;
		if (CrumbSlots.IsValidIndex(Slot))
		{
			CrumbSlots[Slot].Add(i);
		}
	}
	for (int32 i = 0; i < Fxs.Num(); ++i)
	{
		const int32 Slot = Data.FxSlot.IsValidIndex(i) ? Data.FxSlot[i] : INDEX_NONE;
		if (FxSlots.IsValidIndex(Slot))
		{
			FxSlots[Slot].Add(i);
		}
	}
	// Playback looks entries of a slot up by start time.
	auto SortSlot = [](TArray<int32>& L, auto&& StartOf)
	{
		L.StableSort([&StartOf](int32 A, int32 B) { return StartOf(A) < StartOf(B); });
	};
	for (TArray<int32>& L : CrumbSlots)
	{
		SortSlot(L, [this](int32 I) { return Crumbs[I].T0; });
	}
	for (TArray<int32>& L : FxSlots)
	{
		SortSlot(L, [this](int32 I) { return Fxs[I].T0; });
	}
	Sounds.StableSort([](const FReplaySound& A, const FReplaySound& B) { return A.T < B.T; });

	RecState = ERecState::Ready;
	bFromFile = true;
	RecordingId = Data.Header.RecordingId;
	bSaved = true;
	SavedPath = Data.Path;
	HudState->bAvailable = true;

	MatchFileBodies();
	MatchFilePeds(Data.PedPrints);
	HideFilePickups(Data.Pickups);
}

void UTotalledReplay::MatchFileBodies()
{
	UWorld* World = Mode->GetWorld();
	BodyIndex.Reset();
	FileMatchedBodies = 0;

	// Every body of the fresh level, by where it stands.
	auto CellOf = [](const FVector& P) { return FIntVector(FMath::FloorToInt32(P.X / 100.0), FMath::FloorToInt32(P.Y / 100.0), FMath::FloorToInt32(P.Z / 100.0)); };
	TMultiMap<FIntVector, UVoxelBodyComponent*> Fresh;
	for (TObjectIterator<UVoxelBodyComponent> It; It; ++It)
	{
		UVoxelBodyComponent* Body = *It;
		if (IsValid(Body) && !Body->IsTemplate() && Body->GetWorld() == World && Body->IsRegistered() && !Body->IsBeingDestroyed() && !Body->bHiddenInGame)
		{
			Fresh.Add(CellOf(Body->GetComponentLocation()), Body);
		}
	}
	TSet<UVoxelBodyComponent*> Used;
	FVoxelGrid StartGrid;
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		FReplayBody& B = Bodies[i];
		B.bFileMatch = false;
		B.Live.Reset();
		B.Owner.Reset();
		if (B.SpawnT > StartT + 0.001f || B.Xf.Num() == 0)
		{
			continue;
		}
		FVector Pos;
		FQuat Rot;
		BodyXfAt(B, StartT, Pos, Rot);
		const FIntVector C = CellOf(Pos);
		UVoxelBodyComponent* Found = nullptr;
		for (int32 dz = -1; dz <= 1 && !Found; ++dz)
		{
			for (int32 dy = -1; dy <= 1 && !Found; ++dy)
			{
				for (int32 dx = -1; dx <= 1 && !Found; ++dx)
				{
					TArray<UVoxelBodyComponent*, TInlineAllocator<8>> Here;
					Fresh.MultiFind(C + FIntVector(dx, dy, dz), Here);
					for (UVoxelBodyComponent* Live : Here)
					{
						if (Used.Contains(Live) || Live->Grid.Dim != B.Shadow.Dim)
						{
							continue;
						}
						const FTransform& X = Live->GetComponentTransform();
						if (FVector::DistSquared(X.GetLocation(), Pos) > 4.0 || FMath::Abs(X.GetRotation() | Rot) < 0.99999)
						{
							continue;
						}
						// The fresh body must hold exactly the voxels the replay starts with.
						const FVoxelGrid* Want = &B.Shadow;
						if (B.Batches.Num() > 0)
						{
							StartGrid = B.Shadow;
							for (int32 b = B.Batches.Num() - 1; b >= 0; --b)
							{
								const FReplayEditBatch& Batch = B.Batches[b];
								for (int32 e = Batch.First + Batch.Num - 1; e >= Batch.First; --e)
								{
									StartGrid.Cells[B.Edits[e].Index] = B.Edits[e].Old;
								}
							}
							Want = &StartGrid;
						}
						if (Live->Grid.Cells.Num() == Want->Cells.Num() && FMemory::Memcmp(Live->Grid.Cells.GetData(), Want->Cells.GetData(), Want->Cells.Num()) == 0)
						{
							Found = Live;
							break;
						}
					}
				}
			}
		}
		if (Found)
		{
			Used.Add(Found);
			B.Live = Found;
			B.Owner = Found->GetOwner();
			B.bFileMatch = true;
			BodyIndex.Add(Found, i);
			++FileMatchedBodies;
		}
	}
}

void UTotalledReplay::MatchFilePeds(const TArray<uint32>& Prints)
{
	FileMatchedPeds = 0;
	TMultiMap<uint32, AVoxelPed*> ByPrint;
	TArray<AVoxelPed*> All;
	for (TActorIterator<AVoxelPed> It(Mode->GetWorld()); It; ++It)
	{
		if (IsValid(*It))
		{
			ByPrint.Add(TotalledReplayFile::PedPrint(*It), *It);
			All.Add(*It);
		}
	}
	TSet<AVoxelPed*> Used;
	for (int32 i = 0; i < Peds.Num(); ++i)
	{
		Peds[i].Live.Reset();
		if (!Prints.IsValidIndex(i))
		{
			continue;
		}
		TArray<AVoxelPed*, TInlineAllocator<8>> Same;
		ByPrint.MultiFind(Prints[i], Same, true);
		for (AVoxelPed* Ped : Same)
		{
			if (!Used.Contains(Ped))
			{
				Used.Add(Ped);
				Peds[i].Live = Ped;
				++FileMatchedPeds;
				break;
			}
		}
	}
	// Pedestrians the replay has no part for stay out of the picture until it closes.
	for (AVoxelPed* Ped : All)
	{
		if (!Used.Contains(Ped) && !Ped->IsHidden())
		{
			Ped->SetActorHiddenInGame(true);
			Ped->SetActorTickEnabled(false);
			FileHiddenActors.Add(Ped);
		}
	}
}

void UTotalledReplay::HideFilePickups(const TArray<FReplayShownPickup>& Shown)
{
	FileJackpot.Reset();
	bFileJackpotShown = false;
	for (const FReplayShownPickup& P : Shown)
	{
		if (P.Kind == (uint8)EPickupKind::Jackpot)
		{
			bFileJackpotShown = true;
			FileJackpotPos = FVector(P.Pos);
		}
	}
	for (TActorIterator<ATotalledPickup> It(Mode->GetWorld()); It; ++It)
	{
		ATotalledPickup* A = *It;
		if (!IsValid(A))
		{
			continue;
		}
		if (A->Kind == EPickupKind::Jackpot)
		{
			FileJackpot = A;
			continue;
		}
		if (A->IsHidden())
		{
			continue;
		}
		bool bWanted = false;
		for (const FReplayShownPickup& P : Shown)
		{
			if (P.Kind == (uint8)A->Kind && FVector::DistSquared(FVector(P.Pos), A->BasePos) < 900.0)
			{
				bWanted = true;
				break;
			}
		}
		if (!bWanted)
		{
			A->SetActorHiddenInGame(true);
			FileHiddenActors.Add(A);
		}
	}
}

void UTotalledReplay::TickFileOverrides()
{
	// The scoring code places the jackpot marker over the live jackpot vehicle every frame; a saved replay puts it back where it was.
	if (ATotalledPickup* M = FileJackpot.Get())
	{
		if (bFileJackpotShown)
		{
			M->SetShown(true);
			M->BasePos = FileJackpotPos;
			M->Animate(Mode->GetWorld()->GetRealTimeSeconds());
		}
		else
		{
			M->SetShown(false);
		}
	}
}

void UTotalledReplay::EndFileMode()
{
	for (const TWeakObjectPtr<AActor>& Weak : FileHiddenActors)
	{
		if (AActor* A = Weak.Get())
		{
			A->SetActorHiddenInGame(false);
			if (Cast<AVoxelPed>(A))
			{
				A->SetActorTickEnabled(true);
			}
		}
	}
	FileHiddenActors.Reset();
	FileJackpot.Reset();
	bFileJackpotShown = false;
	bFromFile = false;
	if (HudState.IsValid())
	{
		HudState->bFromFile = false;
	}
}

FString UTotalledReplay::ChecksumAt(float T, bool bDrawn, TArray<FString>* OutRows) const
{
	// What the replay holds at T (transforms quantised to 2 cm, which bodies exist, damage applied), hashed so two runs of the same
	// file agree exactly, and what is on screen (how many bodies, how many voxels, crumbs, effects, pedestrians).
	auto Q = [](double V, double Step) { return (int32)FMath::RoundToDouble(V / Step); };
	uint32 Data = 0;
	int64 Solid = 0;
	int32 Shown = 0;
	auto Mix = [](uint32& H, const void* P, int32 N) { H = FCrc::MemCrc32(P, N, H); };
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		const FReplayBody& B = Bodies[i];
		FVector Pos;
		FQuat Rot;
		const bool bAlive = BodyAliveAt(B, T);
		int32 Rec[9] = { i, bAlive ? 1 : 0, BatchesAt(B, T), 0, 0, 0, 0, 0, 0 };
		if (BodyXfAt(B, T, Pos, Rot))
		{
			Rec[3] = Q(Pos.X, 2.0); Rec[4] = Q(Pos.Y, 2.0); Rec[5] = Q(Pos.Z, 2.0);
			const FQuat R = Rot.W < 0.0 ? -Rot : Rot;
			Rec[6] = Q(R.X, 0.002); Rec[7] = Q(R.Y, 0.002); Rec[8] = Q(R.Z, 0.002);
		}
		Mix(Data, Rec, sizeof(Rec));
		if (!bDrawn)
		{
			continue;
		}
		const FVoxelGrid* Grid = nullptr;
		const USceneComponent* Comp = nullptr;
		if (B.Puppet != INDEX_NONE && Stage && Stage->Meshes.IsValidIndex(B.Puppet))
		{
			if (B.bShown)
			{
				Comp = Stage->Meshes[B.Puppet];
				Grid = &B.Grid;
			}
		}
		else if (const UVoxelBodyComponent* Live = B.Live.Get())
		{
			if (!Live->bHiddenInGame && Live->GetVisibleFlag())
			{
				Comp = Live;
				Grid = &Live->Grid;
			}
		}
		if (Comp && Grid)
		{
			const FTransform& X = Comp->GetComponentTransform();
			int32 Count = 0;
			for (uint8 C : Grid->Cells)
			{
				Count += C != 0 ? 1 : 0;
			}
			Solid += Count;
			++Shown;
			if (OutRows)
			{
				// Place and facing (two axes, which unlike a quaternion have one form) of every body on screen, and its voxel count.
				const FVector L = X.GetLocation();
				const FVector Fwd = X.GetUnitAxis(EAxis::X);
				const FVector Up = X.GetUnitAxis(EAxis::Z);
				OutRows->Add(FString::Printf(TEXT("%d %.2f %.2f %.2f %.5f %.5f %.5f %.5f %.5f %.5f %d %s"), i, L.X, L.Y, L.Z, Fwd.X, Fwd.Y, Fwd.Z, Up.X, Up.Y, Up.Z, Count,
					Comp == B.Live.Get() ? TEXT("live") : TEXT("stand-in")));
			}
		}
	}
	int32 CrumbsOn = 0;
	for (int32 S : CrumbShown)
	{
		CrumbsOn += S != INDEX_NONE ? 1 : 0;
	}
	int32 FxOn = 0;
	for (int32 S : FxShown)
	{
		FxOn += S != INDEX_NONE ? 1 : 0;
	}
	uint32 PedSum = 0;
	for (const FReplayPed& P : Peds)
	{
		if (const AVoxelPed* Ped = P.Live.Get())
		{
			const FVector L = Ped->GetActorLocation();
			const int32 R[5] = { Q(L.X, 2.0), Q(L.Y, 2.0), Q(L.Z, 2.0), Q(Ped->GetActorRotation().Yaw, 1.0), Ped->GetPoseIndex() };
			Mix(PedSum, R, sizeof(R));
		}
	}
	if (!bDrawn)
	{
		return FString::Printf(TEXT("data=%08x"), Data);
	}
	// Where each drawn body sits is not hashed: a body the live world draws may be a centimetre from where its stand-in would be, which
	// tips a rounding. OutRows carries those places for a comparison with a tolerance.
	return FString::Printf(TEXT("data=%08x shown=%d solid=%lld crumbs=%d fx=%d peds=%08x"), Data, Shown, Solid, CrumbsOn, FxOn, PedSum);
}
