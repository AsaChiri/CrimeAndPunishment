// SPDX-License-Identifier: GPL-3.0-or-later
// The examples of the design documents behave as the documents say.
#include "FakeGame.h"

#include "core/Schema.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <functional>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kWhiterunGuard = 0xA1;
	constexpr FormID kFartherWhiterunGuard = 0xA2;
	constexpr FormID kHunter = 0xB1;
	constexpr FormID kVigilantOfStendarr = 0xC1;
	constexpr FormID kShrine = 0x000D9F00;

	constexpr std::string_view kTalosLaw = "tests/unit/data/ExampleTests/Laws/Talos.json";

	constexpr std::string_view kSiegeFine = "/codes/realism:whiterun/statutes/realism:theft/punishments/fine/params/gold";
	constexpr std::string_view kTripled = R"x("=floor(incident.count * incident.unitValue * 1.5)")x";

	bool Imposes(const Core& a_core, FormID a_jurisdiction, std::string_view a_punishment)
	{
		return std::ranges::any_of(a_core.Charges(a_jurisdiction), [&](const Charge& a_charge) {
			return std::ranges::any_of(a_charge.items, [&](const ChargeItem& a_item) { return a_item.punishment == a_punishment; });
		});
	}

	bool LoggedNow(const World& a_world, FormID a_jurisdiction, std::string_view a_id)
	{
		const auto* state = a_world.core.StateOf(a_jurisdiction);
		if (!state) {
			return false;
		}
		const auto entry = state->log.find(Id(a_id));
		return entry != state->log.end() && entry->second == a_world.game.now;
	}

	// The courtroom's loop of 05 §3.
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

	struct Example
	{
		std::string where;
		std::string text;
	};

	std::vector<Example> DesignJsonExamples()
	{
		std::vector<Example> examples;
		for (const auto& file : std::filesystem::directory_iterator(Data("docs/design"))) {
			std::ifstream stream(file.path());
			std::optional<Example> open;
			std::string line;
			for (int number = 1; std::getline(stream, line); ++number) {
				if (!open && line.starts_with("```json")) {
					open = Example{ .where = std::format("{}:{}", file.path().filename().string(), number) };
				} else if (open && line.starts_with("```")) {
					examples.push_back(std::move(*open));
					open.reset();
				} else if (open) {
					open->text += line + "\n";
				}
			}
		}
		return examples;
	}
}

TEST_CASE("EX-01: the vigilants rule: a Vigilant of Stendarr begins guards:arrest for a charge tagged heresy in Whiterun", "[examples]")
{
	World w(LawFile::kRealism);
	w.game.npcs.push_back(Npc{ .id = kVigilantOfStendarr, .factions = { kVigilants } });
	w.ReportCrime("talos:worship", kWhiterun);
	REQUIRE(w.Running());
	CHECK(w.Running()->rule == "vigilants");
	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.Enforcer() == kVigilantOfStendarr);
}

