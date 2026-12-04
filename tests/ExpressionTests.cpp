// SPDX-License-Identifier: GPL-3.0-or-later
// Expressions: what each place of the law can read, the names and functions they read, and functions that C++ mods register.
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kVictim = 0x500;
	constexpr FormID kGuard = 0xA1;
	constexpr FormID kBuilding = 0x0001A2B3;  // a house an arson:fire burns
	constexpr FormID kKeyword = 0x09000801;   // Enforcers.esp|0x801
	constexpr FormID kLockpick = 0xA;         // Skyrim.esm|0xA

	// Places of the law, as merge patches into SpecWorld's law: the expression goes in place of the @.
	constexpr std::string_view kStatuteWhen = R"({ "statutes": { "s:theft": { "when": "@" } } })";
	constexpr std::string_view kStatuteParam = R"({ "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": "@" } } } } } })";
	constexpr std::string_view kForget = R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 1, "while": "@" } } } } })";
	constexpr std::string_view kShare = R"({ "jurisdictions": { "s:whiterun": { "share": { "f": { "with": ["s:rift"], "when": "@" } } } } })";
	constexpr std::string_view kRuleWhen = R"({ "enforcement": { "s:rules": { "arrest": { "when": "@" } } } })";
	constexpr std::string_view kRuleParam = R"({ "enforcement": { "s:rules": { "ambush": { "order": 20, "who": { "faction": "Hunters.esp|0x805" },
		"encounter": "ambush:roadside", "params": { "gang": "@" } } } } })";
	constexpr std::string_view kResponseWhen = R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "when": "@" } } } } })";
	constexpr std::string_view kResponseParam = R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": { "price": "@" } } } } } })";
	constexpr std::string_view kPresenterParam = R"({ "jurisdictions": { "s:whiterun": { "presenterParams": { "moveAfterPaying": "@" } } } })";
	constexpr std::string_view kModifierWhen = R"({ "modifiers": { "m:x": { "label": "$X", "when": "@", "effects": {} } } })";
	constexpr std::string_view kMatchedWhen = R"({ "modifiers": { "m:x": { "label": "$X", "match": { "crimes": ["skyrim:theft"] }, "when": "@", "effects": {} } } })";
	constexpr std::string_view kModifierEffect = R"({ "modifiers": { "m:x": { "label": "$X",
		"effects": { "e": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": "@" } } } } } })";
	constexpr std::string_view kMatchedEffect = R"({ "modifiers": { "m:x": { "label": "$X", "match": { "crimes": ["skyrim:theft"] },
		"effects": { "e": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": "@" } } } } } })";
	constexpr std::string_view kConversionWhen = R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "when": "@" } } } } })";
	constexpr std::string_view kConversionParam = R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "params": { "days": "@" } } } } } })";
	constexpr std::string_view kMerge = R"({ "punishments": { "skyrim:jail": { "merge": { "days": "@" } } } })";

	// The patch with the expression in place of its @.
	std::string With(std::string_view a_patch, std::string_view a_expression)
	{
		std::string text(a_patch);
		text.replace(text.find('@'), 1, a_expression);
		return text;
	}

	// Whether a punishment definition loads with this requirement.
	bool RequirementLoads(std::string_view a_expression)
	{
		Definitions definitions;
		Problems problems;
		const auto text = With(R"({ "punishments": { "test:fee": { "title": "$Fee", "handler": "Fee.esp|0x800", "params": { "gold": "int" }, "requires": "@" } } })",
			a_expression);
		return definitions.LoadText(text, "test.json", problems) && problems.empty();
	}

	// exptest.ten, which gives 10, registered once for the whole run.
	void RegisterTen()
	{
		[[maybe_unused]] static const bool registered = RegisterExprFunction("exptest.ten", [](const std::vector<double>&, const ExprContext&) { return 10.0; });
	}

	// arson.damage, registered once for the whole run: 500 for the building, 0 for anything else. True if that registration was accepted.
	bool RegisterArsonDamage()
	{
		static const bool accepted = RegisterExprFunction("arson.damage", [](const std::vector<double>& a_args, const ExprContext&) {
			return a_args.size() == 1 && a_args[0] == static_cast<double>(kBuilding) ? 500.0 : 0.0;
		});
		return accepted;
	}

	// The value `x` of the first charge of the crime in the jurisdiction, from its test:mixed punishment: what an expression gave in a statute.
	double Mixed(const World& a_world, FormID a_jurisdiction = kWhiterun, std::string_view a_crime = "test:vandalism")
	{
		for (const auto& charge : a_world.core.Charges(a_jurisdiction)) {
			if (charge.crime == a_crime) {
				for (const auto& item : charge.items) {
					if (item.punishment == "test:mixed") {
						return item.params.Number("x");
					}
				}
			}
		}
		return -1.0;
	}

	// What an expression gives in a statute's param (MixedStatute), for a test:vandalism reported in Whiterun with these fields.
	double InStatute(std::string_view a_expression, Params a_fields = {})
	{
		SpecWorld world(MixedStatute(a_expression));
		world.ReportCrime("test:vandalism", kWhiterun, std::move(a_fields));
		return Mixed(world);
	}

	// The `x` of each test:vandalism charge in Whiterun.
	std::vector<double> Rolls(const World& a_world)
	{
		std::vector<double> values;
		for (const auto& charge : a_world.core.Charges(kWhiterun)) {
			values.push_back(charge.items.front().params.Number("x"));
		}
		return values;
	}

	// What `<actor>.<question>` gives: for the offender and the victim in a statute's param, for the enforcer in guards:bribe's price while
	// an encounter runs. a_setup gives the actor what the question looks for, before the law is read.
	double Ask(std::string_view a_actor, std::string_view a_question, const std::function<void(FakeGame&, FormID)>& a_setup = {})
	{
		const auto expression = std::format("={}.{}", a_actor, a_question);
		SpecWorld world;
		world.game.forms["enforcers.esp|0x801"] = kKeyword;
		world.game.forms["skyrim.esm|0xa"] = kLockpick;
		if (a_actor == "enforcer") {
			world.game.AddGuard(kGuard, kWhiterun);
			if (a_setup) {
				a_setup(world.game, kGuard);
			}
			world.Law(With(kResponseParam, expression), true);
			world.Steal(kWhiterun, 10);
			REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
			return world.core.GetParamFloat("guards:bribe", "price");
		}
		if (a_setup) {
			a_setup(world.game, a_actor == "victim" ? kVictim : kPlayer);
		}
		world.Law(MixedStatute(expression), true);
		world.ReportCrime("test:vandalism", kWhiterun, {}, kVictim);
		return Mixed(world);
	}

	constexpr std::string_view kActors[] = { "offender", "victim", "enforcer" };

	// The subject and target of the last check of a Creation Kit condition; 0, 0 if it was never checked.
	std::pair<FormID, FormID> LastCheck(const FakeGame& a_game, std::string_view a_condition)
	{
		for (auto it = a_game.checked.rbegin(); it != a_game.checked.rend(); ++it) {
			const auto& [texts, subject, target] = *it;
			if (std::ranges::find(texts, a_condition) != texts.end()) {
				return { subject, target };
			}
		}
		return { 0, 0 };
	}

	bool Has(const std::vector<Id>& a_ids, std::string_view a_id)
	{
		return std::ranges::find(a_ids, a_id) != a_ids.end();
	}
}

