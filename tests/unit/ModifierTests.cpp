// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr double kSpecAssaultFine = 40;

	double WhiterunFine(World& a_world, const std::vector<Id>& a_modifiers = {})
	{
		return a_world.core.GetSentenceValue(a_world.Sentence(kWhiterun, a_modifiers), "skyrim:fine", "gold");
	}
}

TEST_CASE("GetModifiers lists the modifiers whose when and conditions hold", "[modifiers]")
{
	SECTION("Realism Whiterun: vanilla:guild_influence only while TGCrimeWhiterunTaken is 1")
	{
		World w(LawFile::kRealism);
		w.Necklace();
		CHECK(w.Modifiers(kWhiterun).empty());
		w.game.globals[kTGWhiterun] = 1;
		CHECK(w.Modifiers(kWhiterun) == std::vector<Id>{ "vanilla:guild_influence" });
		w.game.globals[kTGWhiterun] = 0;
		CHECK(w.Modifiers(kWhiterun).empty());
	}
	SECTION("conditions")
	{
		SpecWorld w(R"({ "modifiers": { "m:speech": { "label": "$Speech", "conditions": ["Self GetActorValue Speechcraft >= 50"], "effects": {} } } })");
		w.Steal(kWhiterun, 10);
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 49;
		CHECK(w.Modifiers(kWhiterun).empty());
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 50;
		CHECK(w.Modifiers(kWhiterun) == std::vector<Id>{ "m:speech" });
	}
}

TEST_CASE("a modifier's availability reads the charges, before any sentence is asked for", "[modifiers]")
{
	SpecWorld w(R"x({ "modifiers": { "m:thief": { "label": "$Thief", "when": "=charges('skyrim:theft') > 0", "effects": {} } } })x");
	w.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("only an assault")
	{
		CHECK(w.Modifiers(kWhiterun).empty());
	}
	SECTION("a theft charged")
	{
		w.Steal(kWhiterun, 10);
		CHECK(w.Modifiers(kWhiterun) == std::vector<Id>{ "m:thief" });
	}
}

TEST_CASE("only the modifiers the presenter passes apply: a trial's modifier, available with no when, changes the sentence once passed", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:trial": { "label": "$Trial_Won", "effects": { "acquit": { "remove": { "punishment": "skyrim:fine" } } } } } })");
	w.Steal(kWhiterun, 150);
	REQUIRE(w.Modifiers(kWhiterun) == std::vector<Id>{ "m:trial" });
	const auto lost = w.core.GetSentence();
	CHECK(w.Value(lost, "skyrim:fine", "gold") == 150);
	const auto won = w.core.ApplyModifier(lost, "m:trial");
	CHECK_FALSE(Has(w.core.GetPunishments(won), "skyrim:fine"));
}

TEST_CASE("scale: vanilla:guild_influence halves a fine of 150 to 75", "[modifiers]")
{
	World w(LawFile::kRealism);
	w.Necklace();
	w.game.globals[kTGWhiterun] = 1;
	CHECK(WhiterunFine(w, { "vanilla:guild_influence" }) == 75);
}

TEST_CASE("a scale's by, as an expression, is evaluated in the modifier's context", "[modifiers]")
{
	SpecWorld w(R"x({ "modifiers": {
	    "m:local":  { "label": "$Local", "effects": { "s": { "scale": { "punishment": "skyrim:fine", "param": "gold",
	                  "by": "=if(jurisdiction.is('s:whiterun'), 0.5, 2)" } } } },
	    "m:dearer": { "label": "$Dearer", "match": { "crimes": ["skyrim:theft"] }, "effects": { "s": { "scale": { "punishment": "skyrim:fine", "param": "gold",
	                  "by": "=if(charge.unitValue > 100, 0.5, 1)" } } } } } })x");

	SECTION("its jurisdiction")
	{
		w.Steal(kWhiterun, 150);
		w.Steal(kRift, 150);
		CHECK(WhiterunFine(w, { "m:local" }) == 75);
		CHECK(w.Value(w.Sentence(kRift, { "m:local" }), "skyrim:fine", "gold") == 300);
	}
	SECTION("with match, the charge it changes")
	{
		w.Steal(kWhiterun, 150);
		w.Steal(kWhiterun, 50);
		CHECK(WhiterunFine(w, { "m:dearer" }) == 75 + 50);
	}
}

