// SPDX-License-Identifier: GPL-3.0-or-later
// example-magistrate (docs/design/05 §6): its law file, merged into the Vanilla law, makes its court Whiterun's presenter. Here the courtroom is
// a room piece of the test cell on its navmesh (0x32AF1, 400 units west of where the player stands), and the player, charged with an assault,
// comes quietly to a Whiterun guard, who walks them there.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;
	constexpr std::int32_t kFine = 40;
	constexpr RE::FormID kCourtroom = 0x32AF1;
	constexpr RE::FormID kWoods = 0x10477F;  // an XMarker in the woods near Falkreath
	constexpr auto kPlugin = "CnPExampleMagistrate.esp";
	constexpr auto kPresenter = "magistrate:court";

	// Vanilla Scenes' arrest lines.
	constexpr RE::FormID kArrestGreetTopic = 0x821;
	constexpr RE::FormID kSubmitTopic = 0x822;
	// The court's.
	constexpr RE::FormID kGreetTopic = 0x80C;
	constexpr RE::FormID kAcceptTopic = 0x80D;
	constexpr RE::FormID kServeTopic = 0x80E;
	constexpr RE::FormID kPleadTopic = 0x80F;

	RE::FormID CourtForm(RE::FormID a_local) { return PluginForm<RE::TESForm>(a_local, kPlugin)->GetFormID(); }

	RE::Actor* AliasActor(std::uint32_t a_alias)
	{
		for (auto* alias : PluginForm<RE::TESQuest>(0x800, kPlugin)->aliases) {
			if (alias && alias->aliasID == a_alias) {
				return static_cast<RE::BGSRefAlias*>(alias)->GetActorReference();
			}
		}
		return nullptr;
	}

	RE::Actor* Bailiff() { return AliasActor(1); }
	RE::Actor* Magistrate() { return AliasActor(3); }

	// The player, charged with an assault in Whiterun, comes quietly to a Whiterun guard and is in the court's custody, with the guard as the
	// bailiff. Then Whiterun pardons, and the player is back at the start with their gold and Speech.
	class InCourtCustody
	{
	public:
		explicit InCourtCustody(const HoldNpcs& a_hold) :
			_guard((Prepare(), a_hold), 150.0f, 0.0f)
		{
			mark = EventMark();
			Report("skyrim:assault", kWhiterun);
			const bool began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").empty(); }, 30s);
			const bool greeted = began && WaitOnMain(
											  [this] {
												  const auto conversation = ReadConversation();
												  return conversation.open && conversation.speaker == _guard.id &&
														 conversation.chosen == ScenesForm(kArrestGreetTopic);
											  },
											  60s);
			INFO(std::format("the arrest: {}", Now()));
			REQUIRE(greeted);
			REQUIRE(Choose(ScenesForm(kSubmitTopic)));
			REQUIRE(WaitFor([] { return Custody() == kPresenter; }, 10s));
			guard = _guard.id;
		}

		InCourtCustody(const InCourtCustody&) = delete;
		InCourtCustody& operator=(const InCourtCustody&) = delete;

		~InCourtCustody()
		{
			try {
				EndConversation();
				Pardon(kWhiterun);
				ReturnToStart();
				OnMain([this] {
					SetPlayerGold(_gold);
					Player()->AsActorValueOwner()->SetBaseActorValue(RE::ActorValue::kSpeech, _speech);
					return true;
				});
			} catch (const std::exception& e) {
				logger::error("the court wasn't left: {}", e.what());
			}
		}

		// The player walks to the courtroom, where the bailiff brings them, and the magistrate greets them with the sentence.
		Conversation GoToCourt() const
		{
			OnMain([] {
				CallPapyrus(Player(), "ObjectReference", "SetPosition", 2320.0f, 2016.0f, 6976.0f);
				return true;
			});
			const bool greeted = WaitOnMain(
				[] {
					const auto conversation = ReadConversation();
					return conversation.open && Magistrate() && conversation.speaker == Magistrate()->GetFormID() &&
						   conversation.chosen == CourtForm(kGreetTopic);
				},
				90s);
			INFO(std::format("at court, {}; the bailiff {}; the magistrate {}; in session {}", Now(),
				OnMain([] { return Bailiff() ? Sight(Bailiff()->GetHandle()) : std::string("is none"); }),
				OnMain([] { return Magistrate() ? std::format("{}, disabled {}", Sight(Magistrate()->GetHandle()), Magistrate()->IsDisabled()) : std::string("is none"); }),
				OnMain([] { return PluginForm<RE::TESGlobal>(0x801, kPlugin)->value; })));
			REQUIRE(greeted);
			return OnMain([] { return ReadConversation(); });
		}

		RE::FormID guard = 0;
		std::size_t mark = 0;

	private:
		void Prepare()
		{
			WithTheVanillaLaw();
			ImportLaw("Magistrate", true);
			SetLaw("/jurisdictions/skyrim:whiterun/presenterParams/courtroom", std::format(R"("0x{:X}~Skyrim.esm")", kCourtroom).c_str());
			Pardon(kWhiterun);
			StandOnTheNavmesh();
			OnMain([this] {
				_gold = PlayerGold();
				_speech = Player()->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kSpeech);
				SetPlayerGold(100);
				return true;
			});
		}

		std::int32_t _gold = 0;
		float _speech = 0.0f;
		Guard _guard;
	};
}

