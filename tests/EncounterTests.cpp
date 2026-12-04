// SPDX-License-Identifier: GPL-3.0-or-later
// Encounters, responses and the response log, submitting and custody, and the params of encounters, responses and presenters.
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr double kHour = 1.0 / 24.0;
	constexpr double kSecond = 1.0 / 86400;
	constexpr FormID kGuard = 0xA1;           // a guard of Whiterun, near
	constexpr FormID kOtherGuard = 0xA2;      // another guard of Whiterun, far away
	constexpr FormID kRiftGuard = 0xB1;
	constexpr FormID kEastmarchGuard = 0xC1;  // of a hold without a jurisdiction of its own in SpecLaw.h
	constexpr FormID kHunter = 0xD1;
	constexpr FormID kNobody = 0xF1;          // an NPC without a crime faction

	Npc& NpcOf(World& a_world, FormID a_id)
	{
		return *std::ranges::find(a_world.game.npcs, a_id, &Npc::id);
	}

	// The quest and enforcer alias of an encounter or a presenter, as its definition names them.
	const Handler& EncounterHandler(const World& a_world, std::string_view a_encounter)
	{
		return a_world.core.GetDefinitions().Encounter(a_encounter)->handler;
	}

	const Handler& PresenterHandler(const World& a_world, std::string_view a_presenter)
	{
		return a_world.core.GetDefinitions().Presenter(a_presenter)->handler;
	}

	// When the jurisdiction's log has the response last chosen or the encounter last ended. None without an entry: days_since(id) is
	// then very large.
	std::optional<double> Logged(const World& a_world, FormID a_jurisdiction, std::string_view a_id)
	{
		const auto* state = a_world.core.StateOf(a_jurisdiction);
		if (!state) {
			return std::nullopt;
		}
		const auto it = state->log.find(Id(a_id));
		return it == state->log.end() ? std::nullopt : std::optional(it->second);
	}

	// A guard of the jurisdiction begins guards:arrest over a theft there. He is busy afterwards, so that no other encounter begins with him.
	void Arrest(SpecWorld& a_world, FormID a_jurisdiction = kWhiterun, FormID a_guard = kGuard)
	{
		a_world.game.AddGuard(a_guard, a_jurisdiction);
		a_world.Steal(a_jurisdiction, 10);
		REQUIRE(a_world.core.GetRunningEncounter() == "guards:arrest");
		NpcOf(a_world, a_guard).available = false;
	}

	// Realism: a guard of Whiterun begins guards:arrest over the Necklace, and is busy afterwards.
	void RealismArrest(World& a_world)
	{
		a_world.game.AddGuard(kGuard, kWhiterun);
		a_world.Necklace();
		REQUIRE(a_world.core.GetRunningEncounter() == "guards:arrest");
		NpcOf(a_world, kGuard).available = false;
	}

	// Merges a patch into the law; the error, "" if it was taken.
	std::string Try(World& a_world, std::string_view a_patch)
	{
		std::string error;
		const auto patch = json::Parse(a_patch, error);
		return patch ? a_world.core.ImportLaw(*patch, true) : "not JSON: " + error;
	}

	// Whiterun forgets every incident after about half an hour, before an encounter's timeout of an hour.
	constexpr std::string_view kForgetSoon = R"({ "jurisdictions": { "s:whiterun": { "forget": { "all": { "afterDays": 0.02 } } } } })";
}

// ---- Encounters ----

TEST_CASE("ENC-01: beginning an encounter fills its alias with the chosen NPC and sends CnP_EncounterBegan; each encounter sends Began and Ended once", "[encounters]")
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

TEST_CASE("ENC-02: GetRunningEncounter gives the running encounter's ID, or nothing", "[encounters]")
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

TEST_CASE("ENC-03: a call naming an encounter, presenter or punishment that isn't running does nothing and sends no event", "[encounters]")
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
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));  // confiscation, then fine, then jail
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

TEST_CASE("ENC-04: CancelEncounter clears the alias, sends CnP_EncounterEnded with 0 and logs the end; the charges stay and enforcement goes on", "[encounters]")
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

	// Once a guard is free again, the next encounter begins.
	NpcOf(w, kGuard).available = true;
	w.core.Update();
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
}

