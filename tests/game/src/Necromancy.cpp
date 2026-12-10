// SPDX-License-Identifier: GPL-3.0-or-later
// example-cpp: its DLL reports raising a hold's dead, its law file prices that with the DLL's expression function, and
// accepting the hold's sentence lays the dead to rest. The player raises an NPC whom the test has killed, with no one to blame.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;
	constexpr RE::FormID kDreadZombie = 0x16C3F;  // DreadZombieLeftHand: an Expert spell (75), for the dead up to level 30
	constexpr RE::FormID kBandit = 0x3DE8A;       // EncBandit01Melee1HTankNordM, of no crime faction

	// Whether the player commands the actor by a raising spell.
	bool Raised(RE::ObjectRefHandle a_dead)
	{
		auto* process = Player()->GetActorRuntimeData().currentProcess;
		auto* dead = ActorOf(a_dead);
		if (!process || !process->middleHigh || !dead) {
			return false;
		}
		return std::ranges::any_of(process->middleHigh->commandedActors, [dead](const RE::CommandedActorData& a_commanded) {
			const auto* effect = a_commanded.activeEffect ? a_commanded.activeEffect->GetBaseObject() : nullptr;
			return a_commanded.commandedActor.get().get() == dead && effect && effect->GetArchetype() == RE::EffectSetting::Archetype::kReanimate;
		});
	}

	// What the game shows of a raising: the corpse's life state and effects, the actors the player commands, the menus open, and the game time.
	std::string Diagnose(RE::ObjectRefHandle a_dead)
	{
		std::string text = "the corpse: gone";
		if (auto* dead = ActorOf(a_dead)) {
			text = std::format("the corpse: life state {}, 3D {}, ragdoll {}, {:.0f} units away, effects:", std::to_underlying(dead->AsActorState()->GetLifeState()),
				dead->Get3D() != nullptr, dead->IsInRagdollState(), dead->GetPosition().GetDistance(Player()->GetPosition()));
			if (auto* effects = dead->AsMagicTarget()->GetActiveEffectList()) {
				for (auto* effect : *effects) {
					const auto* base = effect ? effect->GetBaseObject() : nullptr;
					if (base) {
						text += std::format(" {:08X} (archetype {}, {:.1f} of {:.1f} s{}{})", base->GetFormID(), std::to_underlying(base->GetArchetype()),
							effect->elapsedSeconds, effect->duration, effect->flags.all(RE::ActiveEffect::Flag::kInactive) ? ", inactive" : "",
							effect->flags.all(RE::ActiveEffect::Flag::kDispelled) ? ", dispelled" : "");
					}
				}
			}
		}
		text += "; the player commands:";
		if (auto* process = Player()->GetActorRuntimeData().currentProcess; process && process->middleHigh) {
			for (const auto& commanded : process->middleHigh->commandedActors) {
				const auto actor = commanded.commandedActor.get();
				const auto* base = commanded.activeEffect ? commanded.activeEffect->GetBaseObject() : nullptr;
				text += std::format(" {:08X} by {:08X}", actor ? actor->GetFormID() : 0, base ? base->GetFormID() : 0);
			}
		}
		text += "; menus open:";
		auto* ui = RE::UI::GetSingleton();
		for (const auto& [name, entry] : ui->menuMap) {
			if (entry.menu && ui->IsMenuOpen(name)) {
				text += std::format(" {}", name.c_str());
			}
		}
		return text + std::format("; paused {}, game hours {:.4f}", ui->GameIsPaused(), RE::Calendar::GetSingleton()->GetHoursPassed());
	}

	std::string Describe(RE::ObjectRefHandle a_dead)
	{
		const auto* dead = ActorOf(a_dead);
		return dead ? std::format("{:08X}, level {}, dead {}, disabled {}, raised {}", dead->GetFormID(), dead->GetLevel(), dead->IsDead(),
						  dead->IsDisabled(), Raised(a_dead))
					: std::string("gone");
	}

	// The Vanilla law with example-cpp's merged in, Whiterun pardoned, and the player on the navmesh with 500 gold. At the end, Whiterun pardons,
	// the NPCs placed are removed, and the player is back at the start with their gold.
	class Necromancy
	{
	public:
		Necromancy() :
			whiterun(Prepare())
		{}

		Necromancy(const Necromancy&) = delete;
		Necromancy& operator=(const Necromancy&) = delete;

		~Necromancy()
		{
			try {
				EndConversation();
				Pardon(kWhiterun);
				for (const auto handle : _placed) {
					Remove(handle);
				}
				ReturnToStart();
				OnMain([this] {
					SetPlayerGold(_gold);
					return true;
				});
			} catch (const std::exception& e) {
				logger::error("the necromancy wasn't cleared: {}", e.what());
			}
		}

		// An NPC of Whiterun, in front of the player.
		RE::ObjectRefHandle Citizen(const std::vector<const RE::TESNPC*>& a_except = {})
		{
			return _placed.emplace_back(PlaceNpc(whiterun, 0.0f, a_except));
		}

		// The NPC, placed in front of the player and killed by no one. Dead once dying is over: a raising spell has no effect on the dying,
		// who IsDead already counts, and dying lasts as long as the fall.
		RE::ObjectRefHandle Dead(RE::ObjectRefHandle a_npc)
		{
			OnMain([a_npc] {
				CallPapyrus(ActorOf(a_npc), "Actor", "Kill", static_cast<RE::Actor*>(nullptr));
				return true;
			});
			const bool dead = WaitOnMain(
				[a_npc] {
					const auto* npc = ActorOf(a_npc);
					return npc && npc->AsActorState()->GetLifeState() == RE::ACTOR_LIFE_STATE::kDead;
				},
				30s);
			INFO(OnMain([a_npc] { return Describe(a_npc) + "; " + Diagnose(a_npc); }));
			REQUIRE(dead);
			return a_npc;
		}

		RE::ObjectRefHandle DeadBandit()
		{
			return Dead(_placed.emplace_back(OnMain([] { return Place(RE::TESForm::LookupByID<RE::TESNPC>(kBandit), 120.0f, 0.0f); })));
		}

		// The player casts the spell at the dead, who rise.
		void Raise(RE::ObjectRefHandle a_dead, RE::FormID a_spell) const
		{
			const auto atCast = OnMain([a_dead] { return Diagnose(a_dead); });
			OnMain([a_dead, a_spell] {
				Player()
					->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)
					->CastSpellImmediate(RE::TESForm::LookupByID<RE::SpellItem>(a_spell), false, ActorOf(a_dead), 1.0f, false, 0.0f, Player());
				return true;
			});
			const bool raised = WaitOnMain([a_dead] { return Raised(a_dead); }, 10s);
			INFO("at the cast, " << atCast);
			INFO(OnMain([a_dead] { return Describe(a_dead) + "; " + Diagnose(a_dead); }));
			REQUIRE(raised);
		}

		HoldNpcs whiterun;

	private:
		HoldNpcs Prepare()
		{
			const auto holds = WithTheVanillaLaw();
			ImportLaw("Necromancy", true);
			Pardon(kWhiterun);
			StandOnTheNavmesh();
			OnMain([this] {
				_gold = PlayerGold();
				SetPlayerGold(500);
				return true;
			});
			return *std::ranges::find_if(holds, [](const HoldNpcs& a_hold) { return a_hold.hold.crimeFaction == kWhiterun; });
		}

		std::int32_t _gold = 0;
		std::vector<RE::ObjectRefHandle> _placed;
	};
}

