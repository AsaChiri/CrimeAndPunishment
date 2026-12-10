// SPDX-License-Identifier: GPL-3.0-or-later
// CnP's Papyrus API, called as a script calls it.
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

TEST_CASE("a script's SetLaw(path, \"null\") removes that part of the law, whatever case the game keeps the string null in", "[papyrus]")
{
	WithTheVanillaLaw();
	constexpr auto kCopy = "/jurisdictions/skyrim:whiterun/statutes/test:copy";
	SetLaw(kCopy, GetLaw("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft").c_str());
	INFO(std::format("the game keeps null as {}", OnMain([] { return std::string(RE::BSFixedString("null").c_str()); })));
	const auto error = CallPapyrusGlobalAndWait("CnP", "SetLaw", RE::BSFixedString(kCopy), RE::BSFixedString("null"));
	CHECK(error.GetString() == "");
	CHECK(GetLaw(kCopy).empty());
}