TEST_CASE("EXP-01: an expression that doesn't compile is refused, and so are loops, assignment and local variables", "[expressions]")
{
	SpecWorld world;
	SECTION("a syntax error")
	{
		CHECK_FALSE(world.Try(With(kStatuteWhen, "=1 +")).empty());
	}
	SECTION("a for loop")
	{
		CHECK_FALSE(world.Try(With(kStatuteWhen, "=for (var i := 0; i < 2; i += 1) { 1 }")).empty());
	}
	SECTION("a while loop")
	{
		CHECK_FALSE(world.Try(With(kStatuteWhen, "=while (true) { 1 }")).empty());
	}
	SECTION("an assignment")
	{
		CHECK_FALSE(world.Try(With(kStatuteWhen, "=x := 1")).empty());
	}
	SECTION("a local variable")
	{
		CHECK_FALSE(world.Try(With(kStatuteWhen, "=var x := 1; x")).empty());
	}
}

TEST_CASE("EXP-02: if(condition, a, b) is available", "[expressions]")
{
	CHECK(InStatute("=if(1 > 0, 5, 7)") == 5);
}

TEST_CASE("EXP-04: statutes, forget and share read incident, offender, victim, jurisdiction and record; other variables and charges are refused", "[expressions]")
{
	SpecWorld world;
	constexpr std::string_view kReadable = "=incident.days + offender.level + victim.level + jurisdiction.is('s:whiterun') + record.charges('s:theft') >= 0";
	constexpr std::string_view kRefused[] = { "=charge.days >= 0", "=enforcer.level >= 0", "=sentence.has('skyrim:fine')", "=params.gold >= 0",
		"=from.gold >= 0", "=total >= 0", "=next >= 0", "=charges('') >= 0" };
	const auto check = [&](std::string_view a_place) {
		CHECK(world.Try(With(a_place, kReadable)).empty());
		for (const auto expression : kRefused) {
			INFO(expression);
			CHECK_FALSE(world.Try(With(a_place, expression)).empty());
		}
	};
	SECTION("statutes")
	{
		check(kStatuteWhen);
	}
	SECTION("forget")
	{
		check(kForget);
	}
	SECTION("share")
	{
		check(kShare);
	}
}

