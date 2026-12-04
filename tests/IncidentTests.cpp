// SPDX-License-Identifier: GPL-3.0-or-later
// Jurisdictions and territory, reports and incidents, statutes and charges, and counting incidents and the record.
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kVictim = 0x500;

	std::vector<std::uint32_t> Sorted(std::vector<std::uint32_t> a_ids)
	{
		std::ranges::sort(a_ids);
		return a_ids;
	}

	std::vector<Id> Sorted(std::vector<Id> a_ids)
	{
		std::ranges::sort(a_ids);
		return a_ids;
	}

	// A param of the first charge of this crime in the jurisdiction, from its punishment of that ID; -1 if there is none.
	double Param(const World& a_world, FormID a_jurisdiction, std::string_view a_crime, std::string_view a_punishment, std::string_view a_param)
	{
		for (const auto& charge : a_world.core.Charges(a_jurisdiction)) {
			if (charge.crime != a_crime) {
				continue;
			}
			for (const auto& item : charge.items) {
				if (item.punishment == a_punishment) {
					return item.params.Number(a_param);
				}
			}
		}
		return -1.0;
	}

	// test:mixed's `x` in the jurisdiction's test:vandalism charge: what an expression gave in a statute.
	double Mixed(const World& a_world, FormID a_jurisdiction)
	{
		return Param(a_world, a_jurisdiction, "test:vandalism", "test:mixed", "x");
	}

	std::uint32_t Vandalism(World& a_world, FormID a_jurisdiction, double a_damage = 0, FormID a_victim = 0)
	{
		Params fields;
		fields.Set("damage", a_damage);
		return a_world.ReportCrime("test:vandalism", a_jurisdiction, fields, a_victim);
	}

	// The item of the charge of this incident that imposes this punishment.
	const ChargeItem* ItemOf(const World& a_world, FormID a_jurisdiction, std::uint32_t a_incident, std::string_view a_punishment)
	{
		for (const auto& charge : a_world.core.Charges(a_jurisdiction)) {
			if (charge.incident != a_incident) {
				continue;
			}
			for (const auto& item : charge.items) {
				if (item.punishment == a_punishment) {
					return &item;
				}
			}
		}
		return nullptr;
	}

	// The enforcement rules that apply in one jurisdiction.
	std::vector<Id> RulesIn(const World& a_world, FormID a_jurisdiction)
	{
		std::vector<Id> rules;
		for (const auto& [faction, rule] : a_world.core.ApplyingRules()) {
			if (faction == a_jurisdiction) {
				rules.push_back(rule->id);
			}
		}
		return rules;
	}

	// A patch that sets the assault fine of the small law (SpecLaw.h) to an expression, read in a statute.
	std::string AssaultFine(std::string_view a_expression)
	{
		return std::format(R"x({{ "statutes": {{ "s:assault": {{ "punishments": {{ "fine": {{ "params": {{ "gold": "{}" }} }} }} }} }} }})x", a_expression);
	}

	double AssaultFineOf(const World& a_world, FormID a_jurisdiction = kWhiterun)
	{
		return Param(a_world, a_jurisdiction, "skyrim:assault", "skyrim:fine", "gold");
	}

	// A patch of Realism: a statute in every code that reads away() into test:mixed's `x` for each test:vandalism.
	constexpr std::string_view kAwayStatute = R"x({
	  "statutes": { "t:away": { "match": { "crimes": ["test:vandalism"] },
	                            "punishments": { "m": { "punishment": "test:mixed", "params": { "x": "=away()" } } } } },
	  "codes": { "realism:hold": { "statutes": { "t:away": {} } }, "realism:whiterun": { "statutes": { "t:away": {} } } } })x";

	// A patch that adds a jurisdiction to the small law (SpecLaw.h), with a faction or, for "", without one.
	std::string NewJurisdiction(std::string_view a_id, std::string_view a_faction)
	{
		const auto faction = a_faction.empty() ? std::string() : std::format(R"("faction": "{}", )", a_faction);
		return std::format(R"({{ "jurisdictions": {{ "{}": {{ {}"code": "s:code", "presenter": "guards:conversation" }} }} }})", a_id, faction);
	}
}

// ---- Jurisdictions and territory ----

TEST_CASE("JUR-01: a report goes to the jurisdiction of the faction it names, else of the victim's crime faction; with neither it is dropped", "[jurisdictions]")
{
	SpecWorld world;
	world.game.victimFactions[kVictim] = kWhiterun;

	SECTION("the faction it names")
	{
		const auto id = world.ReportCrime("skyrim:assault", kRift, {}, kVictim);
		CHECK(world.Knows(kRift, id));
		CHECK_FALSE(world.Knows(kWhiterun, id));
	}
	SECTION("else the victim's crime faction, which knows of it from then")
	{
		const auto id = world.core.ReportNow({ .crime = "skyrim:assault", .victim = kVictim });
		CHECK(world.Knows(kWhiterun, id));
		REQUIRE(world.core.StateOf(kWhiterun));
		CHECK(world.core.StateOf(kWhiterun)->known.at(id).since == world.game.now);
	}
	SECTION("neither: dropped")
	{
		world.core.ReportNow({ .crime = "skyrim:assault", .victim = 0x999 });  // a victim without a crime faction
		CHECK(world.core.KnownJurisdictions().empty());
		CHECK(world.game.CountEvents(EventType::kIncidentRecorded) == 0);
	}
}

