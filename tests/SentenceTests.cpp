// SPDX-License-Identifier: GPL-3.0-or-later
// Sentencing: the sentence of the jurisdiction in custody, its charges and values, how punishments merge, and modifiers.
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	bool Has(const std::vector<Id>& a_ids, std::string_view a_id)
	{
		return std::ranges::find(a_ids, Id(a_id)) != a_ids.end();
	}

	// The fine of Whiterun's sentence with these modifiers, in its custody.
	double Fine(World& a_world, const std::vector<Id>& a_modifiers = {})
	{
		return a_world.core.GetSentenceValue(a_world.Sentence(kWhiterun, a_modifiers), "skyrim:fine", "gold");
	}

	// A report of test:vandalism in Whiterun.
	void Vandalism(World& a_world, double a_damage, double a_public = 0)
	{
		Params fields;
		fields.Set("damage", a_damage);
		fields.Set("public", a_public);
		a_world.ReportCrime("test:vandalism", kWhiterun, fields);
	}

	// A param of Whiterun's sentence over vandalisms of these damages, each charged with that punishment, its param the damage. The
	// patch is merged into the law first.
	double Merged(std::string_view a_patch, std::string_view a_punishment, std::string_view a_param, std::initializer_list<double> a_damages)
	{
		SpecWorld w(std::format(R"x({{ "statutes": {{ "s:damage": {{ "match": {{ "crimes": ["test:vandalism"] }},
		                           "punishments": {{ "p": {{ "punishment": "{}", "params": {{ "{}": "=incident.damage" }} }} }} }} }},
		                           "codes": {{ "s:code": {{ "statutes": {{ "s:damage": {{}} }} }} }} }})x",
			a_punishment, a_param));
		if (!a_patch.empty()) {
			w.Law(a_patch, true);
		}
		for (const double damage : a_damages) {
			Vandalism(w, damage);
		}
		return w.Value(w.Sentence(kWhiterun), a_punishment, a_param);
	}

	// test:mixed for each vandalism: `n` its damage, `flag` whether it was public, and the text and form "first" and the Bribery perk for
	// a damage of 1, "later" and the amulet list otherwise.
	constexpr std::string_view kMixed = R"x({ "statutes": {
	    "s:first": { "match": { "crimes": ["test:vandalism"] }, "when": "=incident.damage == 1",
	                 "punishments": { "m": { "punishment": "test:mixed",
	                   "params": { "n": "=incident.damage", "flag": "=incident.public", "text": "first", "item": "Skyrim.esm|0x58F72" } } } },
	    "s:later": { "match": { "crimes": ["test:vandalism"] }, "when": "=incident.damage != 1",
	                 "punishments": { "m": { "punishment": "test:mixed",
	                   "params": { "n": "=incident.damage", "flag": "=incident.public", "text": "later", "item": "Skyrim.esm|0xF759C" } } } } },
	  "codes": { "s:code": { "statutes": { "s:first": {}, "s:later": {} } } },
	  "punishments": { "test:mixed": { "merge": { "n": "=total * 10 + next" } } } })x";

	// The merged test:mixed of a sentence.
	const Params& MixedOf(const World& a_world, std::uint32_t a_sentence)
	{
		return *a_world.core.FindSentence(a_sentence)->Find("test:mixed")->original;
	}
}

// ---- The sentence ----

TEST_CASE("SEN-01: GetSentence gives a sentence ID, or 0 if there is nothing to sentence", "[sentencing]")
{
	SpecWorld w(R"x({ "statutes": { "s:theft": { "when": "=global('Favor.esp|0x801') == 0" } } })x");
	w.Steal(kWhiterun, 150);
	REQUIRE(w.Custody(kWhiterun));
	CHECK(w.core.GetSentence({}) != 0);
	w.game.globals[kFavorDone] = 1;  // the theft statute turns off
	CHECK(w.core.GetSentence({}) == 0);
}

