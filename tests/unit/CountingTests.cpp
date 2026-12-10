// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::string AssaultFinePatch(std::string_view a_expression)
	{
		return std::format(R"x({{ "statutes": {{ "s:assault": {{ "punishments": {{ "fine": {{ "params": {{ "gold": "{}" }} }} }} }} }} }})x", a_expression);
	}

	double AssaultFineOf(const World& a_world, FormID a_jurisdiction = kWhiterun)
	{
		return FirstChargeParam(a_world, a_jurisdiction, "skyrim:assault", "skyrim:fine", "gold");
	}
}

TEST_CASE("incidents(name) counts the open incidents the jurisdiction knows of a crime, tag or statute", "[counting]")
{
	auto counted = [](std::string_view a_expression) {
		SpecWorld world(AssaultFinePatch(a_expression));
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kRift, 1);
		world.ReportCrime("skyrim:assault", kWhiterun);
		return AssaultFineOf(world);
	};

	SECTION("a crime")
	{
		CHECK(counted("=incidents('skyrim:theft')") == 3);
	}
	SECTION("a tag")
	{
		CHECK(counted("=incidents('property')") == 3);
	}
	SECTION("all")
	{
		CHECK(counted("=incidents('')") == 4);
	}
}

TEST_CASE("incidents() of a statute counts what its match matches, as the jurisdiction's code changes it, whatever its when", "[counting]")
{
	SpecWorld world(R"x({ "statutes": { "s:assault": { "punishments": { "fine": { "params": { "gold": "=incidents('s:theft')" } } } } },
	  "codes": { "s:pick": { "statutes": { "s:theft": { "match": { "crimes": ["skyrim:pickpocket"] } }, "s:assault": {} } },
	             "s:none": { "statutes": { "s:assault": {} } },
	             "s:off":  { "statutes": { "s:theft": { "when": "=false" }, "s:assault": {} } } },
	  "jurisdictions": { "s:rift": { "code": "s:pick" }, "s:haafingar": { "code": "s:none" },
	                     "s:reach": { "faction": "CrimeFactionReach", "code": "s:off", "presenter": "guards:conversation" } } })x");
	for (const FormID jurisdiction : { kRift, kHaafingar, kReach }) {
		world.Steal(jurisdiction, 1);
		world.Steal(jurisdiction, 1);
		world.ReportCrime("skyrim:pickpocket", jurisdiction);
		world.ReportCrime("skyrim:assault", jurisdiction);
	}

	SECTION("a code that matches pickpockets with s:theft counts them")
	{
		CHECK(AssaultFineOf(world, kRift) == 1);
	}
	SECTION("a statute not in the code counts 0")
	{
		CHECK(AssaultFineOf(world, kHaafingar) == 0);
	}
	SECTION("turned off, it still counts what it matches")
	{
		CHECK(AssaultFineOf(world, kReach) == 2);
	}
}

TEST_CASE("incidents() is every open incident the jurisdiction knows at the moment, in a statute and in a share alike", "[counting]")
{
	SECTION("each of three break-ins' charges sees 3")
	{
		SpecWorld world(R"x({ "statutes": { "s:burglary": { "match": { "crimes": ["burglary:lockpick"] },
		    "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": "=incidents('burglary:lockpick')" } } } } },
		  "codes": { "s:code": { "statutes": { "s:burglary": {} } } } })x");
		world.ReportCrime("burglary:lockpick", kWhiterun);
		world.ReportCrime("burglary:lockpick", kWhiterun);
		world.ReportCrime("burglary:lockpick", kWhiterun);
		std::vector<double> seen;
		for (const auto& charge : world.core.Charges(kWhiterun)) {
			seen.push_back(charge.items.at(0).params.Number("gold"));
		}
		CHECK(seen == std::vector<double>{ 3, 3, 3 });
	}
	SECTION("a share shares both assaults once the second is reported")
	{
		SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "share": {
		    "a": { "match": { "tags": ["violent"] }, "with": ["s:rift"], "when": "=incidents('skyrim:assault') >= 2" } } } } })x");
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Update();
		CHECK(world.Known(kRift) == 0);
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Update();
		CHECK(world.Known(kRift) == 2);
	}
}

TEST_CASE("forgetting is worked out from what the jurisdictions knew before the pass", "[counting]")
{
	// Forgotten one at a time, the second and third would see fewer than three.
	SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "forget": {
	    "petty": { "match": { "tags": ["property"] }, "afterDays": 1, "while": "=incidents('property') >= 3" } } } } })x");
	world.Steal(kWhiterun, 10);
	world.Steal(kWhiterun, 10);
	world.Steal(kWhiterun, 10);
	REQUIRE(world.Known(kWhiterun) == 3);
	world.Advance(1);
	CHECK(world.Known(kWhiterun) == 0);
}

