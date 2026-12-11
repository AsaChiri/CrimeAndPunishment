// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <engine/Address.h>

// The engine's functions that Vanilla Reports hooks and calls (engine/Address.h).
namespace vr::addresses
{
	using engine::Address, engine::kSE, engine::kAE;

	// The report, and the withdrawal's question for each record.
	inline const Address kReportCrime{ "ReportCrime", { { kSE, 36671 }, { kAE, 37679 } } };
	inline const Address kIsCrimeWithdrawn{ "IsCrimeWithdrawn", { { kSE, 41440 }, { kAE, 42509 } } };

	// What one item is worth, as the engine values it for a theft.
	inline const Address kGoldValue{ "GoldValue", { { kSE, 14799 }, { kAE, 14978 } } };
}
