// SPDX-License-Identifier: GPL-3.0-or-later
// The examples of the design documents behave as the documents say.
#include "FakeGame.h"

#include <catch2/catch_test_macros.hpp>

#include <functional>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kGuard = 0xA1;     // a guard of Whiterun
	constexpr FormID kFarGuard = 0xA2;  // another, farther from the player
	constexpr FormID kHunter = 0xB1;    // one of example-hunters' hunters
	constexpr FormID kVigilant = 0xC1;  // a Vigilant of Stendarr
	constexpr FormID kShrine = 0x000D9F00;

	constexpr std::string_view kTalosLaw = "tests/data/ExampleTests/Laws/Talos.json";

	// The siege of 05 §3: the path of Whiterun's theft fine in its code, and the tripled fine.
	constexpr std::string_view kFine = "/codes/realism:whiterun/statutes/realism:theft/punishments/fine/params/gold";
	constexpr std::string_view kTripled = R"x("=floor(incident.count * incident.unitValue * 1.5)")x";

	// Whether one of the jurisdiction's charges imposes the punishment.
	bool Imposes(const Core& a_core, FormID a_jurisdiction, std::string_view a_punishment)
	{
		return std::ranges::any_of(a_core.Charges(a_jurisdiction), [&](const Charge& a_charge) {
			return std::ranges::any_of(a_charge.items, [&](const ChargeItem& a_item) { return a_item.punishment == a_punishment; });
		});
	}

	// Whether the jurisdiction's response log has the response or encounter at the current day.
	bool LoggedNow(const World& a_world, FormID a_jurisdiction, std::string_view a_id)
	{
		const auto* state = a_world.core.StateOf(a_jurisdiction);
		if (!state) {
			return false;
		}
		const auto entry = state->log.find(Id(a_id));
		return entry != state->log.end() && entry->second == a_world.game.now;
	}

	// The courtroom's loop of 05 §3: the sentence with the modifiers granted, its fine converted with `serve`, then accepted, and asked
	// for again while accepting fails. a_meanwhile runs between asking and accepting, at the first attempt. Returns the attempts it took,
	// or 0 if no sentence was accepted.
	int HoldCourt(World& a_world, const std::function<void()>& a_meanwhile)
	{
		const auto granted = a_world.core.GetModifiers();
		int attempts = 0;
		bool done = false;
		while (!done && a_world.core.GetCustody() == "magistrate:court" && attempts < 5) {
			const auto sentence = a_world.core.Convert(a_world.core.GetSentence(granted), "skyrim:fine", "serve", 0.0);
			REQUIRE(sentence != 0);
			if (attempts++ == 0) {
				a_meanwhile();
			}
			done = a_world.core.AcceptSentence(sentence);
		}
		return done ? attempts : 0;
	}
}

TEST_CASE("EX-01: the vigilants rule: a Vigilant of Stendarr begins guards:arrest for a charge tagged heresy in Whiterun", "[examples]")
{
	World w(LawFile::kRealism);
	w.game.npcs.push_back(Npc{ .id = kVigilant, .factions = { kVigilants } });  // and no guard of Whiterun
	w.ReportCrime("talos:worship", kWhiterun);
	REQUIRE(w.Running());
	CHECK(w.Running()->rule == "vigilants");
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.Enforcer() == kVigilant);
}

TEST_CASE("EX-02: a rule with incidents('burglary:lockpick') >= 50 applies with 50 open incidents, not with 49", "[examples]")
{
	World w(LawFile::kRealism);
	w.Law(R"x({ "statutes": { "realism:lockpick": { "match": { "crimes": ["burglary:lockpick"] },
	                                                 "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } },
	            "codes": { "realism:whiterun": { "statutes": { "realism:lockpick": {} } } },
	            "enforcement": { "realism:whiterun": { "lockpicks": {
	              "order": 50, "when": "=incidents('burglary:lockpick') >= 50",
	              "who": { "faction": "CrimeFactionWhiterun", "conditions": ["IsGuard == 1"] }, "encounter": "guards:arrest" } } } })x",
		true);
	for (int i = 0; i < 49; ++i) {
		w.ReportCrime("burglary:lockpick", kWhiterun);
	}
	CHECK_FALSE(w.Applies("lockpicks"));
	w.ReportCrime("burglary:lockpick", kWhiterun);
	CHECK(w.Applies("lockpicks"));
}