TEST_CASE("add puts a punishment with its params into the sentence; with one of that ID there, they merge by its rule", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:labor": { "label": "$Labor", "effects": { "a": { "add": { "punishment": "labor:service", "params": { "days": 2 } } } } },
	    "m:fine":  { "label": "$Fine", "effects": { "a": { "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } } } } } })");
	w.Steal(kWhiterun, 150);

	SECTION("a punishment not in the sentence")
	{
		const auto sentence = w.Sentence(kWhiterun, { "m:labor" });
		CHECK(Has(w.core.GetPunishments(sentence), "labor:service"));
		CHECK(w.Value(sentence, "labor:service", "days") == 2);
	}
	SECTION("one of that ID already there: sum")
	{
		CHECK(WhiterunFine(w, { "m:fine" }) == 160);
	}
}

TEST_CASE("remove takes the punishment out of the sentence, or out of the matched charges", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:goods":    { "label": "$Goods", "effects": { "r": { "remove": { "punishment": "skyrim:confiscation" } } } },
	    "m:no_theft": { "label": "$NoTheft", "match": { "crimes": ["skyrim:theft"] }, "effects": { "r": { "remove": { "punishment": "skyrim:fine" } } } } } })");
	w.Steal(kWhiterun, 150);
	w.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("out of the sentence")
	{
		CHECK_FALSE(Has(w.core.GetPunishments(w.Sentence(kWhiterun, { "m:goods" })), "skyrim:confiscation"));
	}
	SECTION("out of the matched charges")
	{
		CHECK(WhiterunFine(w, { "m:no_theft" }) == kSpecAssaultFine);
	}
}

TEST_CASE("match limits the effects to the charges it matches; without it they apply to the whole sentence", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:half_property": { "label": "$HalfProperty", "match": { "tags": ["property"] },
	                         "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } },
	    "m:half":          { "label": "$Half", "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);
	w.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("with match.tags: [\"property\"]")
	{
		CHECK(WhiterunFine(w, { "m:half_property" }) == 75 + kSpecAssaultFine);
	}
	SECTION("without match")
	{
		CHECK(WhiterunFine(w, { "m:half" }) == (150 + kSpecAssaultFine) / 2);
	}
}

TEST_CASE("an add in a modifier with match adds once per matched charge", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:add_theft": { "label": "$AddTheft", "match": { "crimes": ["skyrim:theft"] },
	                 "effects": { "a": { "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } } } } } })");
	w.Steal(kWhiterun, 100);
	w.Steal(kWhiterun, 100);
	CHECK(WhiterunFine(w, { "m:add_theft" }) == 200 + 20);
}

TEST_CASE("modifiers with match first, then the others in the presenter's order; within one, scales, then adds, then removes", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:scale_add":  { "label": "$ScaleAdd", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } },
	                                                         "b": { "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } } } },
	    "m:add_scale":  { "label": "$AddScale", "effects": { "a": { "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } },
	                                                         "b": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } },
	    "m:remove_add": { "label": "$RemoveAdd", "effects": { "a": { "remove": { "punishment": "skyrim:fine" } },
	                                                          "b": { "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } } } },
	    "m:double":     { "label": "$Double", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 2 } } } },
	    "m:add":        { "label": "$Add", "effects": { "a": { "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } } } },
	    "m:half_theft": { "label": "$HalfTheft", "match": { "crimes": ["skyrim:theft"] },
	                      "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);

	SECTION("within a modifier, however its effects are written")
	{
		CHECK(WhiterunFine(w, { "m:scale_add" }) == 85);
		CHECK(WhiterunFine(w, { "m:add_scale" }) == 85);
		CHECK_FALSE(Has(w.core.GetPunishments(w.Sentence(kWhiterun, { "m:remove_add" })), "skyrim:fine"));
	}
	SECTION("in the order the presenter gives")
	{
		CHECK(WhiterunFine(w, { "m:scale_add", "m:double" }) == 170);
		CHECK(WhiterunFine(w, { "m:double", "m:scale_add" }) == 160);
	}
	SECTION("those with match first, whatever the order given")
	{
		CHECK(WhiterunFine(w, { "m:add", "m:half_theft" }) == 75 + 10);
	}
}

TEST_CASE("an int param is cut toward zero after each step: 151 x 0.5 = 75", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:half":   { "label": "$Half", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } },
	    "m:double": { "label": "$Double", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 2 } } } } } })");
	w.Steal(kWhiterun, 151);
	CHECK(WhiterunFine(w, { "m:half" }) == 75);
	CHECK(WhiterunFine(w, { "m:half", "m:double" }) == 150);
}

TEST_CASE("punishments still due join the sentence after the modifiers, as they are", "[modifiers]")
{
	World w(LawFile::kRealism);
	w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 50));
	REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
	w.core.PunishmentDone("skyrim:confiscation", true);
	w.core.PunishmentDone("skyrim:fine", false);
	w.Necklace();
	w.game.globals[kTGWhiterun] = 1;
	CHECK(WhiterunFine(w, { "vanilla:guild_influence" }) == 75 + 25);
}