TEST_CASE("with example-cpp merged into the Vanilla law, raising a dead citizen of Whiterun with Dread Zombie is reported to Whiterun, which "
		  "fines it 100 and 4 for each of the spell's 75 skill levels; accepting Whiterun's sentence lays the dead to rest",
	"[examples]")
{
	Necromancy necromancy;
	const auto dead = necromancy.Dead(necromancy.Citizen());
	const auto mark = EventMark();
	necromancy.Raise(dead, kDreadZombie);
	REQUIRE(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded, "necromancy:raising").empty(); }, 10s));
	CHECK(EventsSince(mark, CnP::API::EventType::kIncidentRecorded, "necromancy:raising").front().sender == kWhiterun);

	const auto* deadBase = OnMain([dead] { return ActorOf(dead)->GetActorBase(); });
	const auto witness = necromancy.Citizen({ deadBase });
	auto* cnp = &Api();
	REQUIRE(OnMain([cnp, witness] { return cnp->SubmitTo(ActorOf(witness)->GetFormID()); }));
	const auto sentence = OnMain([cnp] { return cnp->GetSentence(); });
	CHECK(OnMain([cnp, sentence] { return cnp->GetSentenceValue(sentence, "skyrim:fine", "gold"); }) == 400.0);
	REQUIRE(OnMain([cnp, sentence] { return cnp->AcceptSentence(sentence); }));
	const bool laidToRest = WaitOnMain([dead] { return !Raised(dead); }, 10s);
	INFO(OnMain([dead] { return Describe(dead); }));
	CHECK(laidToRest);
	CHECK(WaitOnMain([] { return PlayerGold() == 100; }, 10s));
}

TEST_CASE("with example-cpp, raising a dead bandit, of no hold, reports nothing", "[examples]")
{
	Necromancy necromancy;
	const auto dead = necromancy.DeadBandit();
	const auto mark = EventMark();
	necromancy.Raise(dead, kDreadZombie);
	std::this_thread::sleep_for(3s);
	CHECK(EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty());
}
