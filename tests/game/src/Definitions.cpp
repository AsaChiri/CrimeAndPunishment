// SPDX-License-Identifier: GPL-3.0-or-later
// Whether a handler's quest has the alias a definition names, as the bridge answers the core from the game (docs/design/04 §3).
#include "CnP.h"

#include "bridge/Game.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

TEST_CASE("a handler's alias is found on its quest by its name, whatever its case; a name its quest has no alias by isn't", "[definitions]")
{
	const cnp::bridge::Game game;
	const auto has = [&](const char* a_handler, const char* a_alias) {
		return OnMain([&] { return game.HasHandler({ .handler = a_handler, .alias = a_alias }); });
	};
	// guards:arrest's quest, whose enforcer alias is Enforcer.
	CHECK(has("0x800~VanillaGuardScenes.esp", "Enforcer"));
	CHECK(has("0x800~VanillaGuardScenes.esp", "enforcer"));
	CHECK_FALSE(has("0x800~VanillaGuardScenes.esp", "Bailiff"));
	CHECK_FALSE(has("0xFFF~VanillaGuardScenes.esp", "Enforcer"));
}
