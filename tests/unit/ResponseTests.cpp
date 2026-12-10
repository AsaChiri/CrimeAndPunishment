// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

TEST_CASE("only responses the law lists for the encounter can be used; {} always, when and conditions limit one", "[responses]")
{
	SpecWorld w(R"x({ "encounters": { "guards:arrest": { "responses": {
	    "guards:bribe":    { "when": "=global('0x801~Favor.esp') == 1" },
	    "guards:persuade": { "conditions": ["Self GetActorValue Speechcraft >= 50"] } } } } })x");
	Arrest(w);

	SECTION("{}: always")
	{
		CHECK(CanRespond(w.core, "guards:arrest", "guards:resist"));
	}
	SECTION("not listed")
	{
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:influence"));
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:never_mind"));
	}
	SECTION("when")
	{
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:bribe"));
		w.game.globals[kFavorDone] = 1;
		CHECK(CanRespond(w.core, "guards:arrest", "guards:bribe"));
	}
	SECTION("conditions")
	{
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 49;
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:persuade"));
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 50;
		CHECK(CanRespond(w.core, "guards:arrest", "guards:persuade"));
	}
}

TEST_CASE("Realism's responses of guards:arrest", "[responses]")
{
	World w(LawFile::kRealism);
	RealismArrest(w);
	w.game.actorValues[{ kPlayer, "speechcraft" }] = 49;

	SECTION("guards:resist can always be used")
	{
		CHECK(CanRespond(w.core, "guards:arrest", "guards:resist"));
		w.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(CanRespond(w.core, "guards:arrest", "guards:resist"));
	}
	SECTION("guards:bribe can't while there is a murder charge")
	{
		CHECK(CanRespond(w.core, "guards:arrest", "guards:bribe"));
		w.ReportCrime("skyrim:murder", kWhiterun);
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:bribe"));
	}
	SECTION("guards:persuade needs Speechcraft 50")
	{
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:persuade"));
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 50;
		CHECK(CanRespond(w.core, "guards:arrest", "guards:persuade"));
	}
	SECTION("guards:influence and guards:never_mind aren't listed")
	{
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:influence"));
		CHECK_FALSE(CanRespond(w.core, "guards:arrest", "guards:never_mind"));
		CHECK_FALSE(w.core.ChooseResponse("guards:arrest", "guards:influence"));
		CHECK_FALSE(w.core.ChooseResponse("guards:arrest", "guards:never_mind"));
	}
}

TEST_CASE("ChooseResponse is false for a response that can't be used; otherwise it logs it and sends CnP_ResponseChosen, and the encounter goes on", "[responses]")
{
	SpecWorld w(R"x({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "when": "=global('0x801~Favor.esp') == 1" } } } } })x");
	Arrest(w, kRift, kRiftGuard);
	w.Advance(0.25 * kHour);

	CHECK_FALSE(w.core.ChooseResponse("guards:arrest", "guards:bribe"));
	CHECK_FALSE(Logged(w, kRift, "guards:bribe"));
	CHECK(w.game.CountEvents(EventType::kResponseChosen) == 0);

	CHECK(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	CHECK(Logged(w, kRift, "guards:resist") == w.game.now);
	REQUIRE(w.game.CountEvents(EventType::kResponseChosen) == 1);
	CHECK(w.game.LastEvent(EventType::kResponseChosen)->text == "guards:resist");
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.game.CountEvents(EventType::kEncounterEnded) == 0);
}

TEST_CASE("the log is per jurisdiction: when each response was last chosen and each encounter last ended", "[responses]")
{
	SpecWorld w;
	Arrest(w, kRift, kRiftGuard);
	REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	CHECK(Logged(w, kRift, "guards:resist") == w.game.now);
	w.Advance(0.5 * kHour);
	REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	CHECK(Logged(w, kRift, "guards:resist") == w.game.now);
	w.Advance(0.25 * kHour);
	w.core.CancelEncounter("guards:arrest");
	CHECK(Logged(w, kRift, "guards:arrest") == w.game.now);
	CHECK_FALSE(Logged(w, kWhiterun, "guards:resist"));
	CHECK_FALSE(Logged(w, kWhiterun, "guards:arrest"));
}

TEST_CASE("every other end of an encounter is logged, CnP's cancels included", "[responses]")
{
	SpecWorld w;
	Arrest(w);

	SECTION("cancelled by its mod")
	{
		w.Advance(0.25 * kHour);
		w.core.CancelEncounter("guards:arrest");
	}
	SECTION("cancelled by CnP: its timeout")
	{
		w.Advance(kHour);
	}
	SECTION("cancelled by CnP: nothing left to sentence")
	{
		w.Advance(0.25 * kHour);
		REQUIRE(w.core.SetLaw("/codes/s:code/statutes/s:theft", R"({ "when": "=false" })").empty());
	}

	REQUIRE(w.core.GetRunningEncounter().empty());
	CHECK(Logged(w, kWhiterun, "guards:arrest") == w.game.now);
}

