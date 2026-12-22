#include "Game/TotalledReplayFile.h"
#include "Game/TotalledReplay.h"
#include "Game/TotalledGameMode.h"
#include "Game/TotalledSave.h"
#include "Game/LevelDef.h"
#include "Game/LevelActors.h"
#include "Voxel/VoxelBodyComponent.h"
#include "Voxel/VoxelLibrary.h"
#include "Voxel/VoxelModel.h"
#include "Voxel/VoxelDebris.h"
#include "Totalled.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "HAL/FileManager.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Dom/JsonObject.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace ReplayFileFormat
{
	const uint8 Magic[8] = { 'T', 'O', 'T', 'A', 'L', 'R', 'P', 'L' };
	constexpr uint32 PayloadTag = 0x31594150; // "PAY1"
	constexpr uint32 EndTag = 0x31444E45;     // "END1"
	/** Sizes nothing real comes near: anything bigger is damage. */
	constexpr int64 MaxRaw = 2000ll * 1024 * 1024;
	constexpr uint32 MaxHeaderBytes = 64 * 1024;
	constexpr int32 MaxGridCells = 64 * 1024 * 1024;
	constexpr int32 PreambleBytes = 16;

	FName CompressorName(uint8 Code)
	{
		return Code == 1 ? NAME_Oodle : (Code == 2 ? NAME_Zlib : NAME_None);
	}
}

// ---------------------------------------------------------------------------------------------
// Writer and reader

void FReplayWriter::PutString(const FString& S)
{
	const FTCHARToUTF8 Utf8(*S);
	Put<int32>(Utf8.Length());
	PutBytes(Utf8.Get(), Utf8.Length());
}

bool FReplayReader::GetBytes(void* Out, int64 Num)
{
	if (bError || Num < 0 || Pos + Num > Size)
	{
		bError = true;
		return false;
	}
	FMemory::Memcpy(Out, Data + Pos, Num);
	Pos += Num;
	return true;
}

FString FReplayReader::GetString()
{
	const int32 Len = Get<int32>();
	if (bError || Len < 0 || Len > 4096 || Pos + Len > Size)
	{
		bError = true;
		return FString();
	}
	const FUTF8ToTCHAR Conv((const ANSICHAR*)(Data + Pos), Len);
	Pos += Len;
	return FString(Conv.Length(), Conv.Get());
}

int32 FReplayReader::GetCount(int32 MinBytes)
{
	const int32 N = Get<int32>();
	if (bError || N < 0 || (int64)N * FMath::Max(MinBytes, 1) > Remaining())
	{
		bError = true;
		return 0;
	}
	return N;
}

// ---------------------------------------------------------------------------------------------
// Payload: written from a finished recording, read back into FReplayFileData

