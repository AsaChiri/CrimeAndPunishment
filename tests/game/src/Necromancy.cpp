// SPDX-License-Identifier: GPL-3.0-or-later
// example-cpp (docs/design/05 §6): its DLL reports raising a hold's dead, its law file prices that with the DLL's expression function, and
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

		// The NPC, placed in front of the player and killed by no one.
		RE::ObjectRefHandle Dead(RE::ObjectRefHandle a_npc)
		{
			OnMain([a_npc] {
				CallPapyrus(ActorOf(a_npc), "Actor", "Kill", static_cast<RE::Actor*>(nullptr));
				return true;
			});
			const bool dead = WaitOnMain([a_npc] { return ActorOf(a_npc) && ActorOf(a_npc)->IsDead(); }, 10s);
			INFO(OnMain([a_npc] { return Describe(a_npc); }));
			REQUIRE(dead);
			std::this_thread::sleep_for(2s);  // fallen
			return a_npc;
		}

		RE::ObjectRefHandle DeadBandit()
		{
			return Dead(_placed.emplace_back(OnMain([] { return Place(RE::TESForm::LookupByID<RE::TESNPC>(kBandit), 120.0f, 0.0f); })));
		}

		// The player casts the spell at the dead, who rise.
		void Raise(RE::ObjectRefHandle a_dead, RE::FormID a_spell) const
		{
			OnMain([a_dead, a_spell] {
				Player()
					->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)
					->CastSpellImmediate(RE::TESForm::LookupByID<RE::SpellItem>(a_spell), false, ActorOf(a_dead), 1.0f, false, 0.0f, Player());
				return true;
			});
			const bool raised = WaitOnMain([a_dead] { return Raised(a_dead); }, 10s);
			INFO(OnMain([a_dead] { return Describe(a_dead); }));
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
