// SPDX-License-Identifier: GPL-3.0-or-later
// example-war: martial law in Whiterun while the original game's siege of the city runs. No siege runs in the tests: they
// call the mod's SiegeBegins and SiegeEnds, which its Watch calls when the siege begins and ends, and its Watch while no siege runs.
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr auto kTheft = "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft";
	constexpr auto kMartialTheft = "/jurisdictions/skyrim:whiterun/statutes/war:theft";

	void Call(const char* a_function)
	{
		CallPapyrusAndWait(PluginForm<RE::TESQuest>(0x800, "CnPExampleWar.esp"), "CnPExampleWarScript", a_function);
	}
}

TEST_CASE("example-war: when the siege of Whiterun begins, war:theft, Whiterun's theft with its fine tripled, takes theft's place among "
		  "Whiterun's statutes; when it ends, theft is put back and war:theft removed",
	"[examples]")
{
	WithTheVanillaLaw();
	const auto theft = GetLaw(kTheft);
	REQUIRE_FALSE(theft.empty());
	Call("SiegeBegins");
	CHECK(GetLaw((std::string(kMartialTheft) + "/punishments/fine/params/gold").c_str()) == R"x("=max(1, floor(incident.count * incident.unitValue * 1.5))")x");
	CHECK(GetLaw((std::string(kMartialTheft) + "/title").c_str()) == R"("$Vanilla_Theft")");
	CHECK(GetLaw(kTheft).empty());
	CHECK_FALSE(GetLaw("/jurisdictions/skyrim:whiterun/statutes/vanilla:murder").empty());
	CHECK(GetLaw("/jurisdictions/skyrim:rift/statutes/vanilla:theft") == theft);
	CHECK(GetLaw("/jurisdictions/skyrim:rift/statutes/war:theft").empty());
	Call("SiegeEnds");
	CHECK(GetLaw(kTheft) == theft);
	CHECK(GetLaw(kMartialTheft).empty());
}

TEST_CASE("example-war: when the siege ends, the statutes the player has given Whiterun since stay", "[examples]")
{
	WithTheVanillaLaw();
	Call("SiegeBegins");
	SetLaw(kMartialTheft, "null");
	Call("SiegeEnds");
	CHECK(GetLaw(kTheft).empty());
	CHECK(GetLaw(kMartialTheft).empty());
}

TEST_CASE("example-war: while no siege runs, the mod ends the martial law it had begun when it next looks, as after a location change", "[examples]")
{
	WithTheVanillaLaw();
	const auto theft = GetLaw(kTheft);
	Call("SiegeBegins");
	REQUIRE(GetLaw(kTheft).empty());
	Call("Watch");
	CHECK(GetLaw(kTheft) == theft);
	CHECK(GetLaw(kMartialTheft).empty());
}
