// SPDX-License-Identifier: GPL-3.0-or-later
// Guards come for the player through CnP: where the engine would arrest the player, CnP begins the encounter that the law's enforcement rules give
// that guard, and CnP also begins encounters itself with a loaded guard that a rule matches.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"
#include "bridge/Addresses.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

#include <regex>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr auto kOwnHudLine = "CnP Game Tests: a line on the HUD";
	// The original game's arrest conversation, which Vanilla Scenes stops.
	constexpr RE::FormID kGameArrestQuest = 0x267EB;  // DialogueCrimeGuards

	struct ActorSeen
	{
		bool alarmed = false;
		bool inCombat = false;
		bool hostile = false;
		float distance = 0.0f;  // in a sample; when merged, the closest
		bool alarmedNow = false;
		std::string alarms;  // when merged: when the alarm began and ended, how far from the player, and the crime gold then
	};

	struct Seen
	{
		std::vector<ActorSeen> guards;
		std::vector<ActorSeen> bystanders;
		bool enemy = false;
		std::size_t samples = 0;
	};

	std::vector<ActorSeen> Sample(const std::vector<RE::ObjectRefHandle>& a_actors)
	{
		std::vector<ActorSeen> seen;
		for (const auto& handle : a_actors) {
			auto* actor = ActorOf(handle);
			seen.push_back(actor ? ActorSeen{ .alarmed = actor->IsAlarmed(),
									   .inCombat = actor->IsInCombat(),
									   .hostile = actor->IsHostileToActor(Player()),
									   .distance = actor->GetPosition().GetDistance(Player()->GetPosition()) }
								 : ActorSeen{});
		}
		return seen;
	}

	void Merge(std::vector<ActorSeen>& a_into, const std::vector<ActorSeen>& a_sample, double a_seconds, std::uint32_t a_crimeGold)
	{
		if (a_into.size() < a_sample.size()) {
			a_into.resize(a_sample.size(), ActorSeen{ .distance = FLT_MAX });
		}
		for (std::size_t i = 0; i < a_sample.size(); ++i) {
			auto& into = a_into[i];
			const auto& now = a_sample[i];
			into.alarmed |= now.alarmed;
			into.inCombat |= now.inCombat;
			into.hostile |= now.hostile;
			into.distance = (std::min)(into.distance, now.distance);
			if (now.alarmed != into.alarmedNow) {
				into.alarms += std::format("{}{} at {:.1f} s, {:.0f} units away, crime gold {}", into.alarms.empty() ? "" : "; ", now.alarmed ? "alarmed" : "calm",
					a_seconds, now.distance, a_crimeGold);
				into.alarmedNow = now.alarmed;
			}
		}
	}

	// Samples the actors on the main thread every 100 ms until it stops.
	class Watch
	{
	public:
		Watch(std::vector<RE::ObjectRefHandle> a_guards, std::vector<RE::ObjectRefHandle> a_bystanders, RE::FormID a_faction) :
			_thread([this, guards = std::move(a_guards), bystanders = std::move(a_bystanders), a_faction](std::stop_token a_stop) {
				const auto started = Clock::now();
				while (!a_stop.stop_requested()) {
					try {
						const auto [guardsSeen, bystandersSeen, enemy, gold] = OnMain([&] {
							const auto* faction = Faction(a_faction);
							return std::tuple{ Sample(guards), Sample(bystanders), faction && faction->IsPlayerEnemy(), Gold(a_faction) };
						});
						const double seconds = std::chrono::duration<double>(Clock::now() - started).count();
						const std::lock_guard lock(_lock);
						Merge(_seen.guards, guardsSeen, seconds, gold);
						Merge(_seen.bystanders, bystandersSeen, seconds, gold);
						_seen.enemy |= enemy;
						++_seen.samples;
					} catch (const std::exception&) {
						return;
					}
					std::this_thread::sleep_for(100ms);
				}
			})
		{}

		Seen Stop()
		{
			_thread.request_stop();
			_thread.join();
			const std::lock_guard lock(_lock);
			return _seen;
		}

	private:
		std::mutex _lock;
		Seen _seen;
		std::jthread _thread;
	};

	RE::BGSRefAlias* EnforcerAlias()
	{
		auto* quest = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESQuest>(0x800, "VanillaScenes.esp");  // guards:arrest
		if (!quest) {
			return nullptr;
		}
		for (auto* alias : quest->aliases) {
			if (alias && alias->aliasName == "Enforcer") {
				return skyrim_cast<RE::BGSRefAlias*>(alias);
			}
		}
		return nullptr;
	}

	// A pickpocketing that a_hold's NPC sees, with two of its guards a_distance away; then what the guards do until a_until or a minute has passed.
	struct Arrest
	{
		Committed crime;
		Seen seen;
		bool until = false;
		std::vector<std::pair<bool, bool>> inCombatAndTalking;  // per guard, at the end: in combat, speaking the original game's arrest lines
		std::vector<bool> alarmed;                              // per guard, at the end
		std::vector<RE::FormID> guardIds;
		RE::FormID enforcer = 0;  // in guards:arrest's alias
	};

	Arrest PickpocketBeforeGuards(const HoldNpcs& a_hold, float a_distance, const std::function<bool()>& a_until)
	{
		Arrest arrest;
		const std::vector guards{ PlaceGuard(a_hold, a_distance, -300.0f), PlaceGuard(a_hold, a_distance, 300.0f) };
		// Guards walk back to their posts: they wait without AI until the crime.
		const auto enableAI = [&](bool a_enable) {
			OnMain([&] {
				for (const auto& guard : guards) {
					ActorOf(guard)->EnableAI(a_enable);
				}
				return true;
			});
		};
		enableAI(false);
		for (const auto& guard : guards) {
			arrest.guardIds.push_back(OnMain([guard] { return ActorOf(guard)->GetFormID(); }));
		}
		Scene(a_hold, 1, [&](const auto& a_npcs) {
			const auto victim = a_npcs[0];
			auto* gold = RE::TESForm::LookupByID(kGold);
			enableAI(true);
			Watch watch(guards, {}, a_hold.hold.crimeFaction);
			arrest.crime = Commit("skyrim:pickpocket", CrimeType::kPickpocket, a_hold, victim,
				[victim, gold] { PickpocketAlarm(Player(), ActorOf(victim), gold, 1); });
			arrest.until = WaitFor(a_until, 60s);
			std::this_thread::sleep_for(3s);  // what would follow: a greeting, a fight
			arrest.seen = watch.Stop();
			for (const auto& seen : arrest.seen.guards) {
				UNSCOPED_INFO(std::format("a guard came within {:.0f} units{}{}; {}", seen.distance, seen.inCombat ? ", fought" : "", seen.hostile ? ", was hostile to the player" : "",
					seen.alarms.empty() ? "never alarmed" : seen.alarms));
			}
			for (const auto& guard : guards) {
				arrest.inCombatAndTalking.push_back(OnMain([guard] {
					const auto* actor = ActorOf(guard);
					const auto* topics = RE::MenuTopicManager::GetSingleton();
					const auto* line = topics ? (topics->currentTopicInfo ? topics->currentTopicInfo : topics->lastTopicInfo) : nullptr;
					const auto* quest = line && line->parentTopic ? line->parentTopic->ownerQuest : nullptr;
					return std::pair{ actor && actor->IsInCombat(), topics && topics->speaker == guard && quest && quest->GetFormID() == kGameArrestQuest };
				}));
				arrest.alarmed.push_back(OnMain([guard] {
					const auto* actor = ActorOf(guard);
					return actor && actor->IsAlarmed();
				}));
				UNSCOPED_INFO(std::format("guard: {}", OnMain([guard] { return Sight(guard); })));
			}
			arrest.enforcer = OnMain([] {
				const auto* alias = EnforcerAlias();
				const auto* npc = alias ? alias->GetActorReference() : nullptr;
				return npc ? npc->GetFormID() : 0;
			});
		});
		Pardon(a_hold.hold.crimeFaction);
		for (const auto& guard : guards) {
			Remove(guard);
		}
		return arrest;
	}

	void CheckNoArrestByTheEngine(const Arrest& a_arrest)
	{
		for (std::size_t i = 0; i < a_arrest.inCombatAndTalking.size(); ++i) {
			INFO(std::format("guard {}", i));
			CHECK_FALSE(a_arrest.inCombatAndTalking[i].first);
			CHECK_FALSE(a_arrest.inCombatAndTalking[i].second);
		}
	}
}

