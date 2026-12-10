// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::string ModifierWithEffect(std::string_view a_effect)
	{
		return ReplaceAtSigns(R"({ "modifiers": { "s:m": { "label": "$M", "effects": { "e": @ } } } })", a_effect);
	}
}

TEST_CASE("an entry without a required key is rejected", "[schema]")
{
	const Cases missing{
		{ "a jurisdiction without faction", R"({ "jurisdictions": { "s:whiterun": { "faction": null } } })" },
		{ "a jurisdiction without presenter", R"({ "jurisdictions": { "s:whiterun": { "presenter": null } } })" },
		{ "a forget entry without afterDays", R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "match": { "crimes": ["skyrim:theft"] } } } } } })" },
		{ "a share entry without with", R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "afterDays": 1 } } } } })" },
		{ "a rule without order", R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "order": null } } } } })" },
		{ "a rule without who", R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "who": null } } } } })" },
		{ "a rule without encounter", R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "encounter": null } } } } })" },
		{ "a statute punishment entry without punishment",
			R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": { "punishment": null } } } } } } })" },
		{ "a modifier without label", R"({ "modifiers": { "s:m": { "effects": { "keep": { "remove": { "punishment": "skyrim:confiscation" } } } } } })" },
		{ "a conversion without to", R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "to": null } } } } })" },
		{ "a conversion without label", R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "label": null } } } } })" },
		{ "scale without punishment", ModifierWithEffect(R"({ "scale": { "param": "gold", "by": 0.5 } })") },
		{ "scale without param", ModifierWithEffect(R"({ "scale": { "punishment": "skyrim:fine", "by": 0.5 } })") },
		{ "scale without by", ModifierWithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold" } })") },
		{ "add without punishment", ModifierWithEffect(R"({ "add": { "params": { "gold": 10 } } })") },
		{ "remove without punishment", ModifierWithEffect(R"({ "remove": {} })") }
	};
	for (const auto& [name, patch] : missing) {
		DYNAMIC_SECTION(name << " is rejected")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(patch).empty());
		}
	}
}

TEST_CASE("unknown keys are rejected everywhere", "[schema]")
{
	const Cases unknown{
		{ "a top-level \"rules\"", R"({ "rules": {} })" },
		{ "a jurisdiction with \"title\"", R"({ "jurisdictions": { "s:whiterun": { "title": "$Whiterun" } } })" },
		{ "a law encounter entry with a key other than responses", R"({ "encounters": { "guards:arrest": { "title": "$Arrest" } } })" },
		{ "a law response with \"label\"", R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "label": "$Bribe" } } } } })" },
		{ "a statute with let", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "let": { "x": "=1" } } } } } })" },
		{ "a statute with match.statutes", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "match": { "statutes": ["s:assault"] } } } } } })" },
		{ "a modifier's match with punishments", R"({ "modifiers": { "s:m": { "label": "$M", "match": { "punishments": ["skyrim:fine"] } } } })" },
		{ "a rule's match with another key", R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "match": { "jurisdictions": ["s:rift"] } } } } } })" }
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
		CHECK(w.Try(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "match": {
		              "crimes": ["skyrim:theft"], "tags": ["property"], "statutes": ["s:theft"], "punishments": ["skyrim:fine"], "due": ["skyrim:fine"] } } } } } })")
				  .empty());
	}
}

TEST_CASE("names (tags, params and partial) match ^[A-Za-z_][A-Za-z0-9_]*$", "[schema]")
{
	SpecWorld w;
	SECTION("the param name \"2x\" is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": { "params": { "2x": 1 } } } } } } } })").empty());
	}
	SECTION("\"a:b\" in a statute's match.tags is rejected")
	{
		CHECK_FALSE(w.Try(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "match": { "tags": ["a:b"] } } } } } })").empty());
	}
}

TEST_CASE("keys of rules, statute punishments, forget and share entries, effects and conversions are a plain name or an ID", "[schema]")
{
	const Cases places{
		{ "a rule",
			R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "@": { "order": 20, "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } } })" },
		{ "a statute punishment", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "@": { "punishment": "skyrim:confiscation" } } } } } } })" },
		{ "a forget entry", R"({ "jurisdictions": { "s:whiterun": { "forget": { "@": { "afterDays": 1 } } } } })" },
		{ "a share entry", R"({ "jurisdictions": { "s:whiterun": { "share": { "@": { "with": ["s:rift"] } } } } })" },
		{ "an effect", R"({ "modifiers": { "s:m": { "label": "$M", "effects": { "@": { "remove": { "punishment": "skyrim:confiscation" } } } } } })" },
		{ "a conversion", R"({ "punishments": { "skyrim:jail": { "conversions": { "@": { "label": "$Pay", "to": "skyrim:fine", "params": { "gold": "=from.days * 100" } } } } } })" }
	};
	for (const auto& [place, patch] : places) {
		DYNAMIC_SECTION(place << ": a plain name and an ID are accepted")
		{
			SpecWorld w;
			CHECK(w.Try(ReplaceAtSigns(patch, "extra_1")).empty());
			CHECK(w.Try(ReplaceAtSigns(patch, "my.mod-x:extra_1")).empty());
		}
		DYNAMIC_SECTION(place << ": other keys are rejected")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(ReplaceAtSigns(patch, "2x")).empty());
			CHECK_FALSE(w.Try(ReplaceAtSigns(patch, "a:b:c")).empty());
			CHECK_FALSE(w.Try(ReplaceAtSigns(patch, "a b")).empty());
		}
	}
}