TEST_CASE("JUR-03: the jurisdiction without a faction covers every crime faction without one of its own, and never one with", "[jurisdictions]")
{
	// s:others charges murders; s:whiterun's code doesn't.
	SpecWorld world(R"({ "statutes": { "s:murder": { "match": { "crimes": ["skyrim:murder"] },
	                                                 "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1000 } } } } },
	                     "codes": { "s:wide": { "statutes": { "s:theft": {}, "s:assault": {}, "s:murder": {} } } },
	                     "jurisdictions": { "s:others": { "code": "s:wide" } } })");

	SECTION("every crime faction without its own")
	{
		world.ReportCrime("skyrim:murder", kHaafingar);
		world.ReportCrime("skyrim:murder", kEastmarch);
		CHECK(world.Charged(kHaafingar) == 1);
		CHECK(world.Charged(kEastmarch) == 1);
	}
	SECTION("never a faction with its own")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(world.Known(kWhiterun) == 1);
		CHECK(world.Charged(kWhiterun) == 0);
	}
}

TEST_CASE("JUR-04: the jurisdiction without a faction acts as one jurisdiction per crime faction it covers", "[jurisdictions]")
{
	World world(LawFile::kRealism);
	const auto theft = world.ReportCrime("skyrim:theft", kRift, Theft(1, 300));  // under skyrim:others

	SECTION("knowledge")
	{
		CHECK(world.Knows(kRift, theft));
		CHECK(world.Known(kFalkreath) == 0);
	}
	SECTION("charges")
	{
		CHECK(world.Charged(kRift) == 1);
		CHECK(world.Charged(kFalkreath) == 0);
	}
	SECTION("crime gold")
	{
		CHECK(world.core.GetCrimeGold(kRift).Total() == 1);
		CHECK(world.core.GetCrimeGold(kFalkreath).Total() == 0);
	}
	SECTION("custody")
	{
		world.game.AddGuard(0xA2, kFalkreath).available = false;
		CHECK_FALSE(world.core.SubmitTo(0xA2));  // Falkreath has nothing to sentence
		world.game.AddGuard(0xA1, kRift).available = false;
		REQUIRE(world.core.SubmitTo(0xA1));
		CHECK(world.InCustody(kRift));
		CHECK_FALSE(world.InCustody(kFalkreath));
	}
	SECTION("the log")
	{
		world.Law(R"({ "enforcement": { "t:others": { "arrest": { "order": 10, "who": { "conditions": ["IsGuard == 1"] }, "encounter": "guards:arrest" } } },
		               "jurisdictions": { "skyrim:others": { "enforcement": "t:others" } } })", true);
		world.game.AddGuard(0xA1, kRift);
		world.core.Update();
		REQUIRE(world.core.GetJurisdiction(world.core.GetRunningEncounter()) == kRift);
		REQUIRE(world.core.ChooseResponse(world.core.GetRunningEncounter(), "guards:resist"));
		REQUIRE(world.core.StateOf(kRift));
		CHECK(world.core.StateOf(kRift)->log.contains("guards:resist"));
		const auto* falkreath = world.core.StateOf(kFalkreath);
		CHECK((falkreath == nullptr || falkreath->log.empty()));
	}
}

TEST_CASE("JUR-05: two jurisdictions with the same faction, or two without one, are refused", "[jurisdictions]")
{
	SpecWorld world;

	SECTION("the same faction")
	{
		REQUIRE(world.Try(NewJurisdiction("s:haafingar", "CrimeFactionHaafingar")).empty());  // such a jurisdiction is taken
		CHECK_FALSE(world.Try(NewJurisdiction("s:second", "Skyrim.esm|0x29DB0")).empty());   // Haafingar again
		CHECK_FALSE(world.Try(NewJurisdiction("s:third", "CrimeFactionWhiterun")).empty());  // Whiterun, by its editor ID
	}
	SECTION("two without a faction")
	{
		CHECK_FALSE(world.Try(NewJurisdiction("s:second", "")).empty());
	}
}

TEST_CASE("JUR-09: with territory, away() is false in the listed locations and those inside them, and true elsewhere", "[jurisdictions]")
{
	// The core asks the game with Raven Rock's territory resolved to forms; the game answers whether the player's location is in it.
	World world(LawFile::kRealism);
	world.Law(kAwayStatute, true);

	SECTION("in DLC2SolstheimLocation, or a location inside it")
	{
		world.game.present.insert(kRavenRock);
		Vandalism(world, kRavenRock);
		CHECK(world.game.territories[kRavenRock] == std::vector<FormID>{ kSolstheim });
		CHECK(Mixed(world, kRavenRock) == 0);
	}
	SECTION("elsewhere, or in open wilderness")
	{
		Vandalism(world, kRavenRock);
		CHECK(world.game.territories[kRavenRock] == std::vector<FormID>{ kSolstheim });
		CHECK(Mixed(world, kRavenRock) == 1);
	}
}

