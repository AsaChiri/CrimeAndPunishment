// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace cnp;
using namespace cnp::test;

namespace
{
	const std::vector<std::string> kGuardsArrestResponses{ "guards:bribe", "guards:influence", "guards:never_mind", "guards:persuade", "guards:resist" };
}

TEST_CASE("definition files are read from Definitions/<mod>/*.json, and one mod's files are combined", "[definitions]")
{
	Installing w("Split");
	REQUIRE_FALSE(w.core.Stopped());
	CHECK(Has(w.core.ListDefinitions("/crimes"), "split:crime"));
	CHECK(Has(w.core.ListDefinitions("/encounters"), "split:meeting"));
}

TEST_CASE("each definition file is checked against the schema, with a report logged per file; one that fails stops CnP", "[definitions]")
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
		CHECK(StoppedWithErrors(w));
		CHECK(Describe(w.core.Errors()).find("not-json.json") != std::string::npos);
	}
	SECTION("a file with a top-level key other than crimes, encounters, punishments, presenters and $schema stops CnP, with its errors")
	{
		Installing w("TopLevelKey");
		CHECK(StoppedWithErrors(w));
		CHECK(Describe(w.core.Errors()).find("top-level-key.json") != std::string::npos);
	}
}

TEST_CASE("tags are unique names; fields and params map a name to int, float, bool, string or form", "[definitions]")
{
	SECTION("each type, in crime fields such as {\"shrine\":\"form\"} and in the params of punishments, encounters, responses and presenters, is accepted")
	{
		Installing w("Types");
		CHECK_FALSE(w.core.Stopped());
	}
	const Cases stopping{
		{ R"(a field {"x":"date"})", "FieldDate" },
		{ R"(a param { "type": "int", "default": 0 })", "ParamDefault" },
		{ "a tag given twice", "TagTwice" },
		{ "a tag \"a:b\", which isn't a name", "TagColon" }
	};
	for (const auto& [name, folder] : stopping) {
		DYNAMIC_SECTION(name << " stops CnP")
		{
			Installing w(folder);
			CHECK(StoppedWithErrors(w));
		}
	}
}

TEST_CASE("the required keys of encounters, responses, punishments and presenters; timeoutHours is greater than 0", "[definitions]")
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
			CHECK(StoppedWithErrors(w));
		}
	}
}

TEST_CASE("a param that nothing sets has its type's empty value", "[definitions]")
{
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

TEST_CASE("a handler is a quest, or for a punishment a built-in handler; one that doesn't exist stops CnP", "[definitions]")
{
	const Installed others{ .examples = false };
	SECTION("0x800~Labor.esp")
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
	SECTION("0x800~Missing.esp, which isn't there, stops CnP")
	{
		World w(LawFile::kNone, others);
		w.game.missingHandlers.insert("0x800~missing.esp");
		Install(w, "MissingHandler");
		CHECK(StoppedWithErrors(w));
	}
}

TEST_CASE("CnP's built-in definitions are skyrim:jail_escape and the engine's fine, confiscation and jail", "[definitions]")
{
	SECTION("the built-in definitions")
	{
		World w(LawFile::kNone, Installed{ .vanillaReports = false, .vanillaScenes = false, .examples = false });
		CHECK(w.core.ListDefinitions("/crimes") == std::vector<std::string>{ "skyrim:jail_escape" });
		CHECK(Sorted(w.core.ListDefinitions("/punishments")) == std::vector<std::string>{ "skyrim:confiscation", "skyrim:fine", "skyrim:jail" });
		CHECK(w.core.ListDefinitions("/encounters").empty());
		CHECK(w.core.ListDefinitions("/presenters").empty());
	}
	SECTION("without Vanilla Reports' definitions, skyrim:theft can't be reported, and skyrim:jail_escape can")
	{
		World w(LawFile::kNone, Installed{ .vanillaReports = false });
		w.Law(R"({ "codes": { "t:none": { "statutes": {} } },
		           "jurisdictions": { "t:whiterun": { "faction": "CrimeFactionWhiterun", "code": "t:none", "presenter": "guards:conversation" } } })");
		CHECK(w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300)) == 0);
		CHECK(w.ReportCrime("skyrim:jail_escape", kWhiterun) != 0);
	}
}

TEST_CASE("the built-in definitions load without errors, and so do Vanilla Reports', Vanilla Scenes' and the example definitions with them", "[definitions]")
{
	SECTION("the built-in definitions alone")
	{
		World w(LawFile::kNone, Installed{ .vanillaReports = false, .vanillaScenes = false, .examples = false });
		CHECK_FALSE(w.core.Stopped());
		CHECK(w.core.Errors().empty());
	}
	SECTION("with Vanilla Reports', Vanilla Scenes' and the example definitions")
	{
		World w(LawFile::kNone);
		CHECK_FALSE(w.core.Stopped());
		CHECK(w.core.Errors().empty());
	}
}

TEST_CASE("ListDefinitions(path) lists the names in that part of the installed definitions, built-ins included", "[definitions]")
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
		CHECK(Sorted(w.core.ListDefinitions("/encounters/guards:arrest/responses")) == kGuardsArrestResponses);
	}
}

TEST_CASE("GetDefinition(path) returns that part of the definitions as JSON", "[definitions]")
{
	World w(LawFile::kNone);
	const auto responses = Parsed(w.core.GetDefinition("/encounters/guards:arrest/responses"));
	REQUIRE(responses.is_object());
	std::vector<std::string> names;
	for (const auto& item : responses.items()) {
		names.push_back(item.key());
	}
	CHECK(Sorted(names) == kGuardsArrestResponses);
	CHECK(responses.at("guards:bribe").at("label") == "$Guards_Bribe");
}

TEST_CASE("an encounter's or presenter's alias that its quest doesn't have stops CnP, naming the alias", "[definitions]")
{
	World w(LawFile::kNone);
	REQUIRE_FALSE(w.core.Stopped());
	w.game.missingAliases.insert("ambusher");
	Problems problems;
	w.core.Load(Json::object(), problems);
	REQUIRE(w.core.Stopped());
	const auto& errors = w.core.Errors();
	CHECK(std::ranges::any_of(errors, [](const auto& a_error) { return a_error.where.ends_with("/encounters/ambush:roadside") && a_error.what.contains("with the alias 'Ambusher' isn't there"); }));
}

TEST_CASE("a definition given a second time, by any mod, stops CnP", "[definitions]")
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
			CHECK(StoppedWithErrors(w));
		}
	}
}

TEST_CASE("player-visible text isn't empty: a response with an empty label stops CnP", "[definitions]")
{
	Installing w("ResponseEmptyLabel");
	CHECK(StoppedWithErrors(w));
}
