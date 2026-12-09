// SPDX-License-Identifier: GPL-3.0-or-later
// Forms created in play, as the bridge saves them and reads them back (docs/design/02 §8).
#include "CnP.h"
#include "CrimeHelpers.h"

#include "bridge/Game.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	// For the law's expressions: the ID of the victim the law reads.
	class VictimFunction final : public CnP::API::IFunction
	{
	public:
		double Call(const CnP::API::IArgs&, const CnP::API::IExprContext& a_context) const noexcept override { return a_context.Victim(); }
	};
}

// The game gives the ID of a deleted form created in play to a form it creates later.
TEST_CASE("a form created in play is saved by its ID; once the game has deleted it, the law reads it as none, also after a load, and the incident that "
		  "names it stays",
	"[saves]")
{
	static VictimFunction victim;
	static const bool registered = OnMain([] { return Api().RegisterFunction("cnpgt.victim", &victim); });
	REQUIRE(registered);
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

	// A statute that charges an assault while the law reads the NPC as its victim.
	const auto statute = std::format(R"({{ "title": "the NPC", "match": {{ "crimes": ["skyrim:assault"] }}, "when": "=cnpgt.victim() == {}" }})", id);
	SetLaw("/statutes/cnpgt:the_npc", statute.c_str());
	SetLaw("/codes/vanilla:hold/statutes/cnpgt:the_npc", "{}");
	const auto incident = Report("skyrim:assault", faction, id);
	const auto namesTheNpc = [faction, incident] { return std::ranges::contains(OnMain([faction] { return Charges(faction, "cnpgt:the_npc"); }), incident); };
	CHECK(namesTheNpc());
	Remove(npc);
	CHECK(WaitFor([&] { return !namesTheNpc(); }, 10s));
	SaveAndLoad();
	CHECK_FALSE(namesTheNpc());
	CHECK(std::ranges::contains(OnMain([faction] { return Charges(faction); }), incident));
	Pardon(faction);
}
