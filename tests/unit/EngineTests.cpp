// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	CrimeGoldAnswer GoldOf(const World& a_world, FormID a_faction)
	{
		return a_world.core.GetCrimeGold(a_faction);
	}

	double WhiterunGoldAfterNecklace(std::string_view a_lawPatch)
	{
		SpecWorld world(a_lawPatch);
		world.Necklace();
		return GoldOf(world, kWhiterun).Total();
	}

	std::vector<Id> PunishmentsDue(const World& a_world, FormID a_jurisdiction)
	{
		std::vector<Id> ids;
		if (const auto* state = a_world.core.StateOf(a_jurisdiction)) {
			for (const auto& due : state->due) {
				ids.push_back(due.part.punishment);
			}
		}
		std::ranges::sort(ids);
		return ids;
	}

	Event Last(const FakeGame& a_game, EventType a_type)
	{
		const auto* event = a_game.LastEvent(a_type);
		return event ? *event : Event{ .type = a_type, .text = "(none)" };
	}

	std::string LastPunishmentHandler(const FakeGame& a_game)
	{
		const auto calls = a_game.CallsOf("punishment");
		return calls.empty() ? std::string() : calls.back().handler;
	}
}

TEST_CASE("GOLD-01: the non-violent part is 1 while the jurisdiction has non-violent charges or punishments due, otherwise 0", "[crimegold]")
{
	SpecWorld world;

	SECTION("the Necklace: 1")
	{
		world.Necklace();
		CHECK(GoldOf(world, kWhiterun).nonviolent == 1);
	}
	SECTION("a failed fine of 25 due alone: 1")
	{
		world.DueFine(kWhiterun, 25);
		REQUIRE(world.Charged(kWhiterun) == 0);
		CHECK(GoldOf(world, kWhiterun).nonviolent == 1);
	}
	SECTION("nothing charged or due: 0")
	{
		world.Necklace();
		world.Settle(kWhiterun);
		CHECK(GoldOf(world, kWhiterun).nonviolent == 0);
	}
}

TEST_CASE("GOLD-02: the violent part is 1 while there is a violent charge, and crime gold is the two parts together", "[crimegold]")
{
	SpecWorld world;
	world.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("a theft and an assault: violent 1, non-violent 1, crime gold 2")
	{
		world.Necklace();
		const auto gold = GoldOf(world, kWhiterun);
		CHECK(gold.violent == 1);
		CHECK(gold.nonviolent == 1);
		CHECK(gold.Total() == 2);
	}
	SECTION("an assault alone: violent 1, non-violent 0, crime gold 1")
	{
		const auto gold = GoldOf(world, kWhiterun);
		CHECK(gold.violent == 1);
		CHECK(gold.nonviolent == 0);
		CHECK(gold.Total() == 1);
	}
}

TEST_CASE("GOLD-03: the punishments don't change crime gold: the Necklace gives 1 whatever its statute imposes", "[crimegold]")
{
	SECTION("only 2 days of skyrim:jail")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "statutes": { "s:theft": { "punishments": {
		                         "fine": null, "goods": null, "cell": { "punishment": "skyrim:jail", "params": { "days": 2 } } } } } })") == 1);
	}
	SECTION("only a second fine with cnp:fine, realism:penalty")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "statutes": { "s:theft": { "punishments": {
		                         "fine": null, "goods": null, "penalty": { "punishment": "realism:penalty", "params": { "gold": 150 } } } } } })") == 1);
	}
	SECTION("no punishment: every entry's when is false")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "when": "=false" }, "goods": { "when": "=false" } } } } })") == 1);
	}
	SECTION("a fine of 150")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": 150 } } } } } })") == 1);
	}
	SECTION("a fine of 5000")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": 5000 } } } } } })") == 1);
	}
}

TEST_CASE("GOLD-06: a crime faction the law gives no jurisdiction has crime gold 0, even with punishments due there", "[crimegold]")
{
	SECTION("the law has no jurisdiction for Whiterun, which has a fine due")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 25);
		REQUIRE(world.Try(R"({ "jurisdictions": { "s:whiterun": null, "s:others": null } })").empty());
		REQUIRE_FALSE(PunishmentsDue(world, kWhiterun).empty());
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
	}
	SECTION("the empty law: every faction, with charges or punishments due")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 25);
		world.ReportCrime("skyrim:assault", kRift);
		REQUIRE(world.core.ImportLaw(Json::object(), false).empty());
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
		CHECK(GoldOf(world, kRift).Total() == 0);
	}
	SECTION("the empty law from the start")
	{
		World world(LawFile::kNone);
		world.Necklace();
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
	}
}

