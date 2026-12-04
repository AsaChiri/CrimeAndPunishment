// SPDX-License-Identifier: GPL-3.0-or-later
// The format of law and definition files: IDs, case, expressions and conditions; the definitions and their checks, the built-ins, and the law's schema.
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kGuard = 0xA1;

	// A name and what goes with it: a patch of the law, or a folder of definition files.
	using Cases = std::vector<std::pair<std::string, std::string>>;

	// The guards' arrest's responses, as Vanilla Guard Scenes defines them.
	const std::vector<std::string> kArrestResponses{ "guards:bribe", "guards:influence", "guards:never_mind", "guards:persuade", "guards:resist" };

	// A file or folder of tests/data/FormatTests.
	std::string File(std::string_view a_name)
	{
		return Data("tests/data/FormatTests/" + std::string(a_name));
	}

	// Installs the definition files of a folder of tests/data/FormatTests, one folder per mod in it, and starts a new game, which checks them.
	void Install(World& a_world, std::string_view a_folder)
	{
		Problems problems;
		a_world.core.GetDefinitions().LoadDirectory(File(a_folder), problems);
		a_world.core.NewGame();
	}

	// A world without a law, with the definition files of a folder installed too.
	struct Installing : World
	{
		explicit Installing(std::string_view a_folder, Installed a_installed = {}) :
			World(LawFile::kNone, a_installed)
		{
			Install(*this, a_folder);
		}
	};

	// CnP stopped, with errors to show.
	bool Stops(const World& a_world)
	{
		return a_world.core.Stopped() && !a_world.core.Errors().empty();
	}

	std::vector<std::string> Sorted(std::vector<std::string> a_names)
	{
		std::ranges::sort(a_names);
		return a_names;
	}

	bool Has(const std::vector<std::string>& a_names, std::string_view a_name)
	{
		return std::ranges::find(a_names, a_name) != a_names.end();
	}

	Json Parsed(std::string_view a_text)
	{
		std::string error;
		const auto value = json::Parse(a_text, error);
		INFO(error);
		REQUIRE(value);
		return *value;
	}

	// The text with each "@" replaced by a_value.
	std::string With(std::string a_text, std::string_view a_value)
	{
		for (auto at = a_text.find('@'); at != std::string::npos; at = a_text.find('@', at + a_value.size())) {
			a_text.replace(at, 1, a_value);
		}
		return a_text;
	}

	// A modifier with one effect.
	std::string WithEffect(std::string_view a_effect)
	{
		return With(R"({ "modifiers": { "s:m": { "label": "$M", "effects": { "e": @ } } } })", a_effect);
	}
}

// ---- Format, IDs and case (FMT) ----

TEST_CASE("FMT-01: law files and definition files may contain comments, and parse to the same content as without them", "[format]")
{
	SECTION("a law file")
	{
		World commented(LawFile::kNone);
		World plain(LawFile::kNone);
		CHECK(commented.core.ImportLawFile(File("CommentedLaw.json"), false).empty());
		REQUIRE(plain.core.ImportLawFile(File("PlainLaw.json"), false).empty());
		CHECK(commented.core.GetLaw("") == plain.core.GetLaw(""));
	}
	SECTION("a definition file")
	{
		Installing commented("CommentedDefinitions");
		Installing plain("PlainDefinitions");
		CHECK_FALSE(commented.core.Stopped());
		REQUIRE_FALSE(plain.core.Stopped());
		CHECK_FALSE(plain.core.GetDefinition("/crimes/fmt:noted").empty());
		CHECK(commented.core.GetDefinition("/crimes/fmt:noted") == plain.core.GetDefinition("/crimes/fmt:noted"));
	}
}

TEST_CASE("FMT-02: a string starting with = is an expression, and every other value is a literal", "[format]")
{
	SpecWorld w;  // s:theft's fine has "gold": "=incident.unitValue", s:assault's jail "days": 2
	SECTION("\"gold\": \"=incident.unitValue\" is evaluated")
	{
		w.Steal(kWhiterun, 300);
		CHECK(w.ChargeValue(kWhiterun, "skyrim:theft", "skyrim:fine", "gold") == 300);
	}
	SECTION("\"label\": \"$Guards_Bribe\" stays text")
	{
		CHECK(w.core.GetDefinition("/encounters/guards:arrest/responses/guards:bribe/label") == R"("$Guards_Bribe")");
	}
	SECTION("\"days\": 2 is the number 2")
	{
		w.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(w.ChargeValue(kWhiterun, "skyrim:assault", "skyrim:jail", "days") == 2);
	}
}

TEST_CASE("FMT-03: an ID is namespace:name wherever one is required", "[format]")
{
	// In the law, as a crime a statute matches; in definitions, as a crime's ID, where no other mod defines skyrim:theft.
	const Installed noReporter{ .vanillaReports = false };
	const auto matching = [](std::string_view a_id) { return With(R"({ "statutes": { "s:theft": { "match": { "crimes": ["@"] } } } })", a_id); };
	SECTION("skyrim:theft is accepted in the law")
	{
		SpecWorld w;
		CHECK(w.Try(matching("skyrim:theft")).empty());
	}
	SECTION("skyrim:theft is accepted as a crime's ID")
	{
		Installing w("IdAccepted", noReporter);
		CHECK_FALSE(w.core.Stopped());
	}
	const Cases rejected{ { "theft", "IdNoColon" }, { "a:b:c", "IdTwoColons" }, { "skyrim: theft", "IdSpace" } };
	for (const auto& [id, folder] : rejected) {
		DYNAMIC_SECTION("'" << id << "' is rejected in the law")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(matching(id)).empty());
		}
		DYNAMIC_SECTION("'" << id << "' is rejected as a crime's ID")
		{
			Installing w(folder, noReporter);
			CHECK(Stops(w));
		}
	}
}

