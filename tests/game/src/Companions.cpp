// SPDX-License-Identifier: GPL-3.0-or-later
// Vanilla Scenes, the Companions (docs/design/03 §5.2): after a crime in Jorrvaskr, a member of their Circle walks up and asks the player to pay;
// apologizing submits, and the conversation goes on in custody with the fine. The player is charged with pickpocketing: a fine of 25 gold,
// and confiscation, which takes nothing, as the Companions have no evidence chest. The member is a copy of Farkas.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kCompanions = 0x48362;  // CompanionsFaction
	constexpr RE::FormID kFarkas = 0x1A692;
	constexpr std::int32_t kFine = 25;

	// Vanilla Scenes' topics for the Companions.
	constexpr RE::FormID kGreetTopic = 0x867;
	constexpr RE::FormID kSubmitTopic = 0x869;
	constexpr RE::FormID kRefuseTopic = 0x86A;
	constexpr RE::FormID kPayTopic = 0x86C;
	constexpr RE::FormID kCantPayTopic = 0x86D;

	RE::TESNPC* Farkas()
	{
		auto* base = OnMain([] { return RE::TESForm::LookupByID<RE::TESNPC>(kFarkas); });
		if (!base) {
			throw Failure("Farkas isn't in Skyrim.esm");
		}
		return base;
	}

	bool Offered(RE::FormID a_topic)
	{
		return WaitOnMain([a_topic] { return std::ranges::contains(ReadConversation().topics, ScenesForm(a_topic)); }, 30s);
	}

	// The member stands at its post, and a pickpocketing is reported to the Companions: the Vanilla law's rule for members within 4000 units
	// begins companions:confront with it, and it walks up and greets.
	class Confrontation
	{
	public:
		Confrontation() :
			member(kCompanions, Farkas(), 450.0f, 0.0f)
		{
			Report("skyrim:pickpocket", kCompanions);
			began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "companions:confront").empty(); }, 30s);
			greeted = began && WaitOnMain(
								   [this] {
									   const auto conversation = ReadConversation();
									   return conversation.open && conversation.speaker == member.id;
								   },
								   60s);
			greeting = OnMain([] { return ReadConversation(); });
		}

		Confrontation(const Confrontation&) = delete;
		Confrontation& operator=(const Confrontation&) = delete;

		std::string Text() const
		{
			return std::format("at the greeting, {}; the member: {}", SkyrimTestFramework::Text(greeting), OnMain([this] { return Sight(member.handle); }));
		}

		// The member greets, and the player apologizes: the encounter ends, and the conversation goes on in the presenter.
		void Apologize() const
		{
			INFO(Text());
			REQUIRE(began);
			REQUIRE(greeted);
			CHECK(greeting.chosen == ScenesForm(kGreetTopic));
			CHECK(std::ranges::contains(greeting.topics, ScenesForm(kRefuseTopic)));
			const bool apologized = Choose(ScenesForm(kSubmitTopic));
			INFO(std::format("after apologizing, {}", Now()));
			REQUIRE(apologized);
			CHECK(WaitFor([] { return Custody() == "companions:payment"; }, 10s));
			CHECK(EventsSince(mark, CnP::API::EventType::kEncounterEnded, "companions:confront").size() == 1);
		}

		const std::size_t mark = EventMark();
		const Guard member;
		bool began = false;
		bool greeted = false;
		Conversation greeting;
	};
}

TEST_CASE("after a crime in Jorrvaskr, a member of the Companions' Circle walks up and asks the player to pay; apologizing puts the player in "
		  "the custody of companions:payment, and they pay the fine",
	"[scenes]")
{
	WithTheVanillaLaw();
	Pardon(kCompanions);
	StandOnTheNavmesh();
	OnMain([] {
		SetPlayerGold(100);
		return true;
	});
	const Confrontation confrontation;
	confrontation.Apologize();

	const bool offered = Offered(kPayTopic);
	INFO(std::format("in custody, {}", Now()));
	CHECK(offered);
	const bool paid = Choose(ScenesForm(kPayTopic));
	INFO(std::format("after paying, {}", Now()));
	REQUIRE(paid);
	CHECK(WaitFor([&] { return !EventsSince(confrontation.mark, CnP::API::EventType::kSentenceAccepted).empty(); }, 30s));
	CHECK(WaitFor([&] { return !EventsSince(confrontation.mark, CnP::API::EventType::kSentenceDone).empty(); }, 60s));
	CHECK(Custody().empty());
	CHECK(OnMain([] { return PlayerGold(); }) == 100 - kFine);
	CHECK(Charges(kCompanions).empty());
}

TEST_CASE("the player who can't pay a member of the Companions' Circle is sent away, and the charges stay", "[scenes]")
{
	WithTheVanillaLaw();
	Pardon(kCompanions);
	StandOnTheNavmesh();
	OnMain([] {
		SetPlayerGold(0);
		return true;
	});
	const Confrontation confrontation;
	confrontation.Apologize();

	const bool offered = Offered(kCantPayTopic);
	INFO(std::format("in custody, {}", Now()));
	CHECK(offered);
	CHECK_FALSE(OnMain([] { return std::ranges::contains(ReadConversation().topics, ScenesForm(kPayTopic)); }));
	const bool sentAway = Choose(ScenesForm(kCantPayTopic));
	INFO(std::format("after saying so, {}", Now()));
	REQUIRE(sentAway);
	CHECK(WaitFor([] { return Custody().empty(); }, 30s));
	CHECK(EventsSince(confrontation.mark, CnP::API::EventType::kSentenceAccepted).empty());
	CHECK_FALSE(Charges(kCompanions).empty());
}

TEST_CASE("refusing to pay a member of the Companions' Circle ends the encounter, and the charges stay; a member the player talks to then asks "
		  "again",
	"[scenes]")
{
	WithTheVanillaLaw();
	Pardon(kCompanions);
	StandOnTheNavmesh();
	const Confrontation confrontation;
	INFO(confrontation.Text());
	REQUIRE(confrontation.greeted);
	const bool refused = Choose(ScenesForm(kRefuseTopic));
	INFO(std::format("after refusing, {}", Now()));
	REQUIRE(refused);
	CHECK(WaitFor([&] { return EventsSince(confrontation.mark, CnP::API::EventType::kEncounterEnded, "companions:confront").size() == 1; }, 30s));
	CHECK(Custody().empty());
	CHECK_FALSE(Charges(kCompanions).empty());

	EndConversation();
	const bool talking = TalkTo(confrontation.member.handle);
	INFO(std::format("talking, {}", Now()));
	REQUIRE(talking);
	CHECK(WaitFor([&] { return EventsSince(confrontation.mark, CnP::API::EventType::kEncounterBegan, "companions:confront").size() == 2; }, 10s));
	const bool offered = Offered(kSubmitTopic) && Offered(kRefuseTopic);
	INFO(std::format("after the member's line, {}", Now()));
	CHECK(offered);
}
