// SPDX-License-Identifier: GPL-3.0-or-later
// The crimes the engine reports, which Vanilla Reports reports to CnP as the original game adds a bounty then (docs/design/03 §3.1, §5.3).
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

#include <map>
#include <regex>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	// The test plugin's globals that its quest for the Story Manager's crime gold event sets.
	constexpr RE::FormID kCrimeGoldEventCount = 0x809;
	constexpr RE::FormID kCrimeGoldEventAmount = 0x80A;
	constexpr RE::FormID kCrimeGoldEventCrime = 0x80B;
	constexpr RE::FormID kCrimeGoldEventFaction = 0x80C;

	// The hooks that the crimes reach; CrimeGold.cpp and Guards.cpp check the others.
	constexpr std::array kHooks{ "H1 steal alarm", "H1 pickpocket alarm", "H1 assault alarm", "H1 murder alarm", "H1 trespass alarm", "H1 werewolf alarm",
		"H1 StartAlarm", "H2 ReportCrimeAddBounty", "H3 ModCrimeGoldValue", "H4 GetCrimeGoldValue", "H6 withdrawal", "H12 DebugNotification", "Papyrus native call" };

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

TEST_CASE("a crime the player commits before a witness is reported to CnP once: a theft, pickpocketing, trespass, an assault, a murder and a werewolf "
		  "sighting",
	"[reports]")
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

TEST_CASE("an act no one witnesses isn't reported", "[reports]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[2];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	auto* gold = RE::TESForm::LookupByID(kGold);

	// No NPC is in the cell.
	const auto mark = EventMark();
	const auto item = OnMain([gold] { return Place(gold->As<RE::TESBoundObject>(), 40.0f, 0.0f); });
	auto* owner = hold.npcs.front();
	OnMain([item, gold, owner] {
		item.get()->SetOwner(owner);
		Player()->StealAlarm(item.get().get(), gold, 1, 1, owner, false);
		return true;
	});
	std::this_thread::sleep_for(10s);
	CHECK(EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty());
	OnMain([item] {
		Remove(item);
		return true;
	});
	Pardon(faction);
}

// The owner's warning keeps the record of a theft on the owner, unreported. The engine reports it as the owner's alarm ends (37474,
// Actor::EndInterruptPackage), unless the player put the item back, and marks it reported after a warning (docs/research/vanilla-crime-system.md §1,
// §3, §9).
TEST_CASE("a stolen item kept after the owner's warning is reported as the warning ends", "[reports]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[7];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	auto* gold = RE::TESForm::LookupByID(kGold);
	Committed crime{ .crime = "skyrim:theft" };
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto owner = a_npcs[0];
		const auto item = OnMain([gold, owner] {
			const auto handle = Place(gold->As<RE::TESBoundObject>(), 40.0f, 0.0f);
			handle.get()->SetOwner(ActorOf(owner)->GetActorBase());
			return handle;
		});
		const auto mark = EventMark();
		OnMain([item, gold, owner] {
			Player()->StealAlarm(item.get().get(), gold, 1, 1, ActorOf(owner)->GetActorBase(), true);
			return true;
		});
		const auto warned = OnMain([owner] { return WarnedRecords(ActorOf(owner)); });
		REQUIRE(warned.size() == 1);
		// The warning ends by itself, as the owner turns to the player; otherwise, the test ends it.
		if (!WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty(); }, 10s)) {
			OnMain([owner] {
				ActorOf(owner)->EndInterruptPackage(false);
				return true;
			});
			WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty(); }, 10s);
		}
		std::this_thread::sleep_for(3s);  // a second report would come within this
		const auto record = OnMain([owner] { return WarnedRecords(ActorOf(owner)); });
		REQUIRE(record.size() == 1);
		CHECK(record.front().number == warned.front().number);
		CHECK(record.front().reportedAfterWarning);
		const auto incidents = EventsSince(mark, CnP::API::EventType::kIncidentRecorded, crime.crime);
		REQUIRE(incidents.size() == 1);
		CHECK(incidents.front().sender == faction);
		crime.incident = static_cast<std::uint32_t>(incidents.front().number);
		CHECK(ReadLog("VanillaReports.log").contains(std::format("skyrim:theft record {} reported to CnP as incident {}", record.front().number, crime.incident)));
		OnMain([item] {
			Remove(item);
			return true;
		});
	});
	CheckReportedOnce({ crime });
	Pardon(faction);
}