TEST_CASE("FMT-04: IDs in the law match whatever their case, among themselves and with what is installed and reported", "[format]")
{
	World w(LawFile::kRealism);
	SECTION("match.crimes [\"Skyrim:Theft\"] charges an incident reported as skyrim:theft")
	{
		w.Law(R"({ "statutes": { "realism:theft": { "match": { "crimes": ["Skyrim:Theft"] } } } })", true);
		w.Necklace();
		CHECK(w.Charged(kWhiterun, "realism:theft") == 1);
	}
	SECTION("\"code\": \"REALISM:HOLD\" resolves realism:hold")
	{
		CHECK(w.core.SetLaw("/jurisdictions/skyrim:whiterun/code", R"("REALISM:HOLD")").empty());
		w.Necklace();
		CHECK(w.Charged(kWhiterun, "realism:theft") == 1);
	}
	SECTION("\"encounter\": \"Guards:Arrest\" names guards:arrest")
	{
		CHECK(w.core.SetLaw("/enforcement/realism:whiterun/arrest/encounter", R"("Guards:Arrest")").empty());
		w.game.AddGuard(kGuard, kWhiterun);
		w.Necklace();
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}
	SECTION("share.with [\"SKYRIM:REACH\"] names skyrim:reach")
	{
		w.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "share": { "allies": { "with": ["SKYRIM:REACH"] } } } } })", true);
		const auto murder = w.ReportCrime("skyrim:murder", kWhiterun);
		w.Advance(3);  // the share's afterDays is 2
		CHECK(w.Knows(kReach, murder));
	}
	SECTION("the law's /encounters/GUARDS:ARREST/responses/Guards:Bribe configures guards:bribe")
	{
		REQUIRE(w.core.SetLaw("/encounters/guards:arrest", "null").empty());
		CHECK(w.core.SetLaw("/encounters/GUARDS:ARREST/responses/Guards:Bribe", R"({ "params": { "price": 7 } })").empty());
		w.game.AddGuard(kGuard, kWhiterun);
		w.Necklace();
		w.core.Update();
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		CHECK(CanRespond(w.core, "guards:arrest", "guards:bribe"));
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 7);
	}
}

TEST_CASE("FMT-08: paths and merges find keys whatever their case, and a key keeps its first spelling", "[format]")
{
	World w(LawFile::kRealism);
	const std::vector<std::string> statutes{ "realism:assault", "realism:heresy", "realism:murder", "realism:theft" };
	SECTION("GetLaw(\"/jurisdictions/SKYRIM:WHITERUN\") finds skyrim:whiterun")
	{
		CHECK_FALSE(w.core.GetLaw("/jurisdictions/SKYRIM:WHITERUN").empty());
		CHECK(w.core.GetLaw("/jurisdictions/SKYRIM:WHITERUN") == w.core.GetLaw("/jurisdictions/skyrim:whiterun"));
	}
	SECTION("SetLaw(\"/statutes/Realism:Theft\", …) replaces realism:theft, which ListLaw still shows as realism:theft")
	{
		auto statute = Parsed(w.core.GetLaw("/statutes/realism:theft"));
		statute["title"] = "$Changed";
		CHECK(w.core.SetLaw("/statutes/Realism:Theft", statute.dump()).empty());
		CHECK(w.core.GetLaw("/statutes/realism:theft/title") == R"("$Changed")");
		CHECK(Sorted(w.core.ListLaw("/statutes")) == statutes);
	}
	SECTION("a merge-patch key Realism:Theft changes realism:theft, which ListLaw still shows as realism:theft")
	{
		CHECK(w.core.PatchLaw("", R"({ "statutes": { "Realism:Theft": { "title": "$Changed" } } })").empty());
		CHECK(w.core.GetLaw("/statutes/realism:theft/title") == R"("$Changed")");
		CHECK(Sorted(w.core.ListLaw("/statutes")) == statutes);
	}
}

TEST_CASE("FMT-09: two keys that differ only in case are an error", "[format]")
{
	constexpr std::string_view twice = R"({ "modifiers": { "m:a": { "label": "$A" }, "M:A": { "label": "$A" } } })";
	SECTION("in a law")
	{
		SpecWorld w;
		CHECK_FALSE(w.core.SetLaw("", twice).empty());
	}
	SECTION("in a patch")
	{
		SpecWorld w;
		CHECK_FALSE(w.core.PatchLaw("", twice).empty());
	}
	SECTION("in a file being merged")
	{
		SpecWorld w;
		CHECK_FALSE(w.core.ImportLawFile(File("CaseTwiceLaw.json"), true).empty());
	}
	SECTION("in a definition file")
	{
		Installing w("CaseTwice");
		CHECK(Stops(w));
	}
}

