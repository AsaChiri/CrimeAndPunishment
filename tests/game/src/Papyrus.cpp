// SPDX-License-Identifier: GPL-3.0-or-later
// CnP's Papyrus API (docs/design/05 §2), called as a script calls it.
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

TEST_CASE("a script's SetLaw(path, \"null\") removes that part of the law, whatever case the game keeps the string null in", "[papyrus]")
{
	WithTheVanillaLaw();
	SetLaw("/codes/test:copy", GetLaw("/codes/vanilla:hold").c_str());
	INFO(std::format("the game keeps null as {}", OnMain([] { return std::string(RE::BSFixedString("null").c_str()); })));
	const auto error = CallPapyrusGlobalAndWait("CnP", "SetLaw", RE::BSFixedString("/codes/test:copy"), RE::BSFixedString("null"));
	CHECK(error.GetString() == "");
	CHECK(GetLaw("/codes/test:copy").empty());
}
