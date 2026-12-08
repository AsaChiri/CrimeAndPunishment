// SPDX-License-Identifier: GPL-3.0-or-later
// Forms created in play, as the bridge saves them and reads them back (docs/design/02 §8).
#include "CnP.h"
#include "CrimeHelpers.h"

#include "bridge/Game.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

TEST_CASE("a form created in play is saved by its ID; once the game has deleted it, it is read as none, and the incident that names it stays", "[saves]")
{
	const auto holds = WithTheVanillaLaw();
	const auto faction = holds[0].hold.crimeFaction;
	Pardon(faction);
	const cnp::bridge::Game game;
	const auto npc = PlaceNpc(holds[0], 0.0f);
	const auto [id, text] = OnMain([&] {
		const auto form = ActorOf(npc)->GetFormID();
		return std::pair{ form, game.EncodeForm(form) };
	});
	INFO(std::format("{:X}, saved as {}", id, text));
	CHECK(id >> 24 == 0xFF);
	CHECK(text == std::format("0x{:X}", id));
	CHECK(OnMain([&] { return game.DecodeForm(text); }) == id);

	const auto incident = Report("skyrim:assault", faction, id);
	OnMain([npc] {
		Remove(npc);
		return true;
	});
	SaveAndLoad();
	INFO(OnMain([id] {
		const auto* form = RE::TESForm::LookupByID(id);
		return !form ? std::string("the game has no such form") : std::format("the game has it, {}deleted, {}disabled", form->IsDeleted() ? "" : "not ", form->IsDisabled() ? "" : "not ");
	}));
	CHECK(OnMain([&] { return game.DecodeForm(text); }) == 0);
	CHECK(std::ranges::contains(OnMain([faction] { return Charges(faction); }), incident));
	Pardon(faction);
}
