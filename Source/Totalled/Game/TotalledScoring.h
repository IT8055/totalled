#pragma once

#include "CoreMinimal.h"
#include "Game/LevelDef.h"
#include "Game/TotalledHudState.h"
#include "Game/TotalledPickup.h"
#include "Game/TotalledWreckToken.h"

class ATotalledLevel;
class AVoxelVehicle;
class UVoxelBodyComponent;
class UVoxelLibrary;
class UWorld;

namespace TotalledScoring
{
	/** Index into Def.Traffic of the jackpot vehicle: the one marked "jackpot", else a deterministic pick. -1 if the level has no traffic. */
	int32 ChooseJackpot(const FLevelDef& Def, UVoxelLibrary* Lib);
}

/**
 * Everything that scores beyond plain damage: near misses, wrong-side driving, impact speed, pickups
 * (banked as a risk bonus), and the crash bonuses (jackpot vehicle, sets, explosion chains, blast catch, skill shots).
 *
 * Owned by the game mode. It is driven by a handful of hook calls and writes toasts, chips and the results
 * checklist into FTotalledHudState::Bonus. All feedback is small and sits at the screen edges.
 */
class FTotalledScoring : public TSharedFromThis<FTotalledScoring>
{
public:
	/** One extra tally line, in the order it should be revealed. */
	struct FTallyLine
	{
		FString Label;
		int32 Count = 1;
		int32 Amount = 0;
		FName Sound;
		float Pitch = 1.0f;
		float Volume = 1.0f;
		EBonusStyle Style = EBonusStyle::Risk;
		bool bFirst = false;
		/** The camera frames this instead of the crash centre. */
		bool bHasFocus = false;
		FVector Focus = FVector::ZeroVector;
		float FocusRadius = 600.0f;
	};

	void Init(UWorld* InWorld, const TSharedPtr<FTotalledHudState>& InHud);

	/** A level has just been built (menu or retry from the menu): pickups, defaults, lane index. */
	void SetLevel(ATotalledLevel* InLevel);
	/** The attempt restarts: forget everything and put the pickups back. Call after the level has been reset. */
	void BeginAttempt();
	/** Once per frame. GameDt is dilated game time, RealDt real time. */
	void Tick(float GameDt, float RealDt, ETotalledPhase InPhase);

	void OnVehicleInvolved(AVoxelVehicle* Vehicle);
	void OnExplosion(const FVector& Location, float Radius, AActor* Source);

	/** Vehicles needed to arm the detonator, lowered by charge tokens. */
	int32 DetonateAt(int32 Base) const;
	/** 1 normally, a little more per charge token. */
	float BlastScale() const;

	/** Wreck tokens: only the player's wreck collects them, in the pile-up. Each is +1 on the final multiplier. */
	int32 WreckTokensTotal() const { return Wreck.Total(); }
	int32 WreckTokensTaken() const { return Wreck.Taken() + ForcedWreck; }
	int32 WreckTokensLeft() const { return Wreck.Total() - Wreck.Taken(); }
	bool NextWreckToken(const FVector& From, FVector& Out) const { return Wreck.NearestUntaken(From, Out); }
	void UntakenWreckTokens(TArray<FVector>& Out) const { Wreck.Untaken(Out); }
	/** Set by the game mode: show a popup at a world point (label, pounds, tier). */
	TFunction<void(const FVector&, const FString&, int32, int32)> PopupCallback;
	/** A boost pad has just kicked the player's car (called from the pad actor). */
	void OnBoostPad(int32 PadIndex, float MphBefore, float MphAfter);

	/** Work out every extra tally line, the checklist and the records. Call once when the tally starts. */
	void BuildTally(int32 Involved, int32 DetonateBase, TArray<FTallyLine>& Out);
	/** The multiplier: one step per 6 vehicles, plus any multiplier tokens if the risk bonus was paid. */
	int32 ComputeMultiplier(int32 Involved, FString& OutReason) const;
	/** The tally is over: remember records and first-time bonuses. */
	void CommitRecords();

private:
	// ---------------------------------------------------------------- data
	struct FPickupState
	{
		TWeakObjectPtr<ATotalledPickup> Actor;
		FLevelPickup Def;
		bool bTaken = false;
	};
	struct FNearState
	{
		float MinGap = 1.0e9f;
		float RelSpeed = 0.0f;
		float OtherSpeed = 0.0f;
		float PlayerMph = 0.0f;
	};
	struct FSkillState
	{
		FLevelBonus Def;
		FString Detail;
		bool bDone = false;
		bool bAnnounced = false;
	};
	struct FLaneSeg
	{
		FVector2D A = FVector2D::ZeroVector;
		FVector2D Dir = FVector2D::ZeroVector;
		float Len = 0.0f;
	};
	struct FSpeedSample
	{
		float Time = 0.0f;
		float Speed = 0.0f;
	};