TEST_CASE("ENC-06: CnP cancels an encounter once its timeoutHours of game time have passed since it began", "[encounters]")
{
	SECTION("guards:arrest: 1 hour")
	{
		SpecWorld w;
		Arrest(w);
		w.Advance(0.99 * kHour);
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		w.Advance(0.01 * kHour + kSecond);  // 1 hour, and a game second for rounding
		CHECK(w.core.GetRunningEncounter().empty());
	}
	SECTION("ambush:roadside: 72 hours")
	{
		SpecWorld w(R"({ "enforcement": { "s:rift_rules": { "arrest": { "who": { "faction": "Hunters.esp|0x805", "conditions": null }, "encounter": "ambush:roadside" } } } })");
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

TEST_CASE("ENC-08: CnP cancels an encounter when nothing is left to sentence in its jurisdiction; a CancelEncounter that follows does nothing", "[encounters]")
{
	SpecWorld w;

	SECTION("a pardon, as guards:influence's")
	{
		Arrest(w);
		w.core.Pardon(kWhiterun, "");
	}
	SECTION("forgetting")
	{
		w.Law(kForgetSoon, true);
		Arrest(w);
		w.Advance(0.5 * kHour);
	}
	SECTION("clearing punishments due")
	{
		w.DueFine(kWhiterun, 25);
		w.game.AddGuard(kGuard, kWhiterun);
		w.core.Update();
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");  // over the fine due
		w.core.ClearPunishmentsDue(kWhiterun);
	}
	SECTION("a law change")
	{
		Arrest(w);
		REQUIRE(w.core.SetLaw("/codes/s:code/statutes/s:theft", R"({ "when": "=false" })").empty());
	}

	CHECK(w.core.GetRunningEncounter().empty());
	REQUIRE(w.game.CountEvents(EventType::kEncounterEnded) == 1);
	CHECK(w.game.LastEvent(EventType::kEncounterEnded)->number == 0);
	const auto events = w.game.events.size();
	w.core.CancelEncounter("guards:arrest");  // its mod, after the response
	CHECK(w.game.events.size() == events);
}

TEST_CASE("ENC-14: after the start, the alias is the mod's: GetEnforcer gives the NPC in it", "[encounters]")
{
	SpecWorld w;
	w.game.AddGuard(kOtherGuard, kWhiterun, 5000).available = false;
	Arrest(w);
	REQUIRE(w.core.GetEnforcer("guards:arrest") == kGuard);
	w.game.aliases[FakeGame::Key(EncounterHandler(w, "guards:arrest"))] = kOtherGuard;  // the mod puts another guard in it
	w.core.Update();
	CHECK(w.core.GetEnforcer("guards:arrest") == kOtherGuard);
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.game.CallsOf("fill").size() == 1);
}

// ---- Responses and the response log ----

TEST_CASE("RSP-01: only responses the law lists for the encounter can be used; {} always, when and conditions limit one", "[responses]")
{
	SpecWorld w(R"x({ "encounters": { "guards:arrest": { "responses": {
	    "guards:bribe":    { "when": "=global('Favor.esp|0x801') == 1" },
	    "guards:persuade": { "conditions": ["GetActorValue Speechcraft >= 50"] } } } } })x");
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

TEST_CASE("RSP-02: Realism's responses of guards:arrest", "[responses]")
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

TEST_CASE("RSP-05: ChooseResponse is false for a response that can't be used; otherwise it logs it and sends CnP_ResponseChosen, and the encounter goes on", "[responses]")
{
	SpecWorld w(R"x({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "when": "=global('Favor.esp|0x801') == 1" } } } } })x");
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

TEST_CASE("RSP-12: the log is per jurisdiction: when each response was last chosen and each encounter last ended", "[responses]")
{
	SpecWorld w;
	Arrest(w, kRift, kRiftGuard);
	REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	CHECK(Logged(w, kRift, "guards:resist") == w.game.now);
	w.Advance(0.5 * kHour);
	REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	CHECK(Logged(w, kRift, "guards:resist") == w.game.now);  // chosen again: the time is updated
	w.Advance(0.25 * kHour);
	w.core.CancelEncounter("guards:arrest");
	CHECK(Logged(w, kRift, "guards:arrest") == w.game.now);
	CHECK_FALSE(Logged(w, kWhiterun, "guards:resist"));
	CHECK_FALSE(Logged(w, kWhiterun, "guards:arrest"));
}

TEST_CASE("RSP-14: a jurisdiction's log is cleared when everything it knows is forgotten or pardoned, after CnP cancels its encounter", "[responses]")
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
		w.Law(kForgetSoon, true);
		Arrest(w);
		REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
		w.Advance(0.5 * kHour);
	}

	REQUIRE(w.core.GetRunningEncounter().empty());
	CHECK_FALSE(Logged(w, kWhiterun, "guards:arrest"));
	CHECK_FALSE(Logged(w, kWhiterun, "guards:resist"));
}