TEST_CASE("FMT-10: every ID and name ignores case, in the API, the law, reports and expressions", "[format]")
{
	SECTION("BeginReport(\"SKYRIM:THEFT\")")
	{
		SpecWorld w;
		const auto theft = w.ReportCrime("SKYRIM:THEFT", kWhiterun, Theft(1, 300));
		CHECK(theft != 0);
		CHECK(w.core.GetIncidents(kWhiterun, "skyrim:theft") == std::vector<std::uint32_t>{ theft });
	}
	SECTION("ChooseResponse(\"GUARDS:ARREST\", \"GUARDS:RESIST\")")
	{
		SpecWorld w;
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 30);
		w.core.Update();
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		CHECK(w.core.ChooseResponse("GUARDS:ARREST", "GUARDS:RESIST"));
		const auto* state = w.core.StateOf(kWhiterun);
		REQUIRE(state);
		CHECK(state->log.contains("guards:resist"));
	}
	SECTION("GetParamFloat(\"LABOR:SERVICE\", \"days\")")
	{
		World w(LawFile::kRealism);  // realism:heresy: labor:service for 3 days
		w.ReportCrime("talos:worship", kWhiterun);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE(w.core.CurrentPunishment() == "labor:service");
		CHECK(w.core.GetParamFloat("LABOR:SERVICE", "days") == 3);
	}
	SECTION("GetDefinition(\"/encounters/GUARDS:ARREST/responses\")")
	{
		World w(LawFile::kNone);
		CHECK_FALSE(w.core.GetDefinition("/encounters/GUARDS:ARREST/responses").empty());
		CHECK(w.core.GetDefinition("/encounters/GUARDS:ARREST/responses") == w.core.GetDefinition("/encounters/guards:arrest/responses"));
	}
	SECTION("a tag: GetIncidents(j, \"PROPERTY\")")
	{
		SpecWorld w;
		const auto theft = w.Steal(kWhiterun, 30);
		w.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(w.core.GetIncidents(kWhiterun, "PROPERTY") == std::vector<std::uint32_t>{ theft });
	}
	SECTION("a tag: Pardon(j, \"Violent\")")
	{
		SpecWorld w;
		const auto theft = w.Steal(kWhiterun, 30);
		w.ReportCrime("skyrim:assault", kWhiterun);
		w.core.Pardon(kWhiterun, "Violent");
		CHECK(w.core.GetIncidents(kWhiterun) == std::vector<std::uint32_t>{ theft });
	}
	SECTION("a field: \"UnitValue\" in a report")
	{
		SpecWorld w;  // s:theft's fine: "=incident.unitValue"
		Params fields;
		fields.Set("count", 1.0);
		fields.Set("UnitValue", 300.0);
		w.ReportCrime("skyrim:theft", kWhiterun, fields);
		CHECK(w.ChargeValue(kWhiterun, "skyrim:theft", "skyrim:fine", "gold") == 300);
	}
	SECTION("a field: incident.UNITVALUE in an expression")
	{
		SpecWorld w(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": "=incident.UNITVALUE" } } } } } })");
		w.Steal(kWhiterun, 300);
		CHECK(w.ChargeValue(kWhiterun, "skyrim:theft", "skyrim:fine", "gold") == 300);
	}
	SECTION("a param: \"GOLD\" in a statute")
	{
		SpecWorld w(R"({ "statutes": { "s:theft": { "punishments": { "fine": null,
		                   "fee": { "punishment": "skyrim:fine", "params": { "GOLD": 70 } } } } } })");
		w.Steal(kWhiterun, 300);
		CHECK(w.ChargeValue(kWhiterun, "skyrim:theft", "skyrim:fine", "gold") == 70);
	}
	SECTION("a param: GetSentenceValue(s, p, \"Gold\")")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 30);
		const auto sentence = w.Sentence(kWhiterun);
		REQUIRE(sentence != 0);
		CHECK(w.core.GetSentenceValue(sentence, "skyrim:fine", "Gold") == 30);
	}
	SECTION("a conversion: Convert(s, p, \"SERVE\")")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 30);
		const auto sentence = w.Sentence(kWhiterun);
		REQUIRE(sentence != 0);
		const auto served = w.core.Convert(sentence, "skyrim:fine", "SERVE", 0);
		REQUIRE(served != 0);
		CHECK(w.core.GetPunishments(served) == w.core.GetPunishments(w.core.Convert(sentence, "skyrim:fine", "serve", 0)));
	}
}

TEST_CASE("FMT-13: when, a forget entry's while and a punishment's requires take only an expression", "[format]")
{
	SECTION("\"when\": \"=false\" never holds")
	{
		SpecWorld w(R"({ "statutes": { "s:theft": { "when": "=false" } } })");
		w.Steal(kWhiterun, 30);
		CHECK(w.Charged(kWhiterun) == 0);
	}
	const Cases refused{
		{ "\"when\": true", R"({ "statutes": { "s:theft": { "when": true } } })" },
		{ "\"when\": false", R"({ "statutes": { "s:theft": { "when": false } } })" },
		{ "\"while\": true", R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 1, "while": true } } } } })" },
		{ "\"while\": \"away()\"", R"x({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 1, "while": "away()" } } } } })x" }
	};
	for (const auto& [name, patch] : refused) {
		DYNAMIC_SECTION(name << " is refused")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(patch).empty());
		}
	}
	SECTION("\"requires\": \"offender.gold >= 1\" is refused")
	{
		Installing w("RequiresText");
		CHECK(Stops(w));
	}
}

