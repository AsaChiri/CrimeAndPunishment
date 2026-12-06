// SPDX-License-Identifier: GPL-3.0-or-later
#include "CnP.h"
#include "CrimeHelpers.h"

#include <GameTest/GameTest.h>

#include <map>
#include <regex>

using namespace GameTest;
using namespace cnp_game_tests;

namespace
{
	constexpr std::array kHooks{ "H1 steal alarm", "H1 pickpocket alarm", "H1 assault alarm", "H1 murder alarm", "H1 trespass alarm", "H1 werewolf alarm",
		"H2 ReportCrimeAddBounty" };

	// GodMode: NPCs who turn hostile can't end the run.
	std::vector<HoldNpcs> WithTheVanillaLaw()
	{
		GodMode();
		const bool esmLoaded = OnMain([] { return IsPluginLoaded("CrimeAndPunishment.esm"); });
		CHECK(esmLoaded);
		ImportLaw("Vanilla");
		const auto holds = OnMain([] { return FindNpcs(); });
		BeSeen(holds[0]);
		return holds;
	}

	// The report lines of Vanilla Reports' log, by incident: how many, and the fields of the last.
	std::map<std::uint32_t, std::pair<int, std::string>> ReportsByIncident(const std::string& a_log)
	{
		const std::regex line(R"((\S+) record \d+ reported to CnP as incident (\d+)(?: with ([^\r\n]*))?)");
		std::map<std::uint32_t, std::pair<int, std::string>> reports;
		for (auto it = std::sregex_iterator(a_log.begin(), a_log.end(), line); it != std::sregex_iterator(); ++it) {
			auto& [count, fields] = reports[static_cast<std::uint32_t>(std::stoul((*it)[2].str()))];
			++count;
			fields = (*it)[3].str();
		}
		return reports;
	}

	void CheckReportedOnce(const std::vector<Committed>& a_committed)
	{
		const auto reports = ReportsByIncident(ReadLog("VanillaReports.log"));
		for (const auto& crime : a_committed) {
			if (!crime.incident) {
				continue;
			}
			INFO(std::format("{}, incident {}", crime.crime, crime.incident));
			const auto it = reports.find(crime.incident);
			const int reportLines = it == reports.end() ? 0 : it->second.first;
			CHECK(reportLines == 1);
			if (!crime.fields.empty() && it != reports.end()) {
				CHECK(it->second.second == crime.fields);
			}
		}
	}

	void EachCrime(const std::vector<HoldNpcs>& a_holds, std::vector<Committed>& a_committed)
	{
		auto* gold = RE::TESForm::LookupByID(kGold);
		Scene(a_holds[1], 1, [&](const auto& a_npcs) {
			const auto witness = a_npcs[0];
			a_committed.push_back(Commit("skyrim:pickpocket", CrimeType::kPickpocket, a_holds[1], witness,
				[witness, gold] { PickpocketAlarm(Player(), ActorOf(witness), gold, 1); }));
		});
		Scene(a_holds[2], 1, [&](const auto& a_npcs) { a_committed.push_back(Steal(a_holds[2], a_npcs[0])); });
		Scene(a_holds[3], 1, [&](const auto& a_npcs) {
			const auto witness = a_npcs[0];
			a_committed.push_back(Commit("skyrim:trespass", CrimeType::kTrespass, a_holds[3], witness,
				[witness] { CallPapyrus(ActorOf(witness), "Actor", "SendTrespassAlarm", static_cast<RE::Actor*>(Player())); }));
		});
		Scene(a_holds[4], 2, [&](const auto& a_npcs) {
			const auto victim = a_npcs[0];
			const auto witness = a_npcs[1];
			a_committed.push_back(
				Commit("skyrim:assault", CrimeType::kAttack, a_holds[4], witness, [victim] { CallPapyrus(ActorOf(victim), "Actor", "SendAssaultAlarm"); }));
		});
		Scene(a_holds[5], 2, [&](const auto& a_npcs) {
			const auto witness = a_npcs[0];
			const auto victim = a_npcs[1];
			a_committed.push_back(Commit("skyrim:murder", CrimeType::kMurder, a_holds[5], witness,
				[victim] { CallPapyrus(ActorOf(victim), "Actor", "Kill", static_cast<RE::Actor*>(Player())); }));
			const auto state = OnMain([victim] {
				auto* actor = ActorOf(victim);
				const auto killer = actor ? actor->GetActorRuntimeData().myKiller.get() : nullptr;
				return std::format("the victim is {}, killed by {}", actor && actor->IsDead() ? "dead" : "alive",
					killer.get() == Player() ? "the player" : killer ? "another"
																	 : "no one");
			});
			logger::info("murder: {}", state);
		});
		Scene(a_holds[6], 1, [&](const auto& a_npcs) {
			const auto witness = a_npcs[0];
			a_committed.push_back(
				Commit("skyrim:werewolf", CrimeType::kWerewolf, a_holds[6], witness, [witness] { WerewolfAlarm(ActorOf(witness), Player()); }));
		});
	}
}

