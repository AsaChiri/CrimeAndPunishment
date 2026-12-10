// SPDX-License-Identifier: GPL-3.0-or-later
// The Status page's model: what the law's jurisdictions know of, read through the API.
#include "MenuWorld.h"

#include "ui/Status.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	const ui::JurisdictionStatus* JurisdictionOf(const ui::Snapshot& a_snapshot, std::string_view a_id)
	{
		const auto& jurisdictions = a_snapshot.status.jurisdictions;
		const auto found = std::ranges::find(jurisdictions, a_id, &ui::JurisdictionStatus::id);
		return found == jurisdictions.end() ? nullptr : &*found;
	}

	const ui::KnownIncident& IncidentOf(const ui::JurisdictionStatus& a_jurisdiction, std::uint32_t a_id)
	{
		const auto found = std::ranges::find(a_jurisdiction.incidents, a_id, &ui::KnownIncident::id);
		INFO(a_jurisdiction.id << " incident " << a_id);
		REQUIRE(found != a_jurisdiction.incidents.end());
		return *found;
	}

	using Statutes = std::vector<std::string>;
}

TEST_CASE("the Status page has each of the law's jurisdictions that knows of open incidents, by its crime faction's name, with each incident's crime and the statutes it is charged by", "[status]")
{
	MenuWorld w;
	w.names[kWhiterun] = "Whiterun";
	const auto necklace = w.world.Necklace();
	const auto assault = w.world.ReportCrime("skyrim:assault", kWhiterun);
	const auto murder = w.world.ReportCrime("skyrim:murder", kRift);
	w.menu.Refresh();
	const auto snapshot = w.menu.Current();

	const auto* whiterun = JurisdictionOf(*snapshot, "skyrim:whiterun");
	REQUIRE(whiterun);
	CHECK(whiterun->name == "Whiterun");
	CHECK(whiterun->incidents.size() == 2);
	CHECK(IncidentOf(*whiterun, necklace).crime == "skyrim:theft");
	CHECK(IncidentOf(*whiterun, necklace).statutes == Statutes{ "vanilla:theft" });
	CHECK(IncidentOf(*whiterun, assault).crime == "skyrim:assault");
	CHECK(IncidentOf(*whiterun, assault).statutes == Statutes{ "vanilla:assault" });

	const auto* rift = JurisdictionOf(*snapshot, "skyrim:rift");
	REQUIRE(rift);
	CHECK(rift->name.empty());  // the game gives the faction no name
	CHECK(IncidentOf(*rift, murder).crime == "skyrim:murder");
	CHECK_FALSE(JurisdictionOf(*snapshot, "skyrim:winterhold"));  // it knows of nothing

	SECTION("an incident no statute charges shows without one")
	{
		REQUIRE(w.world.core.SetLaw("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/when", R"("=0")").empty());
		w.menu.Refresh();
		const auto* changed = JurisdictionOf(*w.menu.Current(), "skyrim:whiterun");
		REQUIRE(changed);
		CHECK(IncidentOf(*changed, necklace).crime == "skyrim:theft");
		CHECK(IncidentOf(*changed, necklace).statutes.empty());
	}
}

TEST_CASE("the Status page reads what the jurisdictions know of again whenever CnP sends an event, and when the menu opens", "[status]")
{
	MenuWorld w;
	w.menu.Listen();
	CHECK(w.menu.Current()->status.jurisdictions.empty());
	const auto necklace = w.world.Necklace();
	const auto* whiterun = JurisdictionOf(*w.menu.Current(), "skyrim:whiterun");
	REQUIRE(whiterun);
	CHECK(IncidentOf(*whiterun, necklace).crime == "skyrim:theft");
	w.world.core.Pardon(kWhiterun, "");
	w.menu.Refresh();  // as when the menu opens
	CHECK(w.menu.Current()->status.jurisdictions.empty());
}

TEST_CASE("the Status page has the running encounter with its jurisdiction and enforcer, then the custody the player submits to with its jurisdiction", "[status]")
{
	MenuWorld w;
	w.names[kWhiterun] = "Whiterun";
	w.names[kGuard] = "Whiterun Guard";
	CHECK(w.menu.Current()->status.encounter.id.empty());
	CHECK(w.menu.Current()->status.custody.id.empty());
	w.world.game.AddGuard(kGuard, kWhiterun);
	w.world.Necklace();
	REQUIRE(w.world.core.GetRunningEncounter() == "guards:arrest");
	w.menu.Refresh();
	const auto& encounter = w.menu.Current()->status.encounter;
	CHECK(encounter.id == "guards:arrest");
	CHECK(encounter.jurisdiction == "skyrim:whiterun");
	CHECK(encounter.jurisdictionName == "Whiterun");
	CHECK(encounter.enforcer == "Whiterun Guard");
	CHECK(w.menu.Current()->status.custody.id.empty());

	REQUIRE(w.world.core.SubmitTo(kGuard));
	w.menu.Refresh();
	const auto& custody = w.menu.Current()->status.custody;
	CHECK(w.menu.Current()->status.encounter.id.empty());
	CHECK(custody.id == "guards:conversation");
	CHECK(custody.jurisdiction == "skyrim:whiterun");
	CHECK(custody.jurisdictionName == "Whiterun");
}
