#pragma once

#include "CoreMinimal.h"
#include "Game/TotalledReplay.h"

/**
 * SAVED REPLAYS. A replay is written to <save folder>/Replays/<date>_<time>_<level>.totreplay:
 *
 *   "TOTALRPL"  8 bytes
 *   uint32      format version (TotalledReplayFile::FormatVersion)
 *   uint32      size of the header block
 *   header      FReplayFileHeader, readable on its own (the list never loads more than this)
 *   payload     everything playback needs, compressed with Oodle (RawSize bytes once unpacked, CRC32 of the packed bytes in the header)
 *
 * The payload holds every recorded body (grid at the end of the recording, its reversible edits, transforms, visibility,
 * wheels), the pedestrians, the live camera, impacts, blasts, sounds, crumbs, effect cubes and the drive-in tokens still
 * showing. Files are written to a temporary name and renamed, and are never deleted by the game.
 */

/** The part of a saved replay the list reads. */
struct FReplayFileHeader
{
	uint32 Version = 0;
	FString LevelId;
	FString LevelName;
	/** A TotalledGarage id and its display name. */
	FString VehicleId;
	FString VehicleName;
	int64 Score = 0;
	/** "", "BRONZE", "SILVER", "GOLD" or "PLATINUM". */
	FString Medal;
	int32 Multiplier = 1;
	int32 Involved = 0;
	/** Seconds of replay. */
	float Length = 0.0f;
	/** Local time it was saved. */
	FDateTime SavedAt;
	/** SHA-1 of the level file and every model it places, as hex. A replay made before the level was edited does not match. */
	FString LevelSignature;
	/** Unique per recording, so the same attempt is never written twice. */
	FString RecordingId;
	int64 RawSize = 0;
	int64 PackedSize = 0;
	uint32 PackedCrc = 0;
	/** 0 stored as is, 1 Oodle, 2 zlib. */
	uint8 Compressor = 1;
};

/** One file in the Replays folder, as the REPLAYS screen lists it. */
struct FReplayFileEntry
{
	FString Path;
	FReplayFileHeader Header;
	bool bReadable = false;
	/** Readable, but the level has changed since it was recorded: listed, never played. */
	bool bOldVersion = false;
	/** Why it cannot be played, for the log. */
	FString Problem;
	int64 FileBytes = 0;
	/** File time, for sorting entries whose header could not be read. */
	FDateTime FileTime;
};

/** A drive-in token still showing when the replay was saved. */
struct FReplayShownPickup
{
	uint8 Kind = 0;
	FVector3f Pos = FVector3f::ZeroVector;
};

/** Everything a saved replay holds, unpacked. Built on a worker thread: no engine objects, models are named, not loaded. */
struct FReplayFileData
{
	FReplayFileHeader Header;
	FString Path;
	float StartT = 0.0f;
	float EndT = 0.0f;
	float CrashT = -1.0f;
	float TallyT = -1.0f;
	float GravityZ = -980.0f;
	TArray<FReplayBody> Bodies;
	/** Per body: 0 the plain voxel material, 1 the building material that can fade. */
	TArray<uint8> BodyMaterial;
	/** Per body, per wheel: the library model to draw it with. */
	TArray<TArray<FName>> WheelModels;
	TArray<FReplayPed> Peds;
	/** Per pedestrian: a print of the model it wears, to find a pedestrian in the fresh level that looks the same. */
	TArray<uint32> PedPrints;
	TArray<FReplayCamKey> CamKeys;
	TArray<FReplayImpact> Impacts;
	TArray<FReplayBlast> Blasts;
	TArray<FReplaySound> Sounds;
	TArray<FReplayCrumb> Crumbs;
	/** Pool slot of each crumb and effect cube, in recording order. */
	TArray<int32> CrumbSlot;
	TArray<FReplayFx> Fxs;
	TArray<int32> FxSlot;
	TArray<FReplayShownPickup> Pickups;
	int32 TotalEdits = 0;
};

/** Little-endian byte writer for the file format. */
struct FReplayWriter
{
	TArray<uint8> Bytes;