TEST_CASE("JUR-08: without territory, the territory is the locations that name the jurisdiction's faction", "[jurisdictions]")
{
	// The core asks the game with no territory, so that it uses the locations that name Whiterun's faction.
	World world(LawFile::kRealism);
	world.Law(kAwayStatute, true);

	SECTION("in Whiterun's locations")
	{
		world.game.present.insert(kWhiterun);
		Vandalism(world, kWhiterun);
		REQUIRE(world.game.territories.contains(kWhiterun));
		CHECK(world.game.territories.at(kWhiterun).empty());
		CHECK(Mixed(world, kWhiterun) == 0);
	}
	SECTION("elsewhere")
	{
		Vandalism(world, kWhiterun);
		REQUIRE(world.game.territories.contains(kWhiterun));
		CHECK(world.game.territories.at(kWhiterun).empty());
		CHECK(Mixed(world, kWhiterun) == 1);
	}
}

// ---- Reports and incidents ----

TEST_CASE("REP-01: a report of a crime that isn't installed gets no ID, and nothing is recorded", "[reports]")
{
	World world(LawFile::kNone, Installed{ .examples = false });  // talos:worship isn't installed
	CHECK(world.core.ReportNow({ .crime = "talos:worship", .jurisdiction = kWhiterun }) == 0);
	CHECK(world.core.QueueReport({ .crime = "talos:worship", .jurisdiction = kWhiterun }) == 0);
	world.core.Flush();
	CHECK(world.core.KnownJurisdictions().empty());
	CHECK(world.game.CountEvents(EventType::kIncidentRecorded) == 0);
}

TEST_CASE("REP-02: only the fields the crime declares are kept, in their declared types", "[reports]")
{
	SpecWorld world;

	SECTION("an undeclared field is dropped")
	{
		auto fields = Theft(1, 300);
		fields.Set("undeclared", 1.0);
		const auto* incident = world.core.FindIncident(world.ReportCrime("skyrim:theft", kWhiterun, fields));
		REQUIRE(incident);
		CHECK_FALSE(incident->fields.Has("undeclared"));
	}
	SECTION("an int field: count 2.7 is 2")
	{
		const auto* incident = world.core.FindIncident(world.ReportCrime("skyrim:theft", kWhiterun, Theft(2.7, 300)));
		REQUIRE(incident);
		CHECK(incident->fields.Number("count") == 2);
	}
	SECTION("a bool field is 0 or 1")
	{
		Params on;
		on.Set("public", 5.0);
		Params off;
		off.Set("public", 0.0);
		const auto* first = world.core.FindIncident(world.ReportCrime("test:vandalism", kWhiterun, on));
		const auto* second = world.core.FindIncident(world.ReportCrime("test:vandalism", kWhiterun, off));
		REQUIRE(first);
		REQUIRE(second);
		CHECK(first->fields.Number("public") == 1);
		CHECK(second->fields.Number("public") == 0);
	}
}

TEST_CASE("REP-05: a report from any thread gets an ID at once, and is recorded later on the main thread under that ID", "[reports]")
{
	SpecWorld world;
	std::uint32_t assault = 0;
	std::uint32_t theft = 0;
	std::thread([&] {
		assault = world.core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kWhiterun });
		theft = world.core.QueueReport({ .crime = "skyrim:theft", .jurisdiction = kWhiterun, .fields = Theft(1, 10) });
	}).join();
	REQUIRE(assault != 0);
	REQUIRE(theft != 0);
	CHECK(world.Known(kWhiterun) == 0);  // not recorded yet
	world.core.Flush();
	CHECK(world.core.GetIncidents(kWhiterun, "skyrim:assault") == std::vector<std::uint32_t>{ assault });
	CHECK(world.core.GetIncidents(kWhiterun, "skyrim:theft") == std::vector<std::uint32_t>{ theft });
}

TEST_CASE("REP-08: recording an incident sends CnP_IncidentRecorded once, by its jurisdiction; learning of it by sharing sends none", "[reports]")
{
	SECTION("recorded")
	{
		SpecWorld world;
		const auto id = world.ReportCrime("skyrim:assault", kRift);
		REQUIRE(world.game.CountEvents(EventType::kIncidentRecorded) == 1);
		const auto* event = world.game.LastEvent(EventType::kIncidentRecorded);
		CHECK(event->jurisdiction == kRift);
		CHECK(event->text == "skyrim:assault");
		CHECK(event->number == id);
	}
	SECTION("shared")
	{
		World world(LawFile::kRealism);
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);
		REQUIRE(world.Knows(kHaafingar, murder));
		CHECK(world.game.CountEvents(EventType::kIncidentRecorded) == 1);
	}
}

