// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::string LastPunishmentHandler(const FakeGame& a_game)
	{
		const auto calls = a_game.CallsOf("punishment");
		return calls.empty() ? std::string() : calls.back().handler;
	}
}

TEST_CASE("cnp:jail is given keepBelongings", "[built-in-handlers]")
{
	SpecWorld world(R"({ "statutes": { "s:assault": { "punishments": { "fine": null, "jail": { "params": { "keepBelongings": true } } } } } })");
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	REQUIRE(world.core.CurrentPunishment() == "skyrim:jail");
	CHECK(LastPunishmentHandler(world.game) == "cnp:jail/");
	CHECK(world.core.GetParamFloat("skyrim:jail", "keepBelongings") == 1);
}

TEST_CASE("a built-in handler's failure acts as PunishmentDone(punishment, false)", "[built-in-handlers]")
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

TEST_CASE("an escape from the engine's jail records skyrim:jail_escape in the prison faction's jurisdiction, and fails a jail punishment of cnp:jail", "[built-in-handlers]")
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

	SECTION("during the jail punishment: it fails and stays due, the escape is recorded in Whiterun, and rules match both")
	{
		world.core.PunishmentDone("skyrim:fine", true);
		REQUIRE(world.core.CurrentPunishment() == "skyrim:jail");
		const auto jail = world.core.GetStage()->current;
		world.core.Escaped(kWhiterun);
		CHECK(Last(world.game, EventType::kPunishmentEnded).number == 0);
		CHECK_FALSE(world.core.GetStage());
		CHECK(world.core.FindDue(jail) != nullptr);
		CHECK(world.Known(kWhiterun, "skyrim:jail_escape") == 1);
		CHECK(world.Rules() == std::vector<Id>{ "jailed", "escape" });
	}
	SECTION("from a jail a script started, during the fine: the fine goes on, and the escape is recorded in the prison's jurisdiction")
	{
		REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
		world.core.Escaped(kRift);
		CHECK(world.core.CurrentPunishment() == "skyrim:fine");
		CHECK(world.Known(kRift, "skyrim:jail_escape") == 1);
		CHECK(world.Known(kWhiterun, "skyrim:jail_escape") == 0);
	}
	SECTION("from a jail a script started, with nothing carried out: the punishments due stay due")
	{
		world.core.PunishmentDone("skyrim:fine", false);
		REQUIRE(world.core.CurrentPunishment().empty());
		world.core.Escaped(kWhiterun);
		CHECK(PunishmentsDue(world, kWhiterun) == std::vector<Id>{ "skyrim:fine", "skyrim:jail" });
		CHECK(world.Known(kWhiterun, "skyrim:jail_escape") == 1);
	}
}

TEST_CASE("a script that clears a faction's crime gold or its prison pardons the jurisdiction and clears its punishments due, a running jail included", "[built-in-handlers]")
{
	SpecWorld world;
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	world.core.PunishmentDone("skyrim:fine", true);
	REQUIRE(world.core.CurrentPunishment() == "skyrim:jail");
	world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 10));
	world.core.ClearedByScript(kWhiterun);
	CHECK(Last(world.game, EventType::kPunishmentEnded).number == -1);
	CHECK(LastCall(world.game, "punishment ended").handler == "cnp:jail/");
	CHECK_FALSE(world.core.GetStage());
	CHECK(PunishmentsDue(world, kWhiterun).empty());
	CHECK(world.Known(kWhiterun) == 0);
}

TEST_CASE("enforcement waits while the player is in the engine's jail, and then goes on", "[built-in-handlers]")
{
	SpecWorld world;
	world.game.AddGuard(kGuard, kWhiterun);
	world.game.inJail = true;
	world.ReportCrime("skyrim:assault", kWhiterun);
	world.core.Update();
	CHECK(world.core.IsWaiting());
	CHECK_FALSE(world.Running());
	CHECK(world.core.RequestEncounter(kGuard).empty());
	CHECK_FALSE(world.core.IsEnforcerWanted(kGuard));

	world.game.inJail = false;
	world.core.Update();
	CHECK(world.Running());
	CHECK(world.Enforcer() == kGuard);
}