void UTotalledReplay::WritePayload(FReplayWriter& W, const TArray<FReplayShownPickup>& ShownPickups) const
{
	using namespace ReplayFileFormat;
	UVoxelLibrary* Lib = UVoxelLibrary::Get(Mode);
	const UMaterialInterface* FadeMat = Lib ? Lib->GetFadeMaterial() : nullptr;

	// Name table: sounds and wheel models.
	TArray<FString> Names;
	TMap<FName, int32> NameIndex;
	auto NameOf = [&Names, &NameIndex](FName N) -> int32
	{
		if (N.IsNone())
		{
			return INDEX_NONE;
		}
		if (const int32* Found = NameIndex.Find(N))
		{
			return *Found;
		}
		const int32 I = Names.Add(N.ToString());
		NameIndex.Add(N, I);
		return I;
	};
	// Palettes, shared by many bodies.
	TArray<const FVoxPaletteLUT*> LUTs;
	TMap<const FVoxPaletteLUT*, int32> LUTIndex;
	TArray<int32> BodyLUT;
	BodyLUT.Reserve(Bodies.Num());
	TArray<TArray<int32>> WheelNames;
	WheelNames.SetNum(Bodies.Num());
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		const FReplayBody& B = Bodies[i];
		int32 L = INDEX_NONE;
		if (B.LUT.IsValid())
		{
			if (const int32* Found = LUTIndex.Find(B.LUT.Get()))
			{
				L = *Found;
			}
			else
			{
				L = LUTs.Add(B.LUT.Get());
				LUTIndex.Add(B.LUT.Get(), L);
			}
		}
		BodyLUT.Add(L);
		for (const FReplayWheel& Wh : B.Wheels)
		{
			WheelNames[i].Add(NameOf(Wh.Model.IsValid() ? Wh.Model->Name : NAME_None));
		}
	}
	TArray<int32> SoundNames;
	SoundNames.Reserve(Sounds.Num());
	for (const FReplaySound& S : Sounds)
	{
		SoundNames.Add(NameOf(S.Name));
	}

	// Rough size first, so the buffer grows once.
	int64 Guess = 4096 + (int64)LUTs.Num() * sizeof(FVoxPaletteLUT);
	for (const FReplayBody& B : Bodies)
	{
		Guess += 128 + B.Shadow.Cells.Num() + (int64)B.Xf.Num() * 32 + (int64)B.Edits.Num() * 6 + (int64)B.Batches.Num() * 12 + (int64)B.Vis.Num() * 5;
		for (const FReplayWheel& Wh : B.Wheels)
		{
			Guess += 32 + (int64)Wh.Keys.Num() * 17;
		}
	}
	for (const FReplayPed& P : Peds)
	{
		Guess += 8 + (int64)P.Keys.Num() * 24;
	}
	Guess += (int64)CamKeys.Num() * 36 + (int64)Sounds.Num() * 28 + (int64)Crumbs.Num() * 96 + (int64)Fxs.Num() * 120 + (int64)Impacts.Num() * 24;
	W.Bytes.Reserve(Guess);

	W.Put(PayloadTag);
	W.Put(StartT);
	W.Put(EndT);
	W.Put(CrashT);
	W.Put(TallyT);
	W.Put(WorldGravityZ);
	W.Put<int32>(TotalEdits);

	W.Put<int32>(Names.Num());
	for (const FString& N : Names)
	{
		W.PutString(N);
	}

	W.Put<int32>(LUTs.Num());
	for (const FVoxPaletteLUT* L : LUTs)
	{
		W.PutBytes(L->Color, sizeof(L->Color));
		W.PutBytes(L->RoughMetal, sizeof(L->RoughMetal));
		W.PutBytes(L->Emissive, sizeof(L->Emissive));
		W.PutBytes(L->Mat, sizeof(L->Mat));
	}

	W.Put<int32>(Bodies.Num());
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		const FReplayBody& B = Bodies[i];
		W.Put<uint8>((uint8)B.Kind);
		W.Put<uint8>(FadeMat && B.Material.Get() == FadeMat ? 1 : 0);
		W.Put<uint8>(B.bWatchFade ? 1 : 0);
		W.Put<int32>(BodyLUT[i]);
		W.Put3(B.PivotVox);
		W.Put(B.Radius);
		W.Put(B.SpawnT);
		W.Put(B.RemoveT);
		W.Put<int32>(B.Shadow.Dim.X);
		W.Put<int32>(B.Shadow.Dim.Y);
		W.Put<int32>(B.Shadow.Dim.Z);
		W.Put<int32>(B.Xf.Num());
		for (const FReplayXfKey& K : B.Xf)
		{
			W.Put(K.T);
			W.Put3(K.Pos);
			W.PutQ(K.Rot);
		}
		W.Put<int32>(B.Vis.Num());
		for (const FReplayVisKey& K : B.Vis)
		{
			W.Put(K.T);
			W.Put<uint8>(K.bVisible ? 1 : 0);
		}
		W.Put<int32>(B.Edits.Num());
		for (const FReplayCellEdit& E : B.Edits)
		{
			W.Put<int32>(E.Index);
			W.Put<uint8>(E.Old);
			W.Put<uint8>(E.New);
		}
		W.Put<int32>(B.Batches.Num());
		for (const FReplayEditBatch& Batch : B.Batches)
		{
			W.Put(Batch.T);
			W.Put<int32>(Batch.First);
			W.Put<int32>(Batch.Num);
		}
		W.Put<int32>(B.Wheels.Num());
		for (int32 w = 0; w < B.Wheels.Num(); ++w)
		{
			const FReplayWheel& Wh = B.Wheels[w];
			W.Put<int32>(WheelNames[i][w]);
			W.Put3(Wh.BaseRel);
			W.Put<uint8>(Wh.bFixed ? 1 : 0);
			W.Put<int32>(Wh.Keys.Num());
			for (const FReplayWheelKey& K : Wh.Keys)
			{
				W.Put(K.T);
				W.Put(K.Spin);
				W.Put(K.Steer);
				W.Put(K.RelZ);
				W.Put<uint8>(K.bVisible ? 1 : 0);
			}
		}
	}
	// Grids last, one after another: long runs of empty space pack well together.
	for (const FReplayBody& B : Bodies)
	{
		W.Put<int32>(B.Shadow.Cells.Num());
		W.PutBytes(B.Shadow.Cells.GetData(), B.Shadow.Cells.Num());
	}

	W.Put<int32>(Peds.Num());
	for (const FReplayPed& P : Peds)
	{
		W.Put<uint32>(TotalledReplayFile::PedPrint(P.Live.Get()));
		W.Put<int32>(P.Keys.Num());
		for (const FReplayPedKey& K : P.Keys)
		{
			W.Put(K.T);
			W.Put3(K.Pos);
			W.Put(K.Yaw);
			W.Put<int32>(K.Pose);
		}
	}

	W.Put<int32>(CamKeys.Num());
	for (const FReplayCamKey& K : CamKeys)
	{
		W.Put(K.T);
		W.Put3(K.Pos);
		W.PutQ(K.Rot);
		W.Put(K.Fov);
	}

	W.Put<int32>(Impacts.Num());
	for (const FReplayImpact& I : Impacts)
	{
		W.Put(I.T);
		W.Put3(I.Pos);
		W.Put<int32>(I.Carved);
		W.Put<int32>(I.Body);
	}

	W.Put<int32>(Blasts.Num());
	for (const FReplayBlast& Bl : Blasts)
	{
		W.Put(Bl.T);
		W.Put3(Bl.Pos);
		W.Put(Bl.Radius);
	}

	W.Put<int32>(Sounds.Num());
	for (int32 i = 0; i < Sounds.Num(); ++i)
	{
		const FReplaySound& S = Sounds[i];
		W.Put(S.T);
		W.Put<int32>(SoundNames[i]);
		W.Put3(S.Pos);
		W.Put(S.Volume);
		W.Put(S.Pitch);
	}

	// Pool slot of every crumb and effect cube: the lists per slot are rebuilt from these on load.
	TArray<int32> CrumbSlotOf;
	CrumbSlotOf.Init(INDEX_NONE, Crumbs.Num());
	for (int32 Slot = 0; Slot < CrumbSlots.Num(); ++Slot)
	{
		for (int32 Index : CrumbSlots[Slot])
		{
			if (CrumbSlotOf.IsValidIndex(Index))
			{
				CrumbSlotOf[Index] = Slot;
			}
		}
	}
	W.Put<int32>(Crumbs.Num());
	for (int32 i = 0; i < Crumbs.Num(); ++i)
	{
		const FReplayCrumb& C = Crumbs[i];
		W.Put<int32>(CrumbSlotOf[i]);
		W.Put(C.T0);
		W.Put(C.T1);
		W.PutColour(C.Color);
		W.Put(C.Emissive);
		W.Put<int32>(C.Keys.Num());
		for (const FReplayCrumbKey& K : C.Keys)
		{
			W.Put(K.T);
			W.Put3(K.K.Pos);
			W.Put3(K.K.Vel);
			W.PutQ(K.K.Rot);
			W.Put3(K.K.AngVel);
			W.Put(K.K.Size);
			W.Put<uint8>(K.K.State);
		}
	}

	TArray<int32> FxSlotOf;
	FxSlotOf.Init(INDEX_NONE, Fxs.Num());
	for (int32 Slot = 0; Slot < FxSlots.Num(); ++Slot)
	{
		for (int32 Index : FxSlots[Slot])
		{
			if (FxSlotOf.IsValidIndex(Index))
			{
				FxSlotOf[Index] = Slot;
			}
		}
	}
	W.Put<int32>(Fxs.Num());
	for (int32 i = 0; i < Fxs.Num(); ++i)
	{
		const FReplayFx& F = Fxs[i];
		const FVoxFxSpawn& S = F.S;
		W.Put<int32>(FxSlotOf[i]);
		W.Put(F.T0);
		W.Put(F.T1);
		W.Put3(S.Pos);
		W.Put3(S.Vel);
		W.PutQ(S.Rot);
		W.Put3(S.AngVel);
		W.Put(S.Size0);
		W.Put(S.Size1);
		W.Put(S.Life);
		W.Put(S.Gravity);
		W.Put(S.Drag);
		W.PutColour(S.Color0);
		W.PutColour(S.Color1);
		W.Put(S.Emissive0);
		W.Put(S.Emissive1);
	}

	W.Put<int32>(ShownPickups.Num());
	for (const FReplayShownPickup& P : ShownPickups)
	{
		W.Put<uint8>(P.Kind);
		W.Put3(P.Pos);
	}

	W.Put(EndTag);
}

