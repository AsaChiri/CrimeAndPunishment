// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace cnp;
using namespace cnp::test;

namespace
{
	using Outcomes = std::vector<std::pair<std::string, double>>;

	std::vector<std::string> CarryOut(World& a_world)
	{
		REQUIRE(a_world.core.AcceptSentence(a_world.Sentence(kWhiterun)));
		std::vector<std::string> told;
		while (!a_world.core.CurrentPunishment().empty()) {
			const auto calls = a_world.game.CallsOf("punishment");
			REQUIRE(calls.size() == told.size() + 1);
			told.push_back(calls.back().text);
			a_world.Done();
		}
		return told;
	}

	void AcceptAssaultAndTheft(SpecWorld& a_world)
	{
		a_world.ReportCrime("skyrim:assault", kWhiterun);
		a_world.Steal(kWhiterun, 10);
		REQUIRE(a_world.core.AcceptSentence(a_world.Sentence(kWhiterun)));
	}

	Outcomes EndedPunishments(const FakeGame& a_game)
	{
		Outcomes outcomes;
		for (const auto& event : a_game.events) {
			if (event.type == EventType::kPunishmentEnded) {
				outcomes.emplace_back(event.text, event.number);
			}
		}
		return outcomes;
	}
}

TEST_CASE("handlers are told one at a time, lowest order first, then by ID", "[punishments]")
{
	PunishmentWorld world;

	SECTION("confiscation (10), fine (20), labor (30), jail (40), then a punishment without an order")
	{
		world.Law(R"({ "statutes": { "realism:mixed": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "m": { "punishment": "test:mixed" } } } },
		               "codes": { "realism:whiterun": { "statutes": { "realism:mixed": {} } } } })",
			true);
		Vandalism(world, kWhiterun, 1);
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.ReportCrime("talos:worship", kWhiterun);
		world.Necklace();
		CHECK(CarryOut(world) == std::vector<std::string>{ "skyrim:confiscation", "skyrim:fine", "labor:service", "skyrim:jail", "test:mixed" });
	}
	SECTION("a:fine and b:labor, both at 20: a:fine first, though the law and the sentence list b:labor first")
	{
		world.Law(R"({ "punishments": { "b:labor": { "order": 20 }, "a:fine": { "order": 20 } },
		               "statutes": { "realism:b": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "labor": { "punishment": "b:labor" } } },
		                             "realism:a": { "match": { "crimes": ["test:gold"] }, "punishments": { "fine": { "punishment": "a:fine" } } } },
		               "codes": { "realism:whiterun": { "statutes": { "realism:b": {}, "realism:a": {} } } } })",
			true);
		Vandalism(world, kWhiterun, 1);
		world.ReportCrime("test:gold", kWhiterun);
		CHECK(CarryOut(world) == std::vector<std::string>{ "a:fine", "b:labor" });
	}
	SECTION("test:execution and test:mixed, both without an order: test:execution first, though listed and reported last")
	{
		world.Law(R"({ "statutes": { "realism:mixed": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "m": { "punishment": "test:mixed" } } },
		                             "realism:death": { "match": { "crimes": ["test:gold"] }, "punishments": { "death": { "punishment": "test:execution" } } } },
		               "codes": { "realism:whiterun": { "statutes": { "realism:mixed": {}, "realism:death": {} } } } })",
			true);
		Vandalism(world, kWhiterun, 1);
		world.ReportCrime("test:gold", kWhiterun);
		CHECK(CarryOut(world) == std::vector<std::string>{ "test:execution", "test:mixed" });
	}
}

TEST_CASE("the next handler is told only after the current one's PunishmentDone", "[punishments]")
{
	World world(LawFile::kRealism);
	world.Necklace();
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	REQUIRE(world.game.CallsOf("punishment").size() == 1);  // confiscation
	world.Advance(1);
	CHECK(world.game.CallsOf("punishment").size() == 1);
	world.core.PunishmentDone("skyrim:confiscation", true);
	CHECK(world.game.CallsOf("punishment").size() == 2);
	CHECK(LastCall(world.game, "punishment").text == "skyrim:fine");
}