TEST_CASE("REP-16: incident.days is the game days since the incident was reported", "[reports]")
{
	SpecWorld world(MixedStatute("=incident.days"));
	Vandalism(world, kWhiterun);
	world.Advance(1.5);
	CHECK(Mixed(world, kWhiterun) == 1.5);
}

TEST_CASE("REP-18: days_known counts from when the jurisdiction learned of the incident, days from the report; today() is the current day", "[reports]")
{
	SECTION("incident.days_known: from the report where it was reported, from the share elsewhere")
	{
		SpecWorld world(MixedStatute("=incident.days_known"));
		world.Law(R"({ "jurisdictions": { "s:whiterun": { "share": {
		    "s": { "match": { "crimes": ["test:vandalism"] }, "with": ["s:rift"], "afterDays": 2 } } } } })", true);
		Vandalism(world, kWhiterun);
		world.Advance(2);  // shared
		world.Advance(0.5);
		CHECK(Mixed(world, kWhiterun) == 2.5);
		CHECK(Mixed(world, kRift) == 0.5);
	}
	SECTION("charge.days_known in a rule, for a day after the share; charge.days from the report")
	{
		SpecWorld world(R"({
		  "jurisdictions": { "s:whiterun": { "share": { "s": { "match": { "crimes": ["skyrim:assault"] }, "with": ["s:rift"], "afterDays": 2 } } } },
		  "enforcement": { "s:rift_rules": {
		    "arrest": null,
		    "known":    { "order": 10, "when": "=charge.days_known < 1", "who": { "faction": "Skyrim.esm|0x2816B", "conditions": ["IsGuard == 1"] }, "encounter": "guards:arrest" },
		    "reported": { "order": 20, "when": "=charge.days < 1", "who": { "faction": "Skyrim.esm|0x2816B", "conditions": ["IsGuard == 1"] }, "encounter": "guards:arrest" } } } })");
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.Advance(2);  // shared
		CHECK(RulesIn(world, kRift) == std::vector<Id>{ "known" });
		world.Advance(0.9);
		CHECK(RulesIn(world, kRift) == std::vector<Id>{ "known" });
		world.Advance(0.2);
		CHECK(RulesIn(world, kRift).empty());
	}
	SECTION("today()")
	{
		SpecWorld world(MixedStatute("=today()"));
		world.Advance(1.5);
		Vandalism(world, kWhiterun);
		CHECK(Mixed(world, kWhiterun) == world.game.now);
	}
}

TEST_CASE("REP-17: what each crime faction knows is kept whatever the law says", "[reports]")
{
	SECTION("a faction without a jurisdiction: kept, and charged with its days once it has one")
	{
		World world(LawFile::kNone);
		const auto id = world.ReportCrime("skyrim:theft", kRift, Theft(1, 300));
		REQUIRE(world.core.StateOf(kRift));
		CHECK(world.core.StateOf(kRift)->known.contains(id));
		world.Advance(1);
		world.Law(kSpecLaw);
		CHECK(world.Charged(kRift) == 1);
		REQUIRE(world.core.Charges(kRift).size() == 1);
		CHECK(world.core.Charges(kRift).front().day == 10);      // reported
		CHECK(world.core.Charges(kRift).front().learned == 10);  // learned
	}
	SECTION("Falkreath given its own jurisdiction, and then without it again")
	{
		World world(LawFile::kRealism);
		const auto id = world.ReportCrime("skyrim:theft", kFalkreath, Theft(1, 300));
		REQUIRE(world.Fine(kFalkreath) == 150);  // skyrim:others
		// Falkreath's own jurisdiction fines a theft 1 gold.
		world.Law(R"({ "codes": { "t:lenient": { "statutes": { "realism:theft": { "punishments": { "fine": { "params": { "gold": 1 } } } } } } },
		               "jurisdictions": { "t:falkreath": { "faction": "CrimeFactionFalkreath", "code": "t:lenient", "presenter": "guards:conversation" } } })", true);
		CHECK(world.Knows(kFalkreath, id));
		CHECK(world.Fine(kFalkreath) == 1);
		world.Law(R"({ "jurisdictions": { "t:falkreath": null } })", true);
		CHECK(world.Knows(kFalkreath, id));
		CHECK(world.Fine(kFalkreath) == 150);  // skyrim:others again
	}
}

// ---- Statutes and charges ----

