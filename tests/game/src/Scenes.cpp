// SPDX-License-Identifier: GPL-3.0-or-later
#include "Scenes.h"

#include "CnP.h"
#include "ui/Client.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;

namespace cnp_game_tests
{
	namespace
	{
		// The test plugin's quest that holds an NPC where it stands, as at its post (tests/game/papyrus/CnPGT_PostScript.psc).
		RE::TESQuest* Post() { return TestForm<RE::TESQuest>(0x825); }
	}

	RE::FormID ScenesForm(RE::FormID a_local) { return PluginForm(a_local, "VanillaScenes.esp")->GetFormID(); }

	std::string Custody() { return cnp::ui::Client(Api()).GetCustody(); }

	std::string Now()
	{
		return Text(OnMain([] { return ReadConversation(); }));
	}

	// The navmesh is a rectangle from (2112, 1856) to (2688, 2176) at the height 6976, under a table from (2521, 1931) to (2727, 2034). The player
	// stands at its east end, north of the table, facing west along it, landed.
	void StandOnTheNavmesh()
	{
		static constexpr RE::NiPoint3 kSpot{ 2640.0f, 2104.0f, 6976.0f };
		OnMain([] {
			auto* player = Player();
			CallPapyrus(player, "ObjectReference", "SetAngle", 0.0f, 0.0f, 270.0f);
			CallPapyrus(player, "ObjectReference", "SetPosition", kSpot.x, kSpot.y, kSpot.z);
			return true;
		});
		if (!WaitOnMain([] { return Player()->GetPosition().GetDistance(kSpot) < 50.0f && !Player()->IsInMidair(); }, 10s)) {
			throw Failure(std::format("the player didn't get onto the test cell's navmesh: {}", OnMain([] {
				auto* player = Player();
				const auto at = player->GetPosition();
				const auto* cell = player->GetParentCell();
				return std::format("at ({:.0f}, {:.0f}, {:.0f}) in {}, {:.0f} units away{}", at.x, at.y, at.z, cell ? cell->GetFormEditorID() : "no cell",
					at.GetDistance(kSpot), player->IsInMidair() ? ", in the air" : "");
			})));
		}
	}

	Guard::Guard(const HoldNpcs& a_hold, float a_distance, float a_side) :
		Guard(a_hold.hold.crimeFaction, PlaceGuard(a_hold, a_distance, a_side))
	{}

	Guard::Guard(RE::FormID a_faction, RE::TESNPC* a_base, float a_distance, float a_side) :
		Guard(a_faction, OnMain([=] { return Place(a_base, a_distance, a_side); }))
	{}

	Guard::Guard(RE::FormID a_faction, RE::ObjectRefHandle a_handle) :
		faction(a_faction), handle(a_handle)
	{
		id = OnMain([this] {
			auto* actor = ActorOf(handle);
			CallPapyrus(Post(), "CnPGT_PostScript", "Hold", actor);
			return actor->GetFormID();
		});
		std::this_thread::sleep_for(1s);  // it sees the player
	}

	Guard::~Guard()
	{
		try {
			EndConversation();
			Pardon(faction);
			OnMain([] {
				CallPapyrus(Post(), "CnPGT_PostScript", "Release");
				return true;
			});
			Remove(handle);
		} catch (const std::exception& e) {
			logger::error("the guard wasn't cleared up: {}", e.what());
		}
	}
}
