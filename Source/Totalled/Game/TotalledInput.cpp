#include "Game/TotalledInput.h"
#include "Game/TotalledSettings.h"
#include "Dom/JsonObject.h"
#include "GameFramework/PlayerController.h"

namespace
{
	using namespace TotalledInput;

	TArray<FActionInfo> BuildTable()
	{
		TArray<FActionInfo> T;
		T.SetNum(NumActions);
		auto Set = [&T](ETotalledAction A, const TCHAR* Id, const TCHAR* Label, EGroup Group, uint8 PadUse, uint8 KeyUse, const FKey& Pad, const FKey& Key, const TCHAR* Help) -> FActionInfo&
		{
			FActionInfo& I = T[(int32)A];
			I.Id = Id;
			I.Label = Label;
			I.Group = Group;
			I.PadUse = PadUse;
			I.KeyUse = KeyUse;
			I.DefaultPad = Pad;
			I.DefaultKey = Key;
			I.Help = Help;
			return I;
		};
		const uint8 Road = UseRun;
		// The keyboard pedals and steering also push the wreck about in the pile-up; on a controller that is the left stick's job.
		const uint8 RoadAndWreck = UseRun | UsePileup;
		const uint8 Attempt = UseRun | UsePileup | UseTally;

		Set(ETotalledAction::Accelerate, TEXT("accelerate"), TEXT("ACCELERATE"), EGroup::Driving, Road, RoadAndWreck, EKeys::Gamepad_RightTriggerAxis, EKeys::W,
			TEXT("A TRIGGER STAYS ANALOGUE. ON A BUTTON IT IS FULL THROTTLE OR NOTHING.")).KeyExtras = { EKeys::Up };
		Set(ETotalledAction::Brake, TEXT("brake"), TEXT("BRAKE AND REVERSE"), EGroup::Driving, Road, RoadAndWreck, EKeys::Gamepad_LeftTriggerAxis, EKeys::S,
			TEXT("A TRIGGER STAYS ANALOGUE. HOLD IT AT A STANDSTILL TO REVERSE.")).KeyExtras = { EKeys::Down };
		{
			FActionInfo& I = Set(ETotalledAction::SteerLeft, TEXT("steer_left"), TEXT("STEER LEFT"), EGroup::Driving, 0, RoadAndWreck, FKey(), EKeys::A,
				TEXT("ON A CONTROLLER STEERING IS ALWAYS THE LEFT STICK."));
			I.PadFixed = TEXT("LEFT STICK");
			I.KeyExtras = { EKeys::Left };
		}
		{
			FActionInfo& I = Set(ETotalledAction::SteerRight, TEXT("steer_right"), TEXT("STEER RIGHT"), EGroup::Driving, 0, RoadAndWreck, FKey(), EKeys::D,
				TEXT("ON A CONTROLLER STEERING IS ALWAYS THE LEFT STICK."));
			I.PadFixed = TEXT("LEFT STICK");
			I.KeyExtras = { EKeys::Right };
		}
		Set(ETotalledAction::Boost, TEXT("boost"), TEXT("BOOST"), EGroup::Driving, Road, Road, EKeys::Gamepad_FaceButton_Bottom, EKeys::LeftShift,
			TEXT("BURNS THE BOOST BAR FOR EXTRA SPEED.")).PadExtras = { EKeys::Gamepad_RightShoulder };
		Set(ETotalledAction::Handbrake, TEXT("handbrake"), TEXT("HANDBRAKE"), EGroup::Driving, Road, Road, EKeys::Gamepad_FaceButton_Left, EKeys::SpaceBar,
			TEXT("LOCKS THE BACK WHEELS FOR A SLIDE."));
		Set(ETotalledAction::SlowMotion, TEXT("slow_motion"), TEXT("PILE-UP SLOW MOTION"), EGroup::Driving, UsePileup, UsePileup, EKeys::Gamepad_LeftTriggerAxis, EKeys::LeftShift,
			TEXT("HOLD IN THE PILE-UP FOR DEEP SLOW MOTION."));
		Set(ETotalledAction::SpeedUp, TEXT("speed_up"), TEXT("PILE-UP FULL SPEED"), EGroup::Driving, UsePileup, UsePileup, EKeys::Gamepad_RightTriggerAxis, EKeys::Tab,
			TEXT("HOLD IN THE PILE-UP TO LET IT PLAY OUT AT FULL SPEED."));
		Set(ETotalledAction::Detonate, TEXT("detonate"), TEXT("DETONATE"), EGroup::Driving, UsePileup, UsePileup, EKeys::Gamepad_FaceButton_Bottom, EKeys::Enter,
			TEXT("BLOWS UP YOUR WRECK ONCE THE DETONATOR IS ARMED.")).KeyExtras = { EKeys::SpaceBar };
		Set(ETotalledAction::Restart, TEXT("restart"), TEXT("RESTART ATTEMPT"), EGroup::Driving, Attempt, Attempt, EKeys::Gamepad_Special_Left, EKeys::R,
			TEXT("STARTS THE LEVEL AGAIN STRAIGHT AWAY."));
		Set(ETotalledAction::Quit, TEXT("quit"), TEXT("QUIT TO MENU"), EGroup::Driving, RoadAndWreck, RoadAndWreck, EKeys::Gamepad_Special_Right, EKeys::Escape,
			TEXT("LEAVES THE ATTEMPT FOR THE MAIN MENU."));

		Set(ETotalledAction::ReplayPlay, TEXT("replay_play"), TEXT("PLAY / PAUSE"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_FaceButton_Bottom, EKeys::SpaceBar,
			TEXT("AT THE END IT PLAYS AGAIN FROM THE TOP.")).KeyExtras = { EKeys::Enter };
		Set(ETotalledAction::ReplayNextCamera, TEXT("replay_next_camera"), TEXT("NEXT CAMERA"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_RightShoulder, EKeys::C,
			TEXT("ON A KEYBOARD 1 TO 7 ALSO PICK A CAMERA.")).KeyExtras = { EKeys::Tab };
		Set(ETotalledAction::ReplayPrevCamera, TEXT("replay_prev_camera"), TEXT("PREVIOUS CAMERA"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_LeftShoulder, EKeys::Z,
			TEXT("ON A KEYBOARD 1 TO 7 ALSO PICK A CAMERA."));
		Set(ETotalledAction::ReplayFaster, TEXT("replay_faster"), TEXT("FASTER"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_DPad_Up, EKeys::Up,
			TEXT("PLAYBACK SPEED UP A STEP, TO 2X."));
		Set(ETotalledAction::ReplaySlower, TEXT("replay_slower"), TEXT("SLOWER"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_DPad_Down, EKeys::Down,
			TEXT("PLAYBACK SPEED DOWN A STEP, TO 0.1X."));
		Set(ETotalledAction::ReplayRewind, TEXT("replay_rewind"), TEXT("REWIND"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_DPad_Left, EKeys::Left,
			TEXT("HOLD TO REWIND. PAUSED, A TAP STEPS BACK ONE FRAME."));
		Set(ETotalledAction::ReplayForward, TEXT("replay_forward"), TEXT("FAST FORWARD"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_DPad_Right, EKeys::Right,
			TEXT("HOLD TO FAST FORWARD. PAUSED, A TAP STEPS ON ONE FRAME."));
		Set(ETotalledAction::ReplayRestart, TEXT("replay_restart"), TEXT("RESTART REPLAY"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_FaceButton_Left, EKeys::R,
			TEXT("BACK TO THE START OF THE REPLAY."));
		Set(ETotalledAction::ReplayHideHud, TEXT("replay_hide_hud"), TEXT("HIDE HUD"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_FaceButton_Top, EKeys::H,
			TEXT("A CLEAN SCREEN FOR SCREENSHOTS. PRESS AGAIN TO BRING IT BACK."));
		Set(ETotalledAction::ReplaySave, TEXT("replay_save"), TEXT("SAVE REPLAY"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_Special_Left, EKeys::P,
			TEXT("KEEPS THIS REPLAY. WATCH IT AGAIN FROM REPLAYS ON THE MAIN MENU."));
		Set(ETotalledAction::ReplayExit, TEXT("replay_exit"), TEXT("EXIT REPLAY"), EGroup::Replay, UseReplay, UseReplay, EKeys::Gamepad_FaceButton_Right, EKeys::Escape,
			TEXT("BACK TO THE RESULTS SCREEN, OR TO THE LIST OF SAVED REPLAYS."));
		return T;
	}

	const TArray<FActionInfo>& Table()
	{
		static const TArray<FActionInfo> Built = BuildTable();
		return Built;
	}

	float KeyValue(const APlayerController* PC, const FKey& Key)
	{
		if (!PC || !Key.IsValid())
		{
			return 0.0f;
		}
		if (Key.IsAxis1D())
		{
			return FMath::Clamp(PC->GetInputAnalogKeyState(Key), 0.0f, 1.0f);
		}
		return PC->IsInputKeyDown(Key) ? 1.0f : 0.0f;
	}
}

const TotalledInput::FActionInfo& TotalledInput::Info(ETotalledAction Action)
{
	return Table()[FMath::Clamp((int32)Action, 0, NumActions - 1)];
}

FString TotalledInput::KeyLabel(const FKey& Key)
{
	if (!Key.IsValid())
	{
		return TEXT("-");
	}
	struct FName2 { FKey Key; const TCHAR* Label; };
	static const FName2 Names[] = {
		{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A") },
		{ EKeys::Gamepad_FaceButton_Right, TEXT("B") },
		{ EKeys::Gamepad_FaceButton_Left, TEXT("X") },
		{ EKeys::Gamepad_FaceButton_Top, TEXT("Y") },
		{ EKeys::Gamepad_LeftShoulder, TEXT("LB") },
		{ EKeys::Gamepad_RightShoulder, TEXT("RB") },
		{ EKeys::Gamepad_LeftTrigger, TEXT("LT") },
		{ EKeys::Gamepad_RightTrigger, TEXT("RT") },
		{ EKeys::Gamepad_LeftTriggerAxis, TEXT("LT") },
		{ EKeys::Gamepad_RightTriggerAxis, TEXT("RT") },
		{ EKeys::Gamepad_LeftThumbstick, TEXT("L3") },
		{ EKeys::Gamepad_RightThumbstick, TEXT("R3") },
		{ EKeys::Gamepad_Special_Left, TEXT("VIEW") },
		{ EKeys::Gamepad_Special_Right, TEXT("MENU") },
		{ EKeys::Gamepad_DPad_Up, TEXT("D-PAD UP") },
		{ EKeys::Gamepad_DPad_Down, TEXT("D-PAD DOWN") },
		{ EKeys::Gamepad_DPad_Left, TEXT("D-PAD LEFT") },
		{ EKeys::Gamepad_DPad_Right, TEXT("D-PAD RIGHT") },
		{ EKeys::SpaceBar, TEXT("SPACE") },
		{ EKeys::LeftShift, TEXT("L SHIFT") },
		{ EKeys::RightShift, TEXT("R SHIFT") },
		{ EKeys::LeftControl, TEXT("L CTRL") },
		{ EKeys::RightControl, TEXT("R CTRL") },
		{ EKeys::LeftAlt, TEXT("L ALT") },
		{ EKeys::RightAlt, TEXT("R ALT") },
		{ EKeys::Enter, TEXT("ENTER") },
		{ EKeys::Escape, TEXT("ESC") },
		{ EKeys::Tab, TEXT("TAB") },
		{ EKeys::BackSpace, TEXT("BACKSPACE") },
		{ EKeys::CapsLock, TEXT("CAPS LOCK") },
		{ EKeys::Up, TEXT("UP") },
		{ EKeys::Down, TEXT("DOWN") },
		{ EKeys::Left, TEXT("LEFT") },
		{ EKeys::Right, TEXT("RIGHT") },
		{ EKeys::Insert, TEXT("INSERT") },
		{ EKeys::Delete, TEXT("DELETE") },
		{ EKeys::Home, TEXT("HOME") },
		{ EKeys::End, TEXT("END") },
		{ EKeys::PageUp, TEXT("PAGE UP") },
		{ EKeys::PageDown, TEXT("PAGE DOWN") },
		{ EKeys::Zero, TEXT("0") }, { EKeys::One, TEXT("1") }, { EKeys::Two, TEXT("2") }, { EKeys::Three, TEXT("3") }, { EKeys::Four, TEXT("4") },
		{ EKeys::Five, TEXT("5") }, { EKeys::Six, TEXT("6") }, { EKeys::Seven, TEXT("7") }, { EKeys::Eight, TEXT("8") }, { EKeys::Nine, TEXT("9") },
		{ EKeys::Comma, TEXT(",") }, { EKeys::Period, TEXT(".") }, { EKeys::Slash, TEXT("/") }, { EKeys::Semicolon, TEXT(";") },
		{ EKeys::Apostrophe, TEXT("'") }, { EKeys::LeftBracket, TEXT("[") }, { EKeys::RightBracket, TEXT("]") }, { EKeys::Backslash, TEXT("\\") },
		{ EKeys::Hyphen, TEXT("-") }, { EKeys::Equals, TEXT("=") },
	};
	for (const FName2& N : Names)
	{
		if (N.Key == Key)
		{
			return N.Label;
		}
	}
	return Key.GetDisplayName(false).ToString().ToUpper();
}

FKey TotalledInput::StoredPadKey(const FKey& Key)
{
	if (Key == EKeys::Gamepad_LeftTrigger)
	{
		return EKeys::Gamepad_LeftTriggerAxis;
	}
	if (Key == EKeys::Gamepad_RightTrigger)
	{
		return EKeys::Gamepad_RightTriggerAxis;
	}
	return Key;
}

const TArray<FKey>& TotalledInput::PadCandidates()
{
	// The triggers are listened for as their digital press and stored as the analogue axis (see StoredPadKey).
	static const TArray<FKey> Keys = {
		EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top,
		EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger,
		EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick, EKeys::Gamepad_Special_Left,
		EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
	};
	return Keys;
}

const TArray<FKey>& TotalledInput::KeyboardCandidates()
{
	static const TArray<FKey> Keys = []()
	{
		TArray<FKey> All;
		EKeys::GetAllKeys(All);
		TArray<FKey> Out;
		for (const FKey& K : All)
		{
			// Plain keyboard keys only. Escape cancels listening, the tilde opens the console and F11 toggles full screen.
			if (!K.IsValid() || !K.IsDigital() || K.IsGamepadKey() || K.IsMouseButton() || K.IsTouch() || K.IsGesture() || !K.IsBindableToActions())
			{
				continue;
			}
			if (K.GetMenuCategory() != EKeys::NAME_KeyboardCategory)
			{
				continue;
			}
			if (K == EKeys::Escape || K == EKeys::Tilde || K == EKeys::F11 || K == EKeys::AnyKey)
			{
				continue;
			}
			Out.Add(K);
		}
		return Out;
	}();
	return Keys;
}

bool TotalledInput::CanBindPad(const FKey& Key)
{
	return Key.IsValid() && (PadCandidates().Contains(Key) || Key == EKeys::Gamepad_LeftTriggerAxis || Key == EKeys::Gamepad_RightTriggerAxis)
		&& Key != EKeys::Gamepad_LeftTrigger && Key != EKeys::Gamepad_RightTrigger;
}

bool TotalledInput::CanBindKeyboard(const FKey& Key)
{
	return Key.IsValid() && KeyboardCandidates().Contains(Key);
}

float TotalledInput::DeadZone(float Value)
{
	const float Zone = FMath::Clamp(FTotalledSettings::Get().DeadZone / 100.0f, 0.0f, 0.6f);
	const float A = FMath::Abs(Value);
	return A < Zone ? 0.0f : FMath::Sign(Value) * FMath::Min(1.0f, (A - Zone) / (1.0f - Zone));
}

float TotalledInput::SteerCurve(float Value)
{
	const float Exponent = FTotalledSettings::Get().SteerExponent();
	if (Exponent == 1.0f)
	{
		return Value;
	}
	return FMath::Sign(Value) * FMath::Pow(FMath::Abs(Value), Exponent);
}

// ---------------------------------------------------------------------------------------------
// Bindings

void FTotalledBindings::Reset()
{
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		const TotalledInput::FActionInfo& I = TotalledInput::Info((ETotalledAction)i);
		Pad[i] = I.PadFixed ? FKey() : I.DefaultPad;
		Keys[i] = I.DefaultKey;
	}
}

const FKey& FTotalledBindings::Get(ETotalledAction Action, bool bPad) const
{
	const int32 i = FMath::Clamp((int32)Action, 0, TotalledInput::NumActions - 1);
	return bPad ? Pad[i] : Keys[i];
}

bool FTotalledBindings::operator==(const FTotalledBindings& Other) const
{
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		if (Pad[i] != Other.Pad[i] || Keys[i] != Other.Keys[i])
		{
			return false;
		}
	}
	return true;
}

bool FTotalledBindings::IsTaken(const FKey& Key, bool bPad, TotalledInput::EGroup Group, uint8 Use, ETotalledAction Except) const
{
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		const TotalledInput::FActionInfo& I = TotalledInput::Info((ETotalledAction)i);
		if (i == (int32)Except || I.Group != Group || ((bPad ? I.PadUse : I.KeyUse) & Use) == 0)
		{
			continue;
		}
		if ((bPad ? Pad[i] : Keys[i]) == Key)
		{
			return true;
		}
	}
	return false;
}

bool FTotalledBindings::ExtraFree(const FKey& Key, bool bPad, ETotalledAction Action) const
{
	const TotalledInput::FActionInfo& I = TotalledInput::Info(Action);
	return !IsTaken(Key, bPad, I.Group, bPad ? I.PadUse : I.KeyUse, Action);
}

bool FTotalledBindings::IsValid() const
{
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		const TotalledInput::FActionInfo& A = TotalledInput::Info((ETotalledAction)i);
		for (int32 Dev = 0; Dev < 2; ++Dev)
		{
			const bool bPad = Dev == 0;
			const FKey& Key = bPad ? Pad[i] : Keys[i];
			if (bPad && A.PadFixed)
			{
				continue;
			}
			if (!Key.IsValid())
			{
				return false;
			}
			if (IsTaken(Key, bPad, A.Group, bPad ? A.PadUse : A.KeyUse, (ETotalledAction)i))
			{
				return false;
			}
		}
	}
	return true;
}

bool FTotalledBindings::Rebind(ETotalledAction Action, bool bPad, const FKey& NewKey, TArray<ETotalledAction>& OutSwapped)
{
	OutSwapped.Reset();
	const TotalledInput::FActionInfo& A = TotalledInput::Info(Action);
	if ((bPad && A.PadFixed) || !NewKey.IsValid())
	{
		return false;
	}
	const int32 Index = (int32)Action;
	const FKey Old = bPad ? Pad[Index] : Keys[Index];
	if (Old == NewKey)
	{
		return true;
	}
	FTotalledBindings Copy = *this;
	(bPad ? Copy.Pad[Index] : Copy.Keys[Index]) = NewKey;
	const uint8 Use = bPad ? A.PadUse : A.KeyUse;
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		const TotalledInput::FActionInfo& B = TotalledInput::Info((ETotalledAction)i);
		if (i == Index || B.Group != A.Group || ((bPad ? B.PadUse : B.KeyUse) & Use) == 0)
		{
			continue;
		}
		FKey& Slot = bPad ? Copy.Pad[i] : Copy.Keys[i];
		if (Slot == NewKey)
		{
			Slot = Old;
			OutSwapped.Add((ETotalledAction)i);
		}
	}
	if (!Copy.IsValid())
	{
		OutSwapped.Reset();
		return false;
	}
	*this = Copy;
	return true;
}

void FTotalledBindings::Save(FJsonObject& Obj) const
{
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		const TotalledInput::FActionInfo& I = TotalledInput::Info((ETotalledAction)i);
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		if (!I.PadFixed)
		{
			Entry->SetStringField(TEXT("pad"), Pad[i].GetFName().ToString());
		}
		Entry->SetStringField(TEXT("key"), Keys[i].GetFName().ToString());
		Obj.SetObjectField(I.Id, Entry);
	}
}

void FTotalledBindings::Load(const FJsonObject& Obj)
{
	Reset();
	TArray<int32> NotInFile;
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		const TotalledInput::FActionInfo& I = TotalledInput::Info((ETotalledAction)i);
		const TSharedPtr<FJsonObject>* Entry = nullptr;
		if (!Obj.TryGetObjectField(I.Id, Entry) || !Entry || !Entry->IsValid())
		{
			NotInFile.Add(i);
			continue;
		}
		FString Name;
		if (!I.PadFixed && (*Entry)->TryGetStringField(TEXT("pad"), Name))
		{
			const FKey Key{FName(*Name)};
			if (TotalledInput::CanBindPad(Key) || Key == I.DefaultPad)
			{
				Pad[i] = Key;
			}
		}
		if ((*Entry)->TryGetStringField(TEXT("key"), Name))
		{
			const FKey Key{FName(*Name)};
			if (TotalledInput::CanBindKeyboard(Key) || Key == I.DefaultKey)
			{
				Keys[i] = Key;
			}
		}
	}
	// An action newer than the file (SAVE REPLAY, say) whose default key the player has since given to something else
	// moves to the first free key rather than throwing away every binding the player made.
	for (const int32 i : NotInFile)
	{
		const TotalledInput::FActionInfo& I = TotalledInput::Info((ETotalledAction)i);
		for (int32 Dev = 0; Dev < 2; ++Dev)
		{
			const bool bPad = Dev == 0;
			if (bPad && I.PadFixed)
			{
				continue;
			}
			FKey& Slot = bPad ? Pad[i] : Keys[i];
			if (!IsTaken(Slot, bPad, I.Group, bPad ? I.PadUse : I.KeyUse, (ETotalledAction)i))
			{
				continue;
			}
			for (const FKey& Candidate : bPad ? TotalledInput::PadCandidates() : TotalledInput::KeyboardCandidates())
			{
				const FKey Stored = bPad ? TotalledInput::StoredPadKey(Candidate) : Candidate;
				if (!IsTaken(Stored, bPad, I.Group, bPad ? I.PadUse : I.KeyUse, (ETotalledAction)i))
				{
					Slot = Stored;
					break;
				}
			}
		}
	}
	if (!IsValid())
	{
		// A hand-edited file with two actions on one key: rather than guess, go back to the defaults.
		Reset();
	}
}

float FTotalledBindings::Value(const APlayerController* PC, ETotalledAction Action, TotalledInput::EDevice Device) const
{
	const TotalledInput::FActionInfo& I = TotalledInput::Info(Action);
	const int32 Index = (int32)Action;
	float Out = 0.0f;
	if (Device != TotalledInput::EDevice::Keyboard)
	{
		if (!I.PadFixed)
		{
			Out = FMath::Max(Out, KeyValue(PC, Pad[Index]));
		}
		for (const FKey& Extra : I.PadExtras)
		{
			if (ExtraFree(Extra, true, Action))
			{
				Out = FMath::Max(Out, KeyValue(PC, Extra));
			}
		}
	}
	if (Device != TotalledInput::EDevice::Pad)
	{
		Out = FMath::Max(Out, KeyValue(PC, Keys[Index]));
		for (const FKey& Extra : I.KeyExtras)
		{
			if (ExtraFree(Extra, false, Action))
			{
				Out = FMath::Max(Out, KeyValue(PC, Extra));
			}
		}
	}
	return Out;
}

uint32 FTotalledBindings::HeldBits(const APlayerController* PC, TotalledInput::EDevice Device) const
{
	uint32 Bits = 0;
	for (int32 i = 0; i < TotalledInput::NumActions; ++i)
	{
		if (Held(PC, (ETotalledAction)i, Device))
		{
			Bits |= 1u << i;
		}
	}
	return Bits;
}
