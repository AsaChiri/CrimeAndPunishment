// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <engine/Address.h>

// The engine's functions and globals that CnP hooks and calls (engine/Address.h). Hooks.cpp describes the hooks.
namespace cnp::bridge::addresses
{
	using engine::Address, engine::kSE, engine::kAE;

	// The alarms. The assault alarm also covers the function before it (SE 36429, AE 37424), which jumps into it.
	inline const Address kStealAlarm{ "StealAlarm", { { kSE, 36427 }, { kAE, 37422 } } };
	inline const Address kPickpocketAlarm{ "PickpocketAlarm", { { kSE, 36428 }, { kAE, 37423 } } };
	inline const Address kAssaultAlarm{ "AssaultAlarm", { { kSE, 36430 }, { kAE, 37425 } } };
	inline const Address kMurderAlarm{ "MurderAlarm", { { kSE, 36431 }, { kAE, 37426 } } };
	inline const Address kTrespassAlarm{ "TrespassAlarm", { { kSE, 36432 }, { kAE, 37427 } } };
	inline const Address kWerewolfAlarm{ "WerewolfAlarm", { { kSE, 36433 }, { kAE, 37428 } } };
	inline const Address kStartAlarm{ "StartAlarm", { { kSE, 36553 }, { kAE, 37554 } } };

	// The report and its withdrawal.
	inline const Address kReportCrime{ "ReportCrime", { { kSE, 36671 }, { kAE, 37679 } } };
	inline const Address kWithdrawal{ "Withdrawal", { { kSE, 40350 }, { kAE, 41363 } } };

	// The player's crime gold.
	inline const Address kSetCrimeGold{ "SetCrimeGold", { { kSE, 39552 }, { kAE, 40638 } } };
	inline const Address kModCrimeGold{ "ModCrimeGold", { { kSE, 39553 }, { kAE, 40639 } } };
	inline const Address kRemoveCrimeGold{ "RemoveCrimeGold", { { kSE, 39554 }, { kAE, 40640 } } };
	inline const Address kGetCrimeGold{ "GetCrimeGold", { { kSE, 39555 }, { kAE, 40641 } } };
	inline const Address kGetViolentCrimeGold{ "GetViolentCrimeGold", { { kSE, 39556 }, { kAE, 40642 } } };
	inline const Address kGetNonViolentCrimeGold{ "GetNonViolentCrimeGold", { { kSE, 39557 }, { kAE, 40643 } } };
	inline const Address kClearAllCrimeGold{ "ClearAllCrimeGold", { { kSE, 39567 }, { kAE, 40653 } } };

	// Arrest on sight and the alarmed actor's greeting.
	inline const Address kArrestOnSight{ "ArrestOnSight", { { kSE, 38716 }, { kAE, 39748 } } };
	inline const Address kConfrontAlarmTarget{ "ConfrontAlarmTarget", { { kSE, 39009 }, { kAE, 40076 } } };

	// The payment, the jail, serving time and the escape.
	inline const Address kPayFine{ "PayFine", { { kSE, 39573 }, { kAE, 40659 } } };
	inline const Address kGoToPrison{ "GoToPrison", { { kSE, 39569 }, { kAE, 40655 } } };
	inline const Address kServePrisonTime{ "ServePrisonTime", { { kSE, 39571 }, { kAE, 40657 } } };
	inline const Address kTakeSkillProgress{ "TakeSkillProgress", { { kSE, 40561 }, { kAE, 41568 } } };
	inline const Address kSetEscaping{ "SetEscaping", { { kSE, 39574 }, { kAE, 40660 } } };
	inline const Address kClearPrison{ "ClearPrison", { { kSE, 39623 }, { kAE, 40709 } } };

	// What the built-in handlers call to do what the original fine and jail do.
	inline const Address kTakeGold{ "TakeGold", { { kSE, 36511 }, { kAE, 37511 } } };
	inline const Address kConfiscate{ "Confiscate", { { kSE, 15880 }, { kAE, 16120 } } };
	inline const Address kPayFineEventIndex{ "PayFineEventIndex", { { kSE, 508427 }, { kAE, 380089 } } };
	inline const Address kFinesPaidSource{ "FinesPaidSource", { { kSE, 40052 }, { kAE, 41063 } } };
	inline const Address kIsSynchronized{ "IsSynchronized", { { kSE, 32054 }, { kAE, 32808 } } };
	inline const Address kSynchronizedAnimations{ "SynchronizedAnimations", { { kSE, 514960 }, { kAE, 401100 } } };

	// The HUD notification and the Papyrus virtual machine's call of a native function.
	inline const Address kShowNotification{ "ShowNotification", { { kSE, 52050 }, { kAE, 52933 } } };
	inline const Address kNativeCall{ "NativeCall", { { kSE, 97923 }, { kAE, 104651 } } };
}