TEST_CASE("FMT-14: conditions can be given wherever when can; every condition, and when, must hold", "[format]")
{
	const Cases places{
		{ "a statute", R"({ "statutes": { "s:theft": { "conditions": ["IsSneaking == 1"] } } })" },
		{ "a statute punishment", R"({ "statutes": { "s:theft": { "punishments": { "goods": { "conditions": ["IsSneaking == 1"] } } } } })" },
		{ "a share", R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift"], "conditions": ["IsSneaking == 1"] } } } } })" },
		{ "a rule", R"({ "enforcement": { "s:rules": { "arrest": { "conditions": ["IsSneaking == 1"] } } } })" },
		{ "a law response", R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "conditions": ["IsSneaking == 1"] } } } } })" },
		{ "a modifier", R"({ "modifiers": { "s:m": { "label": "$M", "conditions": ["IsSneaking == 1"] } } })" },
		{ "a conversion", R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "conditions": ["IsSneaking == 1"] } } } } })" }
	};
	for (const auto& [place, patch] : places) {
		DYNAMIC_SECTION("conditions are accepted in " << place)
		{
			SpecWorld w;
			CHECK(w.Try(patch).empty());
		}
	}
	SECTION("[\"IsGuard == 1\", \"GetDetected PlayerRef == 1\"] fails when either fails")
	{
		// Whiterun's guards who see the player arrest.
		SpecWorld w(R"({ "enforcement": { "s:rules": { "arrest": { "who": { "conditions": ["IsGuard == 1", "GetDetected PlayerRef == 1"] } } } } })");
		const auto enforcer = [&] {
			w.Steal(kWhiterun, 30);
			w.core.Update();
			return w.Enforcer();
		};
		SECTION("both hold")
		{
			w.game.AddGuard(kGuard, kWhiterun);
			CHECK(enforcer() == kGuard);
		}
		SECTION("IsGuard == 1 fails")
		{
			w.game.npcs.push_back(Npc{ .id = kGuard, .crimeFaction = kWhiterun, .factions = { kWhiterun } });  // not a guard
			CHECK(enforcer() == 0);
		}
		SECTION("GetDetected PlayerRef == 1 fails")
		{
			w.game.AddGuard(kGuard, kWhiterun);
			w.game.failing.insert({ "GetDetected PlayerRef == 1", kGuard });
			CHECK(enforcer() == 0);
		}
	}
	SECTION("with when and conditions, both must hold")
	{
		SpecWorld w(R"({ "statutes": { "s:theft": { "when": "=incident.unitValue > 100", "conditions": ["IsSneaking == 1"] } } })");
		SECTION("both hold")
		{
			w.Steal(kWhiterun, 300);
			CHECK(w.Charged(kWhiterun) == 1);
		}
		SECTION("when is false")
		{
			w.Steal(kWhiterun, 50);
			CHECK(w.Charged(kWhiterun) == 0);
		}
		SECTION("the conditions fail")
		{
			w.game.failing.insert({ "IsSneaking == 1", 0 });
			w.Steal(kWhiterun, 300);
			CHECK(w.Charged(kWhiterun) == 0);
		}
	}
	SECTION("a statute whose conditions fail charges nothing")
	{
		SpecWorld w(R"({ "statutes": { "s:theft": { "conditions": ["IsSneaking == 1"] } } })");
		w.game.failing.insert({ "IsSneaking == 1", 0 });
		w.Steal(kWhiterun, 30);
		CHECK(w.Charged(kWhiterun) == 0);
	}
	SECTION("a share whose conditions fail shares nothing")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift"], "conditions": ["IsSneaking == 1"] } } } } })");
		w.game.failing.insert({ "IsSneaking == 1", 0 });
		const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);
		w.Advance(1);
		CHECK_FALSE(w.Knows(kRift, assault));
	}
	SECTION("a rule whose conditions fail doesn't apply")
	{
		SpecWorld w(R"({ "enforcement": { "s:rules": { "arrest": { "conditions": ["IsSneaking == 1"] } } } })");
		w.game.failing.insert({ "IsSneaking == 1", 0 });
		w.Steal(kWhiterun, 30);
		w.core.Update();
		CHECK_FALSE(w.Applies("arrest"));
	}
}

