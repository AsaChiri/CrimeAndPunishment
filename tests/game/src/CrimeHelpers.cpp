// SPDX-License-Identifier: GPL-3.0-or-later
#include "CrimeHelpers.h"

#include "CnP.h"

#include <cstring>
#include <numbers>

using namespace GameTest;

namespace cnp_game_tests
{
	namespace
	{
		bool playerNeedsTorch = false;

		template <class T>
		T ReadAt(const RE::Crime* a_crime, std::size_t a_offset)
		{
			T value{};
			std::memcpy(&value, reinterpret_cast<const std::byte*>(a_crime) + a_offset, sizeof(T));
			return value;
		}

		float LightLevel()
		{
			const auto* process = Player()->GetActorRuntimeData().currentProcess;
			return process && process->high ? process->high->lightLevel : -1.0f;
		}

		void SetSetting(const char* a_name, float a_value)
		{
			auto* settings = RE::GameSettingCollection::GetSingleton();
			if (auto* setting = settings ? settings->GetSetting(a_name) : nullptr) {
				setting->data.f = a_value;
			}
		}

		// Again in every scene: a torch burns out.
		void LightTorch()
		{
			OnMain([] { CallPapyrus(Player(), "Actor", "EquipItem", RE::TESForm::LookupByID(kTorch), false, true); return true; });
			std::this_thread::sleep_for(2s);
		}
	}

	std::vector<HoldNpcs> FindNpcs()
	{
		std::vector<HoldNpcs> holds;
		for (const auto& hold : kHolds) {
			const auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(hold.crimeFaction);
			std::vector<RE::TESNPC*> common, unique;
			for (auto* npc : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESNPC>()) {
				const auto* race = npc ? npc->race : nullptr;
				if (!faction || !race || npc->crimeFaction != faction || npc->IsEssential() || npc->IsProtected() || npc->baseTemplateForm ||
					!race->GetPlayable() || race->IsChildRace()) {
					continue;
				}
				(npc->IsUnique() ? unique : common).push_back(npc);
			}
			common.insert(common.end(), unique.begin(), unique.end());
			holds.push_back({ hold, std::move(common) });
		}
		return holds;
	}

	RE::ObjectRefHandle Place(RE::TESBoundObject* a_base, float a_distanceInFront, float a_sideToTheRight)
	{
		auto* player = Player();
		const auto placed = a_base ? player->PlaceObjectAtMe(a_base, false) : nullptr;
		if (!placed) {
			return {};
		}
		const float angle = player->GetAngleZ();
		const RE::NiPoint3 forward{ std::sin(angle), std::cos(angle), 0.0f };
		const RE::NiPoint3 right{ std::cos(angle), -std::sin(angle), 0.0f };
		placed->SetPosition(player->GetPosition() + forward * a_distanceInFront + right * a_sideToTheRight);
		placed->SetAngle({ 0.0f, 0.0f, angle + std::numbers::pi_v<float> });
		return placed->CreateRefHandle();
	}

	void Remove(RE::ObjectRefHandle a_handle)
	{
		if (const auto ref = a_handle.get()) {
			ref->Disable();
			ref->SetDelete(true);
		}
	}

	RE::Actor* ActorOf(RE::ObjectRefHandle a_handle)
	{
		const auto ref = a_handle.get();
		return ref ? ref->As<RE::Actor>() : nullptr;
	}

	std::int32_t Detection(RE::Actor* a_actor) { return a_actor ? a_actor->RequestDetectionLevel(Player(), RE::DETECTION_PRIORITY::kCritical) : -1; }

	std::string Sight(RE::ObjectRefHandle a_npc)
	{
		auto* actor = ActorOf(a_npc);
		auto* player = Player();
		if (!actor) {
			return "the NPC is gone";
		}
		bool unused = false;
		const auto* process = actor->GetActorRuntimeData().currentProcess;
		return std::format("{} {:X}: {:.0f} units away, facing {:.0f} degrees off the player, AI {}, {} process, line of sight {}, in combat {}, detects the player at {}",
			actor->GetName(), actor->GetFormID(), actor->GetPosition().GetDistance(player->GetPosition()), actor->GetHeadingAngle(player->GetPosition(), true),
			actor->IsAIEnabled() ? "on" : "off", process && process->InHighProcess() ? "high" : "not high", actor->HasLineOfSight(player, unused) ? "yes" : "no",
			actor->IsInCombat() ? "yes" : "no", Detection(actor));
	}