TEST_CASE("RSP-16: submitting clears the jurisdiction's log, and the end of the encounter submitted in isn't logged; other jurisdictions' logs stay", "[responses]")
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

TEST_CASE("RSP-17: every other end of an encounter is logged, CnP's cancels included", "[responses]")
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

// ---- Submitting and custody ----

TEST_CASE("SUB-01: SubmitTo during an encounter gives custody of its jurisdiction, whoever the NPC is; the encounter ends with 1", "[custody]")
{
	SpecWorld w;
	w.game.AddGuard(kOtherGuard, kWhiterun, 5000).available = false;
	w.game.AddGuard(kRiftGuard, kRift, 5000).available = false;
	w.Steal(kRift, 10);
	Arrest(w);  // Whiterun's

	FormID npc = 0;
	SECTION("the enforcer")
	{
		npc = kGuard;
	}
	SECTION("another guard")
	{
		npc = kOtherGuard;
	}
	SECTION("a Rift guard during Whiterun's arrest")
	{
		npc = kRiftGuard;
	}

	CHECK(w.core.SubmitTo(npc));
	CHECK(w.InCustody(kWhiterun));
	CHECK(w.core.GetRunningEncounter().empty());
	const auto* ended = w.game.LastEvent(EventType::kEncounterEnded);
	REQUIRE(ended);
	CHECK(ended->text == "guards:arrest");
	CHECK(ended->number == 1);
}

TEST_CASE("SUB-02: SubmitTo without an encounter gives custody of the NPC's crime faction's jurisdiction", "[custody]")
{
	SpecWorld w;

	SECTION("a hold's guard")
	{
		w.game.AddGuard(kRiftGuard, kRift).available = false;
		w.Steal(kRift, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());
		CHECK(w.core.SubmitTo(kRiftGuard));
		CHECK(w.InCustody(kRift));
	}
	SECTION("the jurisdiction without a faction")
	{
		w.game.AddGuard(kEastmarchGuard, kEastmarch);
		w.Steal(kEastmarch, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());  // s:others has no enforcement
		CHECK(w.core.SubmitTo(kEastmarchGuard));
		CHECK(w.InCustody(kEastmarch));
	}
}

TEST_CASE("SUB-04: SubmitTo returns false and does nothing for an NPC of no jurisdiction, in custody, while punished, or with nothing to sentence; a failed fine due is enough", "[custody]")
{
	SpecWorld w(R"x({ "statutes": { "s:theft": { "when": "=global('Favor.esp|0x801') == 0" } } })x");
	w.game.AddGuard(kRiftGuard, kRift).available = false;

	SECTION("an NPC that stands for no jurisdiction")
	{
		w.game.npcs.push_back(Npc{ .id = kNobody });
		w.Steal(kWhiterun, 10);
		CHECK_FALSE(w.core.SubmitTo(kNobody));
		CHECK(w.core.GetCustody().empty());
		CHECK(w.game.CallsOf("sentencing").empty());
		CHECK_FALSE(w.core.IsWaiting());
	}
	SECTION("the player is in custody")
	{
		w.Steal(kWhiterun, 10);
		w.Steal(kRift, 10);
		REQUIRE(w.Custody(kWhiterun));
		CHECK_FALSE(w.core.SubmitTo(kRiftGuard));
		CHECK(w.InCustody(kWhiterun));
		CHECK(w.game.CallsOf("sentencing").size() == 1);
	}
	SECTION("the player is being punished")
	{
		w.Steal(kWhiterun, 10);
		w.Steal(kRift, 10);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE_FALSE(w.core.CurrentPunishment().empty());
		CHECK_FALSE(w.core.SubmitTo(kRiftGuard));
		CHECK(w.core.GetCustody().empty());
		CHECK(w.game.CallsOf("sentencing").size() == 1);
	}
	SECTION("outside an encounter, nothing to sentence: the log stays and enforcement doesn't wait")
	{
		NpcOf(w, kRiftGuard).available = true;
		w.Steal(kRift, 10);
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
		NpcOf(w, kRiftGuard).available = false;
		w.core.CancelEncounter("guards:arrest");
		w.game.globals[kFavorDone] = 1;  // the theft statute turns off; the incident stays known
		w.core.Update();
		REQUIRE(w.Charged(kRift) == 0);
		CHECK_FALSE(w.core.SubmitTo(kRiftGuard));
		CHECK(w.core.GetCustody().empty());
		CHECK(Logged(w, kRift, "guards:resist"));
		CHECK(Logged(w, kRift, "guards:arrest"));
		CHECK_FALSE(w.core.IsWaiting());
	}
	SECTION("only a failed fine due: it works")
	{
		w.DueFine(kRift, 25);
		REQUIRE(w.Charged(kRift) == 0);
		CHECK(w.core.SubmitTo(kRiftGuard));
		CHECK(w.InCustody(kRift));
	}
}

