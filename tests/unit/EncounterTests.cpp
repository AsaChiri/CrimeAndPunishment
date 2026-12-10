// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

TEST_CASE("beginning an encounter fills its alias with the chosen NPC and sends CnP_EncounterBegan; each encounter sends Began and Ended once", "[encounters]")
{
	SpecWorld w;
	Arrest(w);
	const auto fills = w.game.CallsOf("fill");
	REQUIRE(fills.size() == 1);
	CHECK(fills[0].handler == FakeGame::Key(EncounterHandler(w, "guards:arrest")));
	CHECK(fills[0].npc == kGuard);
	CHECK(w.game.AliasRef(EncounterHandler(w, "guards:arrest")) == kGuard);
	const auto* began = w.game.LastEvent(EventType::kEncounterBegan);
	REQUIRE(began);
	CHECK(began->text == "guards:arrest");

	SECTION("cancelled by its mod")
	{
		w.core.CancelEncounter("guards:arrest");
	}
	SECTION("the player submits")
	{
		REQUIRE(w.core.SubmitTo(kGuard));
	}
	SECTION("cancelled by CnP when its timeout runs out")
	{
		w.Advance(kHour);
	}

	REQUIRE(w.core.GetRunningEncounter().empty());
	w.Advance(kHour);
	CHECK(w.game.CountEvents(EventType::kEncounterBegan) == 1);
	CHECK(w.game.CountEvents(EventType::kEncounterEnded) == 1);
}

TEST_CASE("GetRunningEncounter gives the running encounter's ID, or nothing", "[encounters]")
{
	SpecWorld w;
	CHECK(w.core.GetRunningEncounter().empty());
	w.game.AddGuard(kGuard, kWhiterun);
	w.Steal(kWhiterun, 10);
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	NpcOf(w, kGuard).available = false;
	w.core.CancelEncounter("guards:arrest");
	CHECK(w.core.GetRunningEncounter().empty());
}

TEST_CASE("after the start, the alias is the mod's: GetEnforcer gives the NPC in it", "[encounters]")
{
	SpecWorld w;
	w.game.AddGuard(kFarWhiterunGuard, kWhiterun, 5000).available = false;
	Arrest(w);
	REQUIRE(w.core.GetEnforcer("guards:arrest") == kGuard);
	w.game.aliases[FakeGame::Key(EncounterHandler(w, "guards:arrest"))] = kFarWhiterunGuard;
	w.core.Update();
	CHECK(w.core.GetEnforcer("guards:arrest") == kFarWhiterunGuard);
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.game.CallsOf("fill").size() == 1);
}

TEST_CASE("CancelEncounter clears the alias, sends CnP_EncounterEnded with 0 and logs the end; the charges stay and enforcement goes on", "[encounters]")
{
	SpecWorld w;
	Arrest(w);
	w.Advance(0.5 * kHour);
	w.core.CancelEncounter("guards:arrest");
	CHECK(w.game.AliasRef(EncounterHandler(w, "guards:arrest")) == 0);
	const auto* ended = w.game.LastEvent(EventType::kEncounterEnded);
	REQUIRE(ended);
	CHECK(ended->text == "guards:arrest");
	CHECK(ended->number == 0);
	CHECK(Logged(w, kWhiterun, "guards:arrest") == w.game.now);
	CHECK(w.Charged(kWhiterun) == 1);

	NpcOf(w, kGuard).available = true;
	w.core.Update();
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
}

TEST_CASE("CnP cancels an encounter once its timeoutHours of game time have passed since it began", "[encounters]")
{
	SECTION("guards:arrest: 1 hour")
	{
		SpecWorld w;
		Arrest(w);
		w.Advance(0.99 * kHour);
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		w.Advance(0.01 * kHour + kSecond);
		CHECK(w.core.GetRunningEncounter().empty());
	}
	SECTION("ambush:roadside: 72 hours")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:rift": { "enforcement": { "arrest": { "who": { "faction": "0x805~CnPExampleHunters.esp", "conditions": null }, "encounter": "ambush:roadside" } } } } })");
		w.game.npcs.push_back(Npc{ .id = kHunter, .factions = { kHunters } });
		w.Steal(kRift, 10);
		REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
		NpcOf(w, kHunter).available = false;
		w.Advance(71 * kHour);
		CHECK(w.core.GetRunningEncounter() == "ambush:roadside");
		w.Advance(kHour);
		CHECK(w.core.GetRunningEncounter().empty());
	}
}