TEST_CASE("SEN-14: sentencing works only during custody; a sentence of a custody that has ended, or from before a load, reads nothing and can't be accepted", "[sentencing]")
{
	SpecWorld w(R"({ "modifiers": { "m:half": { "label": "$Half", "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);

	SECTION("outside custody")
	{
		CHECK(w.core.GetModifiers().empty());
		CHECK(w.core.GetSentence({}) == 0);
	}
	SECTION("a sentence asked in a custody that has ended")
	{
		const auto sentence = w.Sentence(kWhiterun);
		REQUIRE(sentence != 0);
		w.core.EndCustody("guards:conversation");
		CHECK(w.core.GetPunishments(sentence).empty());
		CHECK(w.Value(sentence, "skyrim:fine", "gold") == 0);
		CHECK(w.core.GetSentenceCharges(sentence) == 0);
		CHECK(w.core.GetChargeCrime(sentence, 0).empty());
		CHECK(w.core.GetChargeStatute(sentence, 0).empty());
		CHECK(w.core.GetChargeValue(sentence, 0, "skyrim:fine", "gold") == 0);
		CHECK_FALSE(w.core.MeetsRequirement(sentence, "skyrim:fine"));
		CHECK(w.core.GetConversions(sentence, "skyrim:fine").empty());
		CHECK(w.core.Convert(sentence, "skyrim:fine", "serve", 0) == 0);
		CHECK_FALSE(w.core.AcceptSentence(sentence));
		REQUIRE(w.Custody(kWhiterun));  // a new custody
		CHECK_FALSE(w.core.AcceptSentence(sentence));
	}
	SECTION("a sentence from before a load")
	{
		const auto sentence = w.Sentence(kWhiterun);
		REQUIRE(sentence != 0);
		Problems problems;
		REQUIRE(w.core.Load(w.core.Save(), problems));
		CHECK(w.core.GetPunishments(sentence).empty());
		CHECK(w.Value(sentence, "skyrim:fine", "gold") == 0);
		CHECK_FALSE(w.core.AcceptSentence(sentence));
	}
}

TEST_CASE("SEN-03: punishments merge, crimes don't: each report is its own incident and charge, and the sentence merges the charges' punishments per ID", "[sentencing]")
{
	SECTION("47 theft reports are 47 incidents and 47 charges")
	{
		SpecWorld w;
		for (int i = 0; i < 47; ++i) {
			w.Steal(kWhiterun, 10);
		}
		CHECK(w.Known(kWhiterun) == 47);
		CHECK(w.core.GetSentenceCharges(w.Sentence(kWhiterun)) == 47);
	}
	SECTION("two thefts of 150 and 50: one fine of 200, and confiscation once")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 150);
		w.Steal(kWhiterun, 50);
		const auto sentence = w.Sentence(kWhiterun);
		CHECK(w.core.GetSentenceCharges(sentence) == 2);
		CHECK(w.core.GetPunishments(sentence) == std::vector<Id>{ "skyrim:confiscation", "skyrim:fine" });
		CHECK(w.Value(sentence, "skyrim:fine", "gold") == 200);
	}
	SECTION("different IDs never merge, though both use cnp:fine")
	{
		SpecWorld w(R"({ "statutes": { "s:assault": { "punishments": { "fine": { "params": { "gold": 100 } }, "jail": null,
		                 "penalty": { "punishment": "realism:penalty", "params": { "gold": 50 } } } } } })");
		w.ReportCrime("skyrim:assault", kWhiterun);
		const auto sentence = w.Sentence(kWhiterun);
		CHECK(Has(w.core.GetPunishments(sentence), "skyrim:fine"));
		CHECK(Has(w.core.GetPunishments(sentence), "realism:penalty"));
		CHECK(w.Value(sentence, "skyrim:fine", "gold") == 100);
		CHECK(w.Value(sentence, "realism:penalty", "gold") == 50);
	}
}