TEST_CASE("ID lists have unique items", "[schema]")
{
	// IDs that resolve, so that only the repetition is wrong.
	SpecWorld w;
	SECTION("a crime listed twice in a match")
	{
		CHECK_FALSE(w.Try(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "match": { "crimes": ["skyrim:theft", "skyrim:theft"] } } } } } })").empty());
	}
	SECTION("a share's with naming a jurisdiction twice")
	{
		CHECK_FALSE(w.Try(R"({ "jurisdictions": { "s:whiterun": { "share": { "s": { "with": ["s:rift", "s:rift"] } } } } })").empty());
	}
}

TEST_CASE("a statute punishment entry's param values are a number, a bool or a string", "[schema]")
{
	SpecWorld w;
	const auto theftFine = [](std::string_view a_params) {
		return ReplaceAtSigns(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": { "params": @ } } } } } } })", a_params);
	};
	SECTION("a number")
	{
		CHECK(w.Try(theftFine(R"({ "gold": 60 })")).empty());
	}
	SECTION("a bool")
	{
		CHECK(w.Try(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:assault": { "punishments": { "jail": { "params": { "keepBelongings": true } } } } } } } })").empty());
	}
	SECTION("a string")
	{
		CHECK(w.Try(theftFine(R"({ "gold": "=incident.unitValue * 2" })")).empty());
	}
	SECTION("an object is rejected")
	{
		CHECK_FALSE(w.Try(theftFine(R"({ "gold": { "value": 60 } })")).empty());
	}
	SECTION("a list is rejected")
	{
		CHECK_FALSE(w.Try(theftFine(R"({ "gold": [60] })")).empty());
	}
}

TEST_CASE("a jurisdiction's statutes map a statute ID to an object", "[schema]")
{
	// Set as a whole, so that null is a value and not a removal.
	SpecWorld w;
	SECTION("null is refused")
	{
		CHECK_FALSE(w.core.SetLaw("/jurisdictions/s:whiterun/statutes", R"({ "s:theft": null, "s:assault": {} })").empty());
	}
	SECTION("false is refused")
	{
		CHECK_FALSE(w.core.SetLaw("/jurisdictions/s:whiterun/statutes", R"({ "s:theft": false, "s:assault": {} })").empty());
	}
}

TEST_CASE("day counts are 0 or more", "[schema]")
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

TEST_CASE("who is an object with at least one of faction, keyword and conditions", "[schema]")
{
	SpecWorld w;
	const Cases refused{ { "{}", "{}" }, { "\"guards\"", R"("guards")" }, { "{ \"guards\": true }", R"({ "guards": true })" } };
	for (const auto& [name, who] : refused) {
		DYNAMIC_SECTION("\"who\": " << name << " is refused")
		{
			CHECK_FALSE(w.core.SetLaw("/jurisdictions/s:whiterun/enforcement/arrest/who", who).empty());
		}
	}
}

TEST_CASE("a rule's match fields are lists", "[schema]")
{
	SpecWorld w;
	CHECK_FALSE(w.Try(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "match": { "due": true } } } } } })").empty());
}

TEST_CASE("an effect has exactly one of scale, add or remove; scale's by is a number or an expression, and add takes optional params", "[schema]")
{
	SpecWorld w;
	SECTION("an effect with both scale and add is rejected")
	{
		CHECK_FALSE(w.Try(ModifierWithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 }, "add": { "punishment": "skyrim:fine" } })")).empty());
	}
	SECTION("scale by a number")
	{
		CHECK(w.Try(ModifierWithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } })")).empty());
	}
	SECTION("scale by an expression")
	{
		CHECK(w.Try(ModifierWithEffect(R"({ "scale": { "punishment": "skyrim:fine", "param": "gold", "by": "=0.25 + 0.25" } })")).empty());
	}
	SECTION("add without params")
	{
		CHECK(w.Try(ModifierWithEffect(R"({ "add": { "punishment": "skyrim:confiscation" } })")).empty());
	}
	SECTION("add with params")
	{
		CHECK(w.Try(ModifierWithEffect(R"({ "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } })")).empty());
	}
}

TEST_CASE("a law punishment entry has order, merge (sum, max or an expression) and conversions", "[schema]")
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
			CHECK(w.Try(ReplaceAtSigns(R"({ "punishments": { "skyrim:fine": { "order": 25, "merge": { "gold": @ } } } })", merge)).empty());
		}
	}
}

TEST_CASE("player-visible text isn't empty: a modifier's or conversion's label, a statute's title", "[schema]")
{
	const Cases empty{
		{ "a modifier's label", R"({ "modifiers": { "s:m": { "label": "", "effects": { "keep": { "remove": { "punishment": "skyrim:confiscation" } } } } } })" },
		{ "a conversion's label", R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "label": "" } } } } })" },
		{ "a statute's title", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "title": "" } } } } })" }
	};
	for (const auto& [name, patch] : empty) {
		DYNAMIC_SECTION(name << " that is empty is rejected")
		{
			SpecWorld w;
			CHECK_FALSE(w.Try(patch).empty());
		}
	}
}