TEST_CASE("EXP-05: enforcement rules read charge, jurisdiction, record, the log and the charges; incident and sentence are refused", "[expressions]")
{
	SECTION("charge, jurisdiction, record, days_since and charges")
	{
		SpecWorld world;
		CHECK(world.Try(With(kRuleWhen, "=charge.days + jurisdiction.is('s:whiterun') + record.charges('s:theft') + days_since('guards:arrest') + charges('') >= 0")).empty());
	}
	SECTION("the Vanilla law's rules, which read them, are taken")
	{
		CHECK_NOTHROW(World(LawFile::kVanilla));
	}
	SECTION("incident is refused")
	{
		SpecWorld world;
		CHECK_FALSE(world.Try(With(kRuleWhen, "=incident.days >= 0")).empty());
	}
	SECTION("sentence is refused")
	{
		SpecWorld world;
		CHECK_FALSE(world.Try(With(kRuleWhen, "=sentence.has('skyrim:fine')")).empty());
	}
}

TEST_CASE("EXP-07: modifiers read offender, jurisdiction, record, the charges, and charge in the effects of one with match; incident, sentence and charge in when are refused", "[expressions]")
{
	SpecWorld world;
	SECTION("offender, jurisdiction, record and the charges")
	{
		CHECK(world.Try(With(kModifierWhen, "=offender.level + jurisdiction.is('s:whiterun') + record.charges('s:theft') + charges('') >= 0")).empty());
	}
	SECTION("charge, in the effects of a modifier with match")
	{
		CHECK(world.Try(With(kMatchedEffect, "=if(charge.days < 1, 0.5, 1)")).empty());
	}
	SECTION("incident is refused")
	{
		CHECK_FALSE(world.Try(With(kModifierWhen, "=incident.days >= 0")).empty());
		CHECK_FALSE(world.Try(With(kModifierEffect, "=if(incident.days < 1, 0.5, 1)")).empty());
	}
	SECTION("sentence is refused")
	{
		CHECK_FALSE(world.Try(With(kModifierWhen, "=sentence.has('skyrim:fine')")).empty());
		CHECK_FALSE(world.Try(With(kModifierEffect, "=if(sentence.value('skyrim:fine', 'gold') > 100, 0.5, 1)")).empty());
	}
	SECTION("charge in when is refused, with match or without")
	{
		CHECK_FALSE(world.Try(With(kModifierWhen, "=charge.days >= 0")).empty());
		CHECK_FALSE(world.Try(With(kMatchedWhen, "=charge.days >= 0")).empty());
	}
}

