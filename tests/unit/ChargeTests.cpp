// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	const ChargeItem* ItemOf(const World& a_world, FormID a_jurisdiction, std::uint32_t a_incident, std::string_view a_punishment)
	{
		for (const auto& charge : a_world.core.Charges(a_jurisdiction)) {
			if (charge.incident != a_incident) {
				continue;
			}
			for (const auto& item : charge.items) {
				if (item.punishment == a_punishment) {
					return &item;
				}
			}
		}
		return nullptr;
	}
}

TEST_CASE("a statute's match: crimes, tags, each field narrowing, and without it every incident", "[charges]")
{
	SpecWorld world(R"({ "statutes": {
	    "s:property": { "match": { "tags": ["property"] }, "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } },
	    "s:both": { "match": { "crimes": ["skyrim:theft", "skyrim:assault"], "tags": ["violent"] }, "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } },
	    "s:all": { "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } },
	  "codes": { "s:code": { "statutes": { "s:property": {}, "s:both": {}, "s:all": {} } } } })");
	const auto theft = world.Steal(kWhiterun, 10);
	const auto pickpocket = world.ReportCrime("skyrim:pickpocket", kWhiterun);
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	auto charged = [&](std::string_view a_statute) { return Sorted(world.core.GetCharges(kWhiterun, a_statute)); };

	SECTION("crimes")
	{
		CHECK(charged("s:theft") == std::vector<std::uint32_t>{ theft });
	}
	SECTION("tags: property matches theft and pickpocketing")
	{
		CHECK(charged("s:property") == Sorted({ theft, pickpocket }));
	}
	SECTION("each field narrows: theft or assault, and violent")
	{
		CHECK(charged("s:both") == std::vector<std::uint32_t>{ assault });
	}
	SECTION("without match: every incident")
	{
		CHECK(charged("s:all") == Sorted({ theft, pickpocket, assault, murder }));
	}
}

TEST_CASE("each entry of a statute's punishments imposes its punishment with its params, unless its when is false", "[charges]")
{
	World world(LawFile::kRealism);
	auto sentenceThefts = [&](int a_thefts) {
		for (int i = 0; i < a_thefts; ++i) {
			world.Necklace();
		}
		world.Settle(kWhiterun);
	};

	SECTION("each entry: fine and goods")
	{
		const auto id = world.Necklace();
		const auto* fine = ItemOf(world, kWhiterun, id, "skyrim:fine");
		REQUIRE(fine);
		CHECK(fine->name == "fine");
		CHECK(fine->params.Number("gold") == 150);
		const auto* goods = ItemOf(world, kWhiterun, id, "skyrim:confiscation");
		REQUIRE(goods);
		CHECK(goods->name == "goods");
	}
	SECTION("cell: not with 2 thefts sentenced within 30 days")
	{
		sentenceThefts(2);
		const auto id = world.Necklace();
		REQUIRE(ItemOf(world, kWhiterun, id, "skyrim:fine"));
		CHECK(ItemOf(world, kWhiterun, id, "skyrim:jail") == nullptr);
	}
	SECTION("cell: jail of 2 days with 3")
	{
		sentenceThefts(3);
		const auto id = world.Necklace();
		const auto* cell = ItemOf(world, kWhiterun, id, "skyrim:jail");
		REQUIRE(cell);
		CHECK(cell->params.Number("days") == 2);
	}
}

TEST_CASE("params are worked out per charge, from literals and from incident, offender, victim, jurisdiction and record", "[charges]")
{
	SpecWorld world(R"x({ "statutes": { "s:mixed": { "match": { "crimes": ["test:vandalism"] },
	    "punishments": { "m": { "punishment": "test:mixed", "params": {
	        "n": 7, "text": "as given",
	        "x": "=incident.damage + offender.level * 10 + victim.level * 100 + jurisdiction.is('s:whiterun') * 1000 + record.charges('s:theft') * 10000" } } } } },
	  "codes": { "s:code": { "statutes": { "s:mixed": {} } } } })x");

	SECTION("literals as given")
	{
		const auto id = Vandalism(world, kWhiterun);
		const auto* item = ItemOf(world, kWhiterun, id, "test:mixed");
		REQUIRE(item);
		CHECK(item->params.Number("n") == 7);
		REQUIRE(item->params.Find("text"));
		CHECK(std::get<std::string>(*item->params.Find("text")) == "as given");
	}
	SECTION("expressions, per charge")
	{
		world.game.actorValues[{ kPlayer, "level" }] = 5;
		world.game.actorValues[{ kVictim, "level" }] = 3;
		world.Steal(kWhiterun, 10);
		world.Settle(kWhiterun);
		const auto first = Vandalism(world, kWhiterun, 2, kVictim);
		const auto second = Vandalism(world, kWhiterun, 4);
		REQUIRE(ItemOf(world, kWhiterun, first, "test:mixed"));
		REQUIRE(ItemOf(world, kWhiterun, second, "test:mixed"));
		CHECK(ItemOf(world, kWhiterun, first, "test:mixed")->params.Number("x") == 2 + 50 + 300 + 1000 + 10000);
		CHECK(ItemOf(world, kWhiterun, second, "test:mixed")->params.Number("x") == 4 + 50 + 0 + 1000 + 10000);
	}
}

