// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kVictimWithoutCrimeFaction = 0x999;

	constexpr std::string_view kAwayStatute = R"x({
	  "statutes": { "t:away": { "match": { "crimes": ["test:vandalism"] },
	                            "punishments": { "m": { "punishment": "test:mixed", "params": { "x": "=away()" } } } } },
	  "codes": { "realism:hold": { "statutes": { "t:away": {} } }, "realism:whiterun": { "statutes": { "t:away": {} } } } })x";

	std::string NewJurisdiction(std::string_view a_id, std::string_view a_faction)
	{
		const auto faction = a_faction.empty() ? std::string() : std::format(R"("faction": "{}", )", a_faction);
		return std::format(R"({{ "jurisdictions": {{ "{}": {{ {}"code": "s:code", "presenter": "guards:conversation" }} }} }})", a_id, faction);
	}
}

TEST_CASE("a report goes to the jurisdiction of the faction it names, else of the victim's crime faction; with neither it is dropped", "[jurisdictions]")
{
	SpecWorld world;
	world.game.victimFactions[kVictim] = kWhiterun;

	SECTION("the faction it names")
	{
		const auto id = world.ReportCrime("skyrim:assault", kRift, {}, kVictim);
		CHECK(world.Knows(kRift, id));
		CHECK_FALSE(world.Knows(kWhiterun, id));
	}
	SECTION("else the victim's crime faction, which knows of it from then")
	{
		const auto id = world.core.ReportNow({ .crime = "skyrim:assault", .victim = kVictim });
		CHECK(world.Knows(kWhiterun, id));
		REQUIRE(world.core.StateOf(kWhiterun));
		CHECK(world.core.StateOf(kWhiterun)->known.at(id).since == world.game.now);
	}
	SECTION("neither: dropped")
	{
		world.core.ReportNow({ .crime = "skyrim:assault", .victim = kVictimWithoutCrimeFaction });
		CHECK(world.core.KnownJurisdictions().empty());
		CHECK(world.game.CountEvents(EventType::kIncidentRecorded) == 0);
	}
}

TEST_CASE("the jurisdiction without a faction covers every crime faction without one of its own, and never one with", "[jurisdictions]")
{
	SpecWorld world(R"({ "statutes": { "s:murder": { "match": { "crimes": ["skyrim:murder"] },
	                                                 "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1000 } } } } },
	                     "codes": { "s:wide": { "statutes": { "s:theft": {}, "s:assault": {}, "s:murder": {} } } },
	                     "jurisdictions": { "s:others": { "code": "s:wide" } } })");

	SECTION("every crime faction without its own")
	{
		world.ReportCrime("skyrim:murder", kHaafingar);
		world.ReportCrime("skyrim:murder", kEastmarch);
		CHECK(world.Charged(kHaafingar) == 1);
		CHECK(world.Charged(kEastmarch) == 1);
	}
	SECTION("never a faction with its own")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(world.Known(kWhiterun) == 1);
		CHECK(world.Charged(kWhiterun) == 0);
	}
}

TEST_CASE("the jurisdiction without a faction acts as one jurisdiction per crime faction it covers", "[jurisdictions]")
{
	World world(LawFile::kRealism);
	const auto theft = world.ReportCrime("skyrim:theft", kRift, Theft(1, 300));  // under skyrim:others

	SECTION("knowledge")
	{
		CHECK(world.Knows(kRift, theft));
		CHECK(world.Known(kFalkreath) == 0);
	}
	SECTION("charges")
	{
		CHECK(world.Charged(kRift) == 1);
		CHECK(world.Charged(kFalkreath) == 0);
	}
	SECTION("crime gold")
	{
		CHECK(world.core.GetCrimeGold(kRift).Total() == 1);
		CHECK(world.core.GetCrimeGold(kFalkreath).Total() == 0);
	}
	SECTION("custody")
	{
		world.game.AddGuard(0xA2, kFalkreath).available = false;
		CHECK_FALSE(world.core.SubmitTo(0xA2));
		world.game.AddGuard(0xA1, kRift).available = false;
		REQUIRE(world.core.SubmitTo(0xA1));
		CHECK(world.InCustody(kRift));
		CHECK_FALSE(world.InCustody(kFalkreath));
	}
	SECTION("the log")
	{
		world.Law(R"({ "enforcement": { "t:others": { "arrest": { "order": 10, "who": { "conditions": ["Self IsGuard NONE == 1"] }, "encounter": "guards:arrest" } } },
		               "jurisdictions": { "skyrim:others": { "enforcement": "t:others" } } })",
			true);
		world.game.AddGuard(0xA1, kRift);
		world.core.Update();
		REQUIRE(world.core.GetJurisdiction(world.core.GetRunningEncounter()) == kRift);
		REQUIRE(world.core.ChooseResponse(world.core.GetRunningEncounter(), "guards:resist"));
		REQUIRE(world.core.StateOf(kRift));
		CHECK(world.core.StateOf(kRift)->log.contains("guards:resist"));
		const auto* falkreath = world.core.StateOf(kFalkreath);
		CHECK((falkreath == nullptr || falkreath->log.empty()));
	}
}

TEST_CASE("without territory, the territory is the locations that name the jurisdiction's faction", "[jurisdictions]")
{
	World world(LawFile::kRealism);
	world.Law(kAwayStatute, true);

	SECTION("in Whiterun's locations")
	{
		world.game.present.insert(kWhiterun);
		Vandalism(world, kWhiterun);
		REQUIRE(world.game.territoriesAsked.contains(kWhiterun));
		CHECK(world.game.territoriesAsked.at(kWhiterun).empty());
		CHECK(Mixed(world, kWhiterun) == 0);
	}
	SECTION("elsewhere")
	{
		Vandalism(world, kWhiterun);
		REQUIRE(world.game.territoriesAsked.contains(kWhiterun));
		CHECK(world.game.territoriesAsked.at(kWhiterun).empty());
		CHECK(Mixed(world, kWhiterun) == 1);
	}
}

TEST_CASE("with territory, away() is false in the listed locations and those inside them, and true elsewhere", "[jurisdictions]")
{
	World world(LawFile::kRealism);
	world.Law(kAwayStatute, true);

	SECTION("in DLC2SolstheimLocation, or a location inside it")
	{
		world.game.present.insert(kRavenRock);
		Vandalism(world, kRavenRock);
		CHECK(world.game.territoriesAsked[kRavenRock] == std::vector<FormID>{ kSolstheim });
		CHECK(Mixed(world, kRavenRock) == 0);
	}
	SECTION("elsewhere, or in open wilderness")
	{
		Vandalism(world, kRavenRock);
		CHECK(world.game.territoriesAsked[kRavenRock] == std::vector<FormID>{ kSolstheim });
		CHECK(Mixed(world, kRavenRock) == 1);
	}
}

TEST_CASE("two jurisdictions with the same faction, or two without one, are refused", "[jurisdictions]")
{
	SpecWorld world;

	SECTION("the same faction")
	{
		REQUIRE(world.Try(NewJurisdiction("s:haafingar", "CrimeFactionHaafingar")).empty());
		CHECK_FALSE(world.Try(NewJurisdiction("s:second", "0x29DB0~Skyrim.esm")).empty());   // Haafingar again
		CHECK_FALSE(world.Try(NewJurisdiction("s:third", "CrimeFactionWhiterun")).empty());  // s:whiterun's, by its editor ID
	}
	SECTION("two without a faction")
	{
		CHECK_FALSE(world.Try(NewJurisdiction("s:second", "")).empty());
	}
}
