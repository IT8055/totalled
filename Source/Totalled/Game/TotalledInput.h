#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class APlayerController;
class FJsonObject;

/** Everything the player can rebind. Menu navigation is deliberately not in here, so it can never be lost. */
enum class ETotalledAction : uint8
{
	Accelerate,
	Brake,
	SteerLeft,
	SteerRight,
	Boost,
	Handbrake,
	SlowMotion,
	SpeedUp,
	Detonate,
	Restart,
	Quit,
	ReplayPlay,
	ReplayNextCamera,
	ReplayPrevCamera,
	ReplayFaster,
	ReplaySlower,
	ReplayRewind,
	ReplayForward,
	ReplayRestart,
	ReplayHideHud,
	/** Writes the replay to disk (Game/TotalledReplayFile.h). Kept before ReplayExit so the options list shows it with the rest. */
	ReplaySave,
	ReplayExit,
	Count
};

namespace TotalledInput
{
	constexpr int32 NumActions = (int32)ETotalledAction::Count;

	enum class EGroup : uint8
	{
		Driving,
		Replay
	};

	/**
	 * The parts of the game an action is used in. Two actions of a group only clash on a key when they share a part:
	 * BOOST and DETONATE can both sit on A because one is used on the road and the other in the pile-up.
	 */
	enum EUse : uint8
	{
		UseRun = 1,
		UsePileup = 2,
		UseTally = 4,
		UseReplay = 8
	};

	struct FActionInfo
	{
		const TCHAR* Id = TEXT("");
		const TCHAR* Label = TEXT("");
		EGroup Group = EGroup::Driving;
		uint8 PadUse = 0;
		uint8 KeyUse = 0;
		FKey DefaultPad;
		FKey DefaultKey;
		/** Set when the controller side cannot be rebound: the text shown in its place (steering stays on the left stick). */
		const TCHAR* PadFixed = nullptr;
		/** Fixed alternates kept from before rebinding existed. Each one steps aside while a rebinding has claimed its key. */
		TArray<FKey> PadExtras;
		TArray<FKey> KeyExtras;
		const TCHAR* Help = TEXT("");
	};

	const FActionInfo& Info(ETotalledAction Action);

	/** Short upper case name for a prompt: A, LB, RT, D-PAD UP, VIEW, SPACE, L SHIFT, ESC, UP. Face buttons stay "A" / "B" / "X" / "Y". */
	FString KeyLabel(const FKey& Key);

	/** The key a controller press is stored as: a trigger press becomes the trigger's analogue axis, so it stays analogue. */
	FKey StoredPadKey(const FKey& Key);

	/** Buttons the player may bind on the controller. The sticks and the Menu button (it cancels listening) are left out. */
	const TArray<FKey>& PadCandidates();
	/** Keyboard keys the player may bind. Escape cancels listening and is left out. */
	const TArray<FKey>& KeyboardCandidates();
	bool CanBindPad(const FKey& Key);
	bool CanBindKeyboard(const FKey& Key);

	/** Stick dead zone from the settings (0.18 by default), rescaled so the response still starts at 0 and reaches 1. */
	float DeadZone(float Value);
	/** Steering response curve from the settings: the middle step is linear, as the game always was. */
	float SteerCurve(float Value);

	enum class EDevice : uint8
	{
		Both,
		Pad,
		Keyboard
	};

	/** Analogue triggers count as held from here on when an action is used as a button. */
	constexpr float HeldThreshold = 0.3f;
}

/** One controller binding and one keyboard binding per action. Saved inside TotalledSettings.json. */
struct FTotalledBindings
{
	FKey Pad[TotalledInput::NumActions];
	FKey Keys[TotalledInput::NumActions];

	FTotalledBindings() { Reset(); }

	void Reset();
	const FKey& Get(ETotalledAction Action, bool bPad) const;
	bool operator==(const FTotalledBindings& Other) const;
	bool operator!=(const FTotalledBindings& Other) const { return !(*this == Other); }

	/** True if Key is the binding of an action of Group used in any of the parts in Use, other than Except. */
	bool IsTaken(const FKey& Key, bool bPad, TotalledInput::EGroup Group, uint8 Use, ETotalledAction Except = ETotalledAction::Count) const;

	/** A fixed alternate of Action may be used while no rebinding of an action that shares a part with it has claimed the key. */
	bool ExtraFree(const FKey& Key, bool bPad, ETotalledAction Action) const;

	/**
	 * Binds NewKey to Action on one device. Any action that shared a part with Action and was on NewKey takes Action's old key,
	 * so nothing is ever left unbound. OutSwapped lists them. Returns false (and changes nothing) if the swap would itself clash.
	 */
	bool Rebind(ETotalledAction Action, bool bPad, const FKey& NewKey, TArray<ETotalledAction>& OutSwapped);

	/** No two actions that share a part of the game share a key, and every rebindable slot holds a key. */
	bool IsValid() const;

	void Save(FJsonObject& Obj) const;
	/** Reads what it can; anything missing or not allowed keeps its default. */
	void Load(const FJsonObject& Obj);

	/** How far the action is held now: an analogue trigger gives 0..1, any other button or key 0 or 1. */
	float Value(const APlayerController* PC, ETotalledAction Action, TotalledInput::EDevice Device = TotalledInput::EDevice::Both) const;
	bool Held(const APlayerController* PC, ETotalledAction Action, TotalledInput::EDevice Device = TotalledInput::EDevice::Both) const
	{
		return Value(PC, Action, Device) > TotalledInput::HeldThreshold;
	}
	/** Bit per action that is held now. */
	uint32 HeldBits(const APlayerController* PC, TotalledInput::EDevice Device = TotalledInput::EDevice::Both) const;
};

/** Edge detection per action, so a key can serve menu navigation and a rebindable action in the same frame without either missing it. */
struct FTotalledActionEdges
{
	uint32 Prev = 0;
	uint32 Now = 0;
	uint32 Edge = 0;

	void Update(uint32 HeldNow)
	{
		Edge = HeldNow & ~Prev;
		Prev = HeldNow;
		Now = HeldNow;
	}
	/** Whatever is held already does not count as a fresh press (used when a screen opens). */
	void Prime(uint32 HeldNow)
	{
		Prev = HeldNow;
		Now = HeldNow;
		Edge = 0;
	}
	bool Pressed(ETotalledAction Action) const { return (Edge >> (int32)Action) & 1u; }
	bool Held(ETotalledAction Action) const { return (Now >> (int32)Action) & 1u; }
};