TEST_CASE("SUB-06: submitting clears the encounter's alias and fills the presenter's with the NPC submitted to, in one step; a presenter without an alias gets nothing", "[custody]")
{
	SECTION("the enforcer")
	{
		SpecWorld w;
		Arrest(w);
		w.game.calls.clear();
		REQUIRE(w.core.SubmitTo(kGuard));
		const auto moves = w.game.CallsOf("move");
		REQUIRE(moves.size() == 1);
		CHECK(moves[0].handler == FakeGame::Key(EncounterHandler(w, "guards:arrest")) + " -> " + FakeGame::Key(PresenterHandler(w, "guards:conversation")));
		CHECK(moves[0].npc == kGuard);
		CHECK(w.game.CallsOf("fill").empty());
		CHECK(w.game.AliasRef(EncounterHandler(w, "guards:arrest")) == 0);
		CHECK(w.game.AliasRef(PresenterHandler(w, "guards:conversation")) == kGuard);
	}
	SECTION("another NPC than the enforcer")
	{
		SpecWorld w;
		w.game.AddGuard(kOtherGuard, kWhiterun, 5000).available = false;
		Arrest(w);
		w.game.calls.clear();
		REQUIRE(w.core.SubmitTo(kOtherGuard));
		CHECK(w.game.CallsOf("move").size() == 1);
		CHECK(w.game.CallsOf("fill").empty());
		CHECK(w.game.AliasRef(EncounterHandler(w, "guards:arrest")) == 0);
		CHECK(w.game.AliasRef(PresenterHandler(w, "guards:conversation")) == kOtherGuard);
	}
	SECTION("a presenter without an alias")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "presenter": "test:notice" } } })");
		Arrest(w);
		w.game.calls.clear();
		REQUIRE(w.core.SubmitTo(kGuard));
		CHECK(w.game.CallsOf("fill").empty());
		CHECK(w.game.aliases.empty());
	}
}

TEST_CASE("SUB-08: GetCustody gives the custody's presenter, or nothing", "[custody]")
{
	SpecWorld w;
	w.game.AddGuard(kGuard, kWhiterun).available = false;
	w.Steal(kWhiterun, 10);
	CHECK(w.core.GetCustody().empty());
	REQUIRE(w.core.SubmitTo(kGuard));
	CHECK(w.core.GetCustody() == "guards:conversation");
	w.core.EndCustody("guards:conversation");
	CHECK(w.core.GetCustody().empty());
}

TEST_CASE("SUB-10: custody ends when the sentence is accepted, the presenter ends it, its timeout runs out, or nothing is left to sentence", "[custody]")
{
	SpecWorld w;
	w.game.AddGuard(kGuard, kWhiterun).available = false;
	w.Steal(kWhiterun, 10);
	REQUIRE(w.core.SubmitTo(kGuard));

	SECTION("the sentence is accepted")
	{
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence({})));
	}
	SECTION("EndCustody(presenter)")
	{
		w.core.EndCustody("guards:conversation");
	}
	SECTION("the presenter's timeout of 1 hour")
	{
		w.Advance(0.99 * kHour);
		CHECK(w.core.GetCustody() == "guards:conversation");
		w.Advance(0.01 * kHour + kSecond);  // 1 hour, and a game second for rounding
	}
	SECTION("nothing left to sentence")
	{
		w.core.Pardon(kWhiterun, "");
	}

	CHECK(w.core.GetCustody().empty());
}

