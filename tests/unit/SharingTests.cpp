// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

TEST_CASE("a share entry makes the incidents it matches known to the with jurisdictions after afterDays, or at once without it", "[sharing]")
{
	World world(LawFile::kRealism);

	SECTION("after afterDays: a murder at day 2, not at day 1.9")
	{
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(1.9);
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK_FALSE(world.Knows(kReach, murder));
		world.Advance(0.1);
		CHECK(world.Knows(kHaafingar, murder));
		CHECK(world.Knows(kReach, murder));
	}
	SECTION("only what it matches: a theft isn't violent")
	{
		const auto theft = world.Necklace();
		world.Advance(2);
		CHECK_FALSE(world.Knows(kHaafingar, theft));
		CHECK_FALSE(world.Knows(kReach, theft));
	}
	SECTION("without afterDays: at once")
	{
		world.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "share": { "allies": { "afterDays": null } } } } })", true);
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.core.Update();
		CHECK(world.Knows(kHaafingar, murder));
		CHECK(world.Knows(kReach, murder));
	}
}

TEST_CASE("a share whose when is false shares nothing", "[sharing]")
{
	World world(LawFile::kRealism);
	world.game.globals[kCivilWarOver] = 1;
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(3);
	CHECK_FALSE(world.Knows(kHaafingar, murder));
	world.game.globals[kCivilWarOver] = 0;
	world.Advance(1.0 / 24);
	CHECK(world.Knows(kHaafingar, murder));
}

TEST_CASE("the receiver judges a shared incident by its own statutes", "[sharing]")
{
	World world(LawFile::kRealism);

	SECTION("Haafingar's code charges murder: its violent part of crime gold is 1 from day 2")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(1.9);
		CHECK(world.core.GetCrimeGold(kHaafingar).violent == 0);
		world.Advance(0.1);
		CHECK(world.core.GetCrimeGold(kHaafingar).violent == 1);
	}
	SECTION("Haafingar's code has no murder statute: not charged, and the violent part stays 0")
	{
		world.Law(R"({ "codes": { "t:no_murder": { "statutes": { "realism:theft": {}, "realism:assault": {}, "realism:heresy": {} } } },
		               "jurisdictions": { "skyrim:haafingar": { "code": "t:no_murder" } } })",
			true);
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);
		REQUIRE(world.Knows(kHaafingar, murder));
		CHECK(world.Charged(kHaafingar) == 0);
		CHECK(world.core.GetCrimeGold(kHaafingar).violent == 0);
	}
}

TEST_CASE("only the jurisdiction an incident was reported to shares it", "[sharing]")
{
	World world(LawFile::kRealism);
	world.Law(R"({ "jurisdictions": { "skyrim:haafingar": { "share": { "onward": { "with": ["skyrim:raven_rock"] } } } } })", true);
	const auto own = world.ReportCrime("skyrim:murder", kHaafingar);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(2);
	world.Advance(1);
	REQUIRE(world.Knows(kRavenRock, own));
	REQUIRE(world.Knows(kHaafingar, murder));
	CHECK_FALSE(world.Knows(kRavenRock, murder));
}

TEST_CASE("an incident the origin forgot before the share's afterDays isn't shared", "[sharing]")
{
	SpecWorld world(R"({ "jurisdictions": { "s:whiterun": {
	    "forget": { "f": { "afterDays": 1 } },
	    "share": { "s": { "with": ["s:rift"], "afterDays": 2 } } } } })");
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	world.Advance(1);
	REQUIRE_FALSE(world.Knows(kWhiterun, assault));
	world.Advance(1);
	CHECK_FALSE(world.Knows(kRift, assault));
}
