// SPDX-License-Identifier: GPL-3.0-or-later
// Vanilla Scenes, the bounty collector (docs/design/03 §5.2): in the wilderness, while the Vanilla law's rule for a hold asks for him, he comes from
// the nearest wilderness-encounter center and asks the player to pay. The player stands in the woods near Falkreath, where no hostile NPC is
// placed, at a marker 2268 units from the center 0x8F640, and is charged with a murder in Winterhold, whose guards are far away: his price is
// 1000 for the murder and 200 for the incident.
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
	constexpr std::int32_t kPrice = 1200;

	// Vanilla Scenes' topics for the collector.
	constexpr RE::FormID kGreetTopic = 0x888;
	constexpr RE::FormID kWhatTopic = 0x889;
	constexpr RE::FormID kPayTopic = 0x88A;
	constexpr RE::FormID kRefuseTopic = 0x88B;
	constexpr RE::FormID kSubmitTopic = 0x88C;

	bool Offered(RE::FormID a_topic)
	{
		return WaitOnMain([a_topic] { return std::ranges::contains(ReadConversation().topics, ScenesForm(a_topic)); }, 30s);
	}

	// The collector, and the globals that Vanilla Scenes' lines read.
	std::string State()
	{
		const auto enforcer = Api().GetEnforcer("collector:demand");
		auto* collector = RE::TESForm::LookupByID<RE::Actor>(enforcer);
		const auto global = [](RE::FormID a_local) { return PluginForm<RE::TESGlobal>(a_local, "VanillaScenes.esp")->value; };
		return std::format("the collector: {}; hold {}, price {}, pay {}, refuse {}", collector ? Sight(collector->GetHandle()) : std::format("none ({:X})", enforcer),
			global(0x882), global(0x883), global(0x884), global(0x885));
	}

	// The player stands in the wilderness and is charged with a murder in Winterhold: the collector comes, walks up and greets, and the player asks
	// what he wants. Back at the start, Winterhold pardons.
	class Demand
	{
	public:
		Demand()
		{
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
			began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "collector:demand").empty(); }, 30s);
			greeted = began && WaitOnMain(
								   [] {
									   const auto conversation = ReadConversation();
									   return conversation.open && conversation.line && conversation.chosen == ScenesForm(kGreetTopic);
								   },
								   120s);
			greeting = OnMain([] { return ReadConversation(); });
			state = OnMain([] { return State(); });
		}

		Demand(const Demand&) = delete;
		Demand& operator=(const Demand&) = delete;

		~Demand()
		{
			try {
				EndConversation();
				Pardon(kWinterhold);
				ReturnToStart();
			} catch (const std::exception& e) {
				logger::error("the wilderness wasn't left: {}", e.what());
			}
		}

		std::string Text() const
		{
			return std::format("at the greeting, {}; {}; lines: {}", SkyrimTestFramework::Text(greeting), state, SkyrimTestFramework::Text(SaidSince(lines)));
		}

		// He greets, and the player asks what he wants: refusing and going with him are offered, and paying when the player has his price.
		void Ask(bool a_canPay) const
		{
			INFO(Text());
			REQUIRE(began);
			REQUIRE(greeted);
			const bool asked = Choose(ScenesForm(kWhatTopic));
			INFO(std::format("after asking, {}", Now()));
			REQUIRE(asked);
			CHECK(Offered(kRefuseTopic));
			CHECK(Offered(kSubmitTopic));
			CHECK(OnMain([] { return std::ranges::contains(ReadConversation().topics, ScenesForm(kPayTopic)); }) == a_canPay);
		}

		const std::size_t lines = SaidMark();
		std::size_t mark = 0;
		bool began = false;
		bool greeted = false;
		Conversation greeting;
		std::string state;
	};
}

TEST_CASE("in the wilderness, the bounty collector of a hold that charges the player with a murder comes and asks them to pay; paying his price "
		  "pardons the hold",
	"[scenes]")
{
	WithTheVanillaLaw();
	Pardon(kWinterhold);
	OnMain([] {
		SetPlayerGold(2000);
		return true;
	});
	const Demand demand;
	demand.Ask(true);
	const bool paid = Choose(ScenesForm(kPayTopic));
	INFO(std::format("after paying, {}", Now()));
	REQUIRE(paid);
	CHECK(WaitFor([&] { return EventsSince(demand.mark, CnP::API::EventType::kEncounterEnded, "collector:demand").size() == 1; }, 30s));
	CHECK(OnMain([] { return PlayerGold(); }) == 2000 - kPrice);
	CHECK(Charges(kWinterhold).empty());
	CHECK(Custody().empty());
}

TEST_CASE("refusing to pay the bounty collector ends his demand, and he attacks", "[scenes]")
{
	WithTheVanillaLaw();
	Pardon(kWinterhold);
	GodMode();
	const Demand demand;
	demand.Ask(false);
	const bool refused = Choose(ScenesForm(kRefuseTopic));
	INFO(std::format("after refusing, {}", Now()));
	REQUIRE(refused);
	CHECK(WaitFor([&] { return EventsSince(demand.mark, CnP::API::EventType::kEncounterEnded, "collector:demand").size() == 1; }, 30s));
	CHECK(WaitFor([&] { return !EventsSince(demand.mark, CnP::API::EventType::kEncounterBegan, "guards:attack").empty(); }, 30s));
	CHECK(OnMain([&] { return Api().GetEnforcer("guards:attack") == demand.greeting.speaker; }));
	CHECK_FALSE(Charges(kWinterhold).empty());
}

TEST_CASE("the bounty collector says each of his lines in the original game's voice, which the build copies from the game's archives", "[scenes]")
{
	// Each of his lines as the engine makes it for him to say, with the voice file it looks for, and whether the game's files have it.
	const auto voices = OnMain([] {
		auto* watch = PluginForm<RE::TESQuest>(0x88E, "VanillaScenes.esp");
		RE::Actor* collector = nullptr;
		for (auto* alias : watch->aliases) {
			if (alias && alias->aliasID == 1) {
				collector = static_cast<RE::BGSRefAlias*>(alias)->GetActorReference();
			}
		}
		std::vector<std::pair<std::string, bool>> found;
		for (RE::FormID local = 0x890; collector && local <= 0x89D; ++local) {
			auto* line = PluginForm<RE::TESTopicInfo>(local, "VanillaScenes.esp");
			RE::BSTSmartPointer<RE::DialogueItem> item{ new RE::DialogueItem(line->parentTopic->ownerQuest, line->parentTopic, line, collector) };
			for (const auto* response : item->responses) {
				// The engine's path begins with Data\ and ends in .wav; the game's files, loose or in its archives, have the .fuz file.
				const std::string voice = response->voice.c_str();
				auto file = std::filesystem::path(voice).replace_extension(".fuz").string();
				if (file.starts_with("Data\\")) {
					file.erase(0, 5);
				}
				found.emplace_back(voice, RE::BSResourceNiBinaryStream(file).good());
			}
		}
		return found;
	});
	std::string text;
	for (const auto& [voice, there] : voices) {
		text += std::format("{} {}; ", voice, there ? "is there" : "isn't there");
	}
	INFO(text);
	CHECK(voices.size() == 14);
	CHECK(std::ranges::all_of(voices, [](const auto& a_voice) { return a_voice.second; }));
}