TEST_CASE("with example-magistrate merged into the Vanilla law, the guard the player comes quietly to walks them to court, where the magistrate "
		  "reads the sentence; accepting it, the player pays the fine",
	"[examples]")
{
	const auto holds = WithTheVanillaLaw();
	const InCourtCustody custody(holds[0]);
	CHECK(OnMain([] { return Bailiff() ? Bailiff()->GetFormID() : 0; }) == custody.guard);
	const auto court = custody.GoToCourt();
	CHECK(std::ranges::contains(court.topics, CourtForm(kAcceptTopic)));
	CHECK(std::ranges::contains(court.topics, CourtForm(kServeTopic)));
	CHECK_FALSE(std::ranges::contains(court.topics, CourtForm(kPleadTopic)));
	REQUIRE(Choose(CourtForm(kAcceptTopic)));
	CHECK(WaitFor([&] { return !EventsSince(custody.mark, CnP::API::EventType::kSentenceDone).empty(); }, 60s));
	CHECK(Custody().empty());
	CHECK(OnMain([] { return PlayerGold(); }) == 100 - kFine);
}

TEST_CASE("before the court with a Speech of 50, the player pleads for its mercy and pays half the fine", "[examples]")
{
	const auto holds = WithTheVanillaLaw();
	const InCourtCustody custody(holds[0]);
	OnMain([] {
		Player()->AsActorValueOwner()->SetBaseActorValue(RE::ActorValue::kSpeech, 50.0f);
		return true;
	});
	const auto court = custody.GoToCourt();
	REQUIRE(std::ranges::contains(court.topics, CourtForm(kPleadTopic)));
	REQUIRE(Choose(CourtForm(kPleadTopic)));
	CHECK(WaitFor([&] { return !EventsSince(custody.mark, CnP::API::EventType::kSentenceDone).empty(); }, 60s));
	CHECK(OnMain([] { return PlayerGold(); }) == 100 - kFine / 2);
}

TEST_CASE("getting away from the bailiff on the way to court ends custody, and Whiterun charges the flight", "[examples]")
{
	const auto holds = WithTheVanillaLaw();
	const InCourtCustody custody(holds[0]);
	OnMain([] {
		CallPapyrus(Player(), "ObjectReference", "MoveTo", RE::TESForm::LookupByID<RE::TESObjectREFR>(kWoods), 0.0f, 0.0f, 0.0f, true);
		return true;
	});
	CHECK(WaitFor([&] { return !EventsSince(custody.mark, CnP::API::EventType::kIncidentRecorded, "magistrate:flight").empty(); }, 60s));
	CHECK(WaitFor([] { return Custody().empty(); }, 10s));
	CHECK(OnMain([] { return Charges(kWhiterun, "magistrate:flight").size(); }) == 1);
}
