// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include "core/Api.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr EventType kEveryEvent[] = { EventType::kIncidentRecorded, EventType::kEnforcementChanged, EventType::kEncounterBegan,
		EventType::kEncounterEnded, EventType::kResponseChosen, EventType::kSentenceAccepted, EventType::kPunishmentEnded,
		EventType::kSentenceDone, EventType::kLawChanged };

	void ArrestInRiftThenChangeLaw(SpecWorld& a_world)
	{
		a_world.game.AddGuard(kRiftGuard, kRift);
		a_world.Steal(kRift, 10);
		REQUIRE(a_world.core.ChooseResponse("guards:arrest", "guards:resist"));
		REQUIRE(a_world.core.SubmitTo(kRiftGuard));
		REQUIRE(a_world.core.AcceptSentence(a_world.core.GetSentence()));
		while (!a_world.core.CurrentPunishment().empty()) {
			a_world.Done();
		}
		REQUIRE(a_world.core.SetLaw("/jurisdictions/s:rift/statutes/s:theft/title", R"("$Theft")").empty());
		for (const auto type : kEveryEvent) {
			INFO(EventName(type));
			REQUIRE(a_world.game.CountEvents(type) > 0);
		}
	}

	double g_cppFunctionValue = 0.0;

	void RegisterCppFunction()
	{
		if (!IsExprFunctionRegistered("eventtests.value")) {
			RegisterExprFunction("eventtests.value", [](const std::vector<double>&, const ExprContext&) { return g_cppFunctionValue; });
		}
	}

	struct Received
	{
		std::uint32_t type = 0;
		FormID sender = 0;
		std::string text;
		double number = 0.0;

		bool operator==(const Received&) const = default;
	};

	struct Listener final : CnP::API::IListener
	{
		void OnEvent(const CnP::API::Event& a_event) noexcept override
		{
			received.push_back({ static_cast<std::uint32_t>(a_event.type), a_event.sender, a_event.text ? a_event.text : "", a_event.number });
		}

		std::vector<Received> received;
	};
}