TEST_CASE("a stolen horse is reported as horse theft, with the horse and its owner", "[reports]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[4];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	auto* horse = OnMain([] { return AHorse(); });
	REQUIRE(horse);
	Committed crime;
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto witness = a_npcs[0];
		const auto [mount, owner] = OnMain([horse, witness] {
			auto* base = ActorOf(witness)->GetActorBase();
			const auto placed = Place(horse, 300.0f, 200.0f);
			placed.get()->SetOwner(base);
			return std::pair{ placed, base->GetFormID() };
		});
		crime = Commit(
			"skyrim:horse_theft", CrimeType::kSteal, hold, witness,
			[mount, horse, witness] { Player()->StealAlarm(mount.get().get(), horse, 1, 0, ActorOf(witness)->GetActorBase(), false); },
			std::format("horse {}, owner {}", horse->GetFormID(), owner));
		OnMain([mount] {
			Remove(mount);
			return true;
		});
	});
	CheckReportedOnce({ crime });
	Pardon(faction);
}

// The engine works out its own bounty from the game's settings and keeps it in its record. Each witness who sees the crime later reports it again
// (37679 from 39631) while that bounty is 0 (docs/research/vanilla-crime-system.md §1, §9). Vanilla Reports knows a crime by its record, which the save
// keeps.
TEST_CASE("a crime is reported once, whatever bounty the game's settings give it, however many of its witnesses report it, also after a load", "[reports]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[6];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	auto* gold = RE::TESForm::LookupByID(kGold);
	Committed crime{ .crime = "skyrim:pickpocket" };
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto witness = a_npcs[0];
		WaitOnMain([witness] { return Detection(ActorOf(witness)) > 0; }, 15s);
		const auto before = OnMain([] { return NewestRecord(CrimeType::kPickpocket); });
		const auto mark = EventMark();
		const auto bountyBefore = OnMain([&] {
			const auto had = SetPickpocketBounty(faction, 0);
			PickpocketAlarm(Player(), ActorOf(witness), gold, 1);
			return had;
		});
		const bool reported = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty(); }, 10s);
		const auto [record, state] = OnMain([faction, bountyBefore] {
			SetPickpocketBounty(faction, bountyBefore);
			return std::pair{ NewestRecord(CrimeType::kPickpocket), RecordOf(CrimeType::kPickpocket) };
		});
		INFO(state);
		REQUIRE(record);
		REQUIRE((!before || record->number != before->number));
		CHECK(record->amount == 0);
		REQUIRE(reported);
		const auto incidents = EventsSince(mark, CnP::API::EventType::kIncidentRecorded, crime.crime);
		REQUIRE(incidents.size() == 1);
		CHECK(incidents.front().sender == faction);
		crime.incident = static_cast<std::uint32_t>(incidents.front().number);

		// A witness reports it again: the player's witness, as the engine's late witnesses do, before and after a load.
		const auto witnessId = OnMain([witness] { return ActorOf(witness)->GetFormID(); });
		const auto reportedAgain = [&] {
			const auto again = EventMark();
			OnMain([&] {
				ReportAgain(CrimeType::kPickpocket, record->number, RE::TESForm::LookupByID<RE::Actor>(witnessId));
				return true;
			});
			std::this_thread::sleep_for(5s);  // a second report would come within this
			return !EventsSince(again, CnP::API::EventType::kIncidentRecorded).empty();
		};
		CHECK_FALSE(reportedAgain());
		// Saved with the witness alive; the scene can't remove it after the load, which makes new references.
		SaveAndLoad();
		const auto kept = OnMain([&] { return HasRecord(CrimeType::kPickpocket, record->number); });
		REQUIRE(kept);
		CHECK_FALSE(reportedAgain());
		OnMain([witness = witnessId] {
			if (auto* actor = RE::TESForm::LookupByID<RE::Actor>(witness)) {
				actor->Disable();
				actor->SetDelete(true);
			}
			return true;
		});
	});
	CheckReportedOnce({ crime });
	Pardon(faction);
}

// The engine takes a crime back when every witness dies soon after it (docs/research/vanilla-crime-system.md §3).
TEST_CASE("killing the only witness right after a theft takes the crime back, as in the original game, and its incident is pardoned", "[reports]")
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
	// The withdrawal takes the bounty off.
	const bool removeHookSees = ReadLog("CrimeAndPunishment.log").contains("hook H3 RemoveCrimeGoldValue (");
	CHECK(removeHookSees);
}

