// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <GameTest/GameTest.h>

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
	RE::ObjectRefHandle Place(RE::TESBoundObject* a_base, float a_distanceInFront, float a_sideToTheRight);
	void Remove(RE::ObjectRefHandle a_handle);
	RE::Actor* ActorOf(RE::ObjectRefHandle a_handle);
	std::int32_t Detection(RE::Actor* a_actor);
	std::string Sight(RE::ObjectRefHandle a_npc);
	std::uint32_t Gold(RE::FormID a_crimeFaction);
	std::string RecordOf(CrimeType a_type);
	void PickpocketAlarm(RE::Actor* a_thief, RE::TESObjectREFR* a_target, RE::TESForm* a_object, std::int32_t a_count);
	void WerewolfAlarm(RE::Actor* a_witness, RE::Actor* a_werewolf);

	// ---- On the test thread ----

	RE::ObjectRefHandle PlaceNpc(const HoldNpcs& a_hold, float a_sideToTheRight);
	void BeSeen(const HoldNpcs& a_hold);
	Committed Commit(const std::string& a_crime, CrimeType a_type, const HoldNpcs& a_hold, RE::ObjectRefHandle a_witness,
		const std::function<void()>& a_commitOnMain, std::string a_fields = {});
	void Scene(const HoldNpcs& a_hold, int a_npcs, const std::function<void(const std::vector<RE::ObjectRefHandle>&)>& a_play);
	Committed Steal(const HoldNpcs& a_hold, RE::ObjectRefHandle a_witness);
}