TEST_CASE("a statute whose when is false charges nothing", "[charges]")
{
	World world(LawFile::kRealism);
	world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 0));
	REQUIRE(world.Known(kWhiterun) == 1);
	CHECK(world.Charged(kWhiterun) == 0);
}

TEST_CASE("two entries of one statute that impose the same punishment merge by its rule within that charge", "[charges]")
{
	SpecWorld world(R"({ "statutes": { "s:assault": { "punishments": {
	    "fine": { "params": { "gold": 10 } }, "surcharge": { "punishment": "skyrim:fine", "params": { "gold": 5 } } } } } })");
	world.ReportCrime("skyrim:assault", kWhiterun);
	const auto sentence = world.Sentence(kWhiterun);
	REQUIRE(world.core.GetSentenceCharges(sentence) == 1);
	CHECK(world.core.GetChargeValue(sentence, 0, "skyrim:fine", "gold") == 15);
}

TEST_CASE("a matching statute makes a charge even when none of its punishments apply", "[charges]")
{
	SpecWorld world(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "when": "=false" }, "goods": { "when": "=false" } } } } })");
	world.Steal(kWhiterun, 10);
	CHECK(world.Charged(kWhiterun) == 1);
	const auto sentence = world.Sentence(kWhiterun);
	REQUIRE(sentence != 0);
	CHECK(world.core.GetPunishments(sentence).empty());
	REQUIRE(world.core.AcceptSentence(sentence));
	REQUIRE(world.core.CriminalRecord().size() == 1);
	CHECK(world.core.CriminalRecord().front().statute == "s:theft");
}

TEST_CASE("two statutes of a code that match one incident make two charges, and two record entries", "[charges]")
{
	SpecWorld world(R"({ "statutes": { "s:property": { "match": { "tags": ["property"] }, "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 5 } } } } },
	                     "codes": { "s:code": { "statutes": { "s:property": {} } } } })");
	world.Steal(kWhiterun, 10);
	const auto sentence = world.Sentence(kWhiterun);
	REQUIRE(sentence != 0);

	SECTION("two charges")
	{
		REQUIRE(world.core.GetSentenceCharges(sentence) == 2);
		CHECK(Sorted({ world.core.GetChargeStatute(sentence, 0), world.core.GetChargeStatute(sentence, 1) }) == std::vector<Id>{ "s:property", "s:theft" });
	}
	SECTION("two record entries")
	{
		REQUIRE(world.core.AcceptSentence(sentence));
		std::vector<Id> statutes;
		for (const auto& entry : world.core.CriminalRecord()) {
			statutes.push_back(entry.statute);
		}
		CHECK(Sorted(statutes) == std::vector<Id>{ "s:property", "s:theft" });
	}
}

TEST_CASE("only open incidents the jurisdiction knows are charged, listed and enforced", "[charges]")
{
	SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 1 } } } } })");
	const auto id = world.Steal(kWhiterun, 10);
	REQUIRE(world.Charged(kWhiterun) == 1);
	REQUIRE(world.Knows(kWhiterun, id));
	REQUIRE(world.Applies("arrest"));

	SECTION("forgotten")
	{
		world.Advance(1);
	}
	SECTION("pardoned")
	{
		world.core.Pardon(kWhiterun, "");
	}
	SECTION("sentenced")
	{
		world.Settle(kWhiterun);
	}
	CHECK(world.Charged(kWhiterun) == 0);
	CHECK_FALSE(world.Knows(kWhiterun, id));
	CHECK_FALSE(world.Applies("arrest"));
}

TEST_CASE("incident.is() takes a tag, a crime, or a statute as the jurisdiction's code changes it", "[charges]")
{
	auto is = [](std::string_view a_name, FormID a_jurisdiction, std::string_view a_crime) {
		SpecWorld world(std::format(R"x({{ "statutes": {{ "s:probe": {{ "punishments": {{ "m": {{ "punishment": "test:mixed", "params": {{ "x": "=incident.is('{}')" }} }} }} }} }},
		  "codes": {{ "s:code": {{ "statutes": {{ "s:probe": {{}} }} }},
		             "s:pick": {{ "statutes": {{ "s:theft": {{ "match": {{ "crimes": ["skyrim:pickpocket"] }} }}, "s:assault": {{}}, "s:probe": {{}} }} }} }},
		  "jurisdictions": {{ "s:rift": {{ "code": "s:pick" }} }} }})x",
			a_name));
		world.ReportCrime(a_crime, a_jurisdiction, a_crime == "skyrim:theft" ? Theft(1, 10) : Params{});
		return FirstChargeParam(world, a_jurisdiction, a_crime, "test:mixed", "x");
	};

	SECTION("a tag")
	{
		CHECK(is("property", kWhiterun, "skyrim:theft") == 1);
		CHECK(is("property", kWhiterun, "skyrim:murder") == 0);
	}
	SECTION("a crime")
	{
		CHECK(is("skyrim:theft", kWhiterun, "skyrim:theft") == 1);
	}
	SECTION("a statute, as the jurisdiction's code changes it")
	{
		CHECK(is("s:theft", kWhiterun, "skyrim:theft") == 1);
		CHECK(is("s:theft", kRift, "skyrim:pickpocket") == 1);
		CHECK(is("s:theft", kRift, "skyrim:theft") == 0);
	}
}