TEST_CASE("SUB-11: the presenter's alias is cleared when custody ends, at the latest when its timeout runs out", "[custody]")
{
	SpecWorld w;
	w.game.AddGuard(kGuard, kWhiterun).available = false;
	w.Steal(kWhiterun, 10);
	REQUIRE(w.core.SubmitTo(kGuard));
	const auto& presenter = PresenterHandler(w, "guards:conversation");
	REQUIRE(w.game.AliasRef(presenter) == kGuard);

	SECTION("the sentence is accepted")
	{
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence({})));
	}
	SECTION("EndCustody(presenter)")
	{
		w.core.EndCustody("guards:conversation");
	}
	SECTION("its timeout")
	{
		w.Advance(0.99 * kHour);
		CHECK(w.game.AliasRef(presenter) == kGuard);
		w.Advance(0.01 * kHour + kSecond);  // 1 hour, and a game second for rounding
	}
	SECTION("nothing left to sentence")
	{
		w.core.Pardon(kWhiterun, "");
	}

	CHECK(w.game.AliasRef(presenter) == 0);
}

// ---- Params of encounters, responses and presenters ----

TEST_CASE("PRM-02: the law sets params of responses, of enforcement rules for their encounter, and presenterParams; an undeclared param or a wrong type is refused", "[params]")
{
	World w(LawFile::kRealism);

	SECTION("a response's params under encounters")
	{
		CHECK(Try(w, R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": { "price": 60 } } } } } })").empty());
		CHECK_FALSE(Try(w, R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": { "cost": 60 } } } } } })").empty());
		CHECK_FALSE(Try(w, R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": { "price": "60" } } } } } })").empty());
	}
	SECTION("an enforcement rule's params, for its encounter")
	{
		CHECK(Try(w, R"({ "enforcement": { "realism:whiterun": { "hunt": { "params": { "gang": 3 } } } } })").empty());
		CHECK_FALSE(Try(w, R"({ "enforcement": { "realism:whiterun": { "hunt": { "params": { "size": 3 } } } } })").empty());
		CHECK_FALSE(Try(w, R"({ "enforcement": { "realism:whiterun": { "hunt": { "params": { "gang": "two" } } } } })").empty());
	}
	SECTION("a jurisdiction's presenterParams")
	{
		CHECK(Try(w, R"({ "jurisdictions": { "skyrim:whiterun": { "presenterParams": { "courtroom": "Magistrate.esp|0x812" } } } })").empty());
		CHECK_FALSE(Try(w, R"({ "jurisdictions": { "skyrim:whiterun": { "presenterParams": { "room": "Magistrate.esp|0x812" } } } })").empty());
		CHECK_FALSE(Try(w, R"({ "jurisdictions": { "skyrim:whiterun": { "presenterParams": { "courtroom": 5 } } } })").empty());
	}
}

TEST_CASE("PRM-03: GetParamFloat of a response's param during its encounter gives the law's value, worked out when read; 0 when unset or no running encounter has it", "[params]")
{
	World w(LawFile::kRealism);
	RealismArrest(w);
	CHECK(w.core.GetParamFloat("guards:bribe", "price") == 300);  // 300 * incidents('')
	w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));
	CHECK(w.core.GetParamFloat("guards:bribe", "price") == 600);

	SECTION("unset")
	{
		w.Law(R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": null } } } } })", true);
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 0);
	}
	SECTION("no running encounter has that response")
	{
		w.core.CancelEncounter("guards:arrest");
		REQUIRE(w.core.GetRunningEncounter().empty());
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 0);
	}
}