TEST_CASE("the handler is told, and reads the accepted terms with GetParamFloat, GetParamString and GetParamForm", "[punishments]")
{
	World world(LawFile::kRealism);
	world.Law(R"({ "statutes": { "realism:works": { "match": { "crimes": ["test:vandalism"] }, "punishments": {
	                   "labor": { "punishment": "labor:service", "params": { "days": "=incident.damage" } },
	                   "m": { "punishment": "test:mixed", "params": { "x": 2.5, "text": "abc", "item": "0x58F72~Skyrim.esm" } } } } },
	               "codes": { "realism:whiterun": { "statutes": { "realism:works": {} } } } })",
		true);
	Vandalism(world, kWhiterun, 3);
	Vandalism(world, kWhiterun, 4);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));

	SECTION("labor's handler is told, and reads the merged days: 3 and 4 under sum give 7")
	{
		const auto call = LastCall(world.game, "punishment");
		CHECK(call.handler == "0x800~labor.esp/");
		CHECK(call.text == "labor:service");
		CHECK(world.core.GetParamFloat("labor:service", "days") == 7);
	}
	SECTION("a float, a string and a form")
	{
		world.Done();  // labor
		REQUIRE(world.core.CurrentPunishment() == "test:mixed");
		CHECK(world.core.GetParamFloat("test:mixed", "x") == 2.5);
		CHECK(world.core.GetParamString("test:mixed", "text") == "abc");
		CHECK(world.core.GetParamForm("test:mixed", "item") == kBribery);
	}
}

TEST_CASE("PunishmentDone(p, true) marks it done; each punishment carried out sends CnP_PunishmentEnded once", "[punishments]")
{
	SpecWorld world;
	AcceptAssaultAndTheft(world);
	REQUIRE(world.core.GetStage());

	SECTION("done: it isn't due, and CnP_PunishmentEnded with its ID and 1")
	{
		const auto confiscation = world.core.GetStage()->current;
		world.core.PunishmentDone("skyrim:confiscation", true);
		CHECK(world.core.FindDue(confiscation) == nullptr);
		CHECK(EndedPunishments(world.game) == Outcomes{ { "skyrim:confiscation", 1 } });
	}
	SECTION("once each: 1 if done, -1 if cleared, 0 if failed")
	{
		world.core.PunishmentDone("skyrim:confiscation", true);
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:fine");
		world.core.PunishmentDone("skyrim:jail", false);
		world.core.PunishmentDone("skyrim:jail", false);
		world.core.PunishmentDone("skyrim:confiscation", true);
		CHECK(EndedPunishments(world.game) == Outcomes{ { "skyrim:confiscation", 1 }, { "skyrim:fine", -1 }, { "skyrim:jail", 0 } });
	}
}

TEST_CASE("the stage is over when every punishment is done; each stage sends CnP_SentenceDone once", "[punishments]")
{
	SpecWorld world;
	world.Steal(kWhiterun, 10);  // confiscation, then a fine
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	REQUIRE(world.core.IsWaiting());
	world.Done();
	REQUIRE(world.core.GetStage());
	CHECK(world.game.CountEvents(EventType::kSentenceDone) == 0);

	SECTION("done")
	{
		world.Done();
		CHECK_FALSE(world.core.GetStage());
		CHECK(world.game.CountEvents(EventType::kSentenceDone) == 1);
		CHECK(Last(world.game, EventType::kSentenceDone).text == "done");
		CHECK_FALSE(world.core.IsWaiting());
	}
	SECTION("failed")
	{
		world.Done(false);
		CHECK(world.game.CountEvents(EventType::kSentenceDone) == 1);
		CHECK(Last(world.game, EventType::kSentenceDone).text == "failed");
	}
	world.core.PunishmentDone("skyrim:fine", true);
	CHECK(world.game.CountEvents(EventType::kSentenceDone) == 1);
}

TEST_CASE("an accepted sentence with no punishments ends the stage at once, done", "[punishments]")
{
	SpecWorld world(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "when": "=false" }, "goods": { "when": "=false" } } } } })");
	world.Steal(kWhiterun, 10);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	CHECK_FALSE(world.core.GetStage());
	CHECK(world.game.CallsOf("punishment").empty());
	CHECK(Last(world.game, EventType::kSentenceDone).text == "done");
}

TEST_CASE("a failed punishment and those after it stay due, and the stage is over, failed", "[punishments]")
{
	SpecWorld world;
	AcceptAssaultAndTheft(world);
	world.Done();  // confiscation
	world.core.PunishmentDone("skyrim:fine", false);
	CHECK(PunishmentsDue(world, kWhiterun) == std::vector<Id>{ "skyrim:fine", "skyrim:jail" });
	CHECK_FALSE(world.core.GetStage());
	CHECK(Last(world.game, EventType::kSentenceDone).text == "failed");
	CHECK(EndedPunishments(world.game).back() == std::pair<std::string, double>{ "skyrim:fine", 0 });
}

