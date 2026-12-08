// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::vector<Id> RulesIn(const World& a_world, FormID a_jurisdiction)
	{
		std::vector<Id> rules;
		for (const auto& [faction, rule] : a_world.core.ApplyingRules()) {
			if (faction == a_jurisdiction) {
				rules.push_back(rule->id);
			}
		}
		return rules;
	}
}

TEST_CASE("recording an incident sends CnP_IncidentRecorded once, by its jurisdiction; learning of it by sharing sends none", "[reports]")
{
	SECTION("recorded")
	{
		SpecWorld world;
		const auto id = world.ReportCrime("skyrim:assault", kRift);
		REQUIRE(world.game.CountEvents(EventType::kIncidentRecorded) == 1);
		const auto* event = world.game.LastEvent(EventType::kIncidentRecorded);
		CHECK(event->jurisdiction == kRift);
		CHECK(event->text == "skyrim:assault");
		CHECK(event->number == id);
	}
	SECTION("shared")
	{
		World world(LawFile::kRealism);
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);
		REQUIRE(world.Knows(kHaafingar, murder));
		CHECK(world.game.CountEvents(EventType::kIncidentRecorded) == 1);
	}
}

TEST_CASE("only the fields the crime declares are kept, in their declared types", "[reports]")
{
	SpecWorld world;

	SECTION("an undeclared field is dropped")
	{
		auto fields = Theft(1, 300);
		fields.Set("undeclared", 1.0);
		const auto* incident = world.core.FindIncident(world.ReportCrime("skyrim:theft", kWhiterun, fields));
		REQUIRE(incident);
		CHECK_FALSE(incident->fields.Has("undeclared"));
	}
	SECTION("an int field: count 2.7 is 2")
	{
		const auto* incident = world.core.FindIncident(world.ReportCrime("skyrim:theft", kWhiterun, Theft(2.7, 300)));
		REQUIRE(incident);
		CHECK(incident->fields.Number("count") == 2);
	}
	SECTION("a bool field is 0 or 1")
	{
		Params on;
		on.Set("public", 5.0);
		Params off;
		off.Set("public", 0.0);
		const auto* first = world.core.FindIncident(world.ReportCrime("test:vandalism", kWhiterun, on));
		const auto* second = world.core.FindIncident(world.ReportCrime("test:vandalism", kWhiterun, off));
		REQUIRE(first);
		REQUIRE(second);
		CHECK(first->fields.Number("public") == 1);
		CHECK(second->fields.Number("public") == 0);
	}
}

TEST_CASE("a report from any thread gets an ID at once, and is recorded later on the main thread under that ID", "[reports]")
{
	SpecWorld world;
	std::uint32_t assault = 0;
	std::uint32_t theft = 0;
	std::thread([&] {
		assault = world.core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kWhiterun });
		theft = world.core.QueueReport({ .crime = "skyrim:theft", .jurisdiction = kWhiterun, .fields = Theft(1, 10) });
	}).join();
	REQUIRE(assault != 0);
	REQUIRE(theft != 0);
	CHECK(world.Known(kWhiterun) == 0);
	world.core.Flush();
	CHECK(world.core.GetIncidents(kWhiterun, "skyrim:assault") == std::vector<std::uint32_t>{ assault });
	CHECK(world.core.GetIncidents(kWhiterun, "skyrim:theft") == std::vector<std::uint32_t>{ theft });
}

TEST_CASE("incident.days is the game days since the incident was reported", "[reports]")
{
	SpecWorld world(MixedStatute("=incident.days"));
	Vandalism(world, kWhiterun);
	world.Advance(1.5);
	CHECK(Mixed(world, kWhiterun) == 1.5);
}