TEST_CASE("scaling or removing a punishment the sentence doesn't have changes nothing", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:jail": { "label": "$Jail", "effects": {
	    "longer":   { "scale": { "punishment": "skyrim:jail", "param": "days", "by": 2 } },
	    "no_labor": { "remove": { "punishment": "labor:service" } } } } } })");
	w.Steal(kWhiterun, 150);
	const auto plain = w.Sentence(kWhiterun);
	const auto modified = w.core.ApplyModifier(plain, "m:jail");
	CHECK(w.core.GetPunishments(modified) == w.core.GetPunishments(plain));
	CHECK(w.Value(modified, "skyrim:fine", "gold") == 150);
	CHECK(w.Value(modified, "skyrim:jail", "days") == 0);
}

TEST_CASE("ApplyModifier gives a new sentence with the modifier as well, and 0 for one that isn't available or doesn't exist; one applied again changes nothing", "[modifiers]")
{
	SpecWorld w(R"x({ "modifiers": {
	    "m:half":  { "label": "$Half", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } },
	    "m:favor": { "label": "$Favor", "when": "=global('0x801~Favor.esp') == 1", "effects": { "a": { "remove": { "punishment": "skyrim:fine" } } } } } })x");
	w.Steal(kWhiterun, 150);
	const auto plain = w.Sentence(kWhiterun);
	REQUIRE(plain != 0);
	CHECK(w.core.ApplyModifier(plain, "m:favor") == 0);
	CHECK(w.core.ApplyModifier(plain, "m:nothing") == 0);
	const auto halved = w.core.ApplyModifier(plain, "M:Half");
	REQUIRE(halved != 0);
	CHECK(halved != plain);
	CHECK(w.core.FindSentence(halved)->modifiers == std::vector<Id>{ "m:half" });
	CHECK(w.Value(halved, "skyrim:fine", "gold") == 75);
	CHECK(w.Value(plain, "skyrim:fine", "gold") == 150);
	const auto again = w.core.ApplyModifier(halved, "m:half");
	CHECK(w.core.FindSentence(again)->modifiers == std::vector<Id>{ "m:half" });
	CHECK(w.Value(again, "skyrim:fine", "gold") == 75);
}

TEST_CASE("a modifier applied to a converted sentence applies before its conversions: halving a fine of 150 that is served gives the jail of a fine of 75", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:half": { "label": "$Half", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);
	const auto served = w.core.Convert(w.Sentence(kWhiterun), "skyrim:fine", "serve", 0.0);
	REQUIRE(served != 0);
	const auto halved = w.core.ApplyModifier(served, "m:half");
	REQUIRE(halved != 0);
	CHECK(w.core.FindSentence(halved)->conversions.size() == 1);
	CHECK(w.Value(halved, "skyrim:jail", "skillLoss") == 7);
	CHECK(w.Value(served, "skyrim:jail", "skillLoss") == 15);
}

TEST_CASE("ApplyModifier gives 0 when a conversion the sentence has can't be made again with the modifier, such as one of a punishment it removes", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:no_fine": { "label": "$NoFine", "effects": { "a": { "remove": { "punishment": "skyrim:fine" } } } } } })");
	w.Steal(kWhiterun, 150);
	const auto plain = w.Sentence(kWhiterun);
	REQUIRE(w.core.ApplyModifier(plain, "m:no_fine") != 0);
	const auto served = w.core.Convert(plain, "skyrim:fine", "serve", 0.0);
	REQUIRE(served != 0);
	CHECK(w.core.ApplyModifier(served, "m:no_fine") == 0);
}