	template <typename T>
	FORCEINLINE void Put(const T& Value)
	{
		static_assert(TIsArithmetic<T>::Value || TIsEnum<T>::Value, "plain values only");
		const int32 At = Bytes.AddUninitialized(sizeof(T));
		FMemory::Memcpy(Bytes.GetData() + At, &Value, sizeof(T));
	}
	FORCEINLINE void PutBytes(const void* Data, int64 Num)
	{
		const int64 At = Bytes.Num();
		Bytes.AddUninitialized(Num);
		FMemory::Memcpy(Bytes.GetData() + At, Data, Num);
	}
	FORCEINLINE void Put3(const FVector3f& V) { Put(V.X); Put(V.Y); Put(V.Z); }
	FORCEINLINE void PutQ(const FQuat4f& Q) { Put(Q.X); Put(Q.Y); Put(Q.Z); Put(Q.W); }
	FORCEINLINE void PutColour(const FLinearColor& C) { Put(C.R); Put(C.G); Put(C.B); Put(C.A); }
	void PutString(const FString& S);
};

/** Bounds-checked reader. Any read past the end sets bError and returns zeros, so a damaged file can never crash the game. */
struct FReplayReader
{
	const uint8* Data = nullptr;
	int64 Size = 0;
	int64 Pos = 0;
	bool bError = false;

	FReplayReader(const uint8* InData, int64 InSize) : Data(InData), Size(InSize) {}

	int64 Remaining() const { return Size - Pos; }

	template <typename T>
	FORCEINLINE T Get()
	{
		T Value{};
		if (bError || Pos + (int64)sizeof(T) > Size)
		{
			bError = true;
			return Value;
		}
		FMemory::Memcpy(&Value, Data + Pos, sizeof(T));
		Pos += sizeof(T);
		return Value;
	}
	bool GetBytes(void* Out, int64 Num);
	FORCEINLINE FVector3f Get3() { const float X = Get<float>(); const float Y = Get<float>(); const float Z = Get<float>(); return FVector3f(X, Y, Z); }
	FORCEINLINE FQuat4f GetQ() { const float X = Get<float>(); const float Y = Get<float>(); const float Z = Get<float>(); const float W = Get<float>(); return FQuat4f(X, Y, Z, W); }
	FORCEINLINE FLinearColor GetColour() { const float R = Get<float>(); const float G = Get<float>(); const float B = Get<float>(); const float A = Get<float>(); return FLinearColor(R, G, B, A); }
	FString GetString();
	/** A count of items at least MinBytes each: anything negative, or more than the rest of the file could hold, is damage. */
	int32 GetCount(int32 MinBytes);
};

namespace TotalledReplayFile
{
	constexpr uint32 FormatVersion = 1;

	/** <save folder>/Replays, through TotalledSave::PathFor so a test profile never touches the player's own. */
	FString Folder();
	const TCHAR* Extension();

	/** SHA-1 of the level's JSON (less its cosmetic and scoring parts) and the files of every model it places. Cached per level for the session. Game thread. */
	FString LevelSignature(const FString& LevelId);

	/** Reads only the header. False with a reason if the file is not a replay of this version, or is shorter than it says. */
	bool ReadHeader(const FString& Path, FReplayFileHeader& OutHeader, FString& OutProblem, int64* OutFileBytes = nullptr);

	/** Every replay file in the folder, newest first. Unreadable files are listed too, so they can be deleted. Game thread. */
	void List(TArray<FReplayFileEntry>& Out);

	/** Header block bytes for a file. */
	void WriteHeader(FReplayWriter& W, const FReplayFileHeader& Header);

	/** Compresses Raw and writes the whole file to Path through a temporary name. Thread safe. */
	bool WriteFile(const FString& Path, FReplayFileHeader Header, const TArray<uint8>& Raw, FString& OutProblem, double& OutPackMs, double& OutWriteMs, int64& OutFileBytes);

	/** Loads and unpacks a whole file. Thread safe (no engine objects are touched). Null with a reason on any problem. */
	TSharedPtr<FReplayFileData> Load(const FString& Path, FString& OutProblem);

	/** Reads the unpacked payload (the layout UTotalledReplay::WritePayload writes), checking every count and index. */
	bool ParsePayload(const uint8* Data, int64 Size, FReplayFileData& Out, FString& OutProblem);

	/** A print of a pedestrian's model, equal for two pedestrians that look the same. Game thread. */
	uint32 PedPrint(const class AVoxelPed* Ped);

	/** "22 DEC 2026  14:05" */
	FString DateText(const FDateTime& When);
}