TEST_CASE("EX-02: a rule with incidents('burglary:lockpick') >= 50 applies with 50 open incidents, not with 49", "[examples]")
{
	World w(LawFile::kRealism);
	w.Law(R"x({ "statutes": { "realism:lockpick": { "match": { "crimes": ["burglary:lockpick"] },
	                                                 "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } },
	            "codes": { "realism:whiterun": { "statutes": { "realism:lockpick": {} } } },
	            "enforcement": { "realism:whiterun": { "lockpicks": {
	              "order": 50, "when": "=incidents('burglary:lockpick') >= 50",
	              "who": { "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1"] }, "encounter": "guards:arrest" } } } })x",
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
	w.game.AddGuard(kFartherWhiterunGuard, kWhiterun, 3000);
	w.game.AddGuard(kWhiterunGuard, kWhiterun, 500);
	const auto& definitions = w.core.GetDefinitions();

	const auto necklace = w.Necklace();
	CHECK(w.Knows(kWhiterun, necklace));
	CHECK(w.Fine(kWhiterun) == 150);
	CHECK(Imposes(w.core, kWhiterun, "skyrim:confiscation"));

	CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.Enforcer() == kWhiterunGuard);
	CHECK_FALSE(w.core.GetResponses("guards:arrest").empty());

	REQUIRE(w.core.SubmitTo(kWhiterunGuard));
	CHECK(w.InCustody(kWhiterun));
	CHECK(w.core.GetCustody() == "guards:conversation");
	CHECK(w.game.AliasRef(definitions.Presenter("guards:conversation")->handler) == kWhiterunGuard);
	CHECK(w.game.AliasRef(definitions.Encounter("guards:arrest")->handler) == 0);

	// The guild's payoff isn't unlocked in Whiterun.
	CHECK(w.core.GetModifiers().empty());
	const auto sentence = w.core.GetSentence({});
	CHECK(w.core.GetPunishments(sentence) == std::vector<Id>{ "skyrim:confiscation", "skyrim:fine" });
	CHECK(w.core.GetSentenceValue(sentence, "skyrim:fine", "gold") == 150);
	const auto conversions = w.core.GetConversions(sentence, "skyrim:fine");
	REQUIRE_FALSE(conversions.empty());
	CHECK(w.core.GetSentenceValue(w.core.Convert(sentence, "skyrim:fine", conversions.front(), 0.0), "skyrim:jail", "days") == 1);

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
	// AddJurisdiction of 05 §3.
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
	CHECK_FALSE(w.core.GetLaw("/jurisdictions/skyrim:whiterun").empty());

	const auto changes = w.game.CountEvents(EventType::kLawChanged);
	addJurisdiction();
	CHECK(imports == 1);
	CHECK(w.game.CountEvents(EventType::kLawChanged) == changes);
}

TEST_CASE("EX-25: the siege triples the theft fine in Whiterun's code only, and puts back the player's value unless the player changed it", "[examples]")
{
	World w(LawFile::kRealism);
	w.Necklace();
	w.ReportCrime("skyrim:theft", kHaafingar, Theft(1, 300));

	std::string before;
	const auto siegeBegins = [&] {
		before = w.core.GetLaw(kSiegeFine);
		CHECK(w.core.SetLaw(kSiegeFine, kTripled).empty());
	};
	const auto siegeEnds = [&] {
		if (w.core.GetLaw(kSiegeFine) == kTripled) {
			CHECK(w.core.SetLaw(kSiegeFine, before.empty() ? std::string("null") : before).empty());
		}
	};

	siegeBegins();
	CHECK(before.empty());
	CHECK(w.Fine(kWhiterun) == 450);
	CHECK(w.Fine(kHaafingar) == 150);

	SECTION("at the end, the fine is put back")
	{
		CHECK(w.core.GetLaw(kSiegeFine) == kTripled);
		siegeEnds();
		CHECK(w.Fine(kWhiterun) == 150);
	}

	SECTION("a value the player set in the meantime stays")
	{
		CHECK(w.core.SetLaw(kSiegeFine, R"x("=floor(incident.count * incident.unitValue * 2)")x").empty());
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
	w.game.AddGuard(kWhiterunGuard, kWhiterun).available = false;
	w.Necklace();
	REQUIRE(w.core.SubmitTo(kWhiterunGuard));
	REQUIRE(w.core.GetCustody() == "magistrate:court");

	SECTION("a flight: the presenter's own crime is reported, then EndCustody")
	{
		const auto flight = w.ReportCrime("test:vandalism", kWhiterun);  // ReportFlight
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

TEST_CASE("EX-32: every JSON example of docs/design is a definitions or law file that its schema accepts", "[examples]")
{
	for (const auto& example : DesignJsonExamples()) {
		INFO(example.where);
		std::string error;
		const auto document = json::Parse(example.text, error);
		INFO(error);
		REQUIRE(document);
		Problems asDefinitions;
		Problems asLaw;
		const bool accepted = schema::Validate(schema::Kind::kDefinitions, *document, asDefinitions) ||
							  schema::Validate(schema::Kind::kLaw, *document, asLaw);
		INFO("as definitions:\n"
			 << Describe(asDefinitions) << "as a law:\n"
			 << Describe(asLaw));
		CHECK(accepted);
	}
}
