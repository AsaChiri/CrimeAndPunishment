// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

TEST_CASE("a matching entry forgets the incident once afterDays days have counted", "[forgetting]")
{
	SECTION("brawl: 30 days")
	{
		World world(LawFile::kRealism);
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		world.Advance(29.9);
		CHECK(world.Knows(kWhiterun, assault));
		world.Advance(0.1);
		CHECK_FALSE(world.Knows(kWhiterun, assault));
	}
	SECTION("afterDays 0: at the next recompute")
	{
		SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 0 } } } } })");
		const auto theft = world.Steal(kWhiterun, 10);
		world.core.Update();
		CHECK_FALSE(world.Knows(kWhiterun, theft));
	}
}

TEST_CASE("an incident that no forget entry matches is never forgotten", "[forgetting]")
{
	World world(LawFile::kRealism);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(365);
	CHECK(world.Knows(kWhiterun, murder));
}

TEST_CASE("while says when the days count", "[forgetting]")
{
	World world(LawFile::kRealism);
	const auto theft = world.Necklace();
	world.game.present.insert(kWhiterun);
	world.Advance(10);
	world.game.present.clear();
	world.Advance(6);
	CHECK(world.Knows(kWhiterun, theft));
	world.Advance(1);
	CHECK_FALSE(world.Knows(kWhiterun, theft));
}

TEST_CASE("with several matching entries, the one with the longest afterDays applies, with its own while", "[forgetting]")
{
	SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "forget": {
	    "short": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" },
	    "long":  { "match": { "crimes": ["skyrim:theft"] }, "afterDays": 30 } } } } })x");
	world.game.present.insert(kWhiterun);
	const auto theft = world.Steal(kWhiterun, 10);
	world.Advance(29);
	CHECK(world.Knows(kWhiterun, theft));
	world.Advance(1);
	CHECK_FALSE(world.Knows(kWhiterun, theft));
}

TEST_CASE("learning of an incident starts again the days of the incidents under the same forget entry", "[forgetting]")
{
	SECTION("a new theft starts petty again, not brawl")
	{
		World world(LawFile::kRealism);
		const auto atDay = [&, start = world.game.now](double a_day) {
			world.game.now = start + a_day;
			world.core.Update();
		};
		const auto theft = world.Necklace();
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		atDay(6);
		world.Necklace();
		atDay(7);
		CHECK(world.Knows(kWhiterun, theft));
		atDay(30);
		CHECK_FALSE(world.Knows(kWhiterun, assault));
	}
	SECTION("learning by sharing: from when the jurisdiction learned")
	{
		World world(LawFile::kRealism);
		world.Law(R"({ "jurisdictions": { "skyrim:haafingar": { "forget": { "brawl": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 30 } } } } })", true);
		const auto atDay = [&, start = world.game.now](double a_day) {
			world.game.now = start + a_day;
			world.core.Update();
		};
		const auto own = world.ReportCrime("skyrim:assault", kHaafingar);
		const double reportedToWhiterun = 17;
		const double sharedWithHaafingar = reportedToWhiterun + 2;
		atDay(reportedToWhiterun);
		const auto shared = world.ReportCrime("skyrim:assault", kWhiterun);
		atDay(sharedWithHaafingar);
		REQUIRE(world.Knows(kHaafingar, shared));
		atDay(sharedWithHaafingar + 29);
		CHECK(world.Knows(kHaafingar, own));
		atDay(sharedWithHaafingar + 30);
		CHECK_FALSE(world.Knows(kHaafingar, own));
	}
}

TEST_CASE("forgetting is per jurisdiction", "[forgetting]")
{
	World world(LawFile::kRealism);
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	world.Advance(2);
	REQUIRE(world.Knows(kHaafingar, assault));
	world.Advance(28);
	CHECK_FALSE(world.Knows(kWhiterun, assault));
	CHECK(world.Knows(kHaafingar, assault));
}

TEST_CASE("an incident that no jurisdiction knows of any more is dropped", "[forgetting]")
{
	SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 1 } },
	                      "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": "=incident.unitValue + incidents('skyrim:assault') * 1000" } } } } } } } })x");
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	world.Advance(1);
	CHECK(world.core.FindIncident(assault) == nullptr);
	world.Steal(kWhiterun, 1);
	CHECK(world.ChargeValue(kWhiterun, "skyrim:theft", "skyrim:fine", "gold") == 1);
	world.Settle(kWhiterun);
	CHECK(std::ranges::none_of(world.core.CriminalRecord(), [](const RecordEntry& a_entry) { return a_entry.crime == "skyrim:assault"; }));
}