TEST_CASE("EX-06: the original game with the Vanilla law: the Necklace, the nearest guard's arrest, coming quietly and paying", "[examples]")
{
	World w;
	w.game.AddGuard(kFarGuard, kWhiterun, 3000);
	w.game.AddGuard(kGuard, kWhiterun, 500);
	const auto& definitions = w.core.GetDefinitions();

	// The theft is recorded in Whiterun; its statute gives a fine of ⌊1 × 300 × 0.5⌋ = 150, and confiscation.
	const auto necklace = w.Necklace();
	CHECK(w.Knows(kWhiterun, necklace));
	CHECK(w.Fine(kWhiterun) == 150);
	CHECK(Imposes(w.core, kWhiterun, "skyrim:confiscation"));

	// Rule 3: the nearest guard begins guards:arrest, which has responses to show.
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.Enforcer() == kGuard);
	CHECK_FALSE(w.core.GetResponses("guards:arrest").empty());

	// Coming quietly: custody of Whiterun, with the guard in guards:conversation's alias.
	REQUIRE(w.core.SubmitTo(kGuard));
	CHECK(w.InCustody(kWhiterun));
	CHECK(w.core.GetCustody() == "guards:conversation");
	CHECK(w.game.AliasRef(definitions.Presenter("guards:conversation")->handler) == kGuard);
	CHECK(w.game.AliasRef(definitions.Encounter("guards:arrest")->handler) == 0);

	// No modifiers: the guild's payoff isn't unlocked in Whiterun. The sentence: confiscation, and a fine of 150 that converts to 1 day in jail.
	CHECK(w.core.GetModifiers().empty());
	const auto sentence = w.core.GetSentence({});
	CHECK(w.core.GetPunishments(sentence) == std::vector<Id>{ "skyrim:confiscation", "skyrim:fine" });
	CHECK(w.core.GetSentenceValue(sentence, "skyrim:fine", "gold") == 150);
	const auto conversions = w.core.GetConversions(sentence, "skyrim:fine");
	REQUIRE_FALSE(conversions.empty());
	CHECK(w.core.GetSentenceValue(w.core.Convert(sentence, "skyrim:fine", conversions.front(), 0.0), "skyrim:jail", "days") == 1);

	// Paying: the sentence as it is. The incident is sentenced; cnp:confiscation, then cnp:fine with 150.
	REQUIRE(w.core.AcceptSentence(sentence));
	CHECK(w.core.GetIncidents(kWhiterun).empty());
	REQUIRE(w.core.CriminalRecord().size() == 1);
	CHECK(w.core.CriminalRecord()[0].crime == "skyrim:theft");
	auto told = w.game.CallsOf("punishment");
	REQUIRE(told.size() == 1);
	CHECK(told[0].handler == "cnp:confiscation/");
	w.Done();
	told = w.game.CallsOf("punishment");
	REQUIRE(told.size() == 2);
	CHECK(told[1].handler == "cnp:fine/");
	CHECK(w.core.GetParamFloat("skyrim:fine", "gold") == 150);
}

TEST_CASE("EX-23: the Talos report records talos:worship with its shrine in the Thalmor's jurisdiction, and sends CnP_IncidentRecorded", "[examples]")
{
	World w(LawFile::kRealism);
	REQUIRE(w.core.ImportLawFile(Data(kTalosLaw), true).empty());

	// BeginReport("talos:worship", None, ThalmorFaction), SetFieldForm(incident, "shrine", shrine), SendReport(incident)
	Params fields;
	fields.Set("shrine", static_cast<double>(kShrine));
	const auto incident = w.core.QueueReport({ .crime = "talos:worship", .jurisdiction = kThalmor, .fields = fields });
	REQUIRE(incident != 0);
	w.core.Flush();

	CHECK(w.Knows(kThalmor, incident));
	REQUIRE(w.core.FindIncident(incident));
	CHECK(w.core.FindIncident(incident)->fields.Number("shrine") == kShrine);
	const auto* recorded = w.game.LastEvent(EventType::kIncidentRecorded);
	REQUIRE(recorded);
	CHECK(recorded->text == "talos:worship");
	CHECK(recorded->number == incident);
}

TEST_CASE("EX-24: the Talos mod merges its law file while the law has no talos:thalmor, and imports nothing the second time", "[examples]")
{
	World w(LawFile::kRealism);
	int imports = 0;
	// AddJurisdiction of 05 §3; ImportLaw("Talos", true) merges the mod's file.
	const auto addJurisdiction = [&] {
		if (w.core.ListLaw("").empty()) {
			return;
		}
		if (w.core.GetLaw("/jurisdictions/talos:thalmor").empty()) {
			CHECK(w.core.ImportLawFile(Data(kTalosLaw), true).empty());
			++imports;
		}
	};

	addJurisdiction();
	CHECK(imports == 1);
	CHECK_FALSE(w.core.GetLaw("/jurisdictions/talos:thalmor").empty());
	CHECK_FALSE(w.core.GetLaw("/jurisdictions/skyrim:whiterun").empty());  // merged into the player's law

	const auto changes = w.game.CountEvents(EventType::kLawChanged);
	addJurisdiction();
	CHECK(imports == 1);
	CHECK(w.game.CountEvents(EventType::kLawChanged) == changes);
}

