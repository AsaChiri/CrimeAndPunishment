// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace cnp;
using namespace cnp::test;

TEST_CASE("law files and definition files may contain comments, and parse to the same content as without them", "[format]")
{
	SECTION("a law file")
	{
		World commented(LawFile::kNone);
		World plain(LawFile::kNone);
		CHECK(commented.core.ImportLawFile(LawPath("CommentedLaw.json"), false).empty());
		REQUIRE(plain.core.ImportLawFile(LawPath("PlainLaw.json"), false).empty());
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

TEST_CASE("an ID is namespace:name wherever one is required", "[format]")
{
	const Installed noReporter{ .vanillaReports = false };
	const auto matching = [](std::string_view a_id) {
		return ReplaceAtSigns(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "match": { "crimes": ["@"] } } } } } })", a_id);
	};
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
			CHECK(StoppedWithErrors(w));
		}
	}
}

TEST_CASE("IDs in the law match whatever their case, among themselves and with what is installed and reported", "[format]")
{
	World w(LawFile::kRealism);
	SECTION("match.crimes [\"Skyrim:Theft\"] charges an incident reported as skyrim:theft")
	{
		w.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:theft": { "match": { "crimes": ["Skyrim:Theft"] } } } } } })", true);
		w.Necklace();
		CHECK(w.Charged(kWhiterun, "realism:theft") == 1);
	}
	SECTION("match.statutes [\"REALISM:THEFT\"] names realism:theft")
	{
		CHECK(w.core.SetLaw("/jurisdictions/skyrim:whiterun/enforcement/arrest/match", R"({ "statutes": ["REALISM:THEFT"] })").empty());
		w.game.AddGuard(kGuard, kWhiterun);
		w.Necklace();
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}
	SECTION("\"encounter\": \"Guards:Arrest\" names guards:arrest")
	{
		CHECK(w.core.SetLaw("/jurisdictions/skyrim:whiterun/enforcement/arrest/encounter", R"("Guards:Arrest")").empty());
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

TEST_CASE("paths and merges find keys whatever their case, and a key keeps its first spelling", "[format]")
{
	World w(LawFile::kRealism);
	const std::vector<std::string> statutes{ "realism:assault", "realism:heresy", "realism:murder", "realism:theft" };
	SECTION("GetLaw(\"/jurisdictions/SKYRIM:WHITERUN\") finds skyrim:whiterun")
	{
		CHECK_FALSE(w.core.GetLaw("/jurisdictions/SKYRIM:WHITERUN").empty());
		CHECK(w.core.GetLaw("/jurisdictions/SKYRIM:WHITERUN") == w.core.GetLaw("/jurisdictions/skyrim:whiterun"));
	}
	SECTION("a path takes an array's element by its index, as JSON Pointers do")
	{
		CHECK(w.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/realism:theft/match/crimes/0") == R"("skyrim:theft")");
		CHECK(w.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/realism:theft/match/crimes/1").empty());
		CHECK(w.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/realism:theft/match/crimes/first").empty());
	}
	SECTION("SetLaw(\"/jurisdictions/skyrim:whiterun/statutes/Realism:Theft\", …) replaces realism:theft, which ListLaw still shows as realism:theft")
	{
		auto statute = Parsed(w.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/realism:theft"));
		statute["title"] = "$Changed";
		CHECK(w.core.SetLaw("/jurisdictions/skyrim:whiterun/statutes/Realism:Theft", statute.dump()).empty());
		CHECK(w.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/realism:theft/title") == R"("$Changed")");
		CHECK(Sorted(w.core.ListLaw("/jurisdictions/skyrim:whiterun/statutes")) == statutes);
	}
	SECTION("a merge-patch key Realism:Theft changes realism:theft, which ListLaw still shows as realism:theft")
	{
		CHECK(w.core.PatchLaw("", R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "Realism:Theft": { "title": "$Changed" } } } } })").empty());
		CHECK(w.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/realism:theft/title") == R"("$Changed")");
		CHECK(Sorted(w.core.ListLaw("/jurisdictions/skyrim:whiterun/statutes")) == statutes);
	}
}

TEST_CASE("every ID and name ignores case, in the API, the law, reports and expressions", "[format]")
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
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": "=incident.UNITVALUE" } } } } } } } })");
		w.Steal(kWhiterun, 300);
		CHECK(w.ChargeValue(kWhiterun, "skyrim:theft", "skyrim:fine", "gold") == 300);
	}
	SECTION("a param: \"GOLD\" in a statute")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": null,
		                   "fee": { "punishment": "skyrim:fine", "params": { "GOLD": 70 } } } } } } } })");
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

TEST_CASE("two keys that differ only in case are an error", "[format]")
{
	constexpr std::string_view kTwice = R"({ "modifiers": { "m:a": { "label": "$A" }, "M:A": { "label": "$A" } } })";
	SECTION("in a law")
	{
		SpecWorld w;
		CHECK_FALSE(w.core.SetLaw("", kTwice).empty());
	}
	SECTION("in a patch")
	{
		SpecWorld w;
		CHECK_FALSE(w.core.PatchLaw("", kTwice).empty());
	}
	SECTION("in a file being merged")
	{
		SpecWorld w;
		CHECK_FALSE(w.core.ImportLawFile(LawPath("CaseTwiceLaw.json"), true).empty());
	}
	SECTION("in a definition file")
	{
		Installing w("CaseTwice");
		CHECK(StoppedWithErrors(w));
	}
}

