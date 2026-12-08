// SPDX-License-Identifier: GPL-3.0-or-later
// Shadow mode (docs/design/02 §11). Its test is hidden: game-tests.ps1 -Shadow (tests/game/game-tests.ps1.in) turns shadow mode on for a run and runs it.
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

TEST_CASE("in shadow mode, the engine's crime functions run as in the original game; CnP records incidents and works out charges, answers none of "
		  "the engine's questions and begins nothing",
	"[.shadow]")
{
	REQUIRE(ReadLog("CrimeAndPunishment.log").contains("shadow mode is on"));
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[8];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	auto* crimeFaction = OnMain([faction] { return RE::TESForm::LookupByID<RE::TESFaction>(faction); });
	constexpr auto kScript = "CnPGT_ScriptCalls";
	CallGlobal(kScript, "SetCrimeGold", crimeFaction, 0);
	CallGlobal(kScript, "SetCrimeGoldViolent", crimeFaction, 0);

	auto* gold = RE::TESForm::LookupByID(kGold);
	Committed crime;
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto victim = a_npcs[0];
		crime = Commit("skyrim:pickpocket", CrimeType::kPickpocket, hold, victim, [victim, gold] { PickpocketAlarm(Player(), ActorOf(victim), gold, 1); });
	});
	CHECK(std::ranges::contains(OnMain([faction] { return Charges(faction); }), crime.incident));
	// Crime gold is the engine's own: the pickpocketing's bounty, not CnP's answer.
	const auto bounty = OnMain([] { return GameSettingInt("iCrimeGoldPickpocket"); });
	CHECK(crime.goldAfter == crime.goldBefore + static_cast<std::uint32_t>(bounty));
	CallGlobal(kScript, "SetCrimeGold", crimeFaction, 500);
	const auto read = CallGlobal(kScript, "GetCrimeGold", crimeFaction);
	CHECK((read.IsInt() ? read.GetSInt() : -1) == 500);

	const auto guard = PlaceGuard(hold, 3000.0f, 0.0f);
	auto* guardActor = OnMain([guard] {
		auto* actor = ActorOf(guard);
		actor->EnableAI(false);
		return actor;
	});
	const auto begun = CallGlobal("CnP", "RequestEncounter", guardActor);
	CHECK(begun.IsString());
	CHECK(begun.GetString().empty());

	OnMain([guard] {
		Remove(guard);
		return true;
	});
	CallGlobal(kScript, "SetCrimeGold", crimeFaction, 0);
	CallGlobal(kScript, "SetCrimeGoldViolent", crimeFaction, 0);
	Pardon(faction);
}
