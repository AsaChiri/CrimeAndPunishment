// SPDX-License-Identifier: GPL-3.0-or-later
#include "Reports.h"

#include "CnP/API.h"

#include <Windows.h>

#include <detours/detours.h>

// The engine's Crime record and the functions used here are described in docs/research/vanilla-crime-system.md §1 and §9.
namespace vr
{
	namespace
	{
		constexpr std::uint32_t kRecord = 'INCS';
		constexpr std::uint32_t kVersion = 1;

		constexpr std::size_t kTypeAt = 0x04;
		constexpr std::size_t kTargetAt = 0x08;
		constexpr std::size_t kCriminalAt = 0x0C;
		constexpr std::size_t kItemAt = 0x18;
		constexpr std::size_t kCountAt = 0x20;
		constexpr std::size_t kRunningNumberAt = 0x48;

		std::atomic<CnP::API::IAPI1*> api = nullptr;
		std::mutex lock;
		// Keyed by type and running number, which the engine saves with the record; 0 for a record whose crime CnP doesn't have.
		std::map<std::uint64_t, CnP::API::ID> incidents;

		template <class T>
		T Read(const RE::Crime* a_crime, std::size_t a_offset)
		{
			T value{};
			std::memcpy(&value, reinterpret_cast<const std::byte*>(a_crime) + a_offset, sizeof(T));
			return value;
		}

		template <class T>
		RE::NiPointer<T> Resolve(const RE::Crime* a_crime, std::size_t a_offset)
		{
			static_assert(sizeof(RE::BSPointerHandle<T>) == sizeof(std::uint32_t));
			return Read<RE::BSPointerHandle<T>>(a_crime, a_offset).get();
		}

		std::uint32_t TypeOf(const RE::Crime* a_crime) { return Read<std::uint32_t>(a_crime, kTypeAt); }
		std::uint64_t KeyOf(const RE::Crime* a_crime) { return (std::uint64_t{ TypeOf(a_crime) } << 32) | Read<std::uint32_t>(a_crime, kRunningNumberAt); }

		const char* CrimeOf(std::uint32_t a_type)
		{
			using Type = RE::PackageNS::CRIME_TYPE;
			switch (a_type) {
			case Type::kSteal:
				return "skyrim:theft";
			case Type::kPickpocket:
				return "skyrim:pickpocket";
			case Type::kTrespass:
				return "skyrim:trespass";
			case Type::kAttack:
				return "skyrim:assault";
			case Type::kMurder:
				return "skyrim:murder";
			case Type::kWerewolf:
				return "skyrim:werewolf";
			default:
				return nullptr;  // escaping, which CnP's own jail reports
			}
		}

		// What one item is worth, as the engine values it for a theft (14978, which 42513 calls).
		double UnitValue(const RE::TESForm* a_item)
		{
			if (!a_item) {
				return 0.0;
			}
			using func_t = std::int32_t(const RE::TESForm*);
			static REL::Relocation<func_t*> goldValue{ REL::ID(14978) };
			return goldValue(a_item);
		}

		RE::FormID IdOf(const RE::TESForm* a_form) { return a_form ? a_form->GetFormID() : 0; }

		// A stolen horse is a theft whose item is the horse's actor base.
		bool IsHorseTheft(const RE::Crime* a_crime)
		{
			const auto* item = Read<RE::TESForm*>(a_crime, kItemAt);
			return TypeOf(a_crime) == RE::PackageNS::CRIME_TYPE::kSteal && item && item->GetFormType() == RE::FormType::NPC;
		}

		// The engine's report (37679) gives a crime of the player its crime faction; the bounty it works out from the game's settings is the engine's own.
		void Report(RE::Actor* a_reportedThrough, const RE::Crime* a_crime)
		{
			auto* cnp = api.load();
			const auto* player = RE::PlayerCharacter::GetSingleton();
			const bool horse = IsHorseTheft(a_crime);
			const char* crime = horse ? "skyrim:horse_theft" : CrimeOf(TypeOf(a_crime));
			const auto* bountyFaction = a_crime->crimeFaction;
			const bool byPlayer = Resolve<RE::Actor>(a_crime, kCriminalAt).get() == player;
			if (!cnp || !crime || !bountyFaction || !byPlayer) {
				return;
			}
			const auto key = KeyOf(a_crime);
			{
				const std::lock_guard guard(lock);
				const bool alreadyReported = !incidents.emplace(key, 0).second;
				if (alreadyReported) {
					return;
				}
			}

			// A theft's target is what was taken, a horse included; the victim is then the actor the engine reports through, of the owner.
			const bool theft = TypeOf(a_crime) == RE::PackageNS::CRIME_TYPE::kSteal;
			const auto target = Resolve<RE::TESObjectREFR>(a_crime, kTargetAt);
			const bool againstAnActor = !theft && target && target->As<RE::Actor>() && target.get() != player;
			const auto* victim = againstAnActor ? target.get() : a_reportedThrough;

			std::vector<CnP::API::Field> fields;
			if (theft) {
				const auto* item = Read<RE::TESForm*>(a_crime, kItemAt);
				const auto* owner = a_crime->owner ? a_crime->owner : (target ? target->GetOwner() : nullptr);
				const CnP::API::Field ownerField{ "owner", static_cast<double>(IdOf(owner)), nullptr };
				if (horse) {
					fields = { { "horse", static_cast<double>(IdOf(item)), nullptr }, ownerField };
				} else {
					fields = { { "item", static_cast<double>(IdOf(item)), nullptr }, { "count", static_cast<double>(Read<std::int32_t>(a_crime, kCountAt)), nullptr },
						{ "unitValue", UnitValue(item), nullptr }, ownerField };
				}
			}
			const CnP::API::IncidentDesc incident{
				.crime = crime,
				.victim = IdOf(victim),
				.jurisdiction = IdOf(bountyFaction),
				.fields = fields.data(),
				.fieldCount = static_cast<std::uint32_t>(fields.size()),
			};
			const auto id = cnp->Report(incident);

			std::string sent;
			for (const auto& field : fields) {
				sent += std::format("{} {} {}", sent.empty() ? " with" : ",", field.name, field.number);
			}
			const std::lock_guard guard(lock);
			incidents[key] = id;
			logger::info("{} record {} reported to CnP as incident {}{}", crime, key & 0xFFFFFFFF, id, sent);
		}