TEST_CASE("ENG-10: an escape during a jail punishment of cnp:jail fails it and records skyrim:jail_escape; outside one, nothing changes", "[engine]")
{
	SpecWorld world(R"({ "statutes": { "s:escape": { "match": { "crimes": ["skyrim:jail_escape"] },
	                                                 "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 100 } } } } },
	                     "codes": { "s:code": { "statutes": { "s:escape": {} } } },
	                     "enforcement": { "s:rules": {
	                       "arrest": null,
	                       "jailed": { "order": 10, "match": { "due": ["skyrim:jail"] }, "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" },
	                       "escape": { "order": 20, "match": { "crimes": ["skyrim:jail_escape"] }, "who": { "faction": "0x267EA~Skyrim.esm" },
	                                   "encounter": "guards:arrest" } } } })");
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	auto escapeChangesNothing = [&] {
		const auto saved = world.core.Save();
		const auto events = world.game.events.size();
		world.core.Escaped();
		CHECK(world.core.Save() == saved);
		CHECK(world.game.events.size() == events);
	};

	SECTION("during the jail: it fails and stays due, the escape is recorded in Whiterun, and rules match both")
	{
		world.core.PunishmentDone("skyrim:fine", true);
		REQUIRE(world.core.CurrentPunishment() == "skyrim:jail");
		const auto jail = world.core.GetStage()->current;
		world.core.Escaped();
		CHECK(Last(world.game, EventType::kPunishmentEnded).number == 0);
		CHECK_FALSE(world.core.GetStage());
		CHECK(world.core.FindDue(jail) != nullptr);
		CHECK(world.Known(kWhiterun, "skyrim:jail_escape") == 1);
		CHECK(world.Rules() == std::vector<Id>{ "jailed", "escape" });
	}
	SECTION("during the fine: nothing changes")
	{
		REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
		escapeChangesNothing();
	}
	SECTION("with the jail due but no punishment carried out: nothing changes")
	{
		world.core.PunishmentDone("skyrim:fine", false);
		REQUIRE(world.core.CurrentPunishment().empty());
		escapeChangesNothing();
	}
}

TEST_CASE("ENG-13: May this guard arrest on sight? is always no", "[engine]")
{
	World world;
	world.game.AddGuard(0xA1, kWhiterun).available = false;

	SECTION("while the player is wanted in the guard's hold")
	{
		world.Necklace();
		CHECK_FALSE(world.core.MayArrestOnSight(0xA1));
	}
	SECTION("while the player isn't")
	{
		CHECK_FALSE(world.core.MayArrestOnSight(0xA1));
	}
}

TEST_CASE("GAME-03: a built-in handler's failure acts as PunishmentDone(punishment, false)", "[game]")
{
	SpecWorld world;
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));

	SECTION("cnp:fine, when the fine can't be paid: the fine and the jail stay due")
	{
		CHECK(LastPunishmentHandler(world.game) == "cnp:fine/");
		world.core.PunishmentDone("skyrim:fine", false);
		CHECK(PunishmentsDue(world, kWhiterun) == std::vector<Id>{ "skyrim:fine", "skyrim:jail" });
		CHECK_FALSE(world.core.GetStage());
		CHECK(Last(world.game, EventType::kSentenceDone).text == "failed");
	}
	SECTION("cnp:jail, without the faction's jail marker: the jail stays due")
	{
		world.core.PunishmentDone("skyrim:fine", true);
		CHECK(LastPunishmentHandler(world.game) == "cnp:jail/");
		world.core.PunishmentDone("skyrim:jail", false);
		CHECK(PunishmentsDue(world, kWhiterun) == std::vector<Id>{ "skyrim:jail" });
		CHECK_FALSE(world.core.GetStage());
		CHECK(Last(world.game, EventType::kSentenceDone).text == "failed");
	}
}

TEST_CASE("GAME-04: cnp:jail is given keepBelongings", "[game]")
{
	SpecWorld world(R"({ "statutes": { "s:assault": { "punishments": { "fine": null, "jail": { "params": { "keepBelongings": true } } } } } })");
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	REQUIRE(world.core.CurrentPunishment() == "skyrim:jail");
	CHECK(LastPunishmentHandler(world.game) == "cnp:jail/");
	CHECK(world.core.GetParamFloat("skyrim:jail", "keepBelongings") == 1);
}
