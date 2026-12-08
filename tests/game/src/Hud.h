// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The notifications that reach the HUD, as the HUD menu receives them, whatever shows them.
namespace cnp_game_tests
{
	// At the plugin's load.
	void ObserveHud();

	std::size_t HudMark();
	std::vector<std::string> HudLinesSince(std::size_t a_mark);
}
