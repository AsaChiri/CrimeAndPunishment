// SPDX-License-Identifier: GPL-3.0-or-later
#include "CnP.h"
#include "CrimeHelpers.h"

#include <GameTest/GameTest.h>

using namespace GameTest;
using namespace cnp_game_tests;

namespace
{
	// Built from tests/game/plugin and tests/game/papyrus.
	constexpr auto kTestPlugin = "CnPGameTests.esp";
	constexpr RE::FormID kModEventCount = 0x800;
	constexpr RE::FormID kModEventIncident = 0x801;
	constexpr RE::FormID kModEventSender = 0x802;
	constexpr RE::FormID kStoryEventCount = 0x803;
	constexpr RE::FormID kStoryEventIncident = 0x804;
	constexpr RE::FormID kStoryQuest = 0x806;
	constexpr RE::FormID kListenerReady = 0x808;
	// New games of a large load order keep the scripts busy for minutes.
	constexpr auto kScriptsCatchUp = 3min;

	template <class T>
	T* TestForm(RE::FormID a_localId)
	{
		auto* form = RE::TESDataHandler::GetSingleton()->LookupForm<T>(a_localId, kTestPlugin);
		if (!form) {
			throw Failure(std::format("{} has no form {:X}", kTestPlugin, a_localId));
		}
		return form;
	}

	double Global(RE::FormID a_localId) { return TestForm<RE::TESGlobal>(a_localId)->value; }

	struct Received
	{
		double modEvents;
		double storyEvents;
	};

	Received ReceivedSoFar()
	{
		return OnMain([] { return Received{ Global(kModEventCount), Global(kStoryEventCount) }; });
	}

	void ListenerRegisters()
	{
		const bool listenerRegistered = WaitOnMain([] { return Global(kListenerReady) == 1.0; }, kScriptsCatchUp);
		CHECK(listenerRegistered);
	}

	void IncidentReachesQuests(const HoldNpcs& a_hold)
	{
		// The Story Manager starts the quest only when it isn't running from an earlier incident.
		const bool storyQuestStopped = WaitOnMain([] { return TestForm<RE::TESQuest>(kStoryQuest)->IsStopped(); }, kScriptsCatchUp);
		CHECK(storyQuestStopped);
		const auto before = ReceivedSoFar();
		Committed crime;
		Scene(a_hold, 1, [&](const auto& a_npcs) {
			const auto victim = a_npcs[0];
			crime = Commit("skyrim:pickpocket", CrimeType::kPickpocket, a_hold, victim,
				[victim] { PickpocketAlarm(Player(), ActorOf(victim), RE::TESForm::LookupByID(kGold), 1); });
		});
		if (!crime.incident) {
			return;  // Commit's checks failed
		}
		const auto incident = static_cast<double>(crime.incident);
		const auto faction = static_cast<double>(a_hold.hold.crimeFaction);

		const bool scriptReceivesIncident =
			WaitOnMain([&] { return Global(kModEventCount) > before.modEvents && Global(kModEventIncident) == incident; }, kScriptsCatchUp);
		UNSCOPED_INFO(std::format("incident {}, the script has {}", crime.incident, OnMain([] { return Global(kModEventIncident); })));
		CHECK(scriptReceivesIncident);
		UNSCOPED_INFO(std::format("{} ({:X})", a_hold.hold.name, a_hold.hold.crimeFaction));
		const auto sender = OnMain([] { return Global(kModEventSender); });
		CHECK(sender == faction);

		const bool storyQuestReceivesIncident =
			WaitOnMain([&] { return Global(kStoryEventCount) > before.storyEvents && Global(kStoryEventIncident) == incident; }, kScriptsCatchUp);
		UNSCOPED_INFO(std::format("incident {}, the quest has {}", crime.incident, OnMain([] { return Global(kStoryEventIncident); })));
		CHECK(storyQuestReceivesIncident);
	}
}

TEST_CASE("events: CnP_IncidentRecorded reaches a quest's script and the Story Manager, also after a load", "[T2]")
{
	const bool testPluginLoaded = OnMain([] { return IsPluginLoaded(kTestPlugin); });
	REQUIRE(testPluginLoaded);
	GodMode();
	ImportLaw("Vanilla");
	// A hold that the other tests leave alone.
	const auto hold = OnMain([] { return FindNpcs(); })[7];
	{
		INFO("before a load");
		ListenerRegisters();
		IncidentReachesQuests(hold);
	}

	// The law, the quests and their registrations for events come from the save.
	SaveAndLoad();
	INFO("after a load");
	CHECK_FALSE(ReadLog("CrimeAndPunishment.log").contains("CnP stopped for this session"));
	GodMode();
	ListenerRegisters();
	IncidentReachesQuests(OnMain([] { return FindNpcs(); })[7]);
}
