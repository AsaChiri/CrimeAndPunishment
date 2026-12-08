// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	void ReportVandalism(World& a_world, double a_damage, double a_public = 0)
	{
		Params fields;
		fields.Set("damage", a_damage);
		fields.Set("public", a_public);
		a_world.ReportCrime("test:vandalism", kWhiterun, fields);
	}

	double MergedOverDamages(std::string_view a_lawPatch, std::string_view a_punishment, std::string_view a_param, std::initializer_list<double> a_damages)
	{
		SpecWorld w(std::format(R"x({{ "statutes": {{ "s:damage": {{ "match": {{ "crimes": ["test:vandalism"] }},
		                           "punishments": {{ "p": {{ "punishment": "{}", "params": {{ "{}": "=incident.damage" }} }} }} }} }},
		                           "codes": {{ "s:code": {{ "statutes": {{ "s:damage": {{}} }} }} }} }})x",
			a_punishment, a_param));
		if (!a_lawPatch.empty()) {
			w.Law(a_lawPatch, true);
		}
		for (const double damage : a_damages) {
			ReportVandalism(w, damage);
		}
		return w.Value(w.Sentence(kWhiterun), a_punishment, a_param);
	}

	constexpr std::string_view kMixed = R"x({ "statutes": {
	    "s:first": { "match": { "crimes": ["test:vandalism"] }, "when": "=incident.damage == 1",
	                 "punishments": { "m": { "punishment": "test:mixed",
	                   "params": { "n": "=incident.damage", "flag": "=incident.public", "text": "first", "item": "0x58F72~Skyrim.esm" } } } },
	    "s:later": { "match": { "crimes": ["test:vandalism"] }, "when": "=incident.damage != 1",
	                 "punishments": { "m": { "punishment": "test:mixed",
	                   "params": { "n": "=incident.damage", "flag": "=incident.public", "text": "later", "item": "0xF759C~Skyrim.esm" } } } } },
	  "codes": { "s:code": { "statutes": { "s:first": {}, "s:later": {} } } },
	  "punishments": { "test:mixed": { "merge": { "n": "=total * 10 + next" } } } })x";

	const Params& MixedOf(const World& a_world, std::uint32_t a_sentence)
	{
		return *a_world.core.FindSentence(a_sentence)->Find("test:mixed")->original;
	}
}

TEST_CASE("merge sum: 3 and 5 days give 8", "[merging]")
{
	CHECK(MergedOverDamages(R"({ "punishments": { "skyrim:jail": { "merge": { "days": "sum" } } } })", "skyrim:jail", "days", { 3, 5 }) == 8);
}

TEST_CASE("merge max: 3 and 5 days give 5", "[merging]")
{
	CHECK(MergedOverDamages(R"({ "punishments": { "skyrim:jail": { "merge": { "days": "max" } } } })", "skyrim:jail", "days", { 3, 5 }) == 5);
}

TEST_CASE("merge by an expression: =min(total, next) over 3 and 5 gives 3", "[merging]")
{
	CHECK(MergedOverDamages(R"x({ "punishments": { "skyrim:jail": { "merge": { "days": "=min(total, next)" } } } })x", "skyrim:jail", "days", { 3, 5 }) == 3);
}

TEST_CASE("a param with no merge rule takes the largest value: 3 and 5 give 5", "[merging]")
{
	SECTION("a param its punishment's merge leaves out")
	{
		CHECK(MergedOverDamages(R"({ "punishments": { "skyrim:jail": { "merge": { "days": null } } } })", "skyrim:jail", "days", { 3, 5 }) == 5);
	}
	SECTION("a punishment with no entry in /punishments")
	{
		CHECK(MergedOverDamages("", "labor:service", "days", { 3, 5 }) == 5);
	}
}

TEST_CASE("each param merges by its own rule: skyrim:jail sums days and skillLoss, so 2 days/10 and 3 days/5 give 5 days/15", "[merging]")
{
	SpecWorld w(R"({ "statutes": { "s:damage": { "match": { "crimes": ["test:vandalism"] },
	                 "punishments": { "jail": { "punishment": "skyrim:jail", "params": { "days": 3, "skillLoss": 5 } } } } },
	                 "codes": { "s:code": { "statutes": { "s:damage": {} } } } })");
	w.ReportCrime("skyrim:assault", kWhiterun);
	ReportVandalism(w, 0);
	const auto sentence = w.Sentence(kWhiterun);
	CHECK(w.Value(sentence, "skyrim:jail", "days") == 5);
	CHECK(w.Value(sentence, "skyrim:jail", "skillLoss") == 15);
}

TEST_CASE("without a merge rule a bool is true if any is, text and forms keep the first; values fold in report order, then punishments due", "[merging]")
{
	SpecWorld w(kMixed);

	SECTION("a bool: true if any is true")
	{
		ReportVandalism(w, 1, 0);
		ReportVandalism(w, 2, 1);
		ReportVandalism(w, 3, 0);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "flag") == 1);
	}
	SECTION("text and forms: the first")
	{
		ReportVandalism(w, 1);
		ReportVandalism(w, 2);
		const auto& mixed = MixedOf(w, w.Sentence(kWhiterun));
		CHECK(std::get<std::string>(*mixed.Find("text")) == "first");
		CHECK(AsNumber(*mixed.Find("item")) == kBribery);
	}
	SECTION("in the order the incidents were reported: =total * 10 + next over 1, 2, 3 gives 123")
	{
		ReportVandalism(w, 1);
		ReportVandalism(w, 2);
		ReportVandalism(w, 3);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "n") == 123);
	}
	SECTION("then punishments due: 2 and 3 reported, with 1 due, give 231")
	{
		ReportVandalism(w, 1);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE(w.core.CurrentPunishment() == "test:mixed");
		w.Done(false);
		ReportVandalism(w, 2);
		ReportVandalism(w, 3);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "n") == 231);
	}
	SECTION("a single value stays as it is, even under an expression that would change it")
	{
		w.Law(R"x({ "punishments": { "test:mixed": { "merge": { "n": "=total + next + 100" } } } })x", true);
		ReportVandalism(w, 7);
		CHECK(w.Value(w.Sentence(kWhiterun), "test:mixed", "n") == 7);
	}
}