	std::uint32_t Gold(RE::FormID a_crimeFaction)
	{
		const auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(a_crimeFaction);
		return faction ? Player()->GetCrimeGoldValue(faction) : 0;
	}

	// The offsets: docs/research/vanilla-crime-system.md §1.
	std::string RecordOf(CrimeType a_type)
	{
		auto* lists = RE::ProcessLists::GetSingleton();
		auto* list = lists ? lists->globalCrimes[a_type] : nullptr;
		const RE::Crime* newest = nullptr;
		std::size_t count = 0;
		if (list) {
			for (const auto* crime : *list) {
				if (crime) {
					++count;
					if (!newest || ReadAt<std::uint32_t>(crime, 0x48) >= ReadAt<std::uint32_t>(newest, 0x48)) {
						newest = crime;
					}
				}
			}
		}
		if (!newest) {
			return "the engine has no record of the type";
		}
		std::string witnesses;
		for (const auto& handle : newest->actorsKnowOfCrime) {
			const auto actor = handle.get();
			witnesses += std::format("{}{}", witnesses.empty() ? "" : ", ",
				!actor ? "gone" : actor.get() == Player() ? "the player"
														  : std::format("{} {:X} ({})", actor->GetName(), actor->GetFormID(), actor->IsDead() ? "dead" : "alive"));
		}
		const auto criminal = ReadAt<RE::ActorHandle>(newest, 0x0C).get();
		return std::format("{} record(s); newest #{}: witnesses [{}]; criminal {}; amount {}; faction {:X}; final {}", count,
			ReadAt<std::uint32_t>(newest, 0x48), witnesses, criminal.get() == Player() ? "the player" : "not the player",
			ReadAt<std::uint32_t>(newest, 0x58) & 0xFFFF, newest->crimeFaction ? newest->crimeFaction->GetFormID() : 0, ReadAt<std::uint8_t>(newest, 0x68));
	}

	// The pickpocket and werewolf alarms have no Papyrus function (docs/research/vanilla-crime-system.md §9).
	void PickpocketAlarm(RE::Actor* a_thief, RE::TESObjectREFR* a_target, RE::TESForm* a_object, std::int32_t a_count)
	{
		using func_t = void(RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t);
		static REL::Relocation<func_t*> alarm{ REL::ID(37423) };
		alarm(a_thief, a_target, a_object, a_count);
	}

	void WerewolfAlarm(RE::Actor* a_witness, RE::Actor* a_werewolf)
	{
		using func_t = void(RE::Actor*, RE::Actor*);
		static REL::Relocation<func_t*> alarm{ REL::ID(37428) };
		alarm(a_witness, a_werewolf);
	}

	// Not a guard, so that the engine's own arrest doesn't begin.
	RE::ObjectRefHandle PlaceNpc(const HoldNpcs& a_hold, float a_sideToTheRight)
	{
		constexpr std::size_t kTries = 10;
		for (std::size_t i = 0; i < a_hold.npcs.size() && i < kTries; ++i) {
			auto* base = a_hold.npcs[i];
			const auto handle = OnMain([base, a_sideToTheRight] { return Place(base, 120.0f, a_sideToTheRight); });
			std::this_thread::sleep_for(1s);
			const bool usable = OnMain([handle] {
				auto* actor = ActorOf(handle);
				return actor && !actor->IsGuard() && !actor->IsDead() && !actor->IsHostileToActor(Player());
			});
			if (usable) {
				return handle;
			}
			OnMain([handle] { Remove(handle); return true; });
		}
		throw Failure(std::format("no NPC of {}'s crime faction to place", a_hold.hold.name));
	}

	// The alarms count only the witnesses who detect the player, and a load order's detection settings can hide a player who doesn't sneak.
	// The two settings below take the original game's values.
	void BeSeen(const HoldNpcs& a_hold)
	{
		std::string steps;
		const auto seen = [&](std::string_view a_how) {
			const auto npc = PlaceNpc(a_hold, 0.0f);
			std::int32_t level = 0;
			const bool detected = WaitFor([&] { return (level = OnMain([npc] { return Detection(ActorOf(npc)); })) > 0; }, 10s);
			OnMain([npc] { Remove(npc); return true; });
			steps += std::format("{}{}: detection {}, light level {:.0f}", steps.empty() ? "" : "; ", a_how, level, OnMain([] { return LightLevel(); }));
			return detected;
		};
		bool npcDetectsPlayer = seen("as the game starts");
		if (!npcDetectsPlayer) {
			playerNeedsTorch = true;
			LightTorch();
			npcDetectsPlayer = seen("with a torch");
		}
		if (!npcDetectsPlayer) {
			OnMain([] {
				SetSetting("fDetectionSneakLightMod", 15.0f);
				SetSetting("fSneakBaseValue", -15.0f);
				return true;
			});
			npcDetectsPlayer = seen("with a torch, fDetectionSneakLightMod 15 and fSneakBaseValue -15");
		}
		UNSCOPED_INFO(steps);
		CHECK(npcDetectsPlayer);
	}

