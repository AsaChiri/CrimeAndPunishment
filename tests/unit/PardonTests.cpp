// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::vector<std::uint32_t> OpenIncidents(const World& a_world, FormID a_jurisdiction)
	{
		return Sorted(a_world.core.GetIncidents(a_jurisdiction));
	}

	double DueFineGold(const World& a_world, FormID a_jurisdiction)
	{
		double gold = 0.0;
		if (const auto* state = a_world.core.StateOf(a_jurisdiction)) {
			for (const auto& due : state->due) {
				if (due.part.punishment == "skyrim:fine" && due.part.original) {
					gold += due.part.original->Number("gold");
				}
			}
		}
		return gold;
	}
}

TEST_CASE("Pardon(j, \"\") closes every incident j knows of without a sentence", "[pardons]")
{
	SpecWorld world;
	world.Steal(kWhiterun, 10);
	world.ReportCrime("skyrim:assault", kWhiterun);
	world.ReportCrime("skyrim:murder", kWhiterun);
	REQUIRE(world.Charged(kWhiterun, "skyrim:murder") == 0);
	world.core.Pardon(kWhiterun, "");
	CHECK(world.core.GetIncidents(kWhiterun).empty());
	CHECK(world.core.CriminalRecord().empty());
}

TEST_CASE("Pardon(j, name) closes only the incidents of that crime, tag or statute", "[pardons]")
{
	SECTION("a crime")
	{
		SpecWorld world;
		world.Steal(kWhiterun, 10);
		const auto pickpocket = world.ReportCrime("skyrim:pickpocket", kWhiterun);
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Pardon(kWhiterun, "skyrim:theft");
		CHECK(OpenIncidents(world, kWhiterun) == Sorted({ pickpocket, assault }));
	}
	SECTION("a tag")
	{
		SpecWorld world;
		const auto theft = world.Steal(kWhiterun, 10);
		const auto pickpocket = world.ReportCrime("skyrim:pickpocket", kWhiterun);
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Pardon(kWhiterun, "violent");
		CHECK(OpenIncidents(world, kWhiterun) == Sorted({ theft, pickpocket }));
	}
	SECTION("a statute, whether or not its when holds")
	{
		World world(LawFile::kRealism);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 0));
		REQUIRE(world.Charged(kWhiterun, "realism:theft") == 0);
		world.Necklace();
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Pardon(kWhiterun, "realism:theft");
		CHECK(OpenIncidents(world, kWhiterun) == std::vector<std::uint32_t>{ assault });
	}
	SECTION("a statute, as j's code changes it")
	{
		World world(LawFile::kRealism);
		world.Law(R"({ "codes": { "realism:whiterun": { "statutes": { "realism:theft": { "match": { "crimes": ["skyrim:pickpocket"] } } } } } })", true);
		const auto theft = world.Necklace();
		world.ReportCrime("skyrim:pickpocket", kWhiterun);
		world.core.Pardon(kWhiterun, "realism:theft");
		CHECK(OpenIncidents(world, kWhiterun) == std::vector<std::uint32_t>{ theft });
	}
}

TEST_CASE("a pardon by the jurisdiction an incident was reported to closes it everywhere; one it was shared with, only there", "[pardons]")
{
	World world(LawFile::kRealism);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(2);
	REQUIRE(world.Knows(kHaafingar, murder));
	REQUIRE(world.Knows(kReach, murder));

	SECTION("by the jurisdiction it was reported to")
	{
		world.core.Pardon(kWhiterun, "");
		CHECK_FALSE(world.Knows(kWhiterun, murder));
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK_FALSE(world.Knows(kReach, murder));
	}
	SECTION("by one it was shared with")
	{
		world.core.Pardon(kHaafingar, "");
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK(world.Knows(kWhiterun, murder));
		CHECK(world.Knows(kReach, murder));
	}
}