TEST_CASE("CHG-03: a statute's match: crimes, tags, each field narrowing, and without it every incident", "[charges]")
{
	SpecWorld world(R"({ "statutes": {
	    "s:property": { "match": { "tags": ["property"] }, "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } },
	    "s:both": { "match": { "crimes": ["skyrim:theft", "skyrim:assault"], "tags": ["violent"] }, "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } },
	    "s:all": { "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } },
	  "codes": { "s:code": { "statutes": { "s:property": {}, "s:both": {}, "s:all": {} } } } })");
	const auto theft = world.Steal(kWhiterun, 10);
	const auto pickpocket = world.ReportCrime("skyrim:pickpocket", kWhiterun);
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	auto charged = [&](std::string_view a_statute) { return Sorted(world.core.GetCharges(kWhiterun, a_statute)); };

	SECTION("crimes")
	{
		CHECK(charged("s:theft") == std::vector<std::uint32_t>{ theft });
	}
	SECTION("tags: property matches theft and pickpocketing")
	{
		CHECK(charged("s:property") == Sorted({ theft, pickpocket }));
	}
	SECTION("each field narrows: theft or assault, and violent")
	{
		CHECK(charged("s:both") == std::vector<std::uint32_t>{ assault });
	}
	SECTION("without match: every incident")
	{
		CHECK(charged("s:all") == Sorted({ theft, pickpocket, assault, murder }));
	}
}

TEST_CASE("CHG-04: a statute whose when is false charges nothing", "[charges]")
{
	World world(LawFile::kRealism);
	world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 0));
	REQUIRE(world.Known(kWhiterun) == 1);
	CHECK(world.Charged(kWhiterun) == 0);
}

TEST_CASE("CHG-08: two statutes of a code that match one incident make two charges, and two record entries", "[charges]")
{
	SpecWorld world(R"({ "statutes": { "s:property": { "match": { "tags": ["property"] }, "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": 5 } } } } },
	                     "codes": { "s:code": { "statutes": { "s:property": {} } } } })");
	world.Steal(kWhiterun, 10);
	const auto sentence = world.Sentence(kWhiterun);
	REQUIRE(sentence != 0);

	SECTION("two charges")
	{
		REQUIRE(world.core.GetSentenceCharges(sentence) == 2);
		CHECK(Sorted({ world.core.GetChargeStatute(sentence, 0), world.core.GetChargeStatute(sentence, 1) }) == std::vector<Id>{ "s:property", "s:theft" });
	}
	SECTION("two record entries")
	{
		REQUIRE(world.core.AcceptSentence(sentence));
		std::vector<Id> statutes;
		for (const auto& entry : world.core.CriminalRecord()) {
			statutes.push_back(entry.statute);
		}
		CHECK(Sorted(statutes) == std::vector<Id>{ "s:property", "s:theft" });
	}
}

TEST_CASE("CHG-09: each entry of a statute's punishments imposes its punishment with its params, unless its when is false", "[charges]")
{
	World world(LawFile::kRealism);
	// Sentences this many thefts in Whiterun at once: as many realism:theft entries in the record.
	auto sentence = [&](int a_thefts) {
		for (int i = 0; i < a_thefts; ++i) {
			world.Necklace();
		}
		world.Settle(kWhiterun);
	};

	SECTION("each entry: fine and goods")
	{
		const auto id = world.Necklace();
		const auto* fine = ItemOf(world, kWhiterun, id, "skyrim:fine");
		REQUIRE(fine);
		CHECK(fine->name == "fine");
		CHECK(fine->params.Number("gold") == 150);
		const auto* goods = ItemOf(world, kWhiterun, id, "skyrim:confiscation");
		REQUIRE(goods);
		CHECK(goods->name == "goods");
	}
	SECTION("cell: not with 2 thefts sentenced within 30 days")
	{
		sentence(2);
		const auto id = world.Necklace();
		REQUIRE(ItemOf(world, kWhiterun, id, "skyrim:fine"));  // charged
		CHECK(ItemOf(world, kWhiterun, id, "skyrim:jail") == nullptr);
	}
	SECTION("cell: jail of 2 days with 3")
	{
		sentence(3);
		const auto id = world.Necklace();
		const auto* cell = ItemOf(world, kWhiterun, id, "skyrim:jail");
		REQUIRE(cell);
		CHECK(cell->params.Number("days") == 2);
	}
}

TEST_CASE("CHG-10: params are worked out per charge, from literals and from incident, offender, victim, jurisdiction and record", "[charges]")
{
	SpecWorld world(R"x({ "statutes": { "s:mixed": { "match": { "crimes": ["test:vandalism"] },
	    "punishments": { "m": { "punishment": "test:mixed", "params": {
	        "n": 7, "text": "as given",
	        "x": "=incident.damage + offender.level * 10 + victim.level * 100 + jurisdiction.is('s:whiterun') * 1000 + record.charges('s:theft') * 10000" } } } } },
	  "codes": { "s:code": { "statutes": { "s:mixed": {} } } } })x");

	SECTION("literals as given")
	{
		const auto id = Vandalism(world, kWhiterun);
		const auto* item = ItemOf(world, kWhiterun, id, "test:mixed");
		REQUIRE(item);
		CHECK(item->params.Number("n") == 7);
		REQUIRE(item->params.Find("text"));
		CHECK(std::get<std::string>(*item->params.Find("text")) == "as given");
	}
	SECTION("expressions, per charge")
	{
		world.game.actorValues[{ kPlayer, "level" }] = 5;
		world.game.actorValues[{ kVictim, "level" }] = 3;
		world.Steal(kWhiterun, 10);
		world.Settle(kWhiterun);  // one s:theft in the record
		const auto first = Vandalism(world, kWhiterun, 2, kVictim);
		const auto second = Vandalism(world, kWhiterun, 4);
		REQUIRE(ItemOf(world, kWhiterun, first, "test:mixed"));
		REQUIRE(ItemOf(world, kWhiterun, second, "test:mixed"));
		CHECK(ItemOf(world, kWhiterun, first, "test:mixed")->params.Number("x") == 2 + 50 + 300 + 1000 + 10000);
		CHECK(ItemOf(world, kWhiterun, second, "test:mixed")->params.Number("x") == 4 + 50 + 0 + 1000 + 10000);
	}
}