TEST_CASE("a string starting with = is an expression, and every other value is a literal", "[format]")
{
	SpecWorld w;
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

TEST_CASE("when, a forget entry's while and a punishment's requires take only an expression", "[format]")
{
	SECTION("\"when\": \"=false\" never holds")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": "=false" } } } } })");
		w.Steal(kWhiterun, 30);
		CHECK(w.Charged(kWhiterun) == 0);
	}
	const Cases refused{
		{ "\"when\": true", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": true } } } } })" },
		{ "\"when\": false", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": false } } } } })" },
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
		CHECK(StoppedWithErrors(w));
	}
}

TEST_CASE("conditions can be given wherever when can; every condition, and when, must hold", "[format]")
{
	const Cases places{
		{ "a statute", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "conditions": ["Self IsSneaking NONE == 1"] } } } } })" },
		{ "a statute punishment",
			R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "goods": { "conditions": ["Self IsSneaking NONE == 1"] } } } } } } })" },
		{ "a share", R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift"], "conditions": ["Self IsSneaking NONE == 1"] } } } } })" },
		{ "a rule", R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "conditions": ["Self IsSneaking NONE == 1"] } } } } })" },
		{ "a law response", R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "conditions": ["Self IsSneaking NONE == 1"] } } } } })" },
		{ "a modifier", R"({ "modifiers": { "s:m": { "label": "$M", "conditions": ["Self IsSneaking NONE == 1"] } } })" },
		{ "a conversion", R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "conditions": ["Self IsSneaking NONE == 1"] } } } } })" }
	};
	for (const auto& [place, patch] : places) {
		DYNAMIC_SECTION("conditions are accepted in " << place)
		{
			SpecWorld w;
			CHECK(w.Try(patch).empty());
		}
	}
	SECTION("[\"Self IsGuard NONE == 1\", \"Self GetDetected PlayerRef == 1\"] fails when either fails")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": {
		                   "who": { "conditions": ["Self IsGuard NONE == 1", "Self GetDetected PlayerRef == 1"] } } } } } })");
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
		SECTION("Self IsGuard NONE == 1 fails")
		{
			w.game.npcs.push_back(Npc{ .id = kGuard, .crimeFaction = kWhiterun, .factions = { kWhiterun } });
			CHECK(enforcer() == 0);
		}
		SECTION("Self GetDetected PlayerRef == 1 fails")
		{
			w.game.AddGuard(kGuard, kWhiterun);
			w.game.failing.insert({ "Self GetDetected PlayerRef == 1", kGuard });
			CHECK(enforcer() == 0);
		}
	}
	SECTION("with when and conditions, both must hold")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": {
		                   "s:theft": { "when": "=incident.unitValue > 100", "conditions": ["Self IsSneaking NONE == 1"] } } } } })");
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
			w.game.failing.insert({ "Self IsSneaking NONE == 1", 0 });
			w.Steal(kWhiterun, 300);
			CHECK(w.Charged(kWhiterun) == 0);
		}
	}
	SECTION("a statute whose conditions fail charges nothing")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "conditions": ["Self IsSneaking NONE == 1"] } } } } })");
		w.game.failing.insert({ "Self IsSneaking NONE == 1", 0 });
		w.Steal(kWhiterun, 30);
		CHECK(w.Charged(kWhiterun) == 0);
	}
	SECTION("a share whose conditions fail shares nothing")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift"], "conditions": ["Self IsSneaking NONE == 1"] } } } } })");
		w.game.failing.insert({ "Self IsSneaking NONE == 1", 0 });
		const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);
		w.Advance(1);
		CHECK_FALSE(w.Knows(kRift, assault));
	}
	SECTION("a rule whose conditions fail doesn't apply")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "conditions": ["Self IsSneaking NONE == 1"] } } } } })");
		w.game.failing.insert({ "Self IsSneaking NONE == 1", 0 });
		w.Steal(kWhiterun, 30);
		w.core.Update();
		CHECK_FALSE(w.Applies("arrest"));
	}
}

TEST_CASE("a form is written 0x123~Plugin.esp or as an editor ID, and the core gets it as a number", "[format]")
{
	SpecWorld w;
	const auto riftGuardComes = [&](std::string_view a_form) {
		REQUIRE(w.core.PatchLaw("", ReplaceAtSigns(R"({ "jurisdictions": { "s:rift": { "faction": "@",
		                                      "enforcement": { "arrest": { "who": { "faction": "@" } } } } } })",
										a_form))
					.empty());
		w.game.AddGuard(kGuard, kRift);
		w.Steal(kRift, 30);
		w.core.Update();
		return w.Enforcer() == kGuard;
	};
	SECTION("0x123~Plugin.esp")
	{
		CHECK(riftGuardComes("0x2816B~Skyrim.esm"));
	}
	SECTION("an editor ID")
	{
		CHECK(riftGuardComes("CrimeFactionRift"));
	}
}
