// SPDX-License-Identifier: GPL-3.0-or-later
#include "CrimeHelpers.h"

#include "CnP.h"
#include "bridge/Addresses.h"

#include <cstring>
#include <variant>

#undef GetObject  // <Windows.h>'s, which renames BGSDefaultObjectManager::GetObject

using namespace SkyrimTestFramework;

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

		// Again in every scene: a torch burns out.
		void LightTorch()
		{
			OnMain([] { CallPapyrus(Player(), "Actor", "EquipItem", RE::TESForm::LookupByID(kTorch), false, true); return true; });
			std::this_thread::sleep_for(2s);
		}

		bool IgnoresACrime(const RE::TESNPC& a_npc)
		{
			using Flag = RE::FACTION_DATA::Flag;
			constexpr std::uint32_t kIgnores = Flag::kIgnoresCrimes_Murder | Flag::kIgnoresCrimes_Assult | Flag::kIgnoresCrimes_Stealing |
											   Flag::kIngoresCrimes_Trespass | Flag::kIgnoresCrimes_Pickpocket | Flag::kIgnoresCrimes_Werewolf;
			return std::ranges::any_of(a_npc.factions, [](const RE::FACTION_RANK& a_rank) { return a_rank.faction && (a_rank.faction->data.flags & kIgnores) != 0; });
		}
	}

	// NPCs of each hold's crime faction that report every crime, common ones first: none of their factions ignores a crime, as the faction of the
	// patients in Whiterun's temple ignores theft.
	std::vector<HoldNpcs> FindNpcs()
	{
		std::vector<HoldNpcs> holds;
		for (const auto& hold : kHolds) {
			const auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(hold.crimeFaction);
			std::vector<RE::TESNPC*> common, unique;
			for (auto* npc : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESNPC>()) {
				const auto* race = npc ? npc->race : nullptr;
				if (!faction || !race || npc->crimeFaction != faction || npc->IsEssential() || npc->IsProtected() || npc->baseTemplateForm || IgnoresACrime(*npc) ||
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

	std::uint32_t Gold(RE::FormID a_crimeFaction)
	{
		const auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(a_crimeFaction);
		return faction ? Player()->GetCrimeGoldValue(faction) : 0;
	}

	// The newest of the engine's Crime records of a type: its stamp is at 0x48.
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

	namespace
	{
		const RE::Crime* FindRecord(CrimeType a_type, const std::function<bool(const RE::Crime*)>& a_pick)
		{
			auto* lists = RE::ProcessLists::GetSingleton();
			auto* list = lists ? lists->globalCrimes[a_type] : nullptr;
			if (!list) {
				return nullptr;
			}
			const RE::Crime* found = nullptr;
			for (const auto* crime : *list) {
				if (crime && ReadAt<RE::ActorHandle>(crime, 0x0C).get().get() == Player() && a_pick(crime) &&
					(!found || ReadAt<std::uint32_t>(crime, 0x48) >= ReadAt<std::uint32_t>(found, 0x48))) {
					found = crime;
				}
			}
			return found;
		}

		const RE::Crime* RecordNumbered(CrimeType a_type, std::uint32_t a_number)
		{
			return FindRecord(a_type, [a_number](const RE::Crime* a_crime) { return ReadAt<std::uint32_t>(a_crime, 0x48) == a_number; });
		}
	}

	namespace
	{
		EngineRecord RecordFrom(const RE::Crime* a_crime)
		{
			return EngineRecord{ .number = ReadAt<std::uint32_t>(a_crime, 0x48),
				.amount = ReadAt<std::uint32_t>(a_crime, 0x58) & 0xFFFF,
				.final = ReadAt<std::uint8_t>(a_crime, 0x68) != 0,
				.reportedAfterWarning = ReadAt<std::uint8_t>(a_crime, 0x10) != 0 };
		}
	}

	std::optional<EngineRecord> NewestRecord(CrimeType a_type)
	{
		const auto* crime = FindRecord(a_type, [](const RE::Crime*) { return true; });
		return crime ? std::optional(RecordFrom(crime)) : std::nullopt;
	}

	std::vector<EngineRecord> WarnedRecords(RE::Actor* a_owner)
	{
		std::vector<EngineRecord> records;
		const auto* list = a_owner ? a_owner->extraList.GetByType<RE::ExtraPlayerCrimeList>() : nullptr;
		if (!list || !list->crimes) {
			return records;
		}
		for (const auto* crime : *list->crimes) {
			if (crime) {
				records.push_back(RecordFrom(crime));
			}
		}
		return records;
	}

	bool HasRecord(CrimeType a_type, std::uint32_t a_number) { return RecordNumbered(a_type, a_number) != nullptr; }

	void ReportAgain(CrimeType a_type, std::uint32_t a_number, RE::Actor* a_actor)
	{
		if (auto* crime = const_cast<RE::Crime*>(RecordNumbered(a_type, a_number))) {
			cnp::bridge::addresses::kReportCrime.As<void(RE::Actor*, RE::Crime*)>()(a_actor, crime);
		}
	}

	RE::TESNPC* AHorse()
	{
		const auto* horseRace = RE::TESForm::LookupByID<RE::TESRace>(0x131FD);  // HorseRace
		for (auto* npc : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESNPC>()) {
			if (npc && npc->race == horseRace && (npc->GetFormID() >> 24) == 0) {
				return npc;
			}
		}
		return nullptr;
	}

	namespace
	{
		// Where the engine reads a faction's pickpocket bounty (37680).
		std::variant<std::int32_t*, std::uint16_t*> PickpocketBountyIn(RE::FormID a_crimeFaction)
		{
			auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(a_crimeFaction);
			if (!faction) {
				throw Failure(std::format("no crime faction {:X}", a_crimeFaction));
			}
			if (faction->data.flags & RE::FACTION_DATA::Flag::kCrimeGold_UseDefaults) {
				return &GameSetting("iCrimeGoldPickpocket")->data.i;
			}
			return &faction->crimeData.crimevalues.pickpocketCrimeGold;
		}
	}

	std::uint32_t PickpocketBounty(RE::FormID a_crimeFaction)
	{
		return std::visit([](auto* a_value) { return static_cast<std::uint32_t>(*a_value); }, PickpocketBountyIn(a_crimeFaction));
	}

	std::uint32_t SetPickpocketBounty(RE::FormID a_crimeFaction, std::uint32_t a_bounty)
	{
		return std::visit(
			[a_bounty](auto* a_value) {
				const auto had = static_cast<std::uint32_t>(*a_value);
				*a_value = static_cast<std::remove_pointer_t<decltype(a_value)>>(a_bounty);
				return had;
			},
			PickpocketBountyIn(a_crimeFaction));
	}

	// The pickpocket and werewolf alarms have no Papyrus function.
	void PickpocketAlarm(RE::Actor* a_thief, RE::TESObjectREFR* a_target, RE::TESForm* a_object, std::int32_t a_count)
	{
		using func_t = void(RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t);
		cnp::bridge::addresses::kPickpocketAlarm.As<func_t>()(a_thief, a_target, a_object, a_count);
	}

	void WerewolfAlarm(RE::Actor* a_witness, RE::Actor* a_werewolf)
	{
		cnp::bridge::addresses::kWerewolfAlarm.As<void(RE::Actor*, RE::Actor*)>()(a_witness, a_werewolf);
	}

	RE::FormID PrisonFaction()
	{
		const auto* faction = Player()->GetPlayerRuntimeData().currentPrisonFaction;
		return faction ? faction->GetFormID() : 0;
	}

	std::vector<HoldNpcs> WithTheVanillaLaw()
	{
		EndConversation();
		ReturnToStart();
		GodMode();
		const bool esmLoaded = OnMain([] { return IsPluginLoaded("CrimeAndPunishment.esm"); });
		CHECK(esmLoaded);
		ImportLaw("Vanilla");
		const auto holds = OnMain([] { return FindNpcs(); });
		BeSeen(holds[0]);
		return holds;
	}

	// Not a guard, so that the engine's own arrest doesn't begin.
	RE::ObjectRefHandle PlaceNpc(const HoldNpcs& a_hold, float a_sideToTheRight, const std::vector<const RE::TESNPC*>& a_except)
	{
		constexpr std::size_t kTries = 10;
		std::size_t tried = 0;
		for (auto* base : a_hold.npcs) {
			if (tried == kTries) {
				break;
			}
			if (std::ranges::contains(a_except, base)) {
				continue;
			}
			++tried;
			const auto handle = OnMain([base, a_sideToTheRight] { return Place(base, 120.0f, a_sideToTheRight); });
			std::this_thread::sleep_for(1s);
			const bool usable = OnMain([handle] {
				auto* actor = ActorOf(handle);
				return actor && !actor->IsGuard() && !actor->IsDead() && !actor->IsHostileToActor(Player());
			});
			if (usable) {
				return handle;
			}
			Remove(handle);
		}
		throw Failure(std::format("no NPC of {}'s crime faction to place", a_hold.hold.name));
	}

	namespace
	{
		// The engine marks an actor as a guard when it is in the guard faction, a default object, and has a crime faction.
		// Hold guards take their factions from templates. The guard, and the NPC it is of.
		std::pair<RE::ObjectRefHandle, RE::TESNPC*> PlaceAGuard(const HoldNpcs& a_hold, float a_distance, float a_sideToTheRight)
		{
			const auto faction = a_hold.hold.crimeFaction;
			std::string searched;
			const auto candidates = OnMain([faction, &searched] {
				const auto* objects = RE::BGSDefaultObjectManager::GetSingleton();
				auto* guardForm = objects ? objects->objects[RE::BGSDefaultObjectManager::DefaultObject::kGuardFaction] : nullptr;
				auto* guards = guardForm ? guardForm->As<RE::TESFaction>() : nullptr;
				// The NPC whose factions an NPC has; none for a leveled template.
				const auto factionsOf = [](const RE::TESNPC* a_npc) {
					for (int depth = 0; a_npc && depth < 8; ++depth) {
						const bool templated = a_npc->UsesTemplate() && a_npc->baseTemplateForm &&
											   a_npc->actorData.templateUseFlags.any(RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG::kFactions);
						if (!templated) {
							return a_npc;
						}
						a_npc = a_npc->baseTemplateForm->As<RE::TESNPC>();
					}
					return static_cast<const RE::TESNPC*>(nullptr);
				};
				// A copy of a unique NPC only for a crime faction whose guards are all unique, such as the Orc strongholds'.
				std::vector<RE::TESNPC*> found;
				std::vector<RE::TESNPC*> unique;
				std::size_t ofFaction = 0;
				for (auto* npc : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::TESNPC>()) {
					const auto* source = npc && !npc->IsEssential() ? factionsOf(npc) : nullptr;
					if (!source || !source->crimeFaction || source->crimeFaction->GetFormID() != faction) {
						continue;
					}
					++ofFaction;
					if (guards && source->IsInFaction(guards)) {
						(npc->IsUnique() ? unique : found).push_back(npc);
					}
				}
				searched = std::format("guard faction {:X}; {} NPCs of the crime faction, {} of them in the guard faction, {} of those unique",
					guards ? guards->GetFormID() : 0, ofFaction, found.size() + unique.size(), unique.size());
				return found.empty() ? unique : found;
			});
			constexpr std::size_t kTries = 10;
			for (std::size_t i = 0; i < candidates.size() && i < kTries; ++i) {
				auto* base = candidates[i];
				const auto handle = OnMain([base, a_distance, a_sideToTheRight] { return Place(base, a_distance, a_sideToTheRight); });
				std::this_thread::sleep_for(1s);
				std::string why;
				const bool usable = OnMain([handle, faction, &why] {
					auto* actor = ActorOf(handle);
					const auto* crimeFaction = actor ? actor->GetCrimeFaction() : nullptr;
					if (!actor) {
						why = "not placed";
						return false;
					}
					why = std::format("{:X}: guard {}, crime faction {:X}, dead {}, hostile {}", actor->GetFormID(), actor->IsGuard(),
						crimeFaction ? crimeFaction->GetFormID() : 0, actor->IsDead(), actor->IsHostileToActor(Player()));
					return actor->IsGuard() && crimeFaction && crimeFaction->GetFormID() == faction && !actor->IsDead() && !actor->IsHostileToActor(Player());
				});
				if (usable) {
					return { handle, base };
				}
				logger::info("placed another guard of {}: {}", a_hold.hold.name, why);
				Remove(handle);
			}
			throw Failure(std::format("no guard of {} to place: {}", a_hold.hold.name, searched));
		}
	}

	RE::ObjectRefHandle PlaceGuard(const HoldNpcs& a_hold, float a_distance, float a_sideToTheRight)
	{
		return PlaceAGuard(a_hold, a_distance, a_sideToTheRight).first;
	}

	RE::TESNPC* GuardBase(const HoldNpcs& a_hold)
	{
		const auto [handle, base] = PlaceAGuard(a_hold, 3000.0f, 0.0f);
		Remove(handle);
		return base;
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
			Remove(npc);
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
				GameSetting("fDetectionSneakLightMod")->data.f = 15.0f;
				GameSetting("fSneakBaseValue")->data.f = -15.0f;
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
		logger::info("witness after the crime: {}", OnMain([a_witness] { return Sight(a_witness); }));
		result.goldAfter = OnMain([faction] { return Gold(faction); });
		const auto record = OnMain([a_type] { return RecordOf(a_type); });
		const auto incidents = EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_crime);
		UNSCOPED_INFO(std::format("witness {}; engine: {}", sight, record));
		// CnP's answer: the player is wanted in the hold.
		CHECK(result.goldAfter > 0);
		CHECK(incidents.size() == 1);
		if (incidents.size() == 1) {
			result.incident = static_cast<std::uint32_t>(incidents.front().number);
			const auto jurisdiction = incidents.front().sender;
			UNSCOPED_INFO(std::format("jurisdiction {:X}, the hold's crime faction {:X}", jurisdiction, faction));
			CHECK(jurisdiction == faction);
		}
		return result;
	}

	namespace
	{
		// The NPCs of a scene, taken out however it ends: one left behind would witness the next scene, or stand between it and the player.
		class Cast
		{
		public:
			Cast() = default;
			Cast(const Cast&) = delete;
			Cast& operator=(const Cast&) = delete;
			~Cast()
			{
				try {
					Dismiss();
				} catch (const std::exception& e) {
					logger::error("an NPC of the scene wasn't taken out: {}", e.what());
				}
			}

			void Dismiss()
			{
				// A conversation with one of them ends with the scene.
				EndConversation();
				while (!npcs.empty()) {
					const auto npc = npcs.back();
					npcs.pop_back();
					Remove(npc);
				}
			}

			std::vector<RE::ObjectRefHandle> npcs;
		};
	}

	void Scene(const HoldNpcs& a_hold, int a_npcs, const std::function<void(const std::vector<RE::ObjectRefHandle>&)>& a_play)
	{
		ReturnToStart();
		if (playerNeedsTorch) {
			LightTorch();
		}
		// An NPC placed can fail to see the player, facing them in the light, and one of a load order's NPCs can keep failing: each try places
		// another.
		const auto placeSeeing = [&](float a_sideToTheRight) {
			constexpr int kTries = 3;
			std::vector<const RE::TESNPC*> blind;
			for (int i = 0; i < kTries; ++i) {
				const auto npc = PlaceNpc(a_hold, a_sideToTheRight, blind);
				if (WaitOnMain([npc] { return Detection(ActorOf(npc)) > 0; }, 10s)) {
					return npc;
				}
				logger::info("placed another: {}", OnMain([npc] { return Sight(npc); }));
				blind.push_back(OnMain([npc] { return static_cast<const RE::TESNPC*>(ActorOf(npc)->GetActorBase()); }));
				Remove(npc);
			}
			throw Failure(std::format("no NPC of {} placed sees the player", a_hold.hold.name));
		};
		Cast cast;
		for (int i = 0; i < a_npcs; ++i) {
			cast.npcs.push_back(placeSeeing(i * 100.0f));
		}
		std::this_thread::sleep_for(5s);  // time to see the player
		a_play(cast.npcs);
		cast.Dismiss();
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
		Remove(item);
		return crime;
	}

	Comeback::~Comeback()
	{
		constexpr RE::FormID kWhiterun = kHolds[0].crimeFaction;
		constexpr RE::FormID kRift = kHolds[1].crimeFaction;
		try {
			Pardon(kWhiterun);
			Pardon(kRift);
			if (OnMain(PrisonFaction) != 0) {
				CallPapyrusGlobalAndWait(kScriptCalls, "ClearPrison");
			}
			OnMain([] {
				if (auto* chest = Faction(kWhiterun)->crimeData.factionPlayerInventoryContainer) {
					CallPapyrus(chest, "ObjectReference", "RemoveAllItems", static_cast<RE::TESObjectREFR*>(Player()), false, false);
				}
				return true;
			});
			ReturnToStart();
			Pardon(kWhiterun);
		} catch (const std::exception& e) {
			logger::error("the player wasn't brought back: {}", e.what());
		}
	}
}