TEST_CASE("EXP-08: requirements and conversions read offender, jurisdiction, sentence, record, params and the charges; conversions also from", "[expressions]")
{
	constexpr std::string_view kReadable =
		"=offender.gold + jurisdiction.is('s:whiterun') + sentence.value('skyrim:fine', 'gold') + record.charges('s:theft') + params.gold + charges('') >= 0";
	SECTION("a requirement")
	{
		CHECK(RequirementLoads(kReadable));
	}
	SECTION("a conversion, and from in its params")
	{
		SpecWorld world;
		CHECK(world.Try(With(kConversionWhen, kReadable)).empty());
		CHECK(world.Try(With(kConversionParam, "=from.gold / 100")).empty());
	}
	SECTION("the charges in buy_off's when")
	{
		SpecWorld world;
		CHECK(world.Try(R"x({ "punishments": { "skyrim:jail": { "conversions": { "buy_off": { "when": "=charges('skyrim:murder') == 0" } } } } })x").empty());
	}
	SECTION("a requirement that reads from is refused")
	{
		CHECK_FALSE(RequirementLoads("=from.gold > 0"));
	}
}

TEST_CASE("EXP-10: global and functions can be read everywhere", "[expressions]")
{
	RegisterTen();
	constexpr std::string_view kNumber = "=global('Favor.esp|0x801') + floor(today()) + exptest.ten()";
	constexpr std::string_view kCondition = "=global('Favor.esp|0x801') + floor(today()) + exptest.ten() > 0";
	SpecWorld world;
	SECTION("statutes")
	{
		CHECK(world.Try(With(kStatuteWhen, kCondition)).empty());
		CHECK(world.Try(With(kStatuteParam, kNumber)).empty());
	}
	SECTION("forget and share")
	{
		CHECK(world.Try(With(kForget, kCondition)).empty());
		CHECK(world.Try(With(kShare, kCondition)).empty());
	}
	SECTION("enforcement rules and their params")
	{
		CHECK(world.Try(With(kRuleWhen, kCondition)).empty());
		CHECK(world.Try(With(kRuleParam, kNumber)).empty());
	}
	SECTION("responses, their params, and presenters' params")
	{
		CHECK(world.Try(With(kResponseWhen, kCondition)).empty());
		CHECK(world.Try(With(kResponseParam, kNumber)).empty());
		CHECK(world.Try(With(kPresenterParam, kCondition)).empty());
	}
	SECTION("modifiers")
	{
		CHECK(world.Try(With(kModifierWhen, kCondition)).empty());
		CHECK(world.Try(With(kModifierEffect, kNumber)).empty());
	}
	SECTION("conversions")
	{
		CHECK(world.Try(With(kConversionWhen, kCondition)).empty());
		CHECK(world.Try(With(kConversionParam, kNumber)).empty());
	}
	SECTION("merge")
	{
		CHECK(world.Try(With(kMerge, "=total + next + global('Favor.esp|0x801') + floor(today()) + exptest.ten()")).empty());
	}
	SECTION("requirements")
	{
		CHECK(RequirementLoads(kCondition));
	}
}

TEST_CASE("EXP-12: the law calls a registered function: arson.damage of 500 gives 400", "[expressions]")
{
	RegisterArsonDamage();
	SpecWorld world(R"x({ "statutes": { "s:arson": { "match": { "crimes": ["arson:fire"] },
	    "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": "=arson.damage(incident.building) * 0.8" } } } } },
	  "codes": { "s:code": { "statutes": { "s:arson": {} } } } })x");
	Params fields;
	fields.Set("building", static_cast<double>(kBuilding));
	world.ReportCrime("arson:fire", kWhiterun, fields);
	CHECK(world.Fine(kWhiterun) == 400);
}

TEST_CASE("EXP-13: a function is registered once, as namespace.name in a namespace that isn't reserved", "[expressions]")
{
	const auto f = [](const std::vector<double>&, const ExprContext&) { return 1.0; };
	SECTION("arson.damage is accepted")
	{
		CHECK(RegisterArsonDamage());
	}
	SECTION("a second registration of a name is refused")
	{
		RegisterArsonDamage();
		CHECK_FALSE(RegisterExprFunction("arson.damage", f));
	}
	SECTION("a name without a namespace is refused")
	{
		CHECK_FALSE(RegisterExprFunction("damage", f));
	}
	SECTION("skyrim is reserved")
	{
		CHECK_FALSE(RegisterExprFunction("skyrim.x", f));
	}
	SECTION("cnp is reserved")
	{
		CHECK_FALSE(RegisterExprFunction("cnp.x", f));
	}
	SECTION("the namespace of a built-in name is reserved")
	{
		CHECK_FALSE(RegisterExprFunction("charge.x", f));
	}
}

