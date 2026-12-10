// SPDX-License-Identifier: GPL-3.0-or-later
// example-ambush: its law file, merged into the Vanilla law, makes example-hunters' bounty hunters ambush the player charged
// with a murder for a week. Here Winterhold's rule applies without the week, and the collector's rules are taken out of Winterhold's set; the player stands
// in the woods near Falkreath, as for the bounty collector (Collector.cpp), and is charged with one murder: the gang is one hunter.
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
	constexpr auto kPlugin = "CnPExampleAmbush.esp";
	constexpr auto kEncounter = "ambush:roadside";

	// The ambush's topics.
	constexpr RE::FormID kGreetTopic = 0x805;
	constexpr RE::FormID kFightTopic = 0x806;
	constexpr RE::FormID kRunTopic = 0x807;
	constexpr RE::FormID kSurrenderTopic = 0x808;

	RE::FormID AmbushForm(RE::FormID a_local) { return PluginForm<RE::TESForm>(a_local, kPlugin)->GetFormID(); }

	// The actors of a quest's aliases from a_first on that are out.
	std::size_t Out(RE::TESQuest* a_quest, std::uint32_t a_first)
	{
		std::size_t out = 0;
		for (auto* alias : a_quest->aliases) {
			const auto* actor = alias && alias->aliasID >= a_first ? static_cast<RE::BGSRefAlias*>(alias)->GetActorReference() : nullptr;
			out += actor && !actor->IsDisabled() ? 1 : 0;
		}
		return out;
	}

	// The gang members the ambush has brought.
	std::size_t GangOut() { return Out(PluginForm<RE::TESQuest>(0x800, kPlugin), 2); }

	// The hunters and the gang members out.
	std::size_t AllOut() { return GangOut() + Out(PluginForm<RE::TESQuest>(0x800, "CnPExampleHunters.esp"), 1); }

	// The hunters ambush the player in the wilderness, and the ambusher greets. Then Winterhold pardons, and back at the start the hunters and
	// the gang go home.
	class Ambush
	{
	public:
		Ambush()
		{
			WithTheVanillaLaw();
			ImportLaw("Ambush", true);
			Pardon(kWinterhold);
			SetLaw("/jurisdictions/skyrim:winterhold/enforcement/collector", "null");
			SetLaw("/jurisdictions/skyrim:winterhold/enforcement/collector_attack", "null");
			SetLaw("/jurisdictions/skyrim:winterhold/enforcement/hunt/when", R"("=days_since('ambush:roadside') >= 1")");
			OnMain([] {
				CallPapyrus(Player(), "ObjectReference", "MoveTo", RE::TESForm::LookupByID<RE::TESObjectREFR>(kSpot), 0.0f, 0.0f, 0.0f, true);
				return true;
			});
			if (!WaitOnMain([] { return Player()->Is3DLoaded() && Player()->GetPosition().GetDistance(RE::TESForm::LookupByID<RE::TESObjectREFR>(kSpot)->GetPosition()) < 300.0f; }, 60s)) {
				throw Failure("the player didn't get to the wilderness");
			}
			std::this_thread::sleep_for(3s);  // the cells around load
			mark = EventMark();
			Report("skyrim:murder", kWinterhold);
			began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, kEncounter).empty(); }, 30s);
			enforcer = Api().GetEnforcer(kEncounter);
			greeted = began && WaitOnMain(
								   [this] {
									   const auto conversation = ReadConversation();
									   return conversation.open && conversation.speaker == enforcer && conversation.chosen == AmbushForm(kGreetTopic);
								   },
								   120s);
			greeting = OnMain([] { return ReadConversation(); });
			gang = OnMain([] { return GangOut(); });
		}

		Ambush(const Ambush&) = delete;
		Ambush& operator=(const Ambush&) = delete;

		~Ambush()
		{
			try {
				EndConversation();
				Pardon(kWinterhold);
				ReturnToStart();
				if (!WaitOnMain([] { return AllOut() == 0; }, 30s)) {
					logger::error("the hunters and the gang didn't go home");
				}
				OnMain([] {
					Player()->AsActorValueOwner()->RestoreActorValue(RE::ActorValue::kHealth, 100000.0f);
					return true;
				});
			} catch (const std::exception& e) {
				logger::error("the ambush wasn't left: {}", e.what());
			}
		}

		std::string Text() const { return std::format("at the greeting, {}; the gang out: {}; {}", SkyrimTestFramework::Text(greeting), gang, Now()); }

		// The ambusher has greeted, and the player chooses a line.
		void Answer(RE::FormID a_topic) const
		{
			INFO(Text());
			REQUIRE(began);
			REQUIRE(greeted);
			const bool chosen = Choose(AmbushForm(a_topic));
			INFO(std::format("after the answer, {}", Now()));
			REQUIRE(chosen);
		}

		// Once the ambusher's answer ends, its fragment chooses the response.
		bool Chosen(const char* a_response) const
		{
			return WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kResponseChosen, a_response).empty(); }, 30s);
		}

		bool Cancelled() const
		{
			return WaitFor(
				[this] {
					const auto ended = EventsSince(mark, CnP::API::EventType::kEncounterEnded, kEncounter);
					return ended.size() == 1 && ended[0].number == 0;
				},
				30s);
		}

		std::size_t mark = 0;
		bool began = false;
		bool greeted = false;
		RE::FormID enforcer = 0;
		Conversation greeting;
		std::size_t gang = 0;
	};
}