TEST_CASE("submitting clears the jurisdiction's log, and the end of the encounter submitted in isn't logged; other jurisdictions' logs stay", "[responses]")
{
	SpecWorld w;
	Arrest(w, kRift, kRiftGuard);
	REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	w.core.CancelEncounter("guards:arrest");

	Arrest(w);
	REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	REQUIRE(w.core.SubmitTo(kGuard));
	CHECK_FALSE(Logged(w, kWhiterun, "guards:arrest"));
	CHECK_FALSE(Logged(w, kWhiterun, "guards:resist"));
	CHECK(Logged(w, kRift, "guards:arrest"));
	CHECK(Logged(w, kRift, "guards:resist"));
}

TEST_CASE("a jurisdiction's log is cleared when everything it knows is forgotten or pardoned, after CnP cancels its encounter", "[responses]")
{
	SpecWorld w;

	SECTION("Pardon(j, \"\") during guards:arrest")
	{
		Arrest(w);
		REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
		w.core.Pardon(kWhiterun, "");
	}
	SECTION("the last incident forgotten")
	{
		w.Law(kForgetBeforeEncounterTimeout, true);
		Arrest(w);
		REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
		w.Advance(0.5 * kHour);
	}

	REQUIRE(w.core.GetRunningEncounter().empty());
	CHECK_FALSE(Logged(w, kWhiterun, "guards:arrest"));
	CHECK_FALSE(Logged(w, kWhiterun, "guards:resist"));
}

namespace
{
	// Whiterun shares what is reported to it with the Rift at once.
	constexpr std::string_view kWhiterunShares = R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift"] } } } } })";

	// Only a Rift guard is near: the Rift's encounter begins for a theft reported to Whiterun.
	std::uint32_t ArrestForSharedTheft(SpecWorld& a_world)
	{
		a_world.game.AddGuard(kRiftGuard, kRift);
		const auto theft = a_world.Steal(kWhiterun, 10);
		REQUIRE(a_world.Knows(kRift, theft));
		REQUIRE(a_world.core.GetRunningEncounter() == "guards:arrest");
		NpcOf(a_world, kRiftGuard).available = false;
		REQUIRE(a_world.core.ChooseResponse("guards:arrest", "guards:resist"));
		REQUIRE(Logged(a_world, kRift, "guards:resist"));
		return theft;
	}
}

TEST_CASE("a jurisdiction's log is cleared when everything it knows is forgotten or pardoned, while what it was told of stays open where it was reported", "[responses]")
{
	SpecWorld w(kWhiterunShares);

	SECTION("pardoned there")
	{
		const auto theft = ArrestForSharedTheft(w);
		w.core.Pardon(kRift, "");
		REQUIRE(w.Knows(kWhiterun, theft));
	}
	SECTION("forgotten there")
	{
		w.Law(R"({ "jurisdictions": { "s:rift": { "forget": { "all": { "afterDays": 0.02 } } } } })", true);
		const auto theft = ArrestForSharedTheft(w);
		w.Advance(0.5 * kHour);
		REQUIRE_FALSE(w.Knows(kRift, theft));
		REQUIRE(w.Knows(kWhiterun, theft));
	}

	REQUIRE(w.core.GetRunningEncounter().empty());
	REQUIRE(w.core.StateOf(kRift));  // it keeps what it won't learn again
	CHECK_FALSE(Logged(w, kRift, "guards:arrest"));
	CHECK_FALSE(Logged(w, kRift, "guards:resist"));
}

TEST_CASE("pardoned where it was reported, an incident is closed everywhere: each jurisdiction left knowing nothing has its log cleared", "[responses]")
{
	SpecWorld w(kWhiterunShares);
	w.ReportCrime("skyrim:assault", kWhiterun);
	w.core.Pardon(kRift, "");  // the Rift won't learn of the assault again, which stays open in Whiterun
	const auto theft = ArrestForSharedTheft(w);

	SECTION("Pardon")
	{
		w.core.Pardon(kWhiterun, "skyrim:theft");
	}
	SECTION("PardonIncident")
	{
		w.core.PardonIncident(theft);
		w.core.Flush();
	}

	REQUIRE_FALSE(w.Knows(kRift, theft));
	REQUIRE(w.core.GetRunningEncounter().empty());
	REQUIRE(w.core.StateOf(kRift));  // it keeps what it won't learn again
	CHECK_FALSE(Logged(w, kRift, "guards:arrest"));
	CHECK_FALSE(Logged(w, kRift, "guards:resist"));
}
