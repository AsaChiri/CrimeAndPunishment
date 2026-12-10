// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kEastmarchGuard = 0xC1;
	constexpr FormID kNpcWithoutCrimeFaction = 0xF1;

	const Handler& PresenterHandler(const World& a_world, std::string_view a_presenter)
	{
		return a_world.core.GetDefinitions().Presenter(a_presenter)->handler;
	}
}

TEST_CASE("SubmitTo during an encounter gives custody of its jurisdiction, whoever the NPC is; the encounter ends with 1", "[custody]")
{
	SpecWorld w;
	w.game.AddGuard(kFarWhiterunGuard, kWhiterun, 5000).available = false;
	w.game.AddGuard(kRiftGuard, kRift, 5000).available = false;
	w.Steal(kRift, 10);
	Arrest(w, kWhiterun);

	FormID npc = 0;
	SECTION("the enforcer")
	{
		npc = kGuard;
	}
	SECTION("another guard")
	{
		npc = kFarWhiterunGuard;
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

TEST_CASE("SubmitTo without an encounter gives custody of the NPC's crime faction's jurisdiction", "[custody]")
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
		REQUIRE(w.core.GetRunningEncounter().empty());
		CHECK(w.core.SubmitTo(kEastmarchGuard));
		CHECK(w.InCustody(kEastmarch));
	}
}

TEST_CASE("submitting clears the encounter's alias and fills the presenter's with the NPC submitted to, in one step; a presenter without an alias gets nothing", "[custody]")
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
		w.game.AddGuard(kFarWhiterunGuard, kWhiterun, 5000).available = false;
		Arrest(w);
		w.game.calls.clear();
		REQUIRE(w.core.SubmitTo(kFarWhiterunGuard));
		CHECK(w.game.CallsOf("move").size() == 1);
		CHECK(w.game.CallsOf("fill").empty());
		CHECK(w.game.AliasRef(EncounterHandler(w, "guards:arrest")) == 0);
		CHECK(w.game.AliasRef(PresenterHandler(w, "guards:conversation")) == kFarWhiterunGuard);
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

TEST_CASE("GetCustody gives the custody's presenter, or nothing", "[custody]")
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

TEST_CASE("custody ends when the sentence is accepted, the presenter ends it, its timeout runs out, or nothing is left to sentence", "[custody]")
{
	SpecWorld w;
	w.game.AddGuard(kGuard, kWhiterun).available = false;
	w.Steal(kWhiterun, 10);
	REQUIRE(w.core.SubmitTo(kGuard));

	SECTION("the sentence is accepted")
	{
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence()));
	}
	SECTION("EndCustody(presenter)")
	{
		w.core.EndCustody("guards:conversation");
	}
	SECTION("the presenter's timeout of 1 hour")
	{
		w.Advance(0.99 * kHour);
		CHECK(w.core.GetCustody() == "guards:conversation");
		w.Advance(0.01 * kHour + kSecond);
	}
	SECTION("nothing left to sentence")
	{
		w.core.Pardon(kWhiterun, "");
	}

	CHECK(w.core.GetCustody().empty());
}

TEST_CASE("the presenter's alias is cleared when custody ends, at the latest when its timeout runs out", "[custody]")
{
	SpecWorld w;
	w.game.AddGuard(kGuard, kWhiterun).available = false;
	w.Steal(kWhiterun, 10);
	REQUIRE(w.core.SubmitTo(kGuard));
	const auto& presenter = PresenterHandler(w, "guards:conversation");
	REQUIRE(w.game.AliasRef(presenter) == kGuard);

	SECTION("the sentence is accepted")
	{
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence()));
	}
	SECTION("EndCustody(presenter)")
	{
		w.core.EndCustody("guards:conversation");
	}
	SECTION("its timeout")
	{
		w.Advance(0.99 * kHour);
		CHECK(w.game.AliasRef(presenter) == kGuard);
		w.Advance(0.01 * kHour + kSecond);
	}
	SECTION("nothing left to sentence")
	{
		w.core.Pardon(kWhiterun, "");
	}

	CHECK(w.game.AliasRef(presenter) == 0);
}

TEST_CASE("SubmitTo returns false and does nothing for an NPC of no jurisdiction, in custody, while punished, or with nothing to sentence; a failed fine due is enough", "[custody]")
{
	SpecWorld w(InEveryJurisdiction(R"x({ "s:theft": { "when": "=global('0x801~Favor.esp') == 0" } })x"));
	w.game.AddGuard(kRiftGuard, kRift).available = false;

	SECTION("an NPC that stands for no jurisdiction")
	{
		w.game.npcs.push_back(Npc{ .id = kNpcWithoutCrimeFaction });
		w.Steal(kWhiterun, 10);
		CHECK_FALSE(w.core.SubmitTo(kNpcWithoutCrimeFaction));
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
		w.game.globals[kFavorDone] = 1;
		w.core.Update();
		REQUIRE(w.Charged(kRift) == 0);
		REQUIRE(w.Known(kRift, "skyrim:theft") > 0);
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