TEST_CASE("handlers are told once when their encounter, custody or punishment begins, and once when it ends, however it ends", "[events]")
{
	SpecWorld w(MixedStatute("=1"));
	auto& guard = w.game.AddGuard(kGuard, kWhiterun);
	w.ReportCrime("test:vandalism", kWhiterun);
	const auto& definitions = w.core.GetDefinitions();
	const auto encounterQuest = FakeGame::Key(definitions.Encounter("guards:arrest")->handler);
	const auto presenterQuest = FakeGame::Key(definitions.Presenter("guards:conversation")->handler);
	const auto punishmentQuest = FakeGame::Key(definitions.Punishment("test:mixed")->handler);

	SECTION("OnCnPEncounter when the alias is filled, OnCnPEncounterEnded when it ends")
	{
		const auto begun = w.game.CallsOf("encounter");
		REQUIRE(begun.size() == 1);
		CHECK(begun[0].handler == encounterQuest);
		CHECK(begun[0].text == "guards:arrest");
		const auto filled = std::ranges::find_if(w.game.calls, [](const Call& a_call) { return a_call.what == "fill"; });
		const auto told = std::ranges::find_if(w.game.calls, [](const Call& a_call) { return a_call.what == "encounter"; });
		REQUIRE(filled != w.game.calls.end());
		CHECK(filled->npc == kGuard);
		CHECK(filled < told);

		SECTION("the player submitted")
		{
			REQUIRE(w.core.SubmitTo(kGuard));
		}
		SECTION("cancelled by its mod")
		{
			guard.available = false;
			w.core.CancelEncounter("guards:arrest");
			w.core.CancelEncounter("guards:arrest");
		}
		SECTION("cancelled by CnP when its timeout runs out")
		{
			guard.available = false;
			w.Advance(2 * kHour);
		}
		const auto ended = w.game.CallsOf("encounter ended");
		REQUIRE(ended.size() == 1);
		CHECK(ended[0].handler == encounterQuest);
		CHECK(ended[0].text == "guards:arrest");
	}

	SECTION("OnCnPCustody when custody begins, OnCnPCustodyEnded when it ends")
	{
		REQUIRE(w.core.SubmitTo(kGuard));
		guard.available = false;
		const auto begun = w.game.CallsOf("sentencing");
		REQUIRE(begun.size() == 1);
		CHECK(begun[0].handler == presenterQuest);
		CHECK(begun[0].id == kWhiterun);
		CHECK(begun[0].npc == kGuard);

		SECTION("the sentence accepted")
		{
			REQUIRE(w.core.AcceptSentence(w.core.GetSentence()));
		}
		SECTION("EndCustody")
		{
			w.core.EndCustody("guards:conversation");
			w.core.EndCustody("guards:conversation");
		}
		SECTION("its timeout")
		{
			w.Advance(2 * kHour);
		}
		SECTION("nothing left to sentence")
		{
			w.core.Pardon(kWhiterun, "");
		}
		const auto ended = w.game.CallsOf("custody ended");
		REQUIRE(ended.size() == 1);
		CHECK(ended[0].handler == presenterQuest);
		CHECK(ended[0].id == kWhiterun);
	}

	SECTION("OnCnPPunishment when its turn comes, OnCnPPunishmentEnded when it ends")
	{
		guard.available = false;
		REQUIRE(w.core.SubmitTo(kGuard));
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence()));
		const auto begun = w.game.CallsOf("punishment");
		REQUIRE(begun.size() == 1);
		CHECK(begun[0].handler == punishmentQuest);
		CHECK(begun[0].text == "test:mixed");

		SECTION("done")
		{
			w.core.PunishmentDone("test:mixed", true);
			w.core.PunishmentDone("test:mixed", true);
		}
		SECTION("failed")
		{
			w.core.PunishmentDone("test:mixed", false);
			w.core.PunishmentDone("test:mixed", false);
		}
		SECTION("cleared")
		{
			w.core.ClearPunishmentsDue(kWhiterun, "test:mixed");
			w.core.ClearPunishmentsDue(kWhiterun, "test:mixed");
		}
		const auto ended = w.game.CallsOf("punishment ended");
		REQUIRE(ended.size() == 1);
		CHECK(ended[0].handler == punishmentQuest);
		CHECK(ended[0].text == "test:mixed");
		CHECK(w.game.CallsOf("punishment").size() == 1);
	}
}

TEST_CASE("every event's sender is the jurisdiction's faction, except CnP_LawChanged and CnP_EnforcementChanged, which have none", "[events]")
{
	SpecWorld w;
	ArrestInRiftThenChangeLaw(w);
	for (const auto& event : w.game.events) {
		INFO(EventName(event.type));
		const bool none = event.type == EventType::kLawChanged || event.type == EventType::kEnforcementChanged;
		CHECK(event.jurisdiction == (none ? 0 : kRift));
	}
}

TEST_CASE("CnP_EnforcementChanged is sent when the rules that apply change, and when enforcement begins or stops waiting", "[events]")
{
	SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "forget": { "all": { "afterDays": 1 } } } } })");
	auto& guard = w.game.AddGuard(kGuard, kWhiterun);
	guard.available = false;
	w.Steal(kWhiterun, 10);
	REQUIRE(w.Rules() == std::vector<Id>{ "arrest" });
	const auto changes = [&] { return w.game.CountEvents(EventType::kEnforcementChanged); };
	const auto before = changes();

	SECTION("a law change")
	{
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/enforcement/arrest/when", R"("=false")").empty());
		REQUIRE(w.Rules().empty());
		CHECK(changes() > before);
	}

	SECTION("an incident forgotten")
	{
		w.Advance(1);
		REQUIRE(w.Rules().empty());
		CHECK(changes() > before);
	}

	SECTION("enforcement begins waiting, then stops")
	{
		guard.available = true;
		w.core.Update();
		REQUIRE(w.core.IsWaiting());
		const auto waiting = changes();
		CHECK(waiting > before);
		guard.available = false;
		w.core.CancelEncounter("guards:arrest");
		REQUIRE_FALSE(w.core.IsWaiting());
		CHECK(changes() > waiting);
	}
}