TEST_CASE("CHG-11: two entries of one statute that impose the same punishment merge by its rule within that charge", "[charges]")
{
	SpecWorld world(R"({ "statutes": { "s:assault": { "punishments": {
	    "fine": { "params": { "gold": 10 } }, "surcharge": { "punishment": "skyrim:fine", "params": { "gold": 5 } } } } } })");
	world.ReportCrime("skyrim:assault", kWhiterun);
	const auto sentence = world.Sentence(kWhiterun);
	REQUIRE(world.core.GetSentenceCharges(sentence) == 1);
	CHECK(world.core.GetChargeValue(sentence, 0, "skyrim:fine", "gold") == 15);
}

TEST_CASE("CHG-12: a matching statute makes a charge even when none of its punishments apply", "[charges]")
{
	SpecWorld world(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "when": "=false" }, "goods": { "when": "=false" } } } } })");
	world.Steal(kWhiterun, 10);
	CHECK(world.Charged(kWhiterun) == 1);
	const auto sentence = world.Sentence(kWhiterun);  // something to sentence: the player can submit
	REQUIRE(sentence != 0);
	CHECK(world.core.GetPunishments(sentence).empty());
	REQUIRE(world.core.AcceptSentence(sentence));
	REQUIRE(world.core.CriminalRecord().size() == 1);
	CHECK(world.core.CriminalRecord().front().statute == "s:theft");
}

TEST_CASE("CHG-14: only open incidents the jurisdiction knows are charged, listed and enforced", "[charges]")
{
	SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 1 } } } } })");
	const auto id = world.Steal(kWhiterun, 10);
	REQUIRE(world.Charged(kWhiterun) == 1);
	REQUIRE(world.Knows(kWhiterun, id));
	REQUIRE(world.Applies("arrest"));

	SECTION("forgotten")
	{
		world.Advance(1);
	}
	SECTION("pardoned")
	{
		world.core.Pardon(kWhiterun, "");
	}
	SECTION("sentenced")
	{
		world.Settle(kWhiterun);
	}
	CHECK(world.Charged(kWhiterun) == 0);
	CHECK_FALSE(world.Knows(kWhiterun, id));
	CHECK_FALSE(world.Applies("arrest"));
}

TEST_CASE("CHG-21: incident.is() takes a tag, a crime, or a statute as the jurisdiction's code changes it", "[charges]")
{
	// incident.is(name) read in a statute that charges every incident; in the Rift, the code makes s:theft match pickpockets, not thefts.
	auto is = [](std::string_view a_name, FormID a_jurisdiction, std::string_view a_crime) {
		SpecWorld world(std::format(R"x({{ "statutes": {{ "s:probe": {{ "punishments": {{ "m": {{ "punishment": "test:mixed", "params": {{ "x": "=incident.is('{}')" }} }} }} }} }},
		  "codes": {{ "s:code": {{ "statutes": {{ "s:probe": {{}} }} }},
		             "s:pick": {{ "statutes": {{ "s:theft": {{ "match": {{ "crimes": ["skyrim:pickpocket"] }} }}, "s:assault": {{}}, "s:probe": {{}} }} }} }},
		  "jurisdictions": {{ "s:rift": {{ "code": "s:pick" }} }} }})x",
			a_name));
		world.ReportCrime(a_crime, a_jurisdiction, a_crime == "skyrim:theft" ? Theft(1, 10) : Params{});
		return Param(world, a_jurisdiction, a_crime, "test:mixed", "x");
	};

	SECTION("a tag")
	{
		CHECK(is("property", kWhiterun, "skyrim:theft") == 1);
		CHECK(is("property", kWhiterun, "skyrim:murder") == 0);
	}
	SECTION("a crime")
	{
		CHECK(is("skyrim:theft", kWhiterun, "skyrim:theft") == 1);
	}
	SECTION("a statute, as the jurisdiction's code changes it")
	{
		CHECK(is("s:theft", kWhiterun, "skyrim:theft") == 1);
		CHECK(is("s:theft", kRift, "skyrim:pickpocket") == 1);
		CHECK(is("s:theft", kRift, "skyrim:theft") == 0);
	}
}