TEST_CASE("clearing the punishment carried out ends it and CnP goes on; clearing another one, or a pardon, leaves it running", "[punishments]")
{
	SpecWorld world;
	AcceptAssaultAndTheft(world);
	world.Done();  // confiscation
	REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
	const auto ended = world.game.CallsOf("punishment ended").size();

	SECTION("the one carried out: it ends, and the next one due begins")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:fine");
		CHECK(LastCall(world.game, "punishment ended").text == "skyrim:fine");
		CHECK(Last(world.game, EventType::kPunishmentEnded).number == -1);
		CHECK(world.core.CurrentPunishment() == "skyrim:jail");
		CHECK(LastCall(world.game, "punishment").text == "skyrim:jail");
	}
	SECTION("another one: the one carried out goes on")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:jail");
		CHECK(world.core.CurrentPunishment() == "skyrim:fine");
		CHECK(world.game.CallsOf("punishment ended").size() == ended);
	}
	SECTION("a pardon: the one carried out goes on")
	{
		world.Steal(kWhiterun, 10);
		world.core.Pardon(kWhiterun, "");
		CHECK(world.core.CurrentPunishment() == "skyrim:fine");
		CHECK(world.game.CallsOf("punishment ended").size() == ended);
	}
}

TEST_CASE("clearing all of the jurisdiction's punishments due ends the one carried out, and the stage is over, done", "[punishments]")
{
	SpecWorld world;
	AcceptAssaultAndTheft(world);
	world.Done();  // confiscation
	REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
	REQUIRE(world.core.IsWaiting());

	world.core.ClearPunishmentsDue(kWhiterun, "");
	const auto ended = LastCall(world.game, "punishment ended");
	CHECK(ended.text == "skyrim:fine");
	CHECK(ended.handler == "cnp:fine/");
	CHECK(EndedPunishments(world.game).back() == std::pair<std::string, double>{ "skyrim:fine", -1 });
	CHECK(PunishmentsDue(world, kWhiterun).empty());
	CHECK_FALSE(world.core.GetStage());
	CHECK(Last(world.game, EventType::kSentenceDone).text == "done");
	CHECK_FALSE(world.core.IsWaiting());

	const auto events = world.game.events.size();
	const auto calls = world.game.calls.size();
	world.core.PunishmentDone("skyrim:fine", true);
	CHECK(world.game.events.size() == events);
	CHECK(world.game.calls.size() == calls);
}

TEST_CASE("punishments due join a later sentence with their terms, merge, are carried out in the order of the law in force, and what didn't come from a conversion can be converted", "[punishments]")
{
	SpecWorld world;

	SECTION("a fine due: it keeps its 25, merges with the new fine, and can be served")
	{
		world.DueFine(kWhiterun, 25);
		REQUIRE(world.core.SetLaw("/statutes/s:theft/punishments/fine/params/gold", R"("=incident.unitValue * 2")").empty());
		REQUIRE(world.core.SetLaw("/punishments/skyrim:fine/order", "5").empty());
		world.Steal(kWhiterun, 100);
		const auto sentence = world.Sentence(kWhiterun);
		CHECK(world.core.GetPunishments(sentence) == std::vector<Id>{ "skyrim:fine", "skyrim:confiscation" });
		CHECK(ValueOf(world, sentence, "skyrim:fine", "gold") == 25 + 200);
		CHECK(Has(world.core.GetConversions(sentence, "skyrim:fine"), "serve"));
		const auto served = world.core.Convert(sentence, "skyrim:fine", "serve", 0);
		CHECK_FALSE(Has(world.core.GetPunishments(served), "skyrim:fine"));
		CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == std::trunc(225.0 / 10));
	}
	SECTION("a jail due that came from a conversion: buying off converts the new jail only")
	{
		world.Steal(kWhiterun, 100);
		REQUIRE(world.core.AcceptSentence(world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0)));
		world.Done();                                    // confiscation
		world.Done(false);                               // 1 day of jail
		world.ReportCrime("skyrim:assault", kWhiterun);  // a fine of 40, and 2 days of jail
		const auto sentence = world.Sentence(kWhiterun);
		REQUIRE(ValueOf(world, sentence, "skyrim:jail", "days") == 1 + 2);
		const auto bought = world.core.Convert(sentence, "skyrim:jail", "buy_off", 0);
		CHECK(ValueOf(world, bought, "skyrim:jail", "days") == 1);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 40 + 400);
	}
}