TEST_CASE("with example-ambush merged into the Vanilla law, a hunter of example-hunters ambushes the player with a gang and offers fighting, "
		  "running and surrendering; surrendering puts the player in the hold's custody",
	"[examples]")
{
	const Ambush ambush;
	INFO(ambush.Text());
	CHECK(ambush.gang == 1);
	CHECK(std::ranges::contains(ambush.greeting.topics, AmbushForm(kFightTopic)));
	CHECK(std::ranges::contains(ambush.greeting.topics, AmbushForm(kRunTopic)));
	CHECK(std::ranges::contains(ambush.greeting.topics, AmbushForm(kSurrenderTopic)));
	ambush.Answer(kSurrenderTopic);
	CHECK(WaitFor([] { return Custody() == "guards:conversation"; }, 10s));
	CHECK(OnMain([] { return Api().GetJurisdiction("guards:conversation"); }) == kWinterhold);
}

TEST_CASE("fighting the ambush, bringing the ambusher down cancels it, and the charges stay", "[examples]")
{
	const Ambush ambush;
	ambush.Answer(kFightTopic);
	REQUIRE(ambush.Chosen("ambush:fight"));
	OnMain([&] {
		CallPapyrus(RE::TESForm::LookupByID<RE::Actor>(ambush.enforcer), "Actor", "Kill", static_cast<RE::Actor*>(nullptr));
		return true;
	});
	CHECK(ambush.Cancelled());
	CHECK_FALSE(Charges(kWinterhold).empty());
	CHECK(Custody().empty());
}

TEST_CASE("fighting the ambush and badly hurt, the player surrenders to the ambusher", "[examples]")
{
	const Ambush ambush;
	ambush.Answer(kFightTopic);
	REQUIRE(ambush.Chosen("ambush:fight"));
	OnMain([] {
		auto* values = Player()->AsActorValueOwner();
		values->DamageActorValue(RE::ActorValue::kHealth, 0.9f * values->GetPermanentActorValue(RE::ActorValue::kHealth));
		return true;
	});
	CHECK(WaitFor([] { return Custody() == "guards:conversation"; }, 10s));
}

TEST_CASE("running from the ambush, the player who gets 4000 units from the ambusher gets away, which cancels it", "[examples]")
{
	const Ambush ambush;
	ambush.Answer(kRunTopic);
	REQUIRE(ambush.Chosen("ambush:run"));
	OnMain([&] {
		CallPapyrus(Player(), "ObjectReference", "MoveTo", static_cast<RE::TESObjectREFR*>(RE::TESForm::LookupByID<RE::Actor>(ambush.enforcer)), 5000.0f, 0.0f, 0.0f, true);
		return true;
	});
	CHECK(ambush.Cancelled());
	CHECK_FALSE(Charges(kWinterhold).empty());
}