// ---- Counting incidents and the record ----

TEST_CASE("CNT-01: incidents(name) counts the open incidents the jurisdiction knows of a crime, tag or statute", "[counting]")
{
	// Three thefts and an assault in Whiterun, and a theft in the Rift; read in the assault's charge.
	auto counted = [](std::string_view a_expression) {
		SpecWorld world(AssaultFine(a_expression));
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kRift, 1);
		world.ReportCrime("skyrim:assault", kWhiterun);
		return AssaultFineOf(world);
	};

	SECTION("a crime")
	{
		CHECK(counted("=incidents('skyrim:theft')") == 3);
	}
	SECTION("a tag")
	{
		CHECK(counted("=incidents('property')") == 3);
	}
	SECTION("all")
	{
		CHECK(counted("=incidents('')") == 4);
	}
}

TEST_CASE("CNT-02: incidents() of a statute counts what its match matches, as the jurisdiction's code changes it, whatever its when", "[counting]")
{
	SpecWorld world(R"x({ "statutes": { "s:assault": { "punishments": { "fine": { "params": { "gold": "=incidents('s:theft')" } } } } },
	  "codes": { "s:pick": { "statutes": { "s:theft": { "match": { "crimes": ["skyrim:pickpocket"] } }, "s:assault": {} } },
	             "s:none": { "statutes": { "s:assault": {} } },
	             "s:off":  { "statutes": { "s:theft": { "when": "=false" }, "s:assault": {} } } },
	  "jurisdictions": { "s:rift": { "code": "s:pick" }, "s:others": { "code": "s:none" },
	                     "s:reach": { "faction": "CrimeFactionReach", "code": "s:off", "presenter": "guards:conversation" } } })x");
	for (const FormID jurisdiction : { kRift, kHaafingar, kReach }) {
		world.Steal(jurisdiction, 1);
		world.Steal(jurisdiction, 1);
		world.ReportCrime("skyrim:pickpocket", jurisdiction);
		world.ReportCrime("skyrim:assault", jurisdiction);
	}

	SECTION("a code that matches pickpockets with s:theft counts them")
	{
		CHECK(AssaultFineOf(world, kRift) == 1);
	}
	SECTION("a statute not in the code counts 0")
	{
		CHECK(AssaultFineOf(world, kHaafingar) == 0);
	}
	SECTION("turned off, it still counts what it matches")
	{
		CHECK(AssaultFineOf(world, kReach) == 2);
	}
}

TEST_CASE("CNT-03: incidents() is every open incident the jurisdiction knows at the moment, in a statute and in a share alike", "[counting]")
{
	SECTION("each of three break-ins' charges sees 3")
	{
		SpecWorld world(R"x({ "statutes": { "s:burglary": { "match": { "crimes": ["burglary:lockpick"] },
		    "punishments": { "f": { "punishment": "skyrim:fine", "params": { "gold": "=incidents('burglary:lockpick')" } } } } },
		  "codes": { "s:code": { "statutes": { "s:burglary": {} } } } })x");
		world.ReportCrime("burglary:lockpick", kWhiterun);
		world.ReportCrime("burglary:lockpick", kWhiterun);
		world.ReportCrime("burglary:lockpick", kWhiterun);
		std::vector<double> seen;
		for (const auto& charge : world.core.Charges(kWhiterun)) {
			seen.push_back(charge.items.at(0).params.Number("gold"));
		}
		CHECK(seen == std::vector<double>{ 3, 3, 3 });
	}
	SECTION("a share shares both assaults once the second is reported")
	{
		SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "share": {
		    "a": { "match": { "tags": ["violent"] }, "with": ["s:rift"], "when": "=incidents('skyrim:assault') >= 2" } } } } })x");
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Update();
		CHECK(world.Known(kRift) == 0);
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Update();
		CHECK(world.Known(kRift) == 2);
	}
}

TEST_CASE("CNT-09: forgetting is worked out from what the jurisdictions knew before the pass", "[counting]")
{
	// The days count only while three thefts are known: each of the three forgotten in one pass still sees all three.
	SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "forget": {
	    "petty": { "match": { "tags": ["property"] }, "afterDays": 1, "while": "=incidents('property') >= 3" } } } } })x");
	world.Steal(kWhiterun, 10);
	world.Steal(kWhiterun, 10);
	world.Steal(kWhiterun, 10);
	REQUIRE(world.Known(kWhiterun) == 3);
	world.Advance(1);
	CHECK(world.Known(kWhiterun) == 0);
}

