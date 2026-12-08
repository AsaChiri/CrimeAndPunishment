// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace cnp
{
	class Core;
}

namespace cnp::bridge
{
	// The hooks of 03 §4, which answer from a_core, ask it for encounters and follow its shadow mode. Before the game's data is loaded.
	bool InstallHooks(Core& a_core);

	// While one lives, the calls its thread makes to the functions CnP takes over are CnP's own: they run as in the original game (03 §4).
	class OwnCalls
	{
	public:
		OwnCalls();
		~OwnCalls();
		OwnCalls(const OwnCalls&) = delete;
		OwnCalls& operator=(const OwnCalls&) = delete;
	};
}