TEST_CASE("EXP-14: roll gives a whole number in its range, the same for an incident and key; only statutes, forget and share use it", "[expressions]")
{
	SECTION("a whole number from min to max, both included")
	{
		SpecWorld world(MixedStatute("=roll('a', 1, 3)"));
		for (int i = 0; i < 60; ++i) {
			world.ReportCrime("test:vandalism", kWhiterun);
		}
		const auto values = Rolls(world);
		REQUIRE(values.size() == 60);
		CHECK(std::ranges::all_of(values, [](double a_value) { return a_value == std::floor(a_value) && a_value >= 1 && a_value <= 3; }));
		CHECK(std::ranges::count(values, 1.0) > 0);
		CHECK(std::ranges::count(values, 3.0) > 0);
	}
	SECTION("five incidents, rolled from 1 to 1000000")
	{
		SpecWorld world(MixedStatute("=roll('a', 1, 1000000)"));
		for (int i = 0; i < 5; ++i) {
			world.ReportCrime("test:vandalism", kWhiterun);
		}
		const auto first = Rolls(world);
		REQUIRE(first.size() == 5);
		SECTION("the same for an incident and key across recomputes")
		{
			world.Advance(1);
			CHECK(Rolls(world) == first);
		}
		SECTION("the same across law changes")
		{
			world.Law(MixedStatute("=roll('a', 1, 1000000) + 0"), true);
			CHECK(Rolls(world) == first);
		}
		SECTION("the same across save and load")
		{
			Problems problems;
			REQUIRE(world.core.Load(world.core.Save(), problems));
			CHECK(Rolls(world) == first);
		}
		SECTION("different incidents or keys can give different values")
		{
			CHECK(std::ranges::adjacent_find(first, std::not_equal_to{}) != first.end());
			world.Law(MixedStatute("=roll('b', 1, 1000000)"), true);
			CHECK(Rolls(world) != first);
		}
	}
	SECTION("statutes, forget and share can use it")
	{
		SpecWorld world;
		CHECK(world.Try(With(kStatuteWhen, "=roll('a', 1, 2) > 1")).empty());
		CHECK(world.Try(With(kForget, "=roll('a', 1, 2) > 1")).empty());
		CHECK(world.Try(With(kShare, "=roll('a', 1, 2) > 1")).empty());
	}
	SECTION("anywhere else the law is refused")
	{
		SpecWorld world;
		for (const auto place : { kRuleWhen, kRuleParam, kResponseWhen, kResponseParam, kPresenterParam, kModifierWhen, kModifierEffect, kConversionWhen,
				 kConversionParam, kMerge }) {
			INFO(place);
			CHECK_FALSE(world.Try(With(place, "=roll('a', 1, 2)")).empty());
		}
	}
}

TEST_CASE("EXP-15: days_since is the game days since an encounter last ended or a response was last chosen, very large without an entry", "[expressions]")
{
	// guards:bribe's price, a thousand times the value, read while a second guards:arrest runs in Whiterun: in the first, the player chose
	// guards:resist, then it was cancelled, and 12 hours passed.
	const auto twelveHoursLater = [](std::string_view a_expression) {
		SpecWorld world(With(kResponseParam, a_expression));
		auto& guard = world.game.AddGuard(kGuard, kWhiterun);
		world.Steal(kWhiterun, 10);
		REQUIRE(world.core.ChooseResponse("guards:arrest", "guards:resist"));
		guard.available = false;
		world.core.CancelEncounter("guards:arrest");
		world.Advance(0.5);
		guard.available = true;
		world.core.Update();
		REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
		return world.core.GetParamFloat("guards:bribe", "price");
	};
	SECTION("a response, 12 hours after it was chosen: 0.5")
	{
		CHECK(twelveHoursLater("=days_since('guards:resist') * 1000") == 500);
	}
	SECTION("an encounter, 12 hours after it ended: 0.5")
	{
		CHECK(twelveHoursLater("=days_since('guards:arrest') * 1000") == 500);
	}
	SECTION("very large when the log has no entry")
	{
		CHECK(twelveHoursLater("=days_since('guards:persuade') > 1000000") == 1);
	}
}