TEST_CASE("guards come for the player after a witnessed crime, and the one that reaches them begins the encounter the law's enforcement rules give it; the "
		  "engine's arrest conversation doesn't start",
	"[guards]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[8];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	const auto mark = EventMark();
	const auto arrest = PickpocketBeforeGuards(hold, 1200.0f, [&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan).empty(); });
	CHECK(arrest.until);
	INFO(std::format("the enforcer {:X}", arrest.enforcer));
	CHECK(std::ranges::contains(arrest.guardIds, arrest.enforcer));
	CheckNoArrestByTheEngine(arrest);
}

// The engine arrests on sight while the faction is an enemy with any bounty. The update that records a
// report begins an encounter with a guard that is already there, so the test places the guard and the engine looks at it in one step.
TEST_CASE("a guard that would arrest the player on sight begins the encounter the law's enforcement rules give it, in place of the engine's arrest",
	"[guards]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[8];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	auto* guardBase = GuardBase(hold);
	OnMain([faction] {
		CallPapyrus(Faction(faction), "Faction", "SetPlayerEnemy", true);
		return true;
	});
	const bool enemy = WaitOnMain([faction] { return Faction(faction)->IsPlayerEnemy(); }, 30s);
	REQUIRE(enemy);
	Report("skyrim:trespass", faction);

	const auto mark = EventMark();
	const auto [guard, guardId, arrests] = OnMain([guardBase] {
		const auto handle = Place(guardBase, 3000.0f, 0.0f);
		auto* actor = ActorOf(handle);
		actor->EnableAI(false);
		const bool wouldArrest = cnp::bridge::addresses::kArrestOnSight.As<bool(RE::Actor*, RE::Actor*)>()(actor, Player());
		return std::tuple{ handle, actor->GetFormID(), wouldArrest };
	});
	CHECK_FALSE(arrests);
	const auto onSight = std::format("{:08X} would arrest the player on sight: CnP begins guards:arrest", guardId);
	const bool began = WaitFor([&] { return CountInLog(onSight) > 0; }, 10s);
	INFO(onSight);
	CHECK(began);
	CHECK(EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").size() == 1);
	const bool inAlias = OnMain([guardId] {
		const auto* alias = EnforcerAlias();
		const auto* enforcer = alias ? alias->GetActorReference() : nullptr;
		return enforcer && enforcer->GetFormID() == guardId;
	});
	CHECK(inAlias);

	Pardon(faction);
	CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterEnded, "guards:arrest").empty(); }, 30s));
	OnMain([faction] {
		CallPapyrus(Faction(faction), "Faction", "SetPlayerEnemy", false);
		return true;
	});
	Remove(guard);
}

