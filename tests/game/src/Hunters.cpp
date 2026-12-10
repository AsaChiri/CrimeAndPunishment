// SPDX-License-Identifier: GPL-3.0-or-later
// example-hunters: its bounty hunters come while an enforcement rule of the law names their faction. The rule here is
// Winterhold's, for a murder, with the guards' arrest; the collector's rules are taken out of Winterhold's set. The player stands in the woods
// near Falkreath, as for the bounty collector (Collector.cpp), 2268 units from the wilderness-encounter center 0x8F640.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWinterhold = 0x2816F;  // CrimeFactionWinterhold
	constexpr RE::FormID kSpot = 0x10477F;       // an XMarker of the wilderness encounter at 0x8F640
	constexpr auto kPlugin = "CnPExampleHunters.esp";

	// The hunters the mod's quest keeps.
	std::vector<RE::Actor*> HuntersNow()
	{
		std::vector<RE::Actor*> hunters;
		for (auto* alias : PluginForm<RE::TESQuest>(0x800, kPlugin)->aliases) {
			if (alias && alias->aliasID != 0) {
				hunters.push_back(static_cast<RE::BGSRefAlias*>(alias)->GetActorReference());
			}
		}
		return hunters;
	}

	std::string Hunters()
	{
		std::string text;
		for (auto* hunter : HuntersNow()) {
			text += hunter ? std::format("{}; ", Sight(hunter->GetHandle())) : "none; ";
		}
		return text;
	}
}

TEST_CASE("with a rule of the law naming them, example-hunters' bounty hunters come to the player in the wilderness, and one of them begins "
		  "the rule's encounter; once they aren't wanted, they go home",
	"[examples]")
{
	WithTheVanillaLaw();
	Pardon(kWinterhold);
	SetLaw("/jurisdictions/skyrim:winterhold/enforcement/collector", "null");
	SetLaw("/jurisdictions/skyrim:winterhold/enforcement/collector_attack", "null");
	SetLaw("/jurisdictions/skyrim:winterhold/enforcement/hunters",
		R"({ "order": 5, "match": { "crimes": ["skyrim:murder"] }, "who": { "faction": "0x805~CnPExampleHunters.esp" }, "encounter": "guards:arrest" })");
	REQUIRE(OnMain([] { return std::ranges::all_of(HuntersNow(), [](RE::Actor* a_hunter) { return a_hunter && a_hunter->IsDisabled(); }); }));

	OnMain([] {
		CallPapyrus(Player(), "ObjectReference", "MoveTo", RE::TESForm::LookupByID<RE::TESObjectREFR>(kSpot), 0.0f, 0.0f, 0.0f, true);
		return true;
	});
	REQUIRE(WaitOnMain([] { return Player()->Is3DLoaded() && Player()->GetPosition().GetDistance(RE::TESForm::LookupByID<RE::TESObjectREFR>(kSpot)->GetPosition()) < 300.0f; }, 60s));
	std::this_thread::sleep_for(3s);  // the cells around load
	const auto mark = EventMark();
	Report("skyrim:murder", kWinterhold);
	const bool began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").empty(); }, 30s);
	const auto enforcer = Api().GetEnforcer("guards:arrest");
	const bool greeted = began && WaitOnMain(
									  [enforcer] {
										  const auto conversation = ReadConversation();
										  return conversation.open && conversation.speaker == enforcer;
									  },
									  120s);
	INFO(std::format("the hunters: {}; {}", OnMain([] { return Hunters(); }), Now()));
	CHECK(began);
	CHECK(OnMain([enforcer] { return std::ranges::any_of(HuntersNow(), [enforcer](RE::Actor* a_hunter) { return a_hunter && a_hunter->GetFormID() == enforcer; }); }));
	CHECK(greeted);

	EndConversation();
	Pardon(kWinterhold);
	ReturnToStart();
	CHECK(WaitOnMain([] { return std::ranges::all_of(HuntersNow(), [](RE::Actor* a_hunter) { return a_hunter->IsDisabled(); }); }, 30s));
}