TEST_CASE("EXP-17: charges(name) counts the jurisdiction's charges of a crime, tag or statute, or all of them", "[expressions]")
{
	World world(LawFile::kRealism);
	world.Law(R"x({ "enforcement": { "realism:whiterun": {
	    "by_crime":   { "order": 50, "when": "=charges('skyrim:murder') == 1",  "who": { "faction": "Hunters.esp|0x805" }, "encounter": "ambush:roadside" },
	    "by_tag":     { "order": 50, "when": "=charges('violent') == 1",        "who": { "faction": "Hunters.esp|0x805" }, "encounter": "ambush:roadside" },
	    "by_statute": { "order": 50, "when": "=charges('realism:murder') == 1", "who": { "faction": "Hunters.esp|0x805" }, "encounter": "ambush:roadside" },
	    "all":        { "order": 50, "when": "=charges('') == 2",               "who": { "faction": "Hunters.esp|0x805" }, "encounter": "ambush:roadside" } } } })x",
		true);
	world.ReportCrime("skyrim:murder", kWhiterun);
	SECTION("a murder charged under realism:murder: 1 by its crime, its tag and its statute")
	{
		CHECK(world.Applies("by_crime"));
		CHECK(world.Applies("by_tag"));
		CHECK(world.Applies("by_statute"));
	}
	SECTION("with a theft too, '' counts 2")
	{
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		CHECK(world.Applies("all"));
	}
}

TEST_CASE("EXP-20: merge reads only total, next, global, today() and registered functions", "[expressions]")
{
	RegisterTen();
	SpecWorld world;
	SECTION("total, next, global, today() and a registered function")
	{
		CHECK(world.Try(With(kMerge, "=total + next + global('Favor.esp|0x801') + today() + exptest.ten()")).empty());
	}
	SECTION("charges is refused")
	{
		CHECK_FALSE(world.Try(With(kMerge, "=total + charges('skyrim:theft')")).empty());
	}
	SECTION("incident is refused")
	{
		CHECK_FALSE(world.Try(With(kMerge, "=total + incident.count")).empty());
	}
}