TEST_CASE("PardonIncident(id) closes that one open incident in every jurisdiction that knows of it", "[pardons]")
{
	SECTION("closed everywhere; the others stay open")
	{
		World world(LawFile::kRealism);
		const auto theft = world.Necklace();
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		const auto other = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);
		REQUIRE(world.Knows(kReach, murder));
		world.core.PardonIncident(murder);
		world.core.Flush();
		CHECK_FALSE(world.Knows(kWhiterun, murder));
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK_FALSE(world.Knows(kReach, murder));
		CHECK(world.Knows(kWhiterun, theft));
		CHECK(world.Knows(kWhiterun, other));
		CHECK(world.Knows(kReach, other));
	}
	SECTION("nothing for an incident already sentenced")
	{
		SpecWorld world;
		const auto sentenced = world.Steal(kWhiterun, 10);
		world.Settle(kWhiterun);
		const auto open = world.Steal(kWhiterun, 20);
		world.core.PardonIncident(sentenced);
		world.core.Flush();
		CHECK(world.core.CriminalRecord().size() == 1);
		CHECK(OpenIncidents(world, kWhiterun) == std::vector<std::uint32_t>{ open });
	}
	SECTION("nothing for an incident already pardoned")
	{
		SpecWorld world;
		const auto pardoned = world.Steal(kWhiterun, 10);
		world.core.PardonIncident(pardoned);
		world.core.Flush();
		const auto open = world.Steal(kWhiterun, 20);
		world.core.PardonIncident(pardoned);
		world.core.Flush();
		CHECK(OpenIncidents(world, kWhiterun) == std::vector<std::uint32_t>{ open });
	}
	SECTION("nothing for an ID that doesn't exist")
	{
		SpecWorld world;
		const auto open = world.Steal(kWhiterun, 10);
		world.core.PardonIncident(open + 1000);
		world.core.Flush();
		CHECK(OpenIncidents(world, kWhiterun) == std::vector<std::uint32_t>{ open });
	}
	SECTION("punishments due stay as they are")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 25);
		const auto theft = world.Steal(kWhiterun, 100);
		world.core.PardonIncident(theft);
		world.core.Flush();
		REQUIRE_FALSE(world.Knows(kWhiterun, theft));
		CHECK(DueFineGold(world, kWhiterun) == 25);
	}
	SECTION("with nothing left to sentence, the encounter is cancelled")
	{
		SpecWorld world;
		world.game.AddGuard(kGuard, kWhiterun);
		const auto theft = world.Steal(kWhiterun, 10);
		REQUIRE(world.Running());
		world.core.PardonIncident(theft);
		world.core.Flush();
		CHECK_FALSE(world.Running());
		REQUIRE(world.game.LastEvent(EventType::kEncounterEnded));
		CHECK(world.game.LastEvent(EventType::kEncounterEnded)->number == 0);
	}
	SECTION("with nothing left to sentence, custody ends")
	{
		SpecWorld world;
		const auto theft = world.Steal(kWhiterun, 10);
		REQUIRE(world.Custody(kWhiterun));
		world.core.PardonIncident(theft);
		world.core.Flush();
		CHECK(world.core.GetCustody().empty());
	}
}

TEST_CASE("PardonIncident can be called from any thread and never overtakes the report of its incident", "[pardons]")
{
	SpecWorld world;
	std::uint32_t id = 0;
	std::thread([&] {
		id = world.core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kWhiterun });
		world.core.PardonIncident(id);
	}).join();
	REQUIRE(id != 0);
	world.core.Flush();
	REQUIRE(world.game.CountEvents(EventType::kIncidentRecorded) == 1);
	CHECK_FALSE(world.Knows(kWhiterun, id));
	CHECK(world.Charged(kWhiterun) == 0);
}

TEST_CASE("pardons and forgetting leave punishments due", "[pardons]")
{
	SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 1 } } } } })");
	world.DueFine(kWhiterun, 25);
	world.Steal(kWhiterun, 100);

	SECTION("Pardon(j, \"\")")
	{
		world.core.Pardon(kWhiterun, "");
	}
	SECTION("forgetting")
	{
		world.Advance(1);
	}
	REQUIRE(world.Known(kWhiterun) == 0);
	CHECK(DueFineGold(world, kWhiterun) == 25);
}

TEST_CASE("ClearPunishmentsDue removes punishments due, all of them or one punishment's; incidents stay", "[pardons]")
{
	SpecWorld world;
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	world.core.PunishmentDone("skyrim:fine", false);
	REQUIRE(PunishmentsDue(world, kWhiterun) == std::vector<Id>{ "skyrim:fine", "skyrim:jail" });
	const auto theft = world.Steal(kWhiterun, 10);

	SECTION("one punishment's")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:jail");
		CHECK(PunishmentsDue(world, kWhiterun) == std::vector<Id>{ "skyrim:fine" });
	}
	SECTION("all")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "");
		CHECK(PunishmentsDue(world, kWhiterun).empty());
	}
	CHECK(world.Knows(kWhiterun, theft));
}