TEST_CASE("C++ listeners get every event in full, filtered by their EventMask", "[events]")
{
	SpecWorld w;
	cnp::Api api(w.core);
	Listener all;
	Listener some;
	api.Listen(&all, CnP::API::kAllEvents);
	api.Listen(&some, CnP::API::MaskOf(CnP::API::EventType::kIncidentRecorded) | CnP::API::MaskOf(CnP::API::EventType::kLawChanged));
	const auto from = w.game.events.size();
	ArrestInRiftThenChangeLaw(w);

	std::vector<Received> sent;
	std::vector<Received> wanted;
	for (std::size_t i = from; i < w.game.events.size(); ++i) {
		const auto& event = w.game.events[i];
		const Received received{ static_cast<std::uint32_t>(event.type), event.jurisdiction, event.text, event.number };
		sent.push_back(received);
		if (event.type == EventType::kIncidentRecorded || event.type == EventType::kLawChanged) {
			wanted.push_back(received);
		}
	}
	CHECK(all.received == sent);
	CHECK(some.received == wanted);
}

TEST_CASE("charges and enforcement are worked out again when an incident or the law changes, when a mod asks, and on the tick", "[events]")
{
	SECTION("an incident reported, then pardoned")
	{
		SpecWorld w;
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		CHECK(w.Charged(kWhiterun) == 1);
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		w.core.Pardon(kWhiterun, "");
		CHECK(w.Charged(kWhiterun) == 0);
		CHECK(w.core.GetRunningEncounter().empty());
	}

	SECTION("the law changed")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 10);
		REQUIRE(w.Applies("arrest"));
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft", "null").empty());
		CHECK(w.Charged(kWhiterun) == 0);
		CHECK(w.Rules().empty());
	}

	SECTION("a mod asks: for the charges, and for an encounter")
	{
		SpecWorld w(R"x({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": "=global('TGCrimeWhiterunTaken') == 1" } } } } })x");
		w.game.AddGuard(kGuard, kWhiterun).available = false;
		w.Steal(kWhiterun, 10);
		REQUIRE(w.Charged(kWhiterun) == 0);
		w.game.globals[kTGWhiterun] = 1;
		CHECK(w.Charged(kWhiterun) == 1);
		CHECK(w.core.RequestEncounter(kGuard) == "guards:arrest");
	}

	SECTION("on the tick: days_since(...) crossing 1")
	{
		SpecWorld w(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "when": "=days_since('guards:arrest') >= 1" } } } } })x");
		auto& guard = w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		guard.available = false;
		w.core.CancelEncounter("guards:arrest");
		guard.available = true;
		w.Advance(0.99);
		CHECK(w.core.GetRunningEncounter().empty());
		w.Advance(0.02);
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}

	SECTION("on the tick: away() turning true")
	{
		SpecWorld w(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "when": "=away()" } } } } })x");
		w.game.present.insert(kWhiterun);
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());
		w.game.present.clear();
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}

	SECTION("on the tick: afterDays passing")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "forget": { "all": { "afterDays": 1 } } } } })");
		w.Steal(kWhiterun, 10);
		w.Advance(0.99);
		REQUIRE(w.Charged(kWhiterun) == 1);
		w.Advance(0.02);
		CHECK(w.Charged(kWhiterun) == 0);
		CHECK(w.Rules().empty());
	}

	SECTION("on the tick: a C++ function's value changing")
	{
		RegisterCppFunction();
		g_cppFunctionValue = 0.0;
		SpecWorld w(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "when": "=eventtests.value() > 0" } } } } })x");
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());
		g_cppFunctionValue = 1.0;
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		g_cppFunctionValue = 0.0;
	}

	SECTION("on the tick: a global variable changing")
	{
		SpecWorld w(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "when": "=global('TGCrimeWhiterunTaken') == 1" } } } } })x");
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());
		w.game.globals[kTGWhiterun] = 1;
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}
}