TEST_CASE("without an enforcement rule for them, guards come after a witnessed crime as in the original game, and the one that reaches the player "
		  "ends its alarm without an arrest; the engine's bounty line isn't shown",
	"[guards]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[8];
	const auto faction = hold.hold.crimeFaction;
	UNSCOPED_INFO(std::format("{} ({:X})", hold.hold.name, faction));
	SetLaw("/jurisdictions/skyrim:winterhold/enforcement", "{}");
	Pardon(faction);
	const auto addCrimeGold = OnMain([] { return std::string(GameSetting("sAddCrimeGold")->GetString()); });
	const auto hiddenBefore = CountInLog("hid the engine's bounty line");
	constexpr auto kReached = "would arrest the player on reaching them";
	const auto arrestsBefore = CountInLog(kReached);
	const auto mark = EventMark();
	const auto hudMark = HudMark();
	OnMain([] {
		RE::SendHUDMessage::ShowHUDMessage(kOwnHudLine);
		return true;
	});

	// Within the reach of 40076, 500 units: in this cell, alarmed guards further away don't come to the player, also in the original game.
	const auto arrest = PickpocketBeforeGuards(hold, 350.0f, [&] { return CountInLog(kReached) > arrestsBefore; });
	CHECK(arrest.crime.goldAfter == 1);  // CnP's answer, not the engine's bounty
	CHECK(arrest.until);
	CheckNoArrestByTheEngine(arrest);
	CHECK(EventsSince(mark, CnP::API::EventType::kEncounterBegan).empty());
	// 40076 runs for an alarmed actor only: the guard who reached the player was alarmed, and its alarm ended at once, without a greeting.
	const auto log = ReadLog(kCnPLog);
	const std::regex reached(R"(([0-9A-F]{8}) would arrest the player on reaching them)");
	RE::FormID reachedBy = 0;
	for (auto it = std::sregex_iterator(log.begin(), log.end(), reached); it != std::sregex_iterator(); ++it) {
		reachedBy = static_cast<RE::FormID>(std::stoul((*it)[1].str(), nullptr, 16));
	}
	const auto guard = std::ranges::find(arrest.guardIds, reachedBy);
	INFO(std::format("reached by {:X}", reachedBy));
	REQUIRE(guard != arrest.guardIds.end());
	CHECK_FALSE(arrest.alarmed[static_cast<std::size_t>(guard - arrest.guardIds.begin())]);

	const auto lines = HudLinesSince(hudMark);
	std::string shown;
	for (const auto& line : lines) {
		shown += std::format("\"{}\" ", line);
	}
	UNSCOPED_INFO(std::format("the HUD shows {}; the engine's bounty line holds \"{}\"", shown, addCrimeGold));
	CHECK(std::ranges::contains(lines, std::string(kOwnHudLine)));
	CHECK_FALSE(addCrimeGold.empty());
	CHECK(std::ranges::none_of(lines, [&](const std::string& a_line) { return a_line.contains(addCrimeGold); }));
	CHECK(CountInLog("hid the engine's bounty line") > hiddenBefore);
	CheckHooksSee({ "H1 StartAlarm", "H5 arrest on sight", "H7 ConfrontAlarmTarget", "H12 DebugNotification" });
}