TEST_CASE("SEN-04: charges are numbered from 0; GetChargeCrime, GetChargeStatute and GetChargeValue read each, its value after modifiers that match charges", "[sentencing]")
{
	SpecWorld w(R"({ "modifiers": { "m:half_property": { "label": "$HalfProperty", "match": { "tags": ["property"] },
	                 "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);
	w.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("each charge's crime, statute and own value")
	{
		const auto sentence = w.Sentence(kWhiterun);
		CHECK(w.core.GetChargeCrime(sentence, 0) == "skyrim:theft");
		CHECK(w.core.GetChargeStatute(sentence, 0) == "s:theft");
		CHECK(w.core.GetChargeValue(sentence, 0, "skyrim:fine", "gold") == 150);
		CHECK(w.core.GetChargeCrime(sentence, 1) == "skyrim:assault");
		CHECK(w.core.GetChargeStatute(sentence, 1) == "s:assault");
		CHECK(w.core.GetChargeValue(sentence, 1, "skyrim:fine", "gold") == 40);
	}
	SECTION("after a modifier that matches charges")
	{
		const auto sentence = w.Sentence(kWhiterun, { "m:half_property" });
		CHECK(w.core.GetChargeValue(sentence, 0, "skyrim:fine", "gold") == 75);
		CHECK(w.core.GetChargeValue(sentence, 1, "skyrim:fine", "gold") == 40);
	}
}

TEST_CASE("SEN-06: GetSentenceValue gives the merged value, and 0 for a punishment or param not in the sentence", "[sentencing]")
{
	SpecWorld w;
	w.Steal(kWhiterun, 150);
	w.Steal(kWhiterun, 50);
	const auto sentence = w.Sentence(kWhiterun);
	CHECK(w.Value(sentence, "skyrim:fine", "gold") == 200);
	CHECK(w.Value(sentence, "skyrim:jail", "days") == 0);
	CHECK(w.Value(sentence, "skyrim:fine", "days") == 0);
}

TEST_CASE("SEN-07: every value keeps where it came from: the jail served for two halved thefts keeps both charges, the modifier and the conversion", "[sentencing]")
{
	World w(LawFile::kRealism);
	const auto first = w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));   // a fine of 150
	const auto second = w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));  // a fine of 50
	w.game.globals[kTGWhiterun] = 1;
	const auto halved = w.Sentence(kWhiterun, { "vanilla:guild_influence" });
	const auto served = w.core.Convert(halved, "skyrim:fine", "serve", 0);
	REQUIRE(served != 0);
	const auto* jail = w.core.FindSentence(served)->Find("skyrim:jail");
	REQUIRE(jail);
	const auto& sources = jail->sources;
	const auto has = [&](const Source& a_source) { return std::ranges::find(sources, a_source) != sources.end(); };
	CHECK(has(Source{ .kind = Source::Kind::kCharge, .incident = first, .id = "realism:theft" }));
	CHECK(has(Source{ .kind = Source::Kind::kCharge, .incident = second, .id = "realism:theft" }));
	CHECK(has(Source{ .kind = Source::Kind::kModifier, .id = "vanilla:guild_influence" }));
	CHECK(std::ranges::any_of(sources, [](const Source& a_source) { return a_source.kind == Source::Kind::kConversion && a_source.id.find("serve") != std::string::npos; }));
}

TEST_CASE("SEN-09: a sentence can be asked for as often as needed, with other modifiers and conversions; each call gives a new one, and those asked before stay readable", "[sentencing]")
{
	SpecWorld w(R"({ "modifiers": { "m:half": { "label": "$Half", "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);
	const auto plain = w.Sentence(kWhiterun);
	const auto halved = w.core.GetSentence({ "m:half" });
	const auto served = w.core.Convert(plain, "skyrim:fine", "serve", 0);
	const auto again = w.core.GetSentence({});
	CHECK(plain != 0);
	CHECK(halved != 0);
	CHECK(served != 0);
	CHECK(again != 0);
	CHECK(std::set<std::uint32_t>{ plain, halved, served, again }.size() == 4);
	CHECK(w.Value(plain, "skyrim:fine", "gold") == 150);
	CHECK(w.Value(halved, "skyrim:fine", "gold") == 75);
	CHECK(w.Value(served, "skyrim:jail", "days") == 1);
	CHECK(w.Value(again, "skyrim:fine", "gold") == 150);
}