TEST_CASE("FMT-15: a form is written Plugin.esp|0x123 or as an editor ID, and the core gets it as a number", "[format]")
{
	// The Rift's jurisdiction and its guards, written either way: a Rift guard comes for a theft there.
	SpecWorld w;
	const auto riftGuardComes = [&](std::string_view a_form) {
		REQUIRE(w.core.PatchLaw("", With(R"({ "jurisdictions": { "s:rift": { "faction": "@" } },
		                                      "enforcement": { "s:rift_rules": { "arrest": { "who": { "faction": "@" } } } } })",
		                                  a_form))
					.empty());
		w.game.AddGuard(kGuard, kRift);
		w.Steal(kRift, 30);
		w.core.Update();
		return w.Enforcer() == kGuard;
	};
	SECTION("Plugin.esp|0x123")
	{
		CHECK(riftGuardComes("Skyrim.esm|0x2816B"));
	}
	SECTION("an editor ID")
	{
		CHECK(riftGuardComes("CrimeFactionRift"));
	}
}

// ---- Definitions: loading and checks (DEF) ----

TEST_CASE("DEF-02: definition files are read from Definitions/<mod>/*.json, and one mod's files are combined", "[definitions]")
{
	Installing w("Split");  // SplitMod: a crime in one file, an encounter in another
	REQUIRE_FALSE(w.core.Stopped());
	CHECK(Has(w.core.ListDefinitions("/crimes"), "split:crime"));
	CHECK(Has(w.core.ListDefinitions("/encounters"), "split:meeting"));
}

TEST_CASE("DEF-04: each definition file is checked against the schema, with a report logged per file; one that fails stops CnP", "[definitions]")
{
	SECTION("a validation report is logged per file")
	{
		Installing w("Split");
		CHECK(w.game.Logged("split-crimes.json"));
		CHECK(w.game.Logged("split-encounters.json"));
	}
	SECTION("$schema is accepted at the top level")
	{
		Installing w("SchemaKey");
		CHECK_FALSE(w.core.Stopped());
	}
	SECTION("a file that isn't JSON stops CnP, with its errors")
	{
		Installing w("NotJson");
		CHECK(Stops(w));
		CHECK(Describe(w.core.Errors()).find("not-json.json") != std::string::npos);
	}
	SECTION("a file with a top-level key other than crimes, encounters, punishments, presenters and $schema stops CnP, with its errors")
	{
		Installing w("TopLevelKey");
		CHECK(Stops(w));
		CHECK(Describe(w.core.Errors()).find("top-level-key.json") != std::string::npos);
	}
}

TEST_CASE("DEF-05: tags are unique names; fields and params map a name to int, float, bool, string or form", "[definitions]")
{
	SECTION("each type, in crime fields such as {\"shrine\":\"form\"} and in the params of punishments, encounters, responses and presenters, is accepted")
	{
		Installing w("Types");
		CHECK_FALSE(w.core.Stopped());
	}
	const Cases stopping{
		{ "a field {\"x\":\"date\"}", "FieldDate" },
		{ "a param { \"type\": \"int\", \"default\": 0 }", "ParamDefault" },
		{ "a tag given twice", "TagTwice" },
		{ "a tag \"a:b\", which isn't a name", "TagColon" }
	};
	for (const auto& [name, folder] : stopping) {
		DYNAMIC_SECTION(name << " stops CnP")
		{
			Installing w(folder);
			CHECK(Stops(w));
		}
	}
}

TEST_CASE("DEF-06: the required keys of encounters, responses, punishments and presenters; timeoutHours is greater than 0", "[definitions]")
{
	SECTION("only the required keys, a response without description, a presenter without alias and timeoutHours 0.5 are accepted")
	{
		Installing w("Required");
		CHECK_FALSE(w.core.Stopped());
	}
	const Cases stopping{
		{ "an encounter without handler", "EncounterNoHandler" },
		{ "an encounter without alias", "EncounterNoAlias" },
		{ "an encounter without timeoutHours", "EncounterNoTimeout" },
		{ "timeoutHours 0", "TimeoutZero" },
		{ "a response without label", "ResponseNoLabel" },
		{ "a punishment without handler", "PunishmentNoHandler" },
		{ "a presenter without handler", "PresenterNoHandler" },
		{ "a presenter without timeoutHours", "PresenterNoTimeout" }
	};
	for (const auto& [name, folder] : stopping) {
		DYNAMIC_SECTION(name << " stops CnP")
		{
			Installing w(folder);
			CHECK(Stops(w));
		}
	}
}

TEST_CASE("DEF-11: a definition given a second time, by any mod, stops CnP", "[definitions]")
{
	const Cases twice{
		{ "a second t:arrest", "SecondEncounter" },
		{ "two reporters' skyrim:theft", "SecondReporter" },
		{ "a mod's skyrim:fine", "ModFine" },
		{ "a response ID that two encounters define", "SharedResponse" },
		{ "an encounter and a punishment both named t:x", "TwoKinds" },
		{ "an entry for another mod's encounter with only responses", "ResponsesOnly" }
	};
	for (const auto& [name, folder] : twice) {
		DYNAMIC_SECTION(name)
		{
			Installing w(folder);
			CHECK(Stops(w));
		}
	}
}