// The Vanilla law's rule for the camps' crime factions, which don't arrest: their soldiers who see the player attack. CnP
// begins the attack with the soldier that reaches the player in the engine's alarm. The camps' soldiers are all made from templates, as is the
// victim.
TEST_CASE("soldiers in a Legion or Stormcloak camp fight the player who commits a crime they see, as in the original game: the Vanilla law's "
		  "jurisdiction for the camp's crime faction charges it, and its rule begins the guards' attack",
	"[guards]")
{
	WithTheVanillaLaw();
	Hold hold{};
	SECTION("the Imperial Legion")
	{
		hold = Hold{ "the Imperial Legion", 0x28848 };  // CrimeFactionImperial
	}
	SECTION("the Stormcloaks")
	{
		hold = Hold{ "the Stormcloaks", 0x28849 };  // CrimeFactionSons
	}
	const HoldNpcs camp{ hold, {} };
	const auto faction = hold.crimeFaction;
	Pardon(faction);
	const std::vector soldiers{ PlaceGuard(camp, 350.0f, -300.0f), PlaceGuard(camp, 350.0f, 300.0f) };
	const auto enableAI = [&](bool a_enable) {
		OnMain([&] {
			for (const auto& soldier : soldiers) {
				ActorOf(soldier)->EnableAI(a_enable);
			}
			return true;
		});
	};
	enableAI(false);  // they wait without AI until the crime, as the hold guards do
	bool fought = false;
	std::size_t incidents = 0;
	std::size_t attacks = 0;
	std::uint32_t gold = 0;
	Seen seen;
	Scene(camp, 0, [&](const auto&) {
		const auto victim = PlaceGuard(camp, 100.0f, 0.0f);
		auto* goldForm = RE::TESForm::LookupByID(kGold);
		enableAI(true);
		Watch watch(soldiers, {}, faction);
		const auto mark = EventMark();
		OnMain([victim, goldForm] {
			PickpocketAlarm(Player(), ActorOf(victim), goldForm, 1);
			return true;
		});
		fought = WaitOnMain(
			[&] {
				return std::ranges::any_of(soldiers, [](const auto& a_soldier) {
					auto* actor = ActorOf(a_soldier);
					return actor && actor->IsInCombat() && actor->IsHostileToActor(Player());
				});
			},
			60s);
		seen = watch.Stop();
		incidents = EventsSince(mark, CnP::API::EventType::kIncidentRecorded).size();
		attacks = EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:attack").size();
		gold = OnMain([faction] { return Gold(faction); });
		Remove(victim);
	});
	for (const auto& soldier : seen.guards) {
		UNSCOPED_INFO(std::format("a soldier came within {:.0f} units{}{}; {}", soldier.distance, soldier.inCombat ? ", fought" : "",
			soldier.hostile ? ", was hostile to the player" : "", soldier.alarms.empty() ? "never alarmed" : soldier.alarms));
	}
	Pardon(faction);
	OnMain([faction] {
		CallPapyrus(Faction(faction), "Faction", "SetPlayerEnemy", false);
		Player()->StopCombat();
		return true;
	});
	for (const auto& soldier : soldiers) {
		Remove(soldier);
	}
	INFO(hold.name);
	CHECK(incidents == 1);
	CHECK(gold > 0);
	CHECK(attacks == 1);
	CHECK(fought);
}