// ---- Merging ----

TEST_CASE("MRG-01: merge sum: 3 and 5 days give 8", "[sentencing]")
{
	CHECK(Merged(R"({ "punishments": { "skyrim:jail": { "merge": { "days": "sum" } } } })", "skyrim:jail", "days", { 3, 5 }) == 8);
}

TEST_CASE("MRG-02: merge max: 3 and 5 days give 5", "[sentencing]")
{
	CHECK(Merged(R"({ "punishments": { "skyrim:jail": { "merge": { "days": "max" } } } })", "skyrim:jail", "days", { 3, 5 }) == 5);
}

TEST_CASE("MRG-03: merge by an expression: =min(total, next) over 3 and 5 gives 3", "[sentencing]")
{
	CHECK(Merged(R"x({ "punishments": { "skyrim:jail": { "merge": { "days": "=min(total, next)" } } } })x", "skyrim:jail", "days", { 3, 5 }) == 3);
}

TEST_CASE("MRG-04: a param with no merge rule takes the largest value: 3 and 5 give 5", "[sentencing]")
{
	SECTION("a param its punishment's merge leaves out")
	{
		CHECK(Merged(R"({ "punishments": { "skyrim:jail": { "merge": { "days": null } } } })", "skyrim:jail", "days", { 3, 5 }) == 5);
	}
	SECTION("a punishment with no entry in /punishments")
	{
		CHECK(Merged("", "labor:service", "days", { 3, 5 }) == 5);
	}
}

TEST_CASE("MRG-05: each param merges by its own rule: skyrim:jail sums days and skillLoss, so 2 days/10 and 3 days/5 give 5 days/15", "[sentencing]")
{
	SpecWorld w(R"({ "statutes": { "s:damage": { "match": { "crimes": ["test:vandalism"] },
	                 "punishments": { "jail": { "punishment": "skyrim:jail", "params": { "days": 3, "skillLoss": 5 } } } } },
	                 "codes": { "s:code": { "statutes": { "s:damage": {} } } } })");
	w.ReportCrime("skyrim:assault", kWhiterun);  // 2 days, skillLoss 10
	Vandalism(w, 0);                             // 3 days, skillLoss 5
	const auto sentence = w.Sentence(kWhiterun);
	CHECK(w.Value(sentence, "skyrim:jail", "days") == 5);
	CHECK(w.Value(sentence, "skyrim:jail", "skillLoss") == 15);
}

TEST_CASE("MRG-10: without a merge rule a bool is true if any is, text and forms keep the first; values fold in report order, then punishments due", "[sentencing]")
{
	SpecWorld w(kMixed);

	SECTION("a bool: true if any is true")
	{
		Vandalism(w, 1, 0);
		Vandalism(w, 2, 1);
		Vandalism(w, 3, 0);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "flag") == 1);
	}
	SECTION("text and forms: the first")
	{
		Vandalism(w, 1);
		Vandalism(w, 2);
		const auto& mixed = MixedOf(w, w.Sentence(kWhiterun));
		CHECK(std::get<std::string>(*mixed.Find("text")) == "first");
		CHECK(AsNumber(*mixed.Find("item")) == kBribery);
	}
	SECTION("in the order the incidents were reported: =total * 10 + next over 1, 2, 3 gives 123")
	{
		Vandalism(w, 1);
		Vandalism(w, 2);
		Vandalism(w, 3);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "n") == 123);
	}
	SECTION("then punishments due: 2 and 3 reported, with 1 due, give 231")
	{
		Vandalism(w, 1);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE(w.core.CurrentPunishment() == "test:mixed");
		w.Done(false);  // it stays due
		Vandalism(w, 2);
		Vandalism(w, 3);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "n") == 231);
	}
	SECTION("a single value stays as it is, even under an expression that would change it")
	{
		w.Law(R"x({ "punishments": { "test:mixed": { "merge": { "n": "=total + next + 100" } } } })x", true);
		Vandalism(w, 7);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "n") == 7);
	}
}