TEST_CASE("PRM-04: GetParamFloat of an encounter's param gives the value the rule that began it sets, worked out when read; 0 once the law drops the rule", "[params]")
{
	World w(LawFile::kRealism);
	w.game.npcs.push_back(Npc{ .id = kHunter, .factions = { kHunters } });
	w.ReportCrime("skyrim:murder", kWhiterun);
	w.Advance(7);
	REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");  // realism's hunt
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 1);
	w.ReportCrime("skyrim:murder", kWhiterun);
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 2);
	for (int i = 0; i < 4; ++i) {
		w.ReportCrime("skyrim:murder", kWhiterun);
	}
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 5);  // six murders

	w.Law(R"({ "enforcement": { "realism:whiterun": { "hunt": null } } })", true);
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 0);
}

TEST_CASE("PRM-05: GetParamForm of the presenter's param during custody gives the custody's jurisdiction's presenterParams value", "[params]")
{
	World w(LawFile::kRealism);

	SECTION("Whiterun sets the courtroom")
	{
		w.ReportCrime("skyrim:assault", kWhiterun);
		REQUIRE(w.Custody(kWhiterun));
		REQUIRE(w.core.GetCustody() == "magistrate:court");
		CHECK(w.core.GetParamForm("magistrate:court", "courtroom") == kCourtroom);
	}
	SECTION("a jurisdiction without it: none")
	{
		w.Law(R"({ "jurisdictions": { "skyrim:haafingar": { "presenter": "magistrate:court" } } })", true);
		w.ReportCrime("skyrim:assault", kHaafingar);
		REQUIRE(w.Custody(kHaafingar));
		REQUIRE(w.core.GetCustody() == "magistrate:court");
		CHECK(w.core.GetParamForm("magistrate:court", "courtroom") == 0);
		CHECK(w.core.GetParamFloat("magistrate:court", "courtroom") == 0);
	}
}

TEST_CASE("PRM-06: responses' when and the params of encounters, responses and presenters read offender, enforcer, jurisdiction, record, the log and the charges, not incident, charge or sentence", "[params]")
{
	World w(LawFile::kRealism);
	// The expression as a response's when, a response's param, an enforcement rule's param and a presenter's param: each change's error.
	const auto errors = [&](std::string_view a_expression) {
		return std::vector<std::string>{
			Try(w, std::format(R"({{ "encounters": {{ "guards:arrest": {{ "responses": {{ "guards:bribe": {{ "when": "{}" }} }} }} }} }})", a_expression)),
			Try(w, std::format(R"({{ "encounters": {{ "guards:arrest": {{ "responses": {{ "guards:bribe": {{ "params": {{ "price": "{}" }} }} }} }} }} }})", a_expression)),
			Try(w, std::format(R"({{ "enforcement": {{ "realism:whiterun": {{ "hunt": {{ "params": {{ "gang": "{}" }} }} }} }} }})", a_expression)),
			Try(w, std::format(R"({{ "jurisdictions": {{ "skyrim:whiterun": {{ "presenterParams": {{ "courtroom": "{}" }} }} }} }})", a_expression))
		};
	};

	for (const auto* read : { "=offender.gold", "=enforcer.level", "=jurisdiction.is('skyrim:whiterun')", "=incidents('')",
			 "=record.charges('realism:theft', 30)", "=record.charges_here('skyrim:theft')", "=days_since('guards:resist')",
			 "=charges('skyrim:murder')" }) {
		INFO(read);
		for (const auto& error : errors(read)) {
			CHECK(error.empty());
		}
	}
	for (const auto* refused : { "=incident.unitValue", "=incident.days", "=charge.days", "=sentence.value('skyrim:fine', 'gold')",
			 "=sentence.has('skyrim:fine')" }) {
		INFO(refused);
		for (const auto& error : errors(refused)) {
			CHECK_FALSE(error.empty());
		}
	}
}

TEST_CASE("PRM-08: int and bool params are read with GetParamFloat: Vanilla's moveAfterPaying in custody", "[params]")
{
	World w;

	SECTION("Whiterun: 1")
	{
		w.Necklace();
		REQUIRE(w.Custody(kWhiterun));
		CHECK(w.core.GetParamFloat("guards:conversation", "moveAfterPaying") == 1);
	}
	SECTION("the Orc strongholds: 0")
	{
		w.ReportCrime("skyrim:theft", kOrcs, Theft(1, 300));
		REQUIRE(w.Custody(kOrcs));
		CHECK(w.core.GetParamFloat("guards:conversation", "moveAfterPaying") == 0);
	}
}