// An alarmed guard who pursues the player shouts the pursue topic, which the original game has in the arrest
// quest that Vanilla Scenes stops: the lines are Vanilla Scenes', which share the original's. In this cell, alarmed guards more than
// 500 units away pursue without coming to the player: Whiterun's do; Winterhold's first, a College Guard, loses sight of the player and walks off.
TEST_CASE("guards who come for the player after a witnessed crime shout the original game's chase lines, which Vanilla Scenes brings", "[guards]")
{
	constexpr RE::FormID kChaseTopic = 0x857;  // Vanilla Scenes' VS_ArrestChase
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[0];
	const auto faction = hold.hold.crimeFaction;
	SetLaw("/jurisdictions/skyrim:whiterun/enforcement", "{}");  // no encounter begins: the guards come as in the original game
	Pardon(faction);
	const auto said = SaidMark();
	const auto topic = ScenesForm(kChaseTopic);
	// Who said a line of the topic first; 0 if no one has.
	const auto speaker = [&] {
		const auto lines = SaidSince(said);
		const auto line = std::ranges::find(lines, topic, &Said::topic);
		return line != lines.end() ? line->speaker : 0;
	};
	const auto arrest = PickpocketBeforeGuards(hold, 1200.0f, [&] { return speaker() != 0; });
	INFO(Text(SaidSince(said)));
	CHECK(arrest.until);
	CHECK(std::ranges::contains(arrest.guardIds, speaker()));
}