// ---- Modifiers ----

TEST_CASE("MOD-01: GetModifiers lists the modifiers whose when and conditions hold", "[modifiers]")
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
		SpecWorld w(R"({ "modifiers": { "m:speech": { "label": "$Speech", "conditions": ["GetActorValue Speechcraft >= 50"], "effects": {} } } })");
		w.Steal(kWhiterun, 10);
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 49;
		CHECK(w.Modifiers(kWhiterun).empty());
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 50;
		CHECK(w.Modifiers(kWhiterun) == std::vector<Id>{ "m:speech" });
	}
}

TEST_CASE("MOD-03: scale: vanilla:guild_influence halves a fine of 150 to 75", "[modifiers]")
{
	World w(LawFile::kRealism);
	w.Necklace();
	w.game.globals[kTGWhiterun] = 1;
	CHECK(Fine(w, { "vanilla:guild_influence" }) == 75);
}

TEST_CASE("MOD-04: a scale's by, as an expression, is evaluated in the modifier's context", "[modifiers]")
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
		CHECK(Fine(w, { "m:local" }) == 75);
		CHECK(w.Value(w.Sentence(kRift, { "m:local" }), "skyrim:fine", "gold") == 300);
	}
	SECTION("with match, the charge it changes")
	{
		w.Steal(kWhiterun, 150);
		w.Steal(kWhiterun, 50);
		CHECK(Fine(w, { "m:dearer" }) == 75 + 50);
	}
}

TEST_CASE("MOD-05: add puts a punishment with its params into the sentence; with one of that ID there, they merge by its rule", "[modifiers]")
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
		CHECK(Fine(w, { "m:fine" }) == 160);
	}
}

TEST_CASE("MOD-06: remove takes the punishment out of the sentence, or out of the matched charges", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:goods":    { "label": "$Goods", "effects": { "r": { "remove": { "punishment": "skyrim:confiscation" } } } },
	    "m:no_theft": { "label": "$NoTheft", "match": { "crimes": ["skyrim:theft"] }, "effects": { "r": { "remove": { "punishment": "skyrim:fine" } } } } } })");
	w.Steal(kWhiterun, 150);
	w.ReportCrime("skyrim:assault", kWhiterun);  // a fine of 40

	SECTION("out of the sentence")
	{
		CHECK_FALSE(Has(w.core.GetPunishments(w.Sentence(kWhiterun, { "m:goods" })), "skyrim:confiscation"));
	}
	SECTION("out of the matched charges")
	{
		CHECK(Fine(w, { "m:no_theft" }) == 40);
	}
}

TEST_CASE("MOD-07: match limits the effects to the charges it matches; without it they apply to the whole sentence", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:half_property": { "label": "$HalfProperty", "match": { "tags": ["property"] },
	                         "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } },
	    "m:half":          { "label": "$Half", "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);
	w.ReportCrime("skyrim:assault", kWhiterun);  // a fine of 40

	SECTION("with match.tags: [\"property\"]")
	{
		CHECK(Fine(w, { "m:half_property" }) == 75 + 40);
	}
	SECTION("without match")
	{
		CHECK(Fine(w, { "m:half" }) == (150 + 40) / 2);
	}
}

TEST_CASE("MOD-09: only the modifiers the presenter passes apply: a trial's modifier, available with no when, changes the sentence once passed", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:trial": { "label": "$Trial_Won", "effects": { "acquit": { "remove": { "punishment": "skyrim:fine" } } } } } })");
	w.Steal(kWhiterun, 150);
	REQUIRE(w.Modifiers(kWhiterun) == std::vector<Id>{ "m:trial" });
	CHECK(w.Value(w.core.GetSentence({}), "skyrim:fine", "gold") == 150);              // available, not passed: the player lost
	CHECK_FALSE(Has(w.core.GetPunishments(w.core.GetSentence({ "m:trial" })), "skyrim:fine"));  // passed once the player won
}