TEST_CASE("CNT-04: days counts back from the present, and one exactly days old counts", "[counting]")
{
	SECTION("incidents() in a statute: the charge's value changes as its incidents age")
	{
		SpecWorld world(AssaultFine("=incidents('skyrim:theft', 1)"));
		world.Steal(kWhiterun, 1);  // day 10
		world.game.now = 10.5;
		world.Steal(kWhiterun, 1);
		world.game.now = 11;
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 2);  // the theft of day 10 is exactly a day old
		world.Advance(0.1);
		CHECK(AssaultFineOf(world) == 1);
	}
	SECTION("incidents() in a rule")
	{
		SpecWorld world(R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=incidents('skyrim:theft', 1) >= 2" } } } })x");
		world.Steal(kWhiterun, 1);  // day 10
		world.game.now = 10.5;
		world.Steal(kWhiterun, 1);
		world.game.now = 11;
		world.core.Update();
		CHECK(world.Applies("arrest"));
		world.Advance(0.1);
		CHECK_FALSE(world.Applies("arrest"));
	}
	SECTION("record.charges() and record.charges_here(), from the sentence")
	{
		SpecWorld world(AssaultFine("=record.charges('s:theft', 1) + record.charges_here('s:theft', 1) * 10"));
		world.game.now = 5;
		world.Steal(kWhiterun, 1);
		world.game.now = 10;
		world.Settle(kWhiterun);
		world.game.now = 11;
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 11);  // sentenced exactly a day ago, reported six days ago
		world.Advance(0.1);
		CHECK(AssaultFineOf(world) == 0);
	}
}

TEST_CASE("CNT-05: record.charges(name, days) counts sentenced charges in the whole record, sentenced within days", "[counting]")
{
	SECTION("a theft sentenced in the Rift counts in Whiterun")
	{
		SpecWorld world(AssaultFine("=record.charges('skyrim:theft')"));
		world.Steal(kRift, 1);
		world.Settle(kRift);
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 1);
	}
	SECTION("within 30 days of the sentence")
	{
		SpecWorld world(AssaultFine("=record.charges('skyrim:theft', 30)"));
		world.game.now = 1;
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.game.now = 14;
		world.Steal(kRift, 1);
		world.Settle(kRift);  // 31 days before day 45
		world.game.now = 40;
		world.Settle(kWhiterun);
		world.game.now = 45;
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 3);
	}
	SECTION("an entry's tags come from its crime's definition")
	{
		SpecWorld world(AssaultFine("=record.charges('violent')"));
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.Settle(kWhiterun);
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(AssaultFineOf(world) == 1);
	}
}

TEST_CASE("CNT-10: with 'report', record.charges() and record.charges_here() count by the report", "[counting]")
{
	// Three thefts reported on day 1 and sentenced on day 40, read on day 45.
	auto counted = [](std::string_view a_expression) {
		SpecWorld world(AssaultFine(a_expression));
		world.game.now = 1;
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.Steal(kWhiterun, 1);
		world.game.now = 40;
		world.Settle(kWhiterun);
		world.game.now = 45;
		world.ReportCrime("skyrim:assault", kWhiterun);
		return AssaultFineOf(world);
	};

	SECTION("record.charges")
	{
		CHECK(counted("=record.charges('skyrim:theft', 30, 'report')") == 0);
	}
	SECTION("record.charges_here")
	{
		CHECK(counted("=record.charges_here('skyrim:theft', 30, 'report')") == 0);
		CHECK(counted("=record.charges_here('skyrim:theft', 30, 'sentence')") == 3);
	}
}

TEST_CASE("CNT-11: incidents(name, days, 'known') counts by the day the jurisdiction learned of an incident", "[counting]")
{
	// Haafingar's jail for a murder is set to the count; Whiterun shares murders with it after 2 days.
	auto counted = [](std::string_view a_expression) {
		World world(LawFile::kRealism);
		world.Law(std::format(R"x({{ "codes": {{ "realism:hold": {{ "statutes": {{ "realism:murder": {{
		    "punishments": {{ "cell": {{ "params": {{ "days": "{}" }} }} }} }} }} }} }} }})x", a_expression), true);
		world.game.now = 1;
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);  // day 3: shared with Haafingar
		world.game.now = 32;
		world.core.Update();
		REQUIRE(world.Charged(kHaafingar, "realism:murder") == 1);
		return world.Total(kHaafingar, "skyrim:jail", "days");
	};

	SECTION("with 'known'")
	{
		CHECK(counted("=incidents('skyrim:murder', 30, 'known')") == 1);
	}
	SECTION("by the report")
	{
		CHECK(counted("=incidents('skyrim:murder', 30)") == 0);
	}
	SECTION("another value of from is refused")
	{
		SpecWorld world;
		CHECK_FALSE(world.Try(AssaultFine("=incidents('skyrim:murder', 30, 'shared')")).empty());
	}
}

TEST_CASE("CNT-06: record.charges_here(name, days) counts only what this jurisdiction sentenced", "[counting]")
{
	SpecWorld world(AssaultFine("=record.charges_here('skyrim:theft', 30)"));
	world.Steal(kRift, 1);
	world.Settle(kRift);
	world.ReportCrime("skyrim:assault", kWhiterun);
	world.ReportCrime("skyrim:assault", kRift);
	CHECK(AssaultFineOf(world, kWhiterun) == 0);
	CHECK(AssaultFineOf(world, kRift) == 1);
}