TEST_CASE("EXP-21: actors, the jurisdiction and the sentence answer the questions of the table", "[expressions]")
{
	const auto value = [](std::string_view a_name, double a_value) {
		return [=](FakeGame& a_game, FormID a_actor) { a_game.actorValues[{ a_actor, std::string(a_name) }] = a_value; };
	};
	const auto has = [](std::string_view a_what, FormID a_form) {
		return [=](FakeGame& a_game, FormID a_actor) { a_game.has.insert({ a_actor, std::string(a_what), a_form }); };
	};
	SECTION("av(name), gold and level")
	{
		for (const auto actor : kActors) {
			INFO(actor);
			CHECK(Ask(actor, "av('Speechcraft')", value("speechcraft", 75)) == 75);
			CHECK(Ask(actor, "av('OneHanded')", value("onehanded", 50)) == 50);
			CHECK(Ask(actor, "av('Health')", value("health", 120)) == 120);
			CHECK(Ask(actor, "gold", value("gold", 300)) == 300);
			CHECK(Ask(actor, "level", value("level", 12)) == 12);
		}
	}
	SECTION("in_faction: 1 for a member, 0 otherwise")
	{
		for (const auto actor : kActors) {
			INFO(actor);
			CHECK(Ask(actor, "in_faction('ThievesGuildFaction')", has("faction", kThievesGuild)) == 1);
			CHECK(Ask(actor, "in_faction('ThievesGuildFaction')") == 0);
		}
	}
	SECTION("has_perk and has_keyword: 1 or 0")
	{
		for (const auto actor : kActors) {
			INFO(actor);
			CHECK(Ask(actor, "has_perk('Skyrim.esm|0x58F72')", has("perk", kBribery)) == 1);
			CHECK(Ask(actor, "has_perk('Skyrim.esm|0x58F72')") == 0);
			CHECK(Ask(actor, "has_keyword('Enforcers.esp|0x801')", has("keyword", kKeyword)) == 1);
			CHECK(Ask(actor, "has_keyword('Enforcers.esp|0x801')") == 0);
		}
	}
	SECTION("worn: 1 when a form of the list is worn, 0 otherwise")
	{
		for (const auto actor : kActors) {
			INFO(actor);
			CHECK(Ask(actor, "worn('Skyrim.esm|0xF759C')", has("worn", kAmuletList)) == 1);
			CHECK(Ask(actor, "worn('Skyrim.esm|0xF759C')") == 0);
		}
	}
	SECTION("item_count gives the count")
	{
		for (const auto actor : kActors) {
			INFO(actor);
			CHECK(Ask(actor, "item_count('Skyrim.esm|0xA')", [](FakeGame& a_game, FormID a_actor) { a_game.items[{ a_actor, kLockpick }] = 3; }) == 3);
			CHECK(Ask(actor, "item_count('Skyrim.esm|0xA')") == 0);
		}
	}
	SECTION("jurisdiction.is('skyrim:whiterun') is 1 only there")
	{
		World world(LawFile::kRealism);
		world.Law(R"x({ "statutes": { "s:probe": { "match": { "crimes": ["test:vandalism"] },
		    "punishments": { "m": { "punishment": "test:mixed", "params": { "x": "=jurisdiction.is('skyrim:whiterun')" } } } } },
		  "codes": { "realism:whiterun": { "statutes": { "s:probe": {} } }, "realism:hold": { "statutes": { "s:probe": {} } } } })x",
			true);
		for (const FormID jurisdiction : { kWhiterun, kRavenRock, kHaafingar, kEastmarch }) {
			world.ReportCrime("test:vandalism", jurisdiction);
		}
		CHECK(Mixed(world, kWhiterun) == 1);
		CHECK(Mixed(world, kRavenRock) == 0);
		CHECK(Mixed(world, kHaafingar) == 0);
		CHECK(Mixed(world, kEastmarch) == 0);
	}
	SECTION("sentence.has('skyrim:jail') is 1 after serve")
	{
		SpecWorld world(R"x({ "punishments": { "skyrim:confiscation": { "conversions": {
		    "probe": { "label": "$Probe", "to": "skyrim:fine", "when": "=sentence.has('skyrim:jail')" } } } } })x");
		world.Steal(kWhiterun, 150);
		const auto sentence = world.Sentence(kWhiterun);
		CHECK_FALSE(Has(world.core.GetConversions(sentence, "skyrim:confiscation"), "probe"));
		const auto served = world.core.Convert(sentence, "skyrim:fine", "serve", 0.0);
		REQUIRE(served != 0);
		CHECK(Has(world.core.GetConversions(served, "skyrim:confiscation"), "probe"));
	}
}

TEST_CASE("EXP-22: conditions are checked on the player with the enforcer, if any, as target; a rule's who on the NPC", "[expressions]")
{
	SECTION("a response's conditions: on the player, with the enforcer as target")
	{
		SpecWorld world(R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "conditions": ["IsTrespassing == 0"] } } } } })");
		world.game.AddGuard(kGuard, kWhiterun);
		world.Steal(kWhiterun, 10);
		REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
		CanRespond(world.core, "guards:arrest", "guards:bribe");
		CHECK(LastCheck(world.game, "IsTrespassing == 0") == std::pair<FormID, FormID>{ kPlayer, kGuard });
	}
	SECTION("a statute's conditions, without an enforcer: on the player, with no target")
	{
		SpecWorld world(R"({ "statutes": { "s:theft": { "conditions": ["IsSneaking == 0"] } } })");
		world.Steal(kWhiterun, 10);
		REQUIRE(world.Charged(kWhiterun) == 1);
		CHECK(LastCheck(world.game, "IsSneaking == 0") == std::pair<FormID, FormID>{ kPlayer, 0 });
	}
	SECTION("a rule's who: on the NPC")
	{
		SpecWorld world;
		world.game.AddGuard(kGuard, kWhiterun);
		world.Steal(kWhiterun, 10);
		REQUIRE(world.Enforcer() == kGuard);
		CHECK(LastCheck(world.game, "IsGuard == 1").first == kGuard);
	}
}

