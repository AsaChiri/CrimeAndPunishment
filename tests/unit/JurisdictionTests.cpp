// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kVictimWithoutCrimeFaction = 0x999;

	constexpr std::string_view kAwayStatute = R"x({ "jurisdictions": {
	  "skyrim:whiterun": { "statutes": { "t:away": { "match": { "crimes": ["test:vandalism"] },
	                                                 "punishments": { "m": { "punishment": "test:mixed", "params": { "x": "=away()" } } } } } },
	  "skyrim:raven_rock": { "statutes": { "t:away": { "match": { "crimes": ["test:vandalism"] },
	                                                   "punishments": { "m": { "punishment": "test:mixed", "params": { "x": "=away()" } } } } } } } })x";

	std::string NewJurisdiction(std::string_view a_id, std::string_view a_faction)
	{
		const auto faction = a_faction.empty() ? std::string() : std::format(R"("faction": "{}", )", a_faction);
		return std::format(R"({{ "jurisdictions": {{ "{}": {{ {}"presenter": "guards:conversation" }} }} }})", a_id, faction);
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

TEST_CASE("a report to a crime faction that the law gives no jurisdiction is dropped: Report gives 0, and nothing is recorded", "[jurisdictions]")
{
	SECTION("a faction the law doesn't name")
	{
		SpecWorld world;
		CHECK(world.core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kWinterhold }) == 0);
		CHECK(world.ReportCrime("skyrim:assault", kWinterhold) == 0);
		world.core.Update();
		CHECK(world.core.KnownJurisdictions().empty());
		CHECK(world.game.CountEvents(EventType::kIncidentRecorded) == 0);
		CHECK(world.core.GetCrimeGold(kWinterhold).Total() == 0);
	}
	SECTION("the empty law")
	{
		World world(LawFile::kNone);
		CHECK(world.Necklace() == 0);
		CHECK(world.core.KnownJurisdictions().empty());
	}
	SECTION("a report waiting to be recorded when the law loses the jurisdiction")
	{
		SpecWorld world;
		REQUIRE(world.core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kRift }) != 0);
		REQUIRE(world.core.SetLaw("/jurisdictions/s:rift", "null").empty());
		world.core.Update();
		CHECK(world.core.KnownJurisdictions().empty());
		CHECK(world.core.GetCrimeGold(kRift).Total() == 0);
	}
}

TEST_CASE("when the law loses a jurisdiction, what it knew, its punishments due and its log go, and what runs for it ends; what it shared stays known where it was shared", "[jurisdictions]")
{
	SECTION("what it knew and its punishments due, then nothing when it has a jurisdiction again")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 25);
		world.Steal(kWhiterun, 10);
		REQUIRE(world.core.SetLaw("/jurisdictions/s:whiterun", "null").empty());
		CHECK(world.core.StateOf(kWhiterun) == nullptr);
		CHECK(world.core.GetCrimeGold(kWhiterun).Total() == 0);
		REQUIRE(world.Try(NewJurisdiction("s:whiterun", "CrimeFactionWhiterun")).empty());
		CHECK(world.core.StateOf(kWhiterun) == nullptr);
	}
	SECTION("its log")
	{
		SpecWorld world;
		Arrest(world);
		REQUIRE(world.core.ChooseResponse("guards:arrest", "guards:resist"));
		REQUIRE(world.core.SetLaw("/jurisdictions/s:whiterun", "null").empty());
		CHECK(world.core.StateOf(kWhiterun) == nullptr);
	}
	SECTION("the encounter running for it")
	{
		SpecWorld world;
		Arrest(world);
		REQUIRE(world.core.SetLaw("/jurisdictions/s:whiterun", "null").empty());
		CHECK(world.core.GetRunningEncounter().empty());
		CHECK(world.game.CountEvents(EventType::kEncounterEnded) == 1);
	}
	SECTION("the custody")
	{
		SpecWorld world;
		world.game.AddGuard(kGuard, kWhiterun).available = false;
		world.Steal(kWhiterun, 10);
		REQUIRE(world.core.SubmitTo(kGuard));
		REQUIRE(world.InCustody(kWhiterun));
		REQUIRE(world.core.SetLaw("/jurisdictions/s:whiterun", "null").empty());
		CHECK(world.core.GetCustody().empty());
	}
	SECTION("the punishment carried out, as when its punishments due are cleared")
	{
		SpecWorld world;
		world.game.AddGuard(kGuard, kWhiterun).available = false;
		world.Steal(kWhiterun, 10);
		REQUIRE(world.core.SubmitTo(kGuard));
		REQUIRE(world.core.AcceptSentence(world.core.GetSentence()));
		REQUIRE(world.core.CurrentPunishment() == "skyrim:confiscation");
		REQUIRE(world.core.SetLaw("/jurisdictions/s:whiterun", "null").empty());
		CHECK(world.core.CurrentPunishment().empty());
		CHECK(world.game.CallsOf("punishment ended").size() == 1);
		CHECK_FALSE(world.core.GetStage());
	}
	SECTION("an incident it shared")
	{
		SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift"] } } } } })");
		const auto theft = world.Steal(kWhiterun, 10);
		REQUIRE(world.Knows(kRift, theft));
		REQUIRE(world.core.SetLaw("/jurisdictions/s:whiterun", "null").empty());
		CHECK(world.Knows(kRift, theft));
		CHECK(world.core.GetCrimeGold(kRift).Total() > 0);
	}
}

TEST_CASE("a change that leaves a crime faction its jurisdiction keeps what it knows, charged by its rules from then, also when the jurisdiction is renamed", "[jurisdictions]")
{
	World world(LawFile::kRealism);
	const auto theft = world.ReportCrime("skyrim:theft", kFalkreath, Theft(1, 300));
	REQUIRE(world.Fine(kFalkreath) == 150);

	SECTION("its statutes changed")
	{
		world.Law(R"({ "jurisdictions": { "skyrim:falkreath": { "statutes": { "realism:theft": null,
		               "t:theft": { "match": { "crimes": ["skyrim:theft"] }, "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } } } } })",
			true);
	}
	SECTION("renamed in the same change, with other statutes")
	{
		world.Law(R"({ "jurisdictions": { "skyrim:falkreath": null,
		               "t:falkreath": { "faction": "CrimeFactionFalkreath", "presenter": "guards:conversation", "statutes": {
		                 "t:theft": { "match": { "crimes": ["skyrim:theft"] }, "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } } } } })",
			true);
	}
	CHECK(world.Knows(kFalkreath, theft));
	CHECK(world.Fine(kFalkreath) == 1);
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

TEST_CASE("a jurisdiction without a faction, or two with the same faction, are refused", "[jurisdictions]")
{
	SpecWorld world;

	SECTION("the same faction")
	{
		REQUIRE(world.Try(NewJurisdiction("s:winterhold", "CrimeFactionWinterhold")).empty());
		CHECK_FALSE(world.Try(NewJurisdiction("s:second", "0x2816F~Skyrim.esm")).empty());   // Winterhold again
		CHECK_FALSE(world.Try(NewJurisdiction("s:third", "CrimeFactionWhiterun")).empty());  // s:whiterun's, by its editor ID
	}
	SECTION("without a faction")
	{
		CHECK_FALSE(world.Try(NewJurisdiction("s:second", "")).empty());
	}
}