TEST_CASE("DEF-15: a param that nothing sets has its type's empty value", "[definitions]")
{
	// test:mixed, imposed without params: an int n, a float x, a bool flag, a string text and a form item.
	SpecWorld w(R"({ "statutes": { "s:mixed": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "m": { "punishment": "test:mixed" } } } },
	                 "codes": { "s:code": { "statutes": { "s:mixed": {} } } } })");
	w.ReportCrime("test:vandalism", kWhiterun);
	REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
	REQUIRE(w.core.CurrentPunishment() == "test:mixed");
	SECTION("int: 0")
	{
		CHECK(w.core.GetParamFloat("test:mixed", "n") == 0);
	}
	SECTION("float: 0")
	{
		CHECK(w.core.GetParamFloat("test:mixed", "x") == 0);
	}
	SECTION("bool: false")
	{
		CHECK(w.core.GetParamFloat("test:mixed", "flag") == 0);
	}
	SECTION("string: \"\"")
	{
		CHECK(w.core.GetParamString("test:mixed", "text").empty());
	}
	SECTION("form: none")
	{
		CHECK(w.core.GetParamForm("test:mixed", "item") == 0);
	}
}

TEST_CASE("DEF-19: a handler is a quest, or for a punishment a built-in handler; one that doesn't exist stops CnP", "[definitions]")
{
	const Installed others{ .examples = false };
	SECTION("Labor.esp|0x800")
	{
		Installing w("QuestHandler", others);
		CHECK_FALSE(w.core.Stopped());
	}
	SECTION("an editor ID")
	{
		Installing w("EditorIdHandler", others);
		CHECK_FALSE(w.core.Stopped());
	}
	SECTION("a punishment's cnp:fine, cnp:confiscation and cnp:jail")
	{
		Installing w("BuiltinHandlers", others);
		CHECK_FALSE(w.core.Stopped());
	}
	SECTION("Missing.esp|0x800, which isn't there, stops CnP")
	{
		World w(LawFile::kNone, others);
		w.game.missingHandlers.insert("missing.esp|0x800");
		Install(w, "MissingHandler");
		CHECK(Stops(w));
	}
}

TEST_CASE("DEF-23: ListDefinitions(path) lists the names in that part of the installed definitions, built-ins included", "[definitions]")
{
	World w(LawFile::kNone);
	SECTION("\"/crimes\" gives the crime IDs")
	{
		std::vector<std::string> installed;
		for (const auto& entry : w.core.GetDefinitions().Crimes()) {
			installed.push_back(entry.first);
		}
		const auto crimes = Sorted(w.core.ListDefinitions("/crimes"));
		CHECK(crimes == Sorted(installed));
		CHECK(Has(crimes, "skyrim:jail_escape"));
	}
	SECTION("\"/encounters/guards:arrest/responses\" gives the encounter's responses")
	{
		CHECK(Sorted(w.core.ListDefinitions("/encounters/guards:arrest/responses")) == kArrestResponses);
	}
}

TEST_CASE("DEF-25: GetDefinition(path) returns that part of the definitions as JSON", "[definitions]")
{
	World w(LawFile::kNone);
	const auto responses = Parsed(w.core.GetDefinition("/encounters/guards:arrest/responses"));
	REQUIRE(responses.is_object());
	std::vector<std::string> names;
	for (const auto& item : responses.items()) {
		names.push_back(item.key());
	}
	CHECK(Sorted(names) == kArrestResponses);
	CHECK(responses.at("guards:bribe").at("label") == "$Guards_Bribe");
}

// ---- Built-in definitions (BI) ----

TEST_CASE("BI-11: the built-in definitions load without errors, and so do Vanilla Reports', Vanilla Guard Scenes' and the example definitions with them", "[builtins]")
{
	SECTION("the built-in definitions alone")
	{
		World w(LawFile::kNone, Installed{ .vanillaReports = false, .vanillaGuardScenes = false, .examples = false });
		CHECK_FALSE(w.core.Stopped());
		CHECK(w.core.Errors().empty());
	}
	SECTION("with Vanilla Reports', Vanilla Guard Scenes' and the example definitions")
	{
		World w(LawFile::kNone);
		CHECK_FALSE(w.core.Stopped());
		CHECK(w.core.Errors().empty());
	}
}

TEST_CASE("BI-12: CnP's built-in definitions are skyrim:jail_escape and the engine's fine, confiscation and jail", "[builtins]")
{
	SECTION("the built-in definitions")
	{
		World w(LawFile::kNone, Installed{ .vanillaReports = false, .vanillaGuardScenes = false, .examples = false });
		CHECK(w.core.ListDefinitions("/crimes") == std::vector<std::string>{ "skyrim:jail_escape" });
		CHECK(Sorted(w.core.ListDefinitions("/punishments")) == std::vector<std::string>{ "skyrim:confiscation", "skyrim:fine", "skyrim:jail" });
		CHECK(w.core.ListDefinitions("/encounters").empty());
		CHECK(w.core.ListDefinitions("/presenters").empty());
	}
	SECTION("without Vanilla Reports' definitions, skyrim:theft can't be reported, and skyrim:jail_escape can")
	{
		World w(LawFile::kNone, Installed{ .vanillaReports = false });
		CHECK(w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300)) == 0);
		CHECK(w.ReportCrime("skyrim:jail_escape", kWhiterun) != 0);
	}
}

// ---- Law schema checks (SCH) ----