TEST_CASE("MOD-10: scaling or removing a punishment the sentence doesn't have changes nothing", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:jail": { "label": "$Jail", "effects": {
	    "longer":   { "scale": { "punishment": "skyrim:jail", "param": "days", "by": 2 } },
	    "no_labor": { "remove": { "punishment": "labor:service" } } } } } })");
	w.Steal(kWhiterun, 150);
	const auto plain = w.Sentence(kWhiterun);
	const auto modified = w.core.GetSentence({ "m:jail" });
	CHECK(w.core.GetPunishments(modified) == w.core.GetPunishments(plain));
	CHECK(w.Value(modified, "skyrim:fine", "gold") == 150);
	CHECK(w.Value(modified, "skyrim:jail", "days") == 0);
}

TEST_CASE("MOD-12: modifiers with match first, then the others in the presenter's order; within one, scales, then adds, then removes", "[modifiers]")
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
		CHECK(Fine(w, { "m:scale_add" }) == 85);
		CHECK(Fine(w, { "m:add_scale" }) == 85);
		CHECK_FALSE(Has(w.core.GetPunishments(w.Sentence(kWhiterun, { "m:remove_add" })), "skyrim:fine"));
	}
	SECTION("in the order the presenter gives")
	{
		CHECK(Fine(w, { "m:scale_add", "m:double" }) == 170);
		CHECK(Fine(w, { "m:double", "m:scale_add" }) == 160);
	}
	SECTION("those with match first, whatever the order given")
	{
		CHECK(Fine(w, { "m:add", "m:half_theft" }) == 75 + 10);
	}
}

TEST_CASE("MOD-13: an int param is cut toward zero after each step: 151 x 0.5 = 75", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": {
	    "m:half":   { "label": "$Half", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } },
	    "m:double": { "label": "$Double", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 2 } } } } } })");
	w.Steal(kWhiterun, 151);
	CHECK(Fine(w, { "m:half" }) == 75);
	CHECK(Fine(w, { "m:half", "m:double" }) == 150);
}

TEST_CASE("MOD-14: an add in a modifier with match adds once per matched charge", "[modifiers]")
{
	SpecWorld w(R"({ "modifiers": { "m:add_theft": { "label": "$AddTheft", "match": { "crimes": ["skyrim:theft"] },
	                 "effects": { "a": { "add": { "punishment": "skyrim:fine", "params": { "gold": 10 } } } } } } })");
	w.Steal(kWhiterun, 100);
	w.Steal(kWhiterun, 100);
	CHECK(Fine(w, { "m:add_theft" }) == 200 + 20);
}

TEST_CASE("MOD-15: a modifier's availability reads the charges, before any sentence is asked for", "[modifiers]")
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

TEST_CASE("MOD-16: GetSentence leaves out modifiers that aren't available or don't exist", "[modifiers]")
{
	SpecWorld w(R"x({ "modifiers": {
	    "m:half":  { "label": "$Half", "effects": { "a": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } },
	    "m:favor": { "label": "$Favor", "when": "=global('Favor.esp|0x801') == 1", "effects": { "a": { "remove": { "punishment": "skyrim:fine" } } } } } })x");
	w.Steal(kWhiterun, 150);
	const auto sentence = w.Sentence(kWhiterun, { "m:favor", "m:nothing", "m:half" });
	REQUIRE(sentence != 0);
	CHECK(w.core.FindSentence(sentence)->modifiers == std::vector<Id>{ "m:half" });
	CHECK(w.Value(sentence, "skyrim:fine", "gold") == 75);
}

TEST_CASE("MOD-19: punishments still due join the sentence after the modifiers, as they are", "[modifiers]")
{
	World w(LawFile::kRealism);
	w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 50));  // a fine of 25
	REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
	w.Done();       // confiscation
	w.Done(false);  // the fine fails, and stays due
	w.Necklace();   // a fine of 150
	w.game.globals[kTGWhiterun] = 1;
	CHECK(Fine(w, { "vanilla:guild_influence" }) == 75 + 25);
}