// CnP leaves the engine's record of the crime as the original game fills it in, so that the engine's own uses of it, such as its Story Manager event,
// see what they would in the original game (docs/design/03 §5.3).
TEST_CASE("a crime whose witnesses live stays charged past the time in which the engine takes a crime back; the engine's record keeps its own bounty, which "
		  "its Story Manager crime gold event carries",
	"[reports]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[1];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	auto* gold = RE::TESForm::LookupByID(kGold);
	const auto eventsBefore = OnMain([] { return Global(kCrimeGoldEventCount); });
	Committed crime;
	std::optional<EngineRecord> record;
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto witness = a_npcs[0];
		crime = Commit("skyrim:pickpocket", CrimeType::kPickpocket, hold, witness, [witness, gold] { PickpocketAlarm(Player(), ActorOf(witness), gold, 1); });
		// The witness lives until the record can no longer be withdrawn.
		WaitOnMain(
			[&] {
				record = NewestRecord(CrimeType::kPickpocket);
				return record && record->final;
			},
			3min);
	});
	REQUIRE(record);
	CHECK(record->final);
	const auto bounty = OnMain([faction] { return PickpocketBounty(faction); });
	CHECK(record->amount == bounty);
	CHECK(std::ranges::contains(OnMain([faction] { return Charges(faction); }), crime.incident));

	// The engine sends the event as the record turns final; the test plugin's quest keeps what it carries.
	const bool sent = WaitOnMain(
		[&] {
			return Global(kCrimeGoldEventCount) > eventsBefore && Global(kCrimeGoldEventCrime) == static_cast<double>(CrimeType::kPickpocket) &&
				   Global(kCrimeGoldEventFaction) == faction;
		},
		kScriptsCatchUp);
	INFO(OnMain([] {
		return std::format("the last of {} events: crime {}, faction {:X}, amount {}", Global(kCrimeGoldEventCount), Global(kCrimeGoldEventCrime),
			static_cast<RE::FormID>(Global(kCrimeGoldEventFaction)), Global(kCrimeGoldEventAmount));
	}));
	CHECK(sent);
	CHECK(OnMain([] { return Global(kCrimeGoldEventAmount); }) == bounty);
	Pardon(faction);
}

TEST_CASE("a crime the law turns off isn't recorded, and the engine taking it back pardons nothing", "[reports]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[3];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	const auto open = Report("skyrim:assault", faction);
	SetLaw("/crimes/skyrim:theft", R"({"off":true})");
	auto* gold = RE::TESForm::LookupByID(kGold);
	std::optional<EngineRecord> record;
	bool withdrawn = false;
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto witness = a_npcs[0];
		const auto item = OnMain([gold] { return Place(gold->As<RE::TESBoundObject>(), 40.0f, 0.0f); });
		WaitOnMain([witness] { return Detection(ActorOf(witness)) > 0; }, 15s);
		const auto before = OnMain([] { return NewestRecord(CrimeType::kSteal); });
		OnMain([item, gold, witness] {
			item.get()->SetOwner(ActorOf(witness)->GetActorBase());
			Player()->StealAlarm(item.get().get(), gold, 1, 1, ActorOf(witness)->GetActorBase(), false);
			return true;
		});
		const bool reported = WaitOnMain(
			[&] {
				record = NewestRecord(CrimeType::kSteal);
				return record && (!before || record->number != before->number) && record->amount > 0;
			},
			10s);
		REQUIRE(reported);
		OnMain([witness] {
			CallPapyrus(ActorOf(witness), "Actor", "Kill", static_cast<RE::Actor*>(nullptr));
			return true;
		});
		withdrawn = WaitOnMain([number = record->number] { return !HasRecord(CrimeType::kSteal, number); }, 1min);
		OnMain([item] {
			Remove(item);
			return true;
		});
	});
	CHECK(withdrawn);
	const auto log = ReadLog("VanillaReports.log");
	CHECK(log.contains(std::format("skyrim:theft record {} reported to CnP as incident 0", record->number)));
	CHECK_FALSE(log.contains(std::format("record {} withdrawn", record->number)));
	CHECK(std::ranges::contains(OnMain([faction] { return Charges(faction); }), open));
	ImportLaw("Vanilla");
	Pardon(faction);
}