	Committed Commit(const std::string& a_crime, CrimeType a_type, const HoldNpcs& a_hold, RE::ObjectRefHandle a_witness,
		const std::function<void()>& a_commitOnMain, std::string a_fields)
	{
		INFO(std::format("{} in {}", a_crime, a_hold.hold.name));
		logger::info("committing {} in {}", a_crime, a_hold.hold.name);
		const auto faction = a_hold.hold.crimeFaction;
		Committed result{ .crime = a_crime, .goldBefore = OnMain([faction] { return Gold(faction); }), .fields = std::move(a_fields) };
		const auto waited = Clock::now();
		const bool sees = WaitOnMain([a_witness] { return Detection(ActorOf(a_witness)) > 0; }, 15s);
		const auto sight = std::format("after {} s, {}", std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - waited).count(),
			OnMain([a_witness] { return Sight(a_witness); }));
		logger::info("witness {}: {}", sees ? "sees the player" : "doesn't see the player", sight);
		const auto mark = EventMark();
		OnMain([a_commitOnMain] { a_commitOnMain(); return true; });
		WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_crime).empty(); }, 10s);
		std::this_thread::sleep_for(3s);  // a second report of the same crime would come within this
		result.goldAfter = OnMain([faction] { return Gold(faction); });
		const auto record = OnMain([a_type] { return RecordOf(a_type); });
		const auto incidents = EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_crime);
		UNSCOPED_INFO(std::format("witness {}; engine: {}", sight, record));
		CHECK(result.goldAfter > result.goldBefore);
		CHECK(incidents.size() == 1);
		if (incidents.size() == 1) {
			result.incident = static_cast<std::uint32_t>(incidents.front().number);
			const auto jurisdiction = incidents.front().sender;
			UNSCOPED_INFO(std::format("jurisdiction {:X}, the hold's crime faction {:X}", jurisdiction, faction));
			CHECK(jurisdiction == faction);
		}
		return result;
	}

	void Scene(const HoldNpcs& a_hold, int a_npcs, const std::function<void(const std::vector<RE::ObjectRefHandle>&)>& a_play)
	{
		if (playerNeedsTorch) {
			LightTorch();
		}
		std::vector<RE::ObjectRefHandle> npcs;
		for (int i = 0; i < a_npcs; ++i) {
			npcs.push_back(PlaceNpc(a_hold, i * 100.0f));
		}
		std::this_thread::sleep_for(5s);  // time to see the player
		a_play(npcs);
		OnMain([npcs] {
			for (const auto& npc : npcs) {
				Remove(npc);
			}
			return true;
		});
		std::this_thread::sleep_for(2s);
	}

	// StealAlarm reports the theft without a warning.
	Committed Steal(const HoldNpcs& a_hold, RE::ObjectRefHandle a_witness)
	{
		auto* gold = RE::TESForm::LookupByID(kGold);
		const auto item = OnMain([a_witness, gold] {
			const auto handle = Place(gold->As<RE::TESBoundObject>(), 40.0f, 0.0f);
			const auto ref = handle.get();
			auto* owner = ActorOf(a_witness);
			if (ref && owner) {
				ref->SetOwner(owner->GetActorBase());
			}
			return handle;
		});
		const auto owner = OnMain([a_witness] { return ActorOf(a_witness)->GetActorBase()->GetFormID(); });
		const auto crime = Commit(
			"skyrim:theft", CrimeType::kSteal, a_hold, a_witness,
			[item, gold, a_witness] { Player()->StealAlarm(item.get().get(), gold, 1, 1, ActorOf(a_witness)->GetActorBase(), false); },
			std::format("item {}, count 1, unitValue 1, owner {}", kGold, owner));
		OnMain([item] { Remove(item); return true; });
		return crime;
	}
}
