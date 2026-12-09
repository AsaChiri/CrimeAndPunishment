// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <SkyrimTestFramework/SkyrimTestFramework.h>

#include <functional>

// Scenes for crimes: NPCs placed in front of the player, who commits a crime that they see.
namespace cnp_game_tests
{
	using CrimeType = RE::PackageNS::CRIME_TYPE;

	inline constexpr RE::FormID kGold = 0xF;       // Gold001, Skyrim.esm
	inline constexpr RE::FormID kTorch = 0x1D4EC;  // Torch01, Skyrim.esm

	// A scene uses a hold of its own, so that what a crime does to its faction, such as making it hostile, leaves the next scene alone.
	struct Hold
	{
		const char* name;
		RE::FormID crimeFaction;
	};
	inline constexpr std::array kHolds{ Hold{ "Whiterun", 0x267EA }, Hold{ "Rift", 0x2816B }, Hold{ "Haafingar", 0x29DB0 },
		Hold{ "Eastmarch", 0x267E3 }, Hold{ "Falkreath", 0x28170 }, Hold{ "Pale", 0x2816E }, Hold{ "Reach", 0x2816C }, Hold{ "Hjaalmarch", 0x2816D },
		Hold{ "Winterhold", 0x2816F } };

	struct HoldNpcs
	{
		Hold hold;
		std::vector<RE::TESNPC*> npcs;
	};

	struct Committed
	{
		std::string crime;
		std::uint32_t incident = 0;
		std::uint32_t goldBefore = 0;
		std::uint32_t goldAfter = 0;
		std::string fields;  // as Vanilla Reports' report line lists them
	};

	// ---- On the main thread ----

	std::vector<HoldNpcs> FindNpcs();
	std::uint32_t Gold(RE::FormID a_crimeFaction);
	std::string RecordOf(CrimeType a_type);
	// The engine's record of a crime the player committed (docs/research/vanilla-crime-system.md §1).
	struct EngineRecord
	{
		std::uint32_t number = 0;  // its running number
		std::uint32_t amount = 0;  // the engine's own bounty
		bool final = false;        // past the time it could be withdrawn
		bool reportedAfterWarning = false;
	};
	std::optional<EngineRecord> NewestRecord(CrimeType a_type);
	bool HasRecord(CrimeType a_type, std::uint32_t a_number);
	// The records of the thefts an NPC warned the player about (ExtraPlayerCrimeList).
	std::vector<EngineRecord> WarnedRecords(RE::Actor* a_owner);
	// Runs the engine's report (ReportCrimeAddBounty) again for a record, as the engine can.
	void ReportAgain(CrimeType a_type, std::uint32_t a_number, RE::Actor* a_actor);
	// A horse of Skyrim.esm, which a theft values at iCrimeGoldStealHorse.
	RE::TESNPC* AHorse();
	// The engine's bounty for a pickpocketing in a crime faction: the faction's own, or iCrimeGoldPickpocket where it uses the defaults. Setting it
	// returns the bounty it had.
	std::uint32_t PickpocketBounty(RE::FormID a_crimeFaction);
	std::uint32_t SetPickpocketBounty(RE::FormID a_crimeFaction, std::uint32_t a_bounty);
	void PickpocketAlarm(RE::Actor* a_thief, RE::TESObjectREFR* a_target, RE::TESForm* a_object, std::int32_t a_count);
	void WerewolfAlarm(RE::Actor* a_witness, RE::Actor* a_werewolf);

	// The crime faction whose jail holds the player; 0 if none.
	RE::FormID PrisonFaction();

	// ---- On the test thread ----

	// The player where the run began, out of any conversation, in god mode, so that NPCs who turn hostile can't end the run; the Vanilla law; the holds' NPCs; a player whom
	// NPCs see.
	std::vector<HoldNpcs> WithTheVanillaLaw();
	// One of the hold's NPCs, not a guard and none of a_except, in front of the player.
	RE::ObjectRefHandle PlaceNpc(const HoldNpcs& a_hold, float a_sideToTheRight, const std::vector<const RE::TESNPC*>& a_except = {});
	// One of the hold's guards, a_distance in front of the player.
	RE::ObjectRefHandle PlaceGuard(const HoldNpcs& a_hold, float a_distance, float a_sideToTheRight);
	// The NPC that PlaceGuard places for the hold, to place with Place on the main thread.
	RE::TESNPC* GuardBase(const HoldNpcs& a_hold);
	void BeSeen(const HoldNpcs& a_hold);
	Committed Commit(const std::string& a_crime, CrimeType a_type, const HoldNpcs& a_hold, RE::ObjectRefHandle a_witness,
		const std::function<void()>& a_commitOnMain, std::string a_fields = {});
	// From where the run began, a_npcs of the hold's NPCs who see the player play a_play, and are taken out however it ends.
	void Scene(const HoldNpcs& a_hold, int a_npcs, const std::function<void(const std::vector<RE::ObjectRefHandle>&)>& a_play);
	Committed Steal(const HoldNpcs& a_hold, RE::ObjectRefHandle a_witness);

	// Brings the player back to where the run began, out of any jail, with their belongings from Whiterun's jail, and Whiterun and the Rift pardoned.
	class Comeback
	{
	public:
		Comeback() = default;
		~Comeback();
		Comeback(const Comeback&) = delete;
		Comeback& operator=(const Comeback&) = delete;
	};
}
