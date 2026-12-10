// SPDX-License-Identifier: GPL-3.0-or-later
// example-war (docs/design/05 §6): martial law in Whiterun while the original game's siege of the city runs. No siege runs in the tests: they
// call the mod's SiegeBegins and SiegeEnds, which its Watch calls when the siege begins and ends, and its Watch while no siege runs.
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr auto kCode = "/jurisdictions/skyrim:whiterun/code";
	constexpr auto kMartial = "/codes/war:martial";

	void Call(const char* a_function)
	{
		CallPapyrusAndWait(PluginForm<RE::TESQuest>(0x800, "CnPExampleWar.esp"), "CnPExampleWarScript", a_function);
	}
}

TEST_CASE("example-war: when the siege of Whiterun begins, Whiterun gets a code of its own, a copy of its code with theft's fine tripled; when it "
		  "ends, Whiterun's code is put back and the copy removed",
	"[examples]")
{
	WithTheVanillaLaw();
	Call("SiegeBegins");
	CHECK(GetLaw(kCode) == R"("war:martial")");
	CHECK(GetLaw("/codes/war:martial/statutes/vanilla:theft/punishments/fine/params/gold") ==
		  R"x("=max(1, floor(incident.count * incident.unitValue * 1.5))")x");
	CHECK(GetLaw("/codes/war:martial/statutes/vanilla:murder") == "{}");
	CHECK(GetLaw("/jurisdictions/skyrim:rift/code") == R"("vanilla:hold")");
	Call("SiegeEnds");
	CHECK(GetLaw(kCode) == R"("vanilla:hold")");
	CHECK(GetLaw(kMartial).empty());
}

TEST_CASE("example-war: when the siege ends, a code the player has given Whiterun since stays", "[examples]")
{
	WithTheVanillaLaw();
	Call("SiegeBegins");
	SetLaw(kCode, R"("vanilla:reach")");
	Call("SiegeEnds");
	CHECK(GetLaw(kCode) == R"("vanilla:reach")");
	CHECK(GetLaw(kMartial).empty());
}

TEST_CASE("example-war: while no siege runs, the mod ends the martial law it had begun when it next looks, as after a location change", "[examples]")
{
	WithTheVanillaLaw();
	Call("SiegeBegins");
	REQUIRE(GetLaw(kCode) == R"("war:martial")");
	Call("Watch");
	CHECK(GetLaw(kCode) == R"("vanilla:hold")");
	CHECK(GetLaw(kMartial).empty());
}