TEST_CASE("SCH-02: an entry without a required key is rejected", "[schema]")
{
	const Cases missing{
		{ "a jurisdiction without code", R"({ "jurisdictions": { "s:whiterun": { "code": null } } })" },
		{ "a jurisdiction without presenter", R"({ "jurisdictions": { "s:whiterun": { "presenter": null } } })" },
		{ "a forget entry without afterDays", R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "match": { "crimes": ["skyrim:theft"] } } } } } })" },
		{ "a share entry without with", R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "afterDays": 1 } } } } })" },
		{ "a rule without order", R"({ "enforcement": { "s:rules": { "arrest": { "order": null } } } })" },
		{ "a rule without who", R"({ "enforcement": { "s:rules": { "arrest": { "who": null } } } })" },
		{ "a rule without encounter", R"({ "enforcement": { "s:rules": { "arrest": { "encounter": null } } } })" },
		{ "a statute punishment entry without punishment", R"({ "statutes": { "s:theft": { "punishments": { "fine": { "punishment": null } } } } })" },
		{ "a modifier without label", R"({ "modifiers": { "s:m": { "effects": { "keep": { "remove": { "punishment": "skyrim:confiscation" } } } } } })" },
		{ "a conversion without to", R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "to": null } } } } })" },
		{ "a conversion without label", R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "label": null } } } } })" },
		{ "scale without punishment", WithEffect(R"({ "scale": { "param": "gold", "by": 0.5 } })") },
		{ "scale without param", WithEffect(R"({ "scale": { "punishment": "skyrim:fine", "by": 0.5 } })") },
		{ "scale without by", WithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold" } })") },
		{ "add without punishment", WithEffect(R"({ "add": { "params": { "gold": 10 } } })") },
		{ "remove without punishment", WithEffect(R"({ "remove": {} })") }
	};
	for (const auto& [name, patch] : missing) {
		DYNAMIC_SECTION(name << " is rejected")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(patch).empty());
		}
	}
}

TEST_CASE("SCH-03: unknown keys are rejected everywhere", "[schema]")
{
	const Cases unknown{
		{ "a top-level \"rules\"", R"({ "rules": {} })" },
		{ "a jurisdiction with \"title\"", R"({ "jurisdictions": { "s:whiterun": { "title": "$Whiterun" } } })" },
		{ "a law encounter entry with a key other than responses", R"({ "encounters": { "guards:arrest": { "title": "$Arrest" } } })" },
		{ "a law response with \"label\"", R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "label": "$Bribe" } } } } })" },
		{ "a statute with let", R"({ "statutes": { "s:theft": { "let": { "x": "=1" } } } })" },
		{ "a statute with match.statutes", R"({ "statutes": { "s:theft": { "match": { "statutes": ["s:assault"] } } } })" },
		{ "a modifier's match with punishments", R"({ "modifiers": { "s:m": { "label": "$M", "match": { "punishments": ["skyrim:fine"] } } } })" },
		{ "a rule's match with another key", R"({ "enforcement": { "s:rules": { "arrest": { "match": { "jurisdictions": ["s:rift"] } } } } })" }
	};
	for (const auto& [name, patch] : unknown) {
		DYNAMIC_SECTION(name << " is rejected")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(patch).empty());
		}
	}
	SECTION("a rule's match with crimes, tags, statutes, punishments and due is accepted")
	{
		SpecWorld w;
		CHECK(w.Try(R"({ "enforcement": { "s:rules": { "arrest": { "match": {
		              "crimes": ["skyrim:theft"], "tags": ["property"], "statutes": ["s:theft"], "punishments": ["skyrim:fine"], "due": ["skyrim:fine"] } } } } })")
				  .empty());
	}
}

TEST_CASE("SCH-06: day counts are 0 or more", "[schema]")
{
	SpecWorld w;
	SECTION("afterDays: -1 is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": -1 } } } } })").empty());
	}
	SECTION("afterDays: 0 is accepted")
	{
		CHECK(w.Try(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 0 } } } } })").empty());
	}
}

TEST_CASE("SCH-09: who is an object with at least one of faction, keyword and conditions", "[schema]")
{
	SpecWorld w;
	const Cases refused{ { "{}", "{}" }, { "\"guards\"", R"("guards")" }, { "{ \"guards\": true }", R"({ "guards": true })" } };
	for (const auto& [name, who] : refused) {
		DYNAMIC_SECTION("\"who\": " << name << " is refused")
		{
			CHECK_FALSE(w.core.SetLaw("/enforcement/s:rules/arrest/who", who).empty());
		}
	}
}

TEST_CASE("SCH-10: a rule's match fields are lists", "[schema]")
{
	SpecWorld w;
	CHECK_FALSE(w.Try(R"({ "enforcement": { "s:rules": { "arrest": { "match": { "due": true } } } } })").empty());
}

TEST_CASE("SCH-12: a statute punishment entry's param values are a number, a bool or a string", "[schema]")
{
	SpecWorld w;
	SECTION("a number")
	{
		CHECK(w.Try(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": 60 } } } } } })").empty());
	}
	SECTION("a bool")
	{
		CHECK(w.Try(R"({ "statutes": { "s:assault": { "punishments": { "jail": { "params": { "keepBelongings": true } } } } } })").empty());
	}
	SECTION("a string")
	{
		CHECK(w.Try(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": "=incident.unitValue * 2" } } } } } })").empty());
	}
	SECTION("an object is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": { "value": 60 } } } } } } })").empty());
	}
	SECTION("a list is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": [60] } } } } } })").empty());
	}
}

