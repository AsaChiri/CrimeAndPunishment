// SPDX-License-Identifier: GPL-3.0-or-later
// Tests that change the game's story, so that each runs on its own, alone in a run of the game (docs/design/03 §7): Cidhna Mine's frame
// (docs/design/03 §5.2).
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	// Vanilla Scenes' topics for the frame.
	constexpr RE::FormID kFrameSubmitTopic = 0x82F;
	constexpr RE::FormID kFrameResistTopic = 0x830;

	// The guards' ambush in MS01, and MS02, Cidhna Mine.
	constexpr RE::FormID kAmbushQuest = 0x210CD;
	constexpr RE::FormID kCidhnaMineQuest = 0x40A5E;

	// The Reach charges the player, so that its enforcement rules would send a guard. The player runs from the ambush (stage 10, which the ambush's
	// own line sets), leaves for another place and comes back, and stands on the test cell's navmesh. The Reach's NPCs.
	HoldNpcs RunFromTheAmbush()
	{
		INFO("a story test runs alone in a run of the game");
		REQUIRE_FALSE(StageDone(kAmbushQuest, 10));
		const auto holds = WithTheVanillaLaw();
		const auto reach = holds[6];
		Pardon(reach.hold.crimeFaction);
		Report("skyrim:assault", reach.hold.crimeFaction);
		OnMain([] {
			CallPapyrus(RE::TESForm::LookupByID<RE::TESQuest>(kAmbushQuest), "Quest", "SetStage", 10);
			return true;
		});
		REQUIRE(WaitFor([] { return StageDone(kAmbushQuest, 10); }, 15s));
		OnMain([] {
			CallPapyrus(Player(), "ObjectReference", "MoveTo", RE::TESForm::LookupByID<RE::TESObjectREFR>(kReleaseMarker), 0.0f, 0.0f, 0.0f, true);
			return true;
		});
		REQUIRE(WaitOnMain([] { return Player()->GetWorldspace() == RE::TESForm::LookupByID<RE::TESObjectREFR>(kReleaseMarker)->GetWorldspace(); }, 30s));
		std::this_thread::sleep_for(2s);
		ReturnToStart();
		StandOnTheNavmesh();
		return reach;
	}

	// The frame's Reach guard comes to the player with the original's two answers.
	void Greets(const Guard& a_guard)
	{
		const bool offered = WaitOnMain(
			[] {
				const auto topics = ReadConversation().topics;
				return std::ranges::contains(topics, ScenesForm(kFrameSubmitTopic)) && std::ranges::contains(topics, ScenesForm(kFrameResistTopic));
			},
			60s);
		INFO(OnMain([&] {
			return std::format("the guard: {}; the player in the cell {:X}, the guard in {:X}; {}", Sight(a_guard.handle), Player()->GetParentCell()->GetFormID(),
				ActorOf(a_guard.handle)->GetParentCell()->GetFormID(), Text(ReadConversation()));
		}));
		REQUIRE(offered);
	}

	// MS02 takes the player to the mine; no encounter began.
	void IntoTheStory(std::size_t a_mark)
	{
		CHECK(WaitFor([] { return StageDone(kAmbushQuest, 100); }, 30s));
		CHECK(WaitFor([] { return StageDone(kCidhnaMineQuest, 5); }, 30s));
		CHECK(EventsSince(a_mark, CnP::API::EventType::kEncounterBegan).empty());
	}
}

TEST_CASE("running from Cidhna Mine's ambush, coming quietly to a Reach guard leads into its story, while the Vanilla law's rules for the Reach wait",
	"[.story]")
{
	const auto reach = RunFromTheAmbush();
	const auto mark = EventMark();
	const Guard guard(reach, 300.0f, 0.0f);
	Greets(guard);
	REQUIRE(Choose(ScenesForm(kFrameSubmitTopic)));
	IntoTheStory(mark);
}

TEST_CASE("running from Cidhna Mine's ambush and resisting a Reach guard, yielding to it, putting the weapon away, leads into its story too",
	"[.story]")
{
	const auto reach = RunFromTheAmbush();
	const Armed armed;
	const auto mark = EventMark();
	const Guard guard(reach, 300.0f, 0.0f);
	Greets(guard);
	REQUIRE(Choose(ScenesForm(kFrameResistTopic)));
	const bool fights = WaitFor([&] { return Fighting(guard.handle); }, 15s);
	INFO(std::format("the guard: {}", OnMain([&] { return Sight(guard.handle); })));
	REQUIRE(fights);

	REQUIRE(Armed::Draw(true));
	REQUIRE(Armed::Draw(false));
	IntoTheStory(mark);
	CHECK(WaitFor([&] { return !Fighting(guard.handle); }, 10s));
}
