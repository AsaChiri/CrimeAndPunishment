// SPDX-License-Identifier: GPL-3.0-or-later
// example-vigilants (docs/design/05 §6): its law file, merged into the Vanilla law, makes the Vigilants of Stendarr start the guards' arrest for a
// crime tagged heresy. The tests' own crime cnpgt:heresy is reported to Whiterun, and a Vigilant stands in front of the player, with no guard
// near.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;
	constexpr RE::FormID kVigilant = 0x10C456;  // EncVigilantOfStendarr01NordM02

	// Vanilla Scenes' topics.
	constexpr RE::FormID kGreetTopic = 0x821;
	constexpr RE::FormID kSubmitTopic = 0x822;
}

TEST_CASE("with the Vigilants example merged into the Vanilla law, a Vigilant who sees the player charged with heresy walks up and begins the "
		  "guards' arrest; coming quietly puts the player in the hold's custody",
	"[examples]")
{
	WithTheVanillaLaw();
	ImportLaw("Vigilants", true);
	Pardon(kWhiterun);
	StandOnTheNavmesh();
	const Guard vigilant(kWhiterun, OnMain([] { return RE::TESForm::LookupByID<RE::TESNPC>(kVigilant); }), 450.0f, 0.0f);
	const auto mark = EventMark();
	Report("cnpgt:heresy", kWhiterun);
	const bool began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").empty(); }, 30s);
	const bool greeted = began && WaitOnMain(
									  [&] {
										  const auto conversation = ReadConversation();
										  return conversation.open && conversation.speaker == vigilant.id;
									  },
									  60s);
	const auto greeting = OnMain([] { return ReadConversation(); });
	INFO(std::format("at the greeting, {}; the Vigilant: {}", Text(greeting), OnMain([&] { return Sight(vigilant.handle); })));
	REQUIRE(began);
	CHECK(Api().GetEnforcer("guards:arrest") == vigilant.id);
	REQUIRE(greeted);
	CHECK(greeting.chosen == ScenesForm(kGreetTopic));
	const bool submitted = Choose(ScenesForm(kSubmitTopic));
	INFO(std::format("after coming quietly, {}", Now()));
	REQUIRE(submitted);
	CHECK(WaitFor([] { return Custody() == "guards:conversation"; }, 10s));
}