// The engine takes a crime back when every witness dies soon after it (docs/research/vanilla-crime-system.md §3).
TEST_CASE("crimes: a theft whose only witness dies right after it is withdrawn and pardoned", "[T3]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[0];
	Committed crime;
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto witness = a_npcs[0];
		crime = Steal(hold, witness);
		OnMain([witness] { CallPapyrus(ActorOf(witness), "Actor", "Kill", static_cast<RE::Actor*>(nullptr)); return true; });
		const auto faction = hold.hold.crimeFaction;
		const auto before = crime.goldBefore;
		const auto killed = Clock::now();
		const bool engineTakesBountyBack = WaitOnMain([faction, before] { return Gold(faction) == before; }, 1min);
		const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - killed).count();
		const auto state = OnMain([witness, faction] {
			auto* actor = ActorOf(witness);
			return std::format("the witness is {}; {} gold now; {}", actor && actor->IsDead() ? "dead" : "alive", Gold(faction), RecordOf(CrimeType::kSteal));
		});
		UNSCOPED_INFO(std::format("{} gold before the crime, {} after it; after {} s {}", before, crime.goldAfter, seconds, state));
		CHECK(engineTakesBountyBack);
	});
	CheckReportedOnce({ crime });
	if (crime.incident) {
		const bool vanillaReportsPardons = ReadLog("VanillaReports.log").contains(std::format("withdrawn: incident {} pardoned", crime.incident));
		CHECK(vanillaReportsPardons);
	}
}

TEST_CASE("crimes: each crime the engine reports reaches CnP once, through CnP's hooks and Vanilla Reports", "[T1][T2][T3]")
{
	const auto holds = WithTheVanillaLaw();
	const auto eventMark = EventMark();
	const auto modEventsBefore = ModEventCount("CnP_IncidentRecorded");
	std::vector<Committed> committed;
	EachCrime(holds, committed);

	// With the Vanilla law, a charge makes enforcement rules apply.
	const bool enforcementChanged = !EventsSince(eventMark, CnP::API::EventType::kEnforcementChanged).empty();
	CHECK(enforcementChanged);
	const auto incidents = static_cast<std::size_t>(std::ranges::count_if(committed, [](const Committed& a_crime) { return a_crime.incident != 0; }));
	const auto incidentModEvents = ModEventCount("CnP_IncidentRecorded") - modEventsBefore;
	CHECK(incidentModEvents == incidents);

	const auto cnp = ReadLog("CrimeAndPunishment.log");
	for (const auto* hook : kHooks) {
		INFO(hook);
		CHECK(cnp.contains(std::format("hook {} (", hook)));
	}
	CHECK_FALSE(cnp.contains("CnP stopped for this session"));
	CHECK_FALSE(cnp.contains("CrimeAndPunishment.esm isn't loaded"));
	CheckReportedOnce(committed);
}