TEST_CASE("days counts back from the present, and one exactly days old counts", "[counting]")
{
	SECTION("incidents() in a statute: the charge's value changes as its incidents age")
	{
		SpecWorld world(AssaultFinePatch("=incidents('skyrim:theft', 1)"));
		world.game.now = 10;
		world.Steal(kWhiterun, 1);
		world.game.now = 10.5;
		world.Steal(kWhiterun, 1);
		world.game.now = 11;
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 2);
		world.Advance(0.1);
		CHECK(AssaultFineOf(world) == 1);
	}
	SECTION("incidents() in a rule")
	{
		SpecWorld world(R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=incidents('skyrim:theft', 1) >= 2" } } } })x");
		world.game.now = 10;
		world.Steal(kWhiterun, 1);
		world.game.now = 10.5;
		world.Steal(kWhiterun, 1);
		world.game.now = 11;
		world.core.Update();
		CHECK(world.Applies("arrest"));
		world.Advance(0.1);
		CHECK_FALSE(world.Applies("arrest"));
	}
	SECTION("record.charges() and record.charges_here(), from the sentence")
	{
		SpecWorld world(AssaultFinePatch("=record.charges('s:theft', 1) + record.charges_here('s:theft', 1) * 10"));
		world.game.now = 5;
		world.Steal(kWhiterun, 1);
		world.game.now = 10;
		world.Settle(kWhiterun);
		world.game.now = 11;
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 11);
		world.Advance(0.1);
		CHECK(AssaultFineOf(world) == 0);
	}
}

TEST_CASE("incidents(name, days, 'known') counts by the day the jurisdiction learned of an incident", "[counting]")
{
	// realism.json: Whiterun shares murders with Haafingar after 2 days.
	auto counted = [](std::string_view a_expression) {
		World world(LawFile::kRealism);
		world.Law(std::format(R"x({{ "codes": {{ "realism:hold": {{ "statutes": {{ "realism:murder": {{
		    "punishments": {{ "cell": {{ "params": {{ "days": "{}" }} }} }} }} }} }} }} }})x",
					  a_expression),
			true);
		world.game.now = 1;
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);
		world.game.now = 32;
		world.core.Update();
		REQUIRE(world.Charged(kHaafingar, "realism:murder") == 1);
		return world.Total(kHaafingar, "skyrim:jail", "days");
	};

	SECTION("with 'known'")
	{
		CHECK(counted("=incidents('skyrim:murder', 30, 'known')") == 1);
	}
	SECTION("by the report")
	{
		CHECK(counted("=incidents('skyrim:murder', 30)") == 0);
	}
	SECTION("another value of from is refused")
	{
		SpecWorld world;
		CHECK_FALSE(world.Try(AssaultFinePatch("=incidents('skyrim:murder', 30, 'shared')")).empty());
	}
}

TEST_CASE("record.charges(name, days) counts sentenced charges in the whole record, sentenced within days", "[counting]")
{
	SECTION("a theft sentenced in the Rift counts in Whiterun")
	{
		SpecWorld world(AssaultFinePatch("=record.charges('skyrim:theft')"));
		world.Steal(kRift, 1);
		world.Settle(kRift);
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 1);
	}
	SECTION("within 30 days of the sentence")
	{
		SpecWorld world(AssaultFinePatch("=record.charges('skyrim:theft', 30)"));
		world.game.now = 1;
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.game.now = 14;
		world.Steal(kRift, 1);
		world.Settle(kRift);
		world.game.now = 40;
		world.Settle(kWhiterun);
		world.game.now = 45;
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 3);
	}
	SECTION("an entry's tags come from its crime's definition")
	{
		SpecWorld world(AssaultFinePatch("=record.charges('violent')"));
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.Settle(kWhiterun);
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 1);
	}
}

TEST_CASE("record.charges_here(name, days) counts only what this jurisdiction sentenced", "[counting]")
{
	SpecWorld world(AssaultFinePatch("=record.charges_here('skyrim:theft', 30)"));
	world.Steal(kRift, 1);
	world.Settle(kRift);
	world.ReportCrime("skyrim:assault", kWhiterun);
	world.ReportCrime("skyrim:assault", kRift);
	CHECK(AssaultFineOf(world, kWhiterun) == 0);
	CHECK(AssaultFineOf(world, kRift) == 1);
}

TEST_CASE("with 'report', record.charges() and record.charges_here() count by the report", "[counting]")
{
	auto counted = [](std::string_view a_expression) {
		SpecWorld world(AssaultFinePatch(a_expression));
		world.game.now = 1;
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.game.now = 40;
		world.Settle(kWhiterun);
		world.game.now = 45;
		world.ReportCrime("skyrim:assault", kWhiterun);
		return AssaultFineOf(world);
	};

	SECTION("record.charges")
	{
		CHECK(counted("=record.charges('skyrim:theft', 30, 'report')") == 0);
	}
	SECTION("record.charges_here")
	{
		CHECK(counted("=record.charges_here('skyrim:theft', 30, 'report')") == 0);
		CHECK(counted("=record.charges_here('skyrim:theft', 30, 'sentence')") == 3);
	}
}