namespace TotalledReplayFile
{
	bool ParsePayload(const uint8* Data, int64 Size, FReplayFileData& Out, FString& OutProblem)
	{
		using namespace ReplayFileFormat;
		FReplayReader R(Data, Size);
		auto Fail = [&OutProblem](const TCHAR* Why)
		{
			OutProblem = Why;
			return false;
		};
		auto Finite = [](float V) { return FMath::IsFinite(V) && FMath::Abs(V) < 1.0e9f; };

		if (R.Get<uint32>() != PayloadTag)
		{
			return Fail(TEXT("payload does not start with its tag"));
		}
		Out.StartT = R.Get<float>();
		Out.EndT = R.Get<float>();
		Out.CrashT = R.Get<float>();
		Out.TallyT = R.Get<float>();
		Out.GravityZ = R.Get<float>();
		Out.TotalEdits = R.Get<int32>();
		if (R.bError || !Finite(Out.StartT) || !Finite(Out.EndT) || Out.EndT <= Out.StartT || Out.EndT - Out.StartT > 600.0f || !Finite(Out.GravityZ))
		{
			return Fail(TEXT("times are out of range"));
		}

		TArray<FName> Names;
		const int32 NumNames = R.GetCount(4);
		for (int32 i = 0; i < NumNames && !R.bError; ++i)
		{
			Names.Add(FName(*R.GetString()));
		}
		auto NameAt = [&Names](int32 I) { return Names.IsValidIndex(I) ? Names[I] : NAME_None; };

		TArray<TSharedPtr<const FVoxPaletteLUT>> LUTs;
		const int32 NumLUTs = R.GetCount((int32)sizeof(FVoxPaletteLUT));
		for (int32 i = 0; i < NumLUTs && !R.bError; ++i)
		{
			TSharedPtr<FVoxPaletteLUT> L = MakeShared<FVoxPaletteLUT>();
			R.GetBytes(L->Color, sizeof(L->Color));
			R.GetBytes(L->RoughMetal, sizeof(L->RoughMetal));
			R.GetBytes(L->Emissive, sizeof(L->Emissive));
			R.GetBytes(L->Mat, sizeof(L->Mat));
			for (int32 c = 0; c < 256; ++c)
			{
				// The mesher looks materials up in tables: keep them in range.
				if ((uint8)L->Mat[c] >= (uint8)EVoxMat::Count)
				{
					L->Mat[c] = EVoxMat::Paint;
				}
			}
			LUTs.Add(L);
		}
		if (R.bError)
		{
			return Fail(TEXT("palettes are cut short"));
		}

		const int32 NumBodies = R.GetCount(60);
		Out.Bodies.SetNum(NumBodies);
		Out.BodyMaterial.SetNumZeroed(NumBodies);
		Out.WheelModels.SetNum(NumBodies);
		for (int32 i = 0; i < NumBodies && !R.bError; ++i)
		{
			FReplayBody& B = Out.Bodies[i];
			const uint8 Kind = R.Get<uint8>();
			B.Kind = Kind <= (uint8)EReplayBodyKind::Chunk ? (EReplayBodyKind)Kind : EReplayBodyKind::Other;
			Out.BodyMaterial[i] = R.Get<uint8>();
			B.bWatchFade = R.Get<uint8>() != 0;
			const int32 LUT = R.Get<int32>();
			B.LUT = LUTs.IsValidIndex(LUT) ? LUTs[LUT] : nullptr;
			B.PivotVox = R.Get3();
			B.Radius = R.Get<float>();
			B.SpawnT = R.Get<float>();
			B.RemoveT = R.Get<float>();
			B.Shadow.Dim.X = R.Get<int32>();
			B.Shadow.Dim.Y = R.Get<int32>();
			B.Shadow.Dim.Z = R.Get<int32>();
			if (B.Shadow.Dim.X < 0 || B.Shadow.Dim.Y < 0 || B.Shadow.Dim.Z < 0 || B.Shadow.Dim.X > 4096 || B.Shadow.Dim.Y > 4096 || B.Shadow.Dim.Z > 4096
				|| (int64)B.Shadow.Dim.X * B.Shadow.Dim.Y * B.Shadow.Dim.Z > MaxGridCells || !Finite(B.Radius) || !Finite(B.SpawnT) || FMath::IsNaN(B.RemoveT))
			{
				return Fail(TEXT("a body is out of range"));
			}

			const int32 NumXf = R.GetCount(32);
			B.Xf.SetNumUninitialized(NumXf);
			for (FReplayXfKey& K : B.Xf)
			{
				K.T = R.Get<float>();
				K.Pos = R.Get3();
				K.Rot = R.GetQ();
				if (!Finite(K.Pos.X) || !Finite(K.Pos.Y) || !Finite(K.Pos.Z) || !FMath::IsFinite(K.Rot.W))
				{
					R.bError = true;
					break;
				}
				K.Rot.Normalize();
			}
			const int32 NumVis = R.GetCount(5);
			B.Vis.SetNumUninitialized(NumVis);
			for (FReplayVisKey& K : B.Vis)
			{
				K.T = R.Get<float>();
				K.bVisible = R.Get<uint8>() != 0;
			}
			const int64 Cells = (int64)B.Shadow.Dim.X * B.Shadow.Dim.Y * B.Shadow.Dim.Z;
			const int32 NumEdits = R.GetCount(6);
			B.Edits.SetNumUninitialized(NumEdits);
			for (FReplayCellEdit& E : B.Edits)
			{
				E.Index = R.Get<int32>();
				E.Old = R.Get<uint8>();
				E.New = R.Get<uint8>();
				if (E.Index < 0 || E.Index >= Cells)
				{
					R.bError = true;
					break;
				}
			}
			const int32 NumBatches = R.GetCount(12);
			B.Batches.SetNumUninitialized(NumBatches);
			for (FReplayEditBatch& Batch : B.Batches)
			{
				Batch.T = R.Get<float>();
				Batch.First = R.Get<int32>();
				Batch.Num = R.Get<int32>();
				if (Batch.First < 0 || Batch.Num < 0 || (int64)Batch.First + Batch.Num > NumEdits)
				{
					R.bError = true;
					break;
				}
			}
			const int32 NumWheels = R.GetCount(21);
			B.Wheels.SetNum(NumWheels);
			for (int32 w = 0; w < NumWheels && !R.bError; ++w)
			{
				FReplayWheel& Wh = B.Wheels[w];
				Out.WheelModels[i].Add(NameAt(R.Get<int32>()));
				Wh.BaseRel = R.Get3();
				Wh.bFixed = R.Get<uint8>() != 0;
				const int32 NumKeys = R.GetCount(17);
				Wh.Keys.SetNumUninitialized(NumKeys);
				for (FReplayWheelKey& K : Wh.Keys)
				{
					K.T = R.Get<float>();
					K.Spin = R.Get<float>();
					K.Steer = R.Get<float>();
					K.RelZ = R.Get<float>();
					K.bVisible = R.Get<uint8>() != 0;
				}
			}
		}
		if (R.bError)
		{
			return Fail(TEXT("body records are damaged"));
		}
		for (FReplayBody& B : Out.Bodies)
		{
			const int32 NumCells = R.Get<int32>();
			const int64 Want = (int64)B.Shadow.Dim.X * B.Shadow.Dim.Y * B.Shadow.Dim.Z;
			if (R.bError || NumCells != Want || NumCells > R.Remaining())
			{
				return Fail(TEXT("a voxel grid is damaged"));
			}
			B.Shadow.Cells.SetNumUninitialized(NumCells);
			R.GetBytes(B.Shadow.Cells.GetData(), NumCells);
		}

		const int32 NumPeds = R.GetCount(8);
		Out.Peds.SetNum(NumPeds);
		Out.PedPrints.SetNum(NumPeds);
		for (int32 i = 0; i < NumPeds && !R.bError; ++i)
		{
			Out.PedPrints[i] = R.Get<uint32>();
			const int32 NumKeys = R.GetCount(24);
			Out.Peds[i].Keys.SetNumUninitialized(NumKeys);
			for (FReplayPedKey& K : Out.Peds[i].Keys)
			{
				K.T = R.Get<float>();
				K.Pos = R.Get3();
				K.Yaw = R.Get<float>();
				K.Pose = R.Get<int32>();
			}
		}

		const int32 NumCam = R.GetCount(36);
		Out.CamKeys.SetNumUninitialized(NumCam);
		for (FReplayCamKey& K : Out.CamKeys)
		{
			K.T = R.Get<float>();
			K.Pos = R.Get3();
			K.Rot = R.GetQ();
			K.Fov = FMath::Clamp(R.Get<float>(), 5.0f, 170.0f);
			K.Rot.Normalize();
		}

		const int32 NumImpacts = R.GetCount(24);
		Out.Impacts.SetNumUninitialized(NumImpacts);
		for (FReplayImpact& I : Out.Impacts)
		{
			I.T = R.Get<float>();
			I.Pos = R.Get3();
			I.Carved = R.Get<int32>();
			I.Body = R.Get<int32>();
			if (!Out.Bodies.IsValidIndex(I.Body))
			{
				I.Body = INDEX_NONE;
			}
		}

		const int32 NumBlasts = R.GetCount(20);
		Out.Blasts.SetNumUninitialized(NumBlasts);
		for (FReplayBlast& Bl : Out.Blasts)
		{
			Bl.T = R.Get<float>();
			Bl.Pos = R.Get3();
			Bl.Radius = R.Get<float>();
		}

		const int32 NumSounds = R.GetCount(28);
		Out.Sounds.SetNum(NumSounds);
		for (FReplaySound& S : Out.Sounds)
		{
			S.T = R.Get<float>();
			S.Name = NameAt(R.Get<int32>());
			S.Pos = R.Get3();
			S.Volume = FMath::Clamp(R.Get<float>(), 0.0f, 4.0f);
			S.Pitch = FMath::Clamp(R.Get<float>(), 0.1f, 4.0f);
		}
		if (R.bError)
		{
			return Fail(TEXT("pedestrian, camera or sound records are damaged"));
		}

		const int32 NumCrumbs = R.GetCount(36);
		Out.Crumbs.SetNum(NumCrumbs);
		Out.CrumbSlot.SetNum(NumCrumbs);
		for (int32 i = 0; i < NumCrumbs && !R.bError; ++i)
		{
			FReplayCrumb& C = Out.Crumbs[i];
			const int32 Slot = R.Get<int32>();
			Out.CrumbSlot[i] = (Slot >= 0 && Slot < AVoxelDebris::MaxCrumbs) ? Slot : INDEX_NONE;
			C.T0 = R.Get<float>();
			C.T1 = R.Get<float>();
			C.Color = R.GetColour();
			C.Emissive = R.Get<float>();
			const int32 NumKeys = R.GetCount(61);
			if (NumKeys == 0)
			{
				// Playback reads the first key of every crumb.
				Out.CrumbSlot[i] = INDEX_NONE;
				FReplayCrumbKey& Stub = C.Keys.AddDefaulted_GetRef();
				Stub.T = C.T0;
				Stub.K.State = 0;
			}
			for (int32 k = 0; k < NumKeys && !R.bError; ++k)
			{
				FReplayCrumbKey& K = C.Keys.AddDefaulted_GetRef();
				K.T = R.Get<float>();
				K.K.Pos = R.Get3();
				K.K.Vel = R.Get3();
				K.K.Rot = R.GetQ();
				K.K.AngVel = R.Get3();
				K.K.Size = R.Get<float>();
				K.K.State = R.Get<uint8>();
			}
		}

		const int32 NumFx = R.GetCount(108);
		Out.Fxs.SetNum(NumFx);
		Out.FxSlot.SetNum(NumFx);
		for (int32 i = 0; i < NumFx && !R.bError; ++i)
		{
			FReplayFx& F = Out.Fxs[i];
			FVoxFxSpawn& S = F.S;
			const int32 Slot = R.Get<int32>();
			Out.FxSlot[i] = (Slot >= 0 && Slot < AVoxelDebris::MaxFx) ? Slot : INDEX_NONE;
			F.T0 = R.Get<float>();
			F.T1 = R.Get<float>();
			S.Pos = R.Get3();
			S.Vel = R.Get3();
			S.Rot = R.GetQ();
			S.AngVel = R.Get3();
			S.Size0 = R.Get<float>();
			S.Size1 = R.Get<float>();
			S.Life = R.Get<float>();
			S.Gravity = R.Get<float>();
			S.Drag = R.Get<float>();
			S.Color0 = R.GetColour();
			S.Color1 = R.GetColour();
			S.Emissive0 = R.Get<float>();
			S.Emissive1 = R.Get<float>();
		}

		const int32 NumPickups = R.GetCount(13);
		Out.Pickups.SetNum(NumPickups);
		for (FReplayShownPickup& P : Out.Pickups)
		{
			P.Kind = R.Get<uint8>();
			P.Pos = R.Get3();
		}

		if (R.bError || R.Get<uint32>() != EndTag)
		{
			return Fail(TEXT("crumbs, effects or the end of the file are damaged"));
		}
		return true;
	}

