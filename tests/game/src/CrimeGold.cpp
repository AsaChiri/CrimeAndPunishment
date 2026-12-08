// SPDX-License-Identifier: GPL-3.0-or-later
// Crime gold is an answer CnP gives: what scripts and the engine read, and what a script's changes do (docs/design/03 §3.3, §3.4).
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	// Built from tests/game/papyrus.
	constexpr auto kScript = "CnPGT_ScriptCalls";

	struct CrimeGold
	{
		std::int64_t total = 0;
		std::int64_t violent = 0;
		std::int64_t nonviolent = 0;

		bool operator==(const CrimeGold&) const = default;
	};

	std::string Text(const CrimeGold& a_gold) { return std::format("{} ({} violent, {} non-violent)", a_gold.total, a_gold.violent, a_gold.nonviolent); }

	// On the main thread: the player's crime gold functions, which conditions and the engine read too.
	CrimeGold Read(RE::FormID a_faction)
	{
		const auto* faction = Faction(a_faction);
		const auto* player = Player();
		return faction ? CrimeGold{ player->GetCrimeGoldValue(faction), player->GetViolentCrimeGoldValue(faction), player->GetNonViolentCrimeGoldValue(faction) } : CrimeGold{ -1, -1, -1 };
	}

	// A global function of the test script that takes a faction and returns an int.
	std::int32_t ScriptInt(const char* a_function, RE::FormID a_faction)
	{
		const auto value = CallGlobal(kScript, a_function, OnMain([a_faction] { return Faction(a_faction); }));
		return value.IsInt() ? value.GetSInt() : -1;
	}

	CrimeGold ScriptRead(RE::FormID a_faction)
	{
		return { ScriptInt("GetCrimeGold", a_faction), ScriptInt("GetCrimeGoldViolent", a_faction), ScriptInt("GetCrimeGoldNonViolent", a_faction) };
	}

	// Crime gold as C++ and a script read it.
	void CheckCrimeGold(RE::FormID a_faction, const CrimeGold& a_expected, std::string_view a_when)
	{
		INFO(std::format("{}: CnP answers {}", a_when, Text(a_expected)));
		CrimeGold read;
		const bool cxxReadsAnswer = WaitFor([&] { return (read = OnMain([a_faction] { return Read(a_faction); })) == a_expected; }, 10s);
		UNSCOPED_INFO(std::format("C++ reads {}", Text(read)));
		CHECK(cxxReadsAnswer);
		const auto script = ScriptRead(a_faction);
		UNSCOPED_INFO(std::format("a script reads {}", Text(script)));
		CHECK(script == a_expected);
	}

	// A script calls a_function of the test script, which calls the engine's native function of the same name; CnP's log names both.
	template <class... Args>
	void ScriptCalls(const char* a_function, const char* a_native, Args... a_args)
	{
		INFO(std::format("{}.{}", kScript, a_function));
		const auto line = std::format("from the script function {}, called by {}.{}", a_native, kScript, a_function);
		const auto before = CountInLog(line);
		OnMain([=] {
			CallPapyrusGlobal(kScript, a_function, a_args...);
			return true;
		});
		const bool logged = WaitFor([&] { return CountInLog(line) > before; }, kScriptsCatchUp);
		UNSCOPED_INFO(std::format("CnP's log should list a line ending \"{}\"", line));
		CHECK(logged);
	}
}

TEST_CASE("a script that reads crime gold gets CnP's answer; one that clears it pardons the jurisdiction, and its other changes do nothing",
	"[crime-gold]")
{
	GodMode();
	ImportLaw("Vanilla");
	const auto hold = OnMain([] { return FindNpcs(); })[7];
	const auto faction = hold.hold.crimeFaction;
	UNSCOPED_INFO(std::format("{} ({:X})", hold.hold.name, faction));
	Pardon(faction);
	CheckCrimeGold(faction, {}, "with nothing charged");

	auto mark = EventMark();
	ScriptCalls("SetCrimeGold", "Faction.SetCrimeGold", Faction(faction), 500);
	ScriptCalls("ModCrimeGold", "Faction.ModCrimeGold", Faction(faction), 300, true);
	ScriptCalls("SetCrimeGoldViolent", "Faction.SetCrimeGoldViolent", Faction(faction), 200);
	CheckCrimeGold(faction, {}, "after a script's changes, with nothing charged");
	const bool scriptsRecordNothing = EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty();
	CHECK(scriptsRecordNothing);

	Report("skyrim:trespass", faction);
	CheckCrimeGold(faction, { 1, 0, 1 }, "with a non-violent charge");
	Report("skyrim:assault", faction);
	CheckCrimeGold(faction, { 2, 1, 1 }, "with a violent charge too");

	mark = EventMark();
	ScriptCalls("ModCrimeGold", "Faction.ModCrimeGold", Faction(faction), -1000, false);
	ScriptCalls("SetCrimeGold", "Faction.SetCrimeGold", Faction(faction), 10);
	CheckCrimeGold(faction, { 2, 1, 1 }, "after a script's changes, with both charges");
	const bool scriptsRecordNothingMore = EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty();
	CHECK(scriptsRecordNothingMore);

	SECTION("a script sets the violent part to 0")
	{
		ScriptCalls("SetCrimeGoldViolent", "Faction.SetCrimeGoldViolent", Faction(faction), 0);
	}
	SECTION("a script sets the non-violent part to 0")
	{
		ScriptCalls("SetCrimeGold", "Faction.SetCrimeGold", Faction(faction), 0);
	}
	CheckCrimeGold(faction, {}, "after a script clears crime gold");
	CHECK(CountInLog("its crime gold was cleared from the script function") > 0);
	Pardon(faction);
	CheckHooksSee({ "H3 SetCrimeGoldValue", "H3 ModCrimeGoldValue", "H4 GetCrimeGoldValue", "H4 violent crime gold", "H4 non-violent crime gold",
		"Papyrus native call" });
}