TEST_CASE("days_known counts from when the jurisdiction learned of the incident, days from the report; today() is the current day", "[reports]")
{
	SECTION("incident.days_known: from the report where it was reported, from the share elsewhere")
	{
		SpecWorld world(MixedStatute("=incident.days_known"));
		world.Law(R"({ "jurisdictions": { "s:whiterun": { "share": {
		    "s": { "match": { "crimes": ["test:vandalism"] }, "with": ["s:rift"], "afterDays": 2 } } } } })",
			true);
		Vandalism(world, kWhiterun);
		world.Advance(2);
		world.Advance(0.5);
		CHECK(Mixed(world, kWhiterun) == 2.5);
		CHECK(Mixed(world, kRift) == 0.5);
	}
	SECTION("charge.days_known in a rule, for a day after the share; charge.days from the report")
	{
		SpecWorld world(R"({
		  "jurisdictions": { "s:whiterun": { "share": { "s": { "match": { "crimes": ["skyrim:assault"] }, "with": ["s:rift"], "afterDays": 2 } } } },
		  "enforcement": { "s:rift_rules": {
		    "arrest": null,
		    "known":    { "order": 10, "when": "=charge.days_known < 1", "who": { "faction": "0x2816B~Skyrim.esm", "conditions": ["Self IsGuard NONE == 1"] }, "encounter": "guards:arrest" },
		    "reported": { "order": 20, "when": "=charge.days < 1", "who": { "faction": "0x2816B~Skyrim.esm", "conditions": ["Self IsGuard NONE == 1"] }, "encounter": "guards:arrest" } } } })");
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.Advance(2);
		CHECK(RulesIn(world, kRift) == std::vector<Id>{ "known" });
		world.Advance(0.9);
		CHECK(RulesIn(world, kRift) == std::vector<Id>{ "known" });
		world.Advance(0.2);
		CHECK(RulesIn(world, kRift).empty());
	}
	SECTION("today()")
	{
		SpecWorld world(MixedStatute("=today()"));
		world.Advance(1.5);
		Vandalism(world, kWhiterun);
		CHECK(Mixed(world, kWhiterun) == world.game.now);
	}
}

TEST_CASE("what each crime faction knows is kept whatever the law says", "[reports]")
{
	SECTION("a faction without a jurisdiction: kept, and charged with its days once it has one")
	{
		World world(LawFile::kNone);
		const auto id = world.ReportCrime("skyrim:theft", kRift, Theft(1, 300));
		REQUIRE(world.core.StateOf(kRift));
		CHECK(world.core.StateOf(kRift)->known.contains(id));
		world.Advance(1);
		world.Law(kSpecLaw);
		CHECK(world.Charged(kRift) == 1);
		REQUIRE(world.core.Charges(kRift).size() == 1);
		CHECK(world.core.Charges(kRift).front().day == 10);
		CHECK(world.core.Charges(kRift).front().learned == 10);
	}
	SECTION("Falkreath given its own jurisdiction, and then without it again")
	{
		World world(LawFile::kRealism);
		const auto id = world.ReportCrime("skyrim:theft", kFalkreath, Theft(1, 300));
		REQUIRE(world.Fine(kFalkreath) == 150);  // skyrim:others
		world.Law(R"({ "codes": { "t:lenient": { "statutes": { "realism:theft": { "punishments": { "fine": { "params": { "gold": 1 } } } } } } },
		               "jurisdictions": { "t:falkreath": { "faction": "CrimeFactionFalkreath", "code": "t:lenient", "presenter": "guards:conversation" } } })",
			true);
		CHECK(world.Knows(kFalkreath, id));
		CHECK(world.Fine(kFalkreath) == 1);
		world.Law(R"({ "jurisdictions": { "t:falkreath": null } })", true);
		CHECK(world.Knows(kFalkreath, id));
		CHECK(world.Fine(kFalkreath) == 150);  // skyrim:others
	}
}

TEST_CASE("a report of a crime that isn't installed gets no ID, and nothing is recorded", "[reports]")
{
	World world(LawFile::kNone, Installed{ .examples = false });
	CHECK(world.core.ReportNow({ .crime = "talos:worship", .jurisdiction = kWhiterun }) == 0);
	CHECK(world.core.QueueReport({ .crime = "talos:worship", .jurisdiction = kWhiterun }) == 0);
	world.core.Flush();
	CHECK(world.core.KnownJurisdictions().empty());
	CHECK(world.game.CountEvents(EventType::kIncidentRecorded) == 0);
}