	FString Folder()
	{
		return TotalledSave::PathFor(TEXT("Replays"));
	}

	const TCHAR* Extension()
	{
		return TEXT(".totreplay");
	}

	FString DateText(const FDateTime& When)
	{
		static const TCHAR* Months[12] = { TEXT("JAN"), TEXT("FEB"), TEXT("MAR"), TEXT("APR"), TEXT("MAY"), TEXT("JUN"), TEXT("JUL"), TEXT("AUG"), TEXT("SEP"), TEXT("OCT"), TEXT("NOV"), TEXT("DEC") };
		return FString::Printf(TEXT("%d %s %d  %02d:%02d"), When.GetDay(), Months[FMath::Clamp(When.GetMonth() - 1, 0, 11)], When.GetYear(), When.GetHour(), When.GetMinute());
	}

	FString LevelSignature(const FString& LevelId)
	{
		static TMap<FString, FString> Cache;
		if (const FString* Found = Cache.Find(LevelId))
		{
			return *Found;
		}
		const FString DataDir = UVoxelLibrary::GetDataDir();
		FSHA1 Sha;
		TArray<uint8> Bytes;
		auto AddFile = [&Sha, &Bytes](const FString& Path)
		{
			Bytes.Reset();
			if (FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
			{
				Sha.Update(Bytes.GetData(), Bytes.Num());
			}
			else
			{
				// A missing file still counts: it changes the result if it appears later.
				const FTCHARToUTF8 Missing(*FPaths::GetCleanFilename(Path));
				Sha.Update((const uint8*)Missing.Get(), Missing.Length());
			}
		};
		// The level file, less the parts that do not change what a replay leaves to the live level: tuning the medal
		// targets or the skill shots, repainting the ground or adding background scenery must not orphan saved replays.
		{
			const FString LevelPath = DataDir / TEXT("Levels") / (LevelId + TEXT(".json"));
			FString Text;
			TSharedPtr<FJsonObject> Root;
			if (FFileHelper::LoadFileToString(Text, *LevelPath) && FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Text), Root) && Root.IsValid())
			{
				for (const TCHAR* Cosmetic : { TEXT("name"), TEXT("subtitle"), TEXT("hint"), TEXT("sun"), TEXT("size_m"), TEXT("base"), TEXT("paint"), TEXT("paint_under"), TEXT("lines"),
					TEXT("rules"), TEXT("targets"), TEXT("bonuses"), TEXT("pickups"), TEXT("boost_pads"), TEXT("backdrop") })
				{
					Root->RemoveField(Cosmetic);
				}
				FString Kept;
				FJsonSerializer::Serialize(Root.ToSharedRef(), TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Kept));
				const FTCHARToUTF8 Utf8(*Kept);
				Sha.Update((const uint8*)Utf8.Get(), Utf8.Length());
			}
			else
			{
				AddFile(LevelPath);
			}
		}

		FString Error;
		TSharedPtr<FLevelDef> Def = FLevelDef::Load(LevelId, Error);
		if (Def.IsValid())
		{
			// The scenery a replay leaves to the live level: buildings, rows, props and parked vehicles.
			TArray<FName> Models;
			for (const FLevelPlacement& P : Def->Structures)
			{
				Models.AddUnique(P.Model);
			}
			for (const FLevelRow& Row : Def->Rows)
			{
				for (FName M : Row.Models)
				{
					Models.AddUnique(M);
				}
			}
			for (const FLevelPlacement& P : Def->Props)
			{
				Models.AddUnique(P.Model);
			}
			for (const FLevelPlacement& P : Def->Parked)
			{
				Models.AddUnique(P.Model);
			}
			Models.Sort([](FName A, FName B) { return A.LexicalLess(B); });
			for (FName M : Models)
			{
				AddFile(DataDir / TEXT("Voxels") / (M.ToString() + TEXT(".vox")));
				const FString Json = DataDir / TEXT("Voxels") / (M.ToString() + TEXT(".json"));
				if (FPaths::FileExists(Json))
				{
					AddFile(Json);
				}
			}
		}
		Sha.Final();
		uint8 Hash[FSHA1::DigestSize];
		Sha.GetHash(Hash);
		const FString Result = BytesToHex(Hash, FSHA1::DigestSize);
		Cache.Add(LevelId, Result);
		return Result;
	}

	void WriteHeader(FReplayWriter& W, const FReplayFileHeader& H)
	{
		W.PutString(H.LevelId);
		W.PutString(H.LevelName);
		W.PutString(H.VehicleId);
		W.PutString(H.VehicleName);
		W.Put<int64>(H.Score);
		W.PutString(H.Medal);
		W.Put<int32>(H.Multiplier);
		W.Put<int32>(H.Involved);
		W.Put<float>(H.Length);
		W.Put<int64>(H.SavedAt.GetTicks());
		W.PutString(H.LevelSignature);
		W.PutString(H.RecordingId);
		W.Put<int64>(H.RawSize);
		W.Put<int64>(H.PackedSize);
		W.Put<uint32>(H.PackedCrc);
		W.Put<uint8>(H.Compressor);
	}

	static bool ParseHeader(const uint8* Data, int64 Size, FReplayFileHeader& H)
	{
		FReplayReader R(Data, Size);
		H.LevelId = R.GetString();
		H.LevelName = R.GetString();
		H.VehicleId = R.GetString();
		H.VehicleName = R.GetString();
		H.Score = R.Get<int64>();
		H.Medal = R.GetString();
		H.Multiplier = R.Get<int32>();
		H.Involved = R.Get<int32>();
		H.Length = R.Get<float>();
		const int64 Ticks = R.Get<int64>();
		H.SavedAt = (Ticks >= FDateTime::MinValue().GetTicks() && Ticks <= FDateTime::MaxValue().GetTicks()) ? FDateTime(Ticks) : FDateTime::MinValue();
		H.LevelSignature = R.GetString();
		H.RecordingId = R.GetString();
		H.RawSize = R.Get<int64>();
		H.PackedSize = R.Get<int64>();
		H.PackedCrc = R.Get<uint32>();
		H.Compressor = R.Get<uint8>();
		return !R.bError && H.RawSize > 0 && H.RawSize <= ReplayFileFormat::MaxRaw && H.PackedSize > 0 && H.PackedSize <= ReplayFileFormat::MaxRaw
			&& H.Compressor <= 2 && FMath::IsFinite(H.Length) && !H.LevelId.IsEmpty();
	}

	/** Checks the 16 byte preamble. Returns the header size, or 0. */
	static uint32 ParsePreamble(const uint8* Data, uint32& OutVersion, FString& OutProblem)
	{
		using namespace ReplayFileFormat;
		if (FMemory::Memcmp(Data, Magic, 8) != 0)
		{
			OutProblem = TEXT("not a replay file");
			return 0;
		}
		FMemory::Memcpy(&OutVersion, Data + 8, 4);
		uint32 HeaderBytes = 0;
		FMemory::Memcpy(&HeaderBytes, Data + 12, 4);
		if (OutVersion != FormatVersion)
		{
			OutProblem = FString::Printf(TEXT("made by another version of the game (format %u, this game reads %u)"), OutVersion, FormatVersion);
			return 0;
		}
		if (HeaderBytes == 0 || HeaderBytes > MaxHeaderBytes)
		{
			OutProblem = TEXT("header size is damaged");
			return 0;
		}
		return HeaderBytes;
	}

	bool ReadHeader(const FString& Path, FReplayFileHeader& OutHeader, FString& OutProblem, int64* OutFileBytes)
	{
		using namespace ReplayFileFormat;
		TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
		if (!Ar)
		{
			OutProblem = TEXT("cannot be opened");
			return false;
		}
		const int64 FileBytes = Ar->TotalSize();
		if (OutFileBytes)
		{
			*OutFileBytes = FileBytes;
		}
		if (FileBytes < PreambleBytes)
		{
			OutProblem = TEXT("too short to be a replay");
			return false;
		}
		uint8 Pre[PreambleBytes];
		Ar->Serialize(Pre, PreambleBytes);
		uint32 Version = 0;
		const uint32 HeaderBytes = ParsePreamble(Pre, Version, OutProblem);
		OutHeader.Version = Version;
		if (HeaderBytes == 0)
		{
			return false;
		}
		if (FileBytes < PreambleBytes + (int64)HeaderBytes)
		{
			OutProblem = TEXT("cut short inside its header");
			return false;
		}
		TArray<uint8> Bytes;
		Bytes.SetNumUninitialized(HeaderBytes);
		Ar->Serialize(Bytes.GetData(), HeaderBytes);
		if (Ar->IsError() || !ParseHeader(Bytes.GetData(), HeaderBytes, OutHeader))
		{
			OutProblem = TEXT("header is damaged");
			return false;
		}
		OutHeader.Version = Version;
		if (FileBytes < PreambleBytes + (int64)HeaderBytes + OutHeader.PackedSize)
		{
			OutProblem = FString::Printf(TEXT("cut short (%lld of %lld bytes)"), FileBytes, PreambleBytes + (int64)HeaderBytes + OutHeader.PackedSize);
			return false;
		}
		return true;
	}

	void List(TArray<FReplayFileEntry>& Out)
	{
		Out.Reset();
		const FString Dir = Folder();
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Dir / (FString(TEXT("*")) + Extension())), true, false);
		// File times are UTC; saved times, like the clock the player reads, are local.
		const FTimespan ToLocal = FTimespan::FromMinutes(FMath::RoundToDouble((FDateTime::Now() - FDateTime::UtcNow()).GetTotalMinutes()));
		for (const FString& Name : Files)
		{
			FReplayFileEntry& E = Out.AddDefaulted_GetRef();
			E.Path = Dir / Name;
			E.FileTime = IFileManager::Get().GetTimeStamp(*E.Path) + ToLocal;
			E.bReadable = ReadHeader(E.Path, E.Header, E.Problem, &E.FileBytes);
		}
		Out.Sort([](const FReplayFileEntry& A, const FReplayFileEntry& B)
		{
			const FDateTime TA = A.bReadable ? A.Header.SavedAt : A.FileTime;
			const FDateTime TB = B.bReadable ? B.Header.SavedAt : B.FileTime;
			if (TA != TB)
			{
				return TA > TB;
			}
			return A.Path > B.Path;
		});
	}

	bool WriteFile(const FString& Path, FReplayFileHeader Header, const TArray<uint8>& Raw, FString& OutProblem, double& OutPackMs, double& OutWriteMs, int64& OutFileBytes)
	{
		using namespace ReplayFileFormat;
		const double PackStart = FPlatformTime::Seconds();
		TArray<uint8> Packed;
		uint8 Compressor = 1;
		int64 Bound = 0;
		bool bPacked = false;
		if (FCompression::CompressMemoryBound(NAME_Oodle, Bound, Raw.Num()) && Bound > 0)
		{
			Packed.SetNumUninitialized(Bound);
			int64 PackedSize = Bound;
			if (FCompression::CompressMemory(NAME_Oodle, Packed.GetData(), PackedSize, Raw.GetData(), Raw.Num(), COMPRESS_NoFlags))
			{
				Packed.SetNum(PackedSize, EAllowShrinking::No);
				bPacked = true;
			}
		}
		if (!bPacked)
		{
			Compressor = 2;
			if (FCompression::CompressMemoryBound(NAME_Zlib, Bound, Raw.Num()) && Bound > 0)
			{
				Packed.SetNumUninitialized(Bound);
				int64 PackedSize = Bound;
				if (FCompression::CompressMemory(NAME_Zlib, Packed.GetData(), PackedSize, Raw.GetData(), Raw.Num(), COMPRESS_NoFlags))
				{
					Packed.SetNum(PackedSize, EAllowShrinking::No);
					bPacked = true;
				}
			}
		}
		if (!bPacked)
		{
			Compressor = 0;
			Packed = Raw;
		}
		OutPackMs = (FPlatformTime::Seconds() - PackStart) * 1000.0;

		const double WriteStart = FPlatformTime::Seconds();
		Header.Version = FormatVersion;
		Header.RawSize = Raw.Num();
		Header.PackedSize = Packed.Num();
		Header.PackedCrc = FCrc::MemCrc32(Packed.GetData(), Packed.Num());
		Header.Compressor = Compressor;
		FReplayWriter HeaderBlock;
		WriteHeader(HeaderBlock, Header);

		const FString Tmp = Path + TEXT(".tmp");
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		{
			TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileWriter(*Tmp, 0));
			if (!Ar)
			{
				OutProblem = TEXT("cannot create the file");
				return false;
			}
			Ar->Serialize(const_cast<uint8*>(Magic), 8);
			uint32 Version = FormatVersion;
			uint32 HeaderBytes = HeaderBlock.Bytes.Num();
			Ar->Serialize(&Version, 4);
			Ar->Serialize(&HeaderBytes, 4);
			Ar->Serialize(HeaderBlock.Bytes.GetData(), HeaderBlock.Bytes.Num());
			Ar->Serialize(Packed.GetData(), Packed.Num());
			const bool bOk = !Ar->IsError() && Ar->Close();
			if (!bOk)
			{
				Ar.Reset();
				IFileManager::Get().Delete(*Tmp, false, true, true);
				OutProblem = TEXT("writing failed (disk full?)");
				return false;
			}
		}
		if (!IFileManager::Get().Move(*Path, *Tmp, false, true, false, true))
		{
			IFileManager::Get().Delete(*Tmp, false, true, true);
			OutProblem = TEXT("could not rename the finished file");
			return false;
		}
		OutWriteMs = (FPlatformTime::Seconds() - WriteStart) * 1000.0;
		OutFileBytes = IFileManager::Get().FileSize(*Path);
		return true;
	}

	TSharedPtr<FReplayFileData> Load(const FString& Path, FString& OutProblem)
	{
		using namespace ReplayFileFormat;
		TArray<uint8> File;
		if (!FFileHelper::LoadFileToArray(File, *Path, FILEREAD_Silent))
		{
			OutProblem = TEXT("cannot be opened");
			return nullptr;
		}
		if (File.Num() < PreambleBytes)
		{
			OutProblem = TEXT("too short to be a replay");
			return nullptr;
		}
		uint32 Version = 0;
		const uint32 HeaderBytes = ParsePreamble(File.GetData(), Version, OutProblem);
		if (HeaderBytes == 0)
		{
			return nullptr;
		}
		TSharedPtr<FReplayFileData> Data = MakeShared<FReplayFileData>();
		Data->Path = Path;
		FReplayFileHeader& H = Data->Header;
		if ((int64)File.Num() < PreambleBytes + (int64)HeaderBytes || !ParseHeader(File.GetData() + PreambleBytes, HeaderBytes, H))
		{
			OutProblem = TEXT("header is damaged");
			return nullptr;
		}
		H.Version = Version;
		const int64 PackedAt = PreambleBytes + (int64)HeaderBytes;
		if ((int64)File.Num() < PackedAt + H.PackedSize)
		{
			OutProblem = TEXT("cut short");
			return nullptr;
		}
		const uint8* Packed = File.GetData() + PackedAt;
		if (FCrc::MemCrc32(Packed, H.PackedSize) != H.PackedCrc)
		{
			OutProblem = TEXT("damaged (checksum does not match)");
			return nullptr;
		}
		TArray<uint8> Raw;
		if (H.Compressor == 0)
		{
			if (H.PackedSize != H.RawSize)
			{
				OutProblem = TEXT("sizes do not agree");
				return nullptr;
			}
			Raw.Append(Packed, H.PackedSize);
		}
		else
		{
			Raw.SetNumUninitialized(H.RawSize);
			if (!FCompression::UncompressMemory(CompressorName(H.Compressor), Raw.GetData(), H.RawSize, Packed, H.PackedSize))
			{
				OutProblem = TEXT("could not be unpacked");
				return nullptr;
			}
		}
		File.Empty();
		if (!ParsePayload(Raw.GetData(), Raw.Num(), *Data, OutProblem))
		{
			return nullptr;
		}
		return Data;
	}

	uint32 PedPrint(const AVoxelPed* Ped)
	{
		if (!Ped)
		{
			return 0;
		}
		TInlineComponentArray<UDynamicMeshComponent*> Comps(Ped);
		TArray<uint32, TInlineAllocator<8>> Prints;
		for (const UDynamicMeshComponent* C : Comps)
		{
			const FDynamicMesh3* Mesh = C ? C->GetMesh() : nullptr;
			if (!Mesh)
			{
				continue;
			}
			uint32 H = HashCombine(GetTypeHash(Mesh->VertexCount()), GetTypeHash(Mesh->TriangleCount()));
			FVector3d PosSum = FVector3d::ZeroVector;
			for (int32 V : Mesh->VertexIndicesItr())
			{
				PosSum += Mesh->GetVertex(V);
			}
			H = HashCombine(H, GetTypeHash(FIntVector((int32)FMath::RoundToDouble(PosSum.X), (int32)FMath::RoundToDouble(PosSum.Y), (int32)FMath::RoundToDouble(PosSum.Z))));
			if (Mesh->HasAttributes() && Mesh->Attributes()->HasPrimaryColors())
			{
				const UE::Geometry::FDynamicMeshColorOverlay* Colors = Mesh->Attributes()->PrimaryColors();
				FVector4d ColSum(0.0, 0.0, 0.0, 0.0);
				for (int32 E : Colors->ElementIndicesItr())
				{
					const FVector4f Col = Colors->GetElement(E);
					ColSum += FVector4d(Col.X, Col.Y, Col.Z, Col.W);
				}
				H = HashCombine(H, GetTypeHash(FIntVector((int32)FMath::RoundToDouble(ColSum.X * 16.0), (int32)FMath::RoundToDouble(ColSum.Y * 16.0), (int32)FMath::RoundToDouble(ColSum.Z * 16.0))));
			}
			Prints.Add(H);
		}
		Prints.Sort();
		uint32 Result = 0x5EED;
		for (uint32 P : Prints)
		{
			Result = HashCombine(Result, P);
		}
		return Result;
	}
}