TEST_CASE("EXP-24: a number used as a condition holds when it isn't 0", "[expressions]")
{
	SECTION("\"=2\" holds")
	{
		SpecWorld world(With(kStatuteWhen, "=2"));
		world.Steal(kWhiterun, 10);
		CHECK(world.Charged(kWhiterun) == 1);
	}
	SECTION("\"=0\" doesn't")
	{
		SpecWorld world(With(kStatuteWhen, "=0"));
		world.Steal(kWhiterun, 10);
		CHECK(world.Charged(kWhiterun) == 0);
	}
}

TEST_CASE("EXP-25: fields and params give their number, 1 or 0, form ID or text", "[expressions]")
{
	SECTION("an int field gives its number")
	{
		Params fields;
		fields.Set("damage", 5.0);
		CHECK(InStatute("=incident.damage", fields) == 5);
	}
	SECTION("a bool field gives 1 or 0")
	{
		Params yes;
		yes.Set("public", 1.0);
		Params no;
		no.Set("public", 0.0);
		CHECK(InStatute("=incident.public", yes) == 1);
		CHECK(InStatute("=incident.public", no) == 0);
	}
	SECTION("a form field gives its form ID, 0 for none")
	{
		SpecWorld world(R"x({ "statutes": { "s:arson": { "match": { "crimes": ["arson:fire"] },
		    "punishments": { "m": { "punishment": "test:mixed", "params": { "x": "=incident.building" } } } } },
		  "codes": { "s:code": { "statutes": { "s:arson": {} } } } })x");
		Params fields;
		fields.Set("building", static_cast<double>(kBuilding));
		world.ReportCrime("arson:fire", kWhiterun, fields);
		world.ReportCrime("arson:fire", kRift);
		CHECK(Mixed(world, kWhiterun, "arson:fire") == static_cast<double>(kBuilding));
		CHECK(Mixed(world, kRift, "arson:fire") == 0);
	}
	SECTION("a string field is text, which == compares")
	{
		Params fields;
		fields.Set("note", std::string("arson"));
		CHECK(InStatute("=incident.note == 'arson'", fields) == 1);
		CHECK(InStatute("=incident.note == 'theft'", fields) == 0);
	}
	SECTION("an unset string is ''")
	{
		CHECK(InStatute("=incident.note == ''") == 1);
	}
	SECTION("params of each type")
	{
		SpecWorld world(R"x({
		  "statutes": { "s:mixed": { "match": { "crimes": ["test:vandalism"] },
		    "punishments": { "m": { "punishment": "test:mixed",
		                            "params": { "n": 7, "x": 2.5, "flag": true, "item": "ThievesGuildFaction", "text": "abc" } } } } },
		  "codes": { "s:code": { "statutes": { "s:mixed": {} } } },
		  "punishments": { "test:mixed": { "conversions": {
		    "of_int":    { "label": "$Int",    "to": "skyrim:fine", "when": "=params.n == 7" },
		    "of_float":  { "label": "$Float",  "to": "skyrim:fine", "when": "=params.x == 2.5" },
		    "of_bool":   { "label": "$Bool",   "to": "skyrim:fine", "when": "=params.flag == 1" },
		    "of_form":   { "label": "$Form",   "to": "skyrim:fine", "when": "=params.item == 171433" },
		    "of_string": { "label": "$String", "to": "skyrim:fine", "when": "=params.text == 'abc'" } } } } })x");
		world.ReportCrime("test:vandalism", kWhiterun);
		const auto conversions = world.core.GetConversions(world.Sentence(kWhiterun), "test:mixed");
		CHECK(Has(conversions, "of_int"));
		CHECK(Has(conversions, "of_float"));
		CHECK(Has(conversions, "of_bool"));
		CHECK(Has(conversions, "of_form"));  // ThievesGuildFaction, 0x29DA9
		CHECK(Has(conversions, "of_string"));
	}
}