// The enforcer stands in Vanilla Scenes' alias.
TEST_CASE("after a crime no guard saw, CnP begins the law's encounter with a loaded guard that an enforcement rule matches, and ends it when the hold "
		  "pardons",
	"[guards]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[8];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	const auto guard = PlaceGuard(hold, 400.0f, 0.0f);
	const auto guardId = OnMain([guard] { return ActorOf(guard)->GetFormID(); });

	const auto mark = EventMark();
	Report("skyrim:assault", faction);
	const bool began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").empty(); }, 30s);
	CHECK(began);
	if (began) {
		std::this_thread::sleep_for(5s);
		const auto [inAlias, inCombat] = OnMain([guardId, guard] {
			const auto* alias = EnforcerAlias();
			const auto* enforcer = alias ? alias->GetActorReference() : nullptr;
			const auto* actor = ActorOf(guard);
			return std::pair{ enforcer && enforcer->GetFormID() == guardId, actor && actor->IsInCombat() };
		});
		CHECK(inAlias);
		CHECK_FALSE(inCombat);
	}

	Pardon(faction);
	const bool ended = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterEnded, "guards:arrest").empty(); }, 30s);
	CHECK(ended);
	// Cleared through Papyrus, which runs the call after the event.
	const bool aliasCleared = WaitFor(
		[] {
			return OnMain([] {
				const auto* alias = EnforcerAlias();
				return alias && !alias->GetActorReference();
			});
		},
		5s);
	CHECK(aliasCleared);
	EndConversation();
	Remove(guard);
}

TEST_CASE("an Orc stronghold's guard passes IsGuard: after a crime in the strongholds, the Vanilla law's rules begin the guards' arrest with it",
	"[guards]")
{
	constexpr RE::FormID kOrcs = 0x28713;  // CrimeFactionOrcs
	WithTheVanillaLaw();
	Pardon(kOrcs);
	const HoldNpcs strongholds{ Hold{ "the Orc strongholds", kOrcs }, {} };
	const Guard guard(strongholds, 300.0f, 0.0f);  // placed only if it passes IsGuard
	CHECK(OnMain([&] { return ActorOf(guard.handle)->IsGuard(); }));
	const auto mark = EventMark();
	Report("skyrim:assault", kOrcs);
	const bool began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").empty(); }, 30s);
	INFO(std::format("the guard {:X}: {}", guard.id, OnMain([&] { return Sight(guard.handle); })));
	REQUIRE(began);
	CHECK(OnMain([] { return Api().GetEnforcer("guards:arrest"); }) == guard.id);
}

TEST_CASE("guards help a victim who fights back: a guard who sees the player assault an NPC that fights back joins the fight against the player, as in "
		  "the original game",
	"[guards]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[0];
	Pardon(hold.hold.crimeFaction);
	// The guard waits without AI until the assault, as in the arrest tests above.
	const Guard guard(hold, 450.0f, 300.0f);
	OnMain([&] {
		ActorOf(guard.handle)->EnableAI(false);
		return true;
	});
	Scene(hold, 1, [&](const std::vector<RE::ObjectRefHandle>& a_npcs) {
		const auto victim = a_npcs.front();
		OnMain([&] {
			ActorOf(guard.handle)->EnableAI(true);
			auto* actor = ActorOf(victim);
			CallPapyrus(actor, "Actor", "SendAssaultAlarm");
			CallPapyrus(actor, "Actor", "StartCombat", static_cast<RE::Actor*>(Player()));
			return true;
		});
		const bool fightsBack = WaitFor([&] { return Fighting(victim); }, 10s);
		const bool helps = WaitOnMain(
			[&] {
				auto* actor = ActorOf(guard.handle);
				return actor && actor->IsInCombat() && actor->GetActorRuntimeData().currentCombatTarget.get().get() == Player();
			},
			20s);
		INFO(std::format("the victim: {}; the guard: {}", OnMain([&] { return Sight(victim); }), OnMain([&] { return Sight(guard.handle); })));
		REQUIRE(fightsBack);
		CHECK(helps);
	});
}