	// ---------------------------------------------------------------- helpers
	void Toast(const FString& Label, const FString& Amount, EBonusStyle Style, int32 Side, const TCHAR* EventType, int32 LogAmount);
	void Sound(FName Name, float Volume = 1.0f, float Pitch = 1.0f) const;
	void BuildLaneIndex();
	void BuildDefaultPickups(TArray<FLevelPickup>& Out);
	void BuildSkillShots();
	void SpawnPickupActors();
	void ResetState();
	void BindPlayer();
	void TickRun(float GameDt, float RealDt);
	void TickPileup(float GameDt, float RealDt);
	void TickVisuals(float RealDt);
	void UpdateJackpotMarker();
	void ScanNearMisses(AVoxelVehicle* Player, float GameDt, float Mph);
	void ScanPickups(const FVector& From, const FVector& To);
	void ScanWreckTokens();
	void CollectPickup(FPickupState& P);
	bool IsWrongSide(const FVector2D& Pos, const FVector2D& Dir) const;
	void AwardNearMiss(float MinGap, float PlayerMph);
	void EndWrongSide();
	void HandlePlayerImpact(UVoxelBodyComponent* Body, AActor* Other, UPrimitiveComponent* OtherComp, const FVector& Point, float Impulse);
	bool JackpotWrecked(const AVoxelVehicle* V) const;
	bool EvaluateSkill(const FSkillState& S) const;
	void FinishNearMiss(AVoxelVehicle* V, const FNearState& St);
	int64 RiskBank() const { return NearTotal + WrongTotal + ImpactAmount + CashTotal; }
	int32 Scaled(int32 Base) const;
	void LoadRecords();
	void SaveRecords() const;
	void RefreshHudChips();
	FString Money(int64 Value, bool bPlus) const;

	// ---------------------------------------------------------------- state
	UWorld* World = nullptr;
	TWeakObjectPtr<ATotalledLevel> Level;
	TSharedPtr<FTotalledHudState> Hud;
	ETotalledPhase Phase = ETotalledPhase::Menu;
	bool bDebug = false;

	/** Pounds scale for this level's bonuses, from its medal targets. */
	float Scale = 1.0f;
	int32 RiskNeed = 6;

	TArray<FPickupState> Pickups;
	FWreckTokens Wreck;
	FVector PrevWreckPos = FVector::ZeroVector;
	bool bHavePrevWreck = false;
	/** -TotalledWreckGive=<n>: test flag that counts n extra wreck tokens, to reach multipliers above x6 on demand. */
	int32 ForcedWreck = 0;
	int32 ForceWreckArg = 0;
	TWeakObjectPtr<ATotalledPickup> JackpotMarker;
	TArray<FSkillState> Skill;
	TMap<TWeakObjectPtr<AVoxelVehicle>, FNearState> Near;
	TSet<TWeakObjectPtr<AActor>> Touched;
	TArray<FSpeedSample> SpeedHistory;

	// Lane index for wrong-side tests: segments bucketed in 4 m cells.
	TArray<FLaneSeg> LaneSegs;
	TMap<FIntPoint, TArray<int32>> LaneCells;

	// Clocks
	float GameClock = 0.0f;
	float RunAge = 0.0f;
	float PileupAge = 0.0f;
	float ToastScanTimer = 0.0f;
	bool bPlayerBound = false;
	bool bPileupStarted = false;
	bool bTallyBuilt = false;
	bool bCommitted = false;
	FVector PrevPlayerPos = FVector::ZeroVector;
	bool bHavePrev = false;

	// Drive in
	int32 NearCount = 0;
	int32 Chain = 0;
	int32 BestNearChain = 0;
	float ChainTimer = 0.0f;
	int64 NearTotal = 0;
	float WrongTime = 0.0f;
	float WrongRun = 0.0f;
	double WrongRunPay = 0.0;
	double WrongPayAcc = 0.0;
	float WrongTickTimer = 0.0f;
	int64 WrongTotal = 0;
	bool bWrongNow = false;
	bool bImpactDone = false;
	int32 ImpactMph = 0;
	int32 ImpactMphRaw = 0;
	FString ImpactName;
	int64 ImpactAmount = 0;
	int32 CashTokens = 0;
	int64 CashTotal = 0;
	int32 MultTokens = 0;
	int32 ChargeTokens = 0;
	int32 TokensTaken = 0;

	// Crash
	int32 ClassCount[6] = { 0, 0, 0, 0, 0, 0 };
	int32 SetsEarned[6] = { 0, 0, 0, 0, 0, 0 };
	bool bFullSet = false;
	TArray<float> InvolveTimes;
	float LastExplosion = -100.0f;
	int32 ChainLen = 0;
	int32 BestChainLen = 0;
	int64 ChainTotal = 0;
	int32 BlastCaught = 0;
	int32 JackpotState = 0;
	FString JackpotName;
	int32 JackpotBase = 0;
	FVector JackpotPlace = FVector::ZeroVector;

	// Pay-out
	bool bRiskPaid = false;
	bool bRiskAnnounced = false;
	int32 PaidMultTokens = 0;

	// Perf trace for -TotalledDebug
	double ScanSeconds = 0.0;
	int32 ScanFrames = 0;
	double ScanWorst = 0.0;

	// Saved records
	TSet<FString> SeenBonuses;
	TMap<FString, TMap<FString, int32>> BestByLevel;
	TArray<TPair<FString, int32>> PendingRecords;
	TArray<FString> PendingFirsts;
};