TEST_CASE("CnP cancels an encounter when nothing is left to sentence in its jurisdiction; a CancelEncounter that follows does nothing", "[encounters]")
{
	SpecWorld w;

	SECTION("a pardon, as guards:influence's")
	{
		Arrest(w);
		w.core.Pardon(kWhiterun, "");
	}
	SECTION("forgetting")
	{
		w.Law(kForgetBeforeEncounterTimeout, true);
		Arrest(w);
		w.Advance(0.5 * kHour);
	}
	SECTION("clearing punishments due")
	{
		w.DueFine(kWhiterun, 25);
		w.game.AddGuard(kGuard, kWhiterun);
		w.core.Update();
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		w.core.ClearPunishmentsDue(kWhiterun);
	}
	SECTION("a law change")
	{
		Arrest(w);
		REQUIRE(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft", "null").empty());
	}

	CHECK(w.core.GetRunningEncounter().empty());
	REQUIRE(w.game.CountEvents(EventType::kEncounterEnded) == 1);
	CHECK(w.game.LastEvent(EventType::kEncounterEnded)->number == 0);
	const auto events = w.game.events.size();
	w.core.CancelEncounter("guards:arrest");
	CHECK(w.game.events.size() == events);
}

TEST_CASE("a call naming an encounter, presenter or punishment that isn't running does nothing and sends no event", "[encounters]")
{
	SpecWorld w;

	SECTION("another encounter than the running guards:arrest")
	{
		Arrest(w);
		const auto events = w.game.events.size();
		CHECK(w.core.GetEnforcer("guards:attack") == 0);
		CHECK(w.core.GetResponses("guards:attack").empty());
		CHECK_FALSE(w.core.ChooseResponse("guards:attack", "guards:resist"));
		w.core.CancelEncounter("guards:attack");
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		CHECK(w.game.AliasRef(EncounterHandler(w, "guards:arrest")) == kGuard);
		CHECK(w.game.events.size() == events);
	}
	SECTION("CancelEncounter for an encounter that has ended")
	{
		Arrest(w);
		w.core.CancelEncounter("guards:arrest");
		const auto events = w.game.events.size();
		w.core.CancelEncounter("guards:arrest");
		CHECK(w.game.events.size() == events);
	}
	SECTION("EndCustody outside custody")
	{
		w.Steal(kWhiterun, 10);
		const auto events = w.game.events.size();
		w.core.EndCustody("guards:conversation");
		CHECK(w.game.CallsOf("custody ended").empty());
		CHECK(w.game.events.size() == events);
	}
	SECTION("EndCustody with another presenter's ID")
	{
		w.Steal(kWhiterun, 10);
		REQUIRE(w.Custody(kWhiterun));
		const auto events = w.game.events.size();
		w.core.EndCustody("test:notice");
		CHECK(w.core.GetCustody() == "guards:conversation");
		CHECK(w.game.events.size() == events);
	}
	SECTION("PunishmentDone for a punishment not yet begun, and a second one for the same punishment")
	{
		w.ReportCrime("skyrim:assault", kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE(w.core.CurrentPunishment() == "skyrim:confiscation");
		auto events = w.game.events.size();
		w.core.PunishmentDone("skyrim:jail", true);
		CHECK(w.core.CurrentPunishment() == "skyrim:confiscation");
		CHECK(w.game.events.size() == events);

		w.core.PunishmentDone("skyrim:confiscation", true);
		REQUIRE(w.core.CurrentPunishment() == "skyrim:fine");
		events = w.game.events.size();
		w.core.PunishmentDone("skyrim:confiscation", true);
		CHECK(w.core.CurrentPunishment() == "skyrim:fine");
		CHECK(w.game.events.size() == events);
	}
}