		void Withdraw(std::uint64_t a_key)
		{
			CnP::API::ID id = 0;
			{
				const std::lock_guard guard(lock);
				const auto it = incidents.find(a_key);
				if (it == incidents.end()) {
					return;
				}
				id = it->second;
				incidents.erase(it);
			}
			if (auto* cnp = api.load(); cnp && id) {
				cnp->PardonIncident(id);
				logger::info("record {} withdrawn: incident {} pardoned", a_key & 0xFFFFFFFF, id);
			}
		}

		struct ReportCrime
		{
			static void Thunk(RE::Actor* a_actor, RE::Crime* a_crime)
			{
				original(a_actor, a_crime);
				if (a_crime) {
					Report(a_actor, a_crime);
				}
			}
			static inline decltype(&Thunk) original = nullptr;
		};

		// The withdrawal (41363) asks this for each record and frees those it returns true for.
		struct IsCrimeWithdrawn
		{
			static bool Thunk(RE::Crime* a_crime)
			{
				const auto key = a_crime ? KeyOf(a_crime) : 0;
				const bool withdrawn = original(a_crime);
				if (withdrawn && a_crime) {
					Withdraw(key);
				}
				return withdrawn;
			}
			static inline decltype(&Thunk) original = nullptr;
		};

		template <class Hook>
		bool Attach(std::uint64_t a_id)
		{
			Hook::original = reinterpret_cast<decltype(Hook::original)>(REL::Relocation<std::uintptr_t>(REL::ID(a_id)).address());
			return DetourAttach(&reinterpret_cast<PVOID&>(Hook::original), reinterpret_cast<PVOID>(&Hook::Thunk)) == NO_ERROR;
		}
	}

	bool InstallHooks()
	{
		DetourTransactionBegin();
		DetourUpdateThread(GetCurrentThread());
		if (!Attach<ReportCrime>(37679) || !Attach<IsCrimeWithdrawn>(42509)) {
			DetourTransactionAbort();
			return false;
		}
		return DetourTransactionCommit() == NO_ERROR;
	}

	void SetApi(CnP::API::IAPI1* a_api)
	{
		api = a_api;
	}

	void Revert()
	{
		const std::lock_guard guard(lock);
		incidents.clear();
	}

	void Save(const SKSE::SerializationInterface& a_save)
	{
		const std::lock_guard guard(lock);
		const auto count = static_cast<std::uint32_t>(incidents.size());
		bool written = a_save.OpenRecord(kRecord, kVersion) && a_save.WriteRecordData(count);
		for (const auto& [key, id] : incidents) {
			written = written && a_save.WriteRecordData(key) && a_save.WriteRecordData(id);
		}
		if (!written) {
			logger::error("could not write the records' incidents to the co-save");
		}
	}

	void Load(const SKSE::SerializationInterface& a_load)
	{
		const std::lock_guard guard(lock);
		incidents.clear();
		std::uint32_t type = 0, version = 0, length = 0;
		while (a_load.GetNextRecordInfo(type, version, length)) {
			if (type != kRecord || version != kVersion) {
				logger::error("the co-save has a record this version can't read: {:08X} version {}", type, version);
				continue;
			}
			std::uint32_t count = 0;
			a_load.ReadRecordData(count);
			for (std::uint32_t i = 0; i < count; ++i) {
				std::uint64_t key = 0;
				CnP::API::ID id = 0;
				if (a_load.ReadRecordData(key) != sizeof(key) || a_load.ReadRecordData(id) != sizeof(id)) {
					logger::error("the co-save's record is cut short");
					break;
				}
				incidents[key] = id;
			}
		}
	}
}