TEST_CASE("EX-25: the siege triples the theft fine in Whiterun's code only, and puts back the player's value unless the player changed it", "[examples]")
{
	World w(LawFile::kRealism);
	w.Necklace();
	w.ReportCrime("skyrim:theft", kHaafingar, Theft(1, 300));  // Haafingar applies realism:hold

	std::string before;
	const auto siegeBegins = [&] {
		before = w.core.GetLaw(kFine);
		CHECK(w.core.SetLaw(kFine, kTripled).empty());
	};
	const auto siegeEnds = [&] {
		if (w.core.GetLaw(kFine) == kTripled) {
			CHECK(w.core.SetLaw(kFine, before.empty() ? std::string("null") : before).empty());
		}
	};

	siegeBegins();
	CHECK(before.empty());
	CHECK(w.Fine(kWhiterun) == 450);
	CHECK(w.Fine(kHaafingar) == 150);

	SECTION("at the end, the fine is put back")
	{
		CHECK(w.core.GetLaw(kFine) == kTripled);
		siegeEnds();
		CHECK(w.Fine(kWhiterun) == 150);
	}

	SECTION("a value the player set in the meantime stays")
	{
		CHECK(w.core.SetLaw(kFine, R"x("=floor(incident.count * incident.unitValue * 2)")x").empty());
		siegeEnds();
		CHECK(w.Fine(kWhiterun) == 600);
	}
}

TEST_CASE("EX-26: hunt applies 7 days after a murder, on the tick; then CnP_EnforcementChanged is sent and the hunter is wanted", "[examples]")
{
	World w(LawFile::kRealism);
	w.game.npcs.push_back(Npc{ .id = kHunter, .factions = { kHunters }, .available = false });  // a placed hunter, kept disabled
	const double day = w.game.now;
	w.ReportCrime("skyrim:murder", kWhiterun);

	w.game.now = day + 6.9;
	w.core.Update();
	CHECK_FALSE(w.Applies("hunt"));

	const auto changes = w.game.CountEvents(EventType::kEnforcementChanged);
	w.game.now = day + 7;
	w.core.Update();
	CHECK(w.Applies("hunt"));
	CHECK(w.game.CountEvents(EventType::kEnforcementChanged) > changes);
	CHECK(w.core.IsEnforcerWanted(kHunter));
}

TEST_CASE("EX-27: the ambush: its responses; surrendering; fighting, won or lost; running, logged without getting away", "[examples]")
{
	World w(LawFile::kRealism);
	auto& hunter = w.game.npcs.emplace_back(Npc{ .id = kHunter, .factions = { kHunters } });
	w.ReportCrime("skyrim:murder", kWhiterun);
	w.Advance(7);  // realism's hunt
	REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
	REQUIRE(w.Enforcer() == kHunter);

	CHECK(w.core.GetResponses("ambush:roadside") == std::vector<Id>{ "ambush:fight", "ambush:run" });

	SECTION("surrendering: SubmitTo the ambusher gives custody")
	{
		CHECK(w.core.SubmitTo(kHunter));
		CHECK(w.InCustody(kWhiterun));
	}

	SECTION("fighting and winning: the encounter is cancelled")
	{
		CHECK(w.core.ChooseResponse("ambush:roadside", "ambush:fight"));
		CHECK(LoggedNow(w, kWhiterun, "ambush:fight"));
		hunter.available = false;
		w.core.CancelEncounter("ambush:roadside");
		CHECK(w.core.GetRunningEncounter().empty());
		CHECK(w.core.GetCustody().empty());
	}

	SECTION("fighting and losing: SubmitTo the ambusher")
	{
		CHECK(w.core.ChooseResponse("ambush:roadside", "ambush:fight"));
		CHECK(LoggedNow(w, kWhiterun, "ambush:fight"));
		CHECK(w.core.SubmitTo(kHunter));
		CHECK(w.InCustody(kWhiterun));
	}

	SECTION("running without getting away")
	{
		CHECK(w.core.ChooseResponse("ambush:roadside", "ambush:run"));
		CHECK(LoggedNow(w, kWhiterun, "ambush:run"));
		CHECK(w.core.GetRunningEncounter() == "ambush:roadside");
	}
}

TEST_CASE("EX-31: the courtroom: a flight ends custody and enforcement goes on; otherwise the sentence is converted and accepted, asked again after a law change", "[examples]")
{
	World w(LawFile::kRealism);
	w.game.AddGuard(kGuard, kWhiterun).available = false;
	w.Necklace();
	REQUIRE(w.core.SubmitTo(kGuard));
	REQUIRE(w.core.GetCustody() == "magistrate:court");

	SECTION("a flight: the presenter's own crime is reported, then EndCustody")
	{
		const auto flight = w.ReportCrime("test:vandalism", kWhiterun);  // ReportFlight: a crime of the presenter's mod
		REQUIRE(w.Knows(kWhiterun, flight));
		w.core.EndCustody("magistrate:court");
		CHECK(w.core.GetCustody().empty());
		CHECK_FALSE(w.core.IsWaiting());
		CHECK(w.Applies("arrest"));
	}

	SECTION("the sentence is accepted at the first attempt")
	{
		CHECK(HoldCourt(w, [] {}) == 1);
	}

	SECTION("a law change between asking and accepting: the loop asks again, and the next attempt succeeds")
	{
		const auto changeLaw = [&] {
			CHECK(w.core.SetLaw("/statutes/realism:theft/punishments/fine/params/gold", R"x("=floor(incident.count * incident.unitValue * 0.6)")x").empty());
		};
		CHECK(HoldCourt(w, changeLaw) == 2);
	}
}