TEST_CASE("SCH-15: a code's statutes map a statute ID to an object", "[schema]")
{
	// Set as a whole, so that null is a value and not a removal.
	SpecWorld w;
	SECTION("null is refused")
	{
		CHECK_FALSE(w.core.SetLaw("/codes/s:code/statutes", R"({ "s:theft": null, "s:assault": {} })").empty());
	}
	SECTION("false is refused")
	{
		CHECK_FALSE(w.core.SetLaw("/codes/s:code/statutes", R"({ "s:theft": false, "s:assault": {} })").empty());
	}
}

TEST_CASE("SCH-18: an effect has exactly one of scale, add or remove; scale's by is a number or an expression, and add takes optional params", "[schema]")
{
	SpecWorld w;
	SECTION("an effect with both scale and add is rejected")
	{
		CHECK_FALSE(w.Try(WithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 }, "add": { "punishment": "skyrim:fine" } })")).empty());
	}
	SECTION("scale by a number")
	{
		CHECK(w.Try(WithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } })")).empty());
	}
	SECTION("scale by an expression")
	{
		CHECK(w.Try(WithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold", "by": "=0.25 + 0.25" } })")).empty());
	}
	SECTION("add without params")
	{
		CHECK(w.Try(WithEffect(R"({ "add": { "punishment": "skyrim:confiscation" } })")).empty());
	}
	SECTION("add with params")
	{
		CHECK(w.Try(WithEffect(R"({ "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } })")).empty());
	}
}

TEST_CASE("SCH-19: a law punishment entry has order, merge (sum, max or an expression) and conversions", "[schema]")
{
	SpecWorld w;
	SECTION("\"merge\": {\"gold\": \"avg\"} is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "punishments": { "skyrim:fine": { "merge": { "gold": "avg" } } } })").empty());
	}
	const Cases merges{ { "sum", R"("sum")" }, { "max", R"("max")" }, { "an expression", R"x("=min(total, next)")x" } };
	for (const auto& [name, merge] : merges) {
		DYNAMIC_SECTION("an order and merge by " << name << " are accepted")
		{
			CHECK(w.Try(With(R"({ "punishments": { "skyrim:fine": { "order": 25, "merge": { "gold": @ } } } })", merge)).empty());
		}
	}
}

TEST_CASE("SCH-21: names (tags, params and partial) match ^[A-Za-z_][A-Za-z0-9_]*$", "[schema]")
{
	SpecWorld w;
	SECTION("the param name \"2x\" is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "2x": 1 } } } } } })").empty());
	}
	SECTION("\"a:b\" in a statute's match.tags is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "statutes": { "s:theft": { "match": { "tags": ["a:b"] } } } })").empty());
	}
}

TEST_CASE("SCH-22: keys of rules, statute punishments, forget and share entries, effects and conversions are a plain name or an ID", "[schema]")
{
	const Cases places{
		{ "a rule", R"({ "enforcement": { "s:rules": { "@": { "order": 20, "who": { "faction": "Skyrim.esm|0x267EA" }, "encounter": "guards:arrest" } } } })" },
		{ "a statute punishment", R"({ "statutes": { "s:theft": { "punishments": { "@": { "punishment": "skyrim:confiscation" } } } } })" },
		{ "a forget entry", R"({ "jurisdictions": { "s:whiterun": { "forget": { "@": { "afterDays": 1 } } } } })" },
		{ "a share entry", R"({ "jurisdictions": { "s:whiterun": { "share": { "@": { "with": ["s:rift"] } } } } })" },
		{ "an effect", R"({ "modifiers": { "s:m": { "label": "$M", "effects": { "@": { "remove": { "punishment": "skyrim:confiscation" } } } } } })" },
		{ "a conversion", R"({ "punishments": { "skyrim:jail": { "conversions": { "@": { "label": "$Pay", "to": "skyrim:fine", "params": { "gold": "=from.days * 100" } } } } } })" }
	};
	for (const auto& [place, patch] : places) {
		DYNAMIC_SECTION(place << ": a plain name and an ID are accepted")
		{
			SpecWorld w;
			CHECK(w.Try(With(patch, "extra_1")).empty());
			CHECK(w.Try(With(patch, "my.mod-x:extra_1")).empty());
		}
		DYNAMIC_SECTION(place << ": other keys are rejected")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(With(patch, "2x")).empty());
			CHECK_FALSE(w.Try(With(patch, "a:b:c")).empty());
			CHECK_FALSE(w.Try(With(patch, "a b")).empty());
		}
	}
}

TEST_CASE("SCH-23: ID lists have unique items", "[schema]")
{
	// IDs that resolve, so that only the repetition is wrong.
	SpecWorld w;
	SECTION("a crime listed twice in a match")
	{
		CHECK_FALSE(w.Try(R"({ "statutes": { "s:theft": { "match": { "crimes": ["skyrim:theft", "skyrim:theft"] } } } })").empty());
	}
	SECTION("a share's with naming a jurisdiction twice")
	{
		CHECK_FALSE(w.Try(R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift", "s:rift"] } } } } })").empty());
	}
}
