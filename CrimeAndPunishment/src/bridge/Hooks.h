// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

namespace cnp
{
	class Core;
}

namespace cnp::bridge
{
	// The hooks of 03 §4, which answer from a_core, ask it for encounters and follow its shadow mode. Before the game's data is loaded.
	bool InstallHooks(Core& a_core);

	// While one lives, the calls its thread makes to the engine's jail (H8, H11) are CnP's own: they run as in the original game, and its
	// ClearPrison pardons nothing (03 §4).
	class OwnCalls
	{
	public:
		OwnCalls();
		~OwnCalls();
		OwnCalls(const OwnCalls&) = delete;
		OwnCalls& operator=(const OwnCalls&) = delete;
	};

	// The jail punishment of cnp:jail that the player serves in the engine's jail: H8 ignores a script's jail during it, and H9 serves it.
	struct ServedJail
	{
		FormID faction = 0;
		std::string punishment;
		std::uint32_t skillLoss = 0;  // how many skills lose their progress when the player serves the time
	};
	// On the main thread; the hooks read it on any.
	void SetServedJail(std::optional<ServedJail> a_jail);
}
