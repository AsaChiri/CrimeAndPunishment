// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::string MergeError(World& a_world, std::string_view a_patch)
	{
		Message error;
		const auto patch = json::Parse(a_patch, error);
		return patch ? a_world.core.ImportLaw(*patch, true) : "not JSON: " + error.detail;
	}
}

TEST_CASE("the law sets params of responses, of enforcement rules for their encounter, and presenterParams; an undeclared param or a wrong type is refused", "[params]")
{
	World w(LawFile::kRealism);

	SECTION("a response's params under encounters")
	{
		CHECK(MergeError(w, R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": { "price": 60 } } } } } })").empty());
		CHECK_FALSE(MergeError(w, R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": { "cost": 60 } } } } } })").empty());
		CHECK_FALSE(MergeError(w, R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": { "price": "60" } } } } } })").empty());
	}
	SECTION("an enforcement rule's params, for its encounter")
	{
		CHECK(MergeError(w, R"({ "jurisdictions": { "skyrim:whiterun": { "enforcement": { "hunt": { "params": { "gang": 3 } } } } } })").empty());
		CHECK_FALSE(MergeError(w, R"({ "jurisdictions": { "skyrim:whiterun": { "enforcement": { "hunt": { "params": { "size": 3 } } } } } })").empty());
		CHECK_FALSE(MergeError(w, R"({ "jurisdictions": { "skyrim:whiterun": { "enforcement": { "hunt": { "params": { "gang": "two" } } } } } })").empty());
	}
	SECTION("a jurisdiction's presenterParams")
	{
		CHECK(MergeError(w, R"({ "jurisdictions": { "skyrim:whiterun": { "presenterParams": { "courtroom": "0xDD050~Skyrim.esm" } } } })").empty());
		CHECK_FALSE(MergeError(w, R"({ "jurisdictions": { "skyrim:whiterun": { "presenterParams": { "room": "0xDD050~Skyrim.esm" } } } })").empty());
		CHECK_FALSE(MergeError(w, R"({ "jurisdictions": { "skyrim:whiterun": { "presenterParams": { "courtroom": 5 } } } })").empty());
	}
}

TEST_CASE("GetParamFloat of a response's param during its encounter gives the law's value, worked out when read; 0 when unset or no running encounter has it", "[params]")
{
	World w(LawFile::kRealism);
	RealismArrest(w);
	CHECK(w.core.GetParamFloat("guards:bribe", "price") == 300);
	w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));
	CHECK(w.core.GetParamFloat("guards:bribe", "price") == 600);

	SECTION("unset")
	{
		w.Law(R"({ "encounters": { "guards:arrest": { "responses": { "guards:bribe": { "params": null } } } } })", true);
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 0);
	}
	SECTION("no running encounter has that response")
	{
		w.core.CancelEncounter("guards:arrest");
		REQUIRE(w.core.GetRunningEncounter().empty());
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 0);
	}
}

TEST_CASE("GetParamFloat of an encounter's param gives the value the rule that began it sets, worked out when read; 0 once the law drops the rule", "[params]")
{
	World w(LawFile::kRealism);
	w.game.npcs.push_back(Npc{ .id = kHunter, .factions = { kHunters } });
	w.ReportCrime("skyrim:murder", kWhiterun);
	w.Advance(7);
	REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 1);
	w.ReportCrime("skyrim:murder", kWhiterun);
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 2);
	for (int murder = 3; murder <= 6; ++murder) {
		w.ReportCrime("skyrim:murder", kWhiterun);
	}
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 5);

	w.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "enforcement": { "hunt": null } } } })", true);
	CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 0);
}

TEST_CASE("GetParamForm of the presenter's param during custody gives the custody's jurisdiction's presenterParams value", "[params]")
{
	World w(LawFile::kRealism);

	SECTION("Whiterun sets the courtroom")
	{
		w.ReportCrime("skyrim:assault", kWhiterun);
		REQUIRE(w.Custody(kWhiterun));
		REQUIRE(w.core.GetCustody() == "magistrate:court");
		CHECK(w.core.GetParamForm("magistrate:court", "courtroom") == kCourtroom);
	}
	SECTION("a jurisdiction without it: none")
	{
		w.Law(R"({ "jurisdictions": { "skyrim:haafingar": { "presenter": "magistrate:court" } } })", true);
		w.ReportCrime("skyrim:assault", kHaafingar);
		REQUIRE(w.Custody(kHaafingar));
		REQUIRE(w.core.GetCustody() == "magistrate:court");
		CHECK(w.core.GetParamForm("magistrate:court", "courtroom") == 0);
		CHECK(w.core.GetParamFloat("magistrate:court", "courtroom") == 0);
	}
}

TEST_CASE("int and bool params are read with GetParamFloat: Vanilla's moveAfterPaying in custody", "[params]")
{
	World w;

	SECTION("Whiterun: 1")
	{
		w.Necklace();
		REQUIRE(w.Custody(kWhiterun));
		CHECK(w.core.GetParamFloat("guards:conversation", "moveAfterPaying") == 1);
	}
	SECTION("the Orc strongholds: 0")
	{
		w.ReportCrime("skyrim:theft", kOrcs, Theft(1, 300));
		REQUIRE(w.Custody(kOrcs));
		CHECK(w.core.GetParamFloat("guards:conversation", "moveAfterPaying") == 0);
	}
}

TEST_CASE("responses' when and the params of encounters, responses and presenters read offender, enforcer, jurisdiction, record, the log and the charges, not incident, charge or sentence", "[params]")
{
	World w(LawFile::kRealism);
	const auto errors = [&](std::string_view a_expression) {
		return std::vector<std::string>{
			MergeError(w, std::format(R"({{ "encounters": {{ "guards:arrest": {{ "responses": {{ "guards:bribe": {{ "when": "{}" }} }} }} }} }})", a_expression)),
			MergeError(w, std::format(R"({{ "encounters": {{ "guards:arrest": {{ "responses": {{ "guards:bribe": {{ "params": {{ "price": "{}" }} }} }} }} }} }})", a_expression)),
			MergeError(w, std::format(R"({{ "jurisdictions": {{ "skyrim:whiterun": {{ "enforcement": {{ "hunt": {{ "params": {{ "gang": "{}" }} }} }} }} }} }})", a_expression)),
			MergeError(w, std::format(R"({{ "jurisdictions": {{ "skyrim:whiterun": {{ "presenterParams": {{ "courtroom": "{}" }} }} }} }})", a_expression))
		};
	};

	for (const auto* read : { "=offender.gold", "=enforcer.level", "=jurisdiction.is('skyrim:whiterun')", "=incidents('')",
			 "=record.charges('realism:theft', 30)", "=record.charges_here('skyrim:theft')", "=days_since('guards:resist')",
			 "=charges('skyrim:murder')" }) {
		INFO(read);
		for (const auto& error : errors(read)) {
			CHECK(error.empty());
		}
	}
	for (const auto* refused : { "=incident.unitValue", "=incident.days", "=charge.days", "=sentence.value('skyrim:fine', 'gold')",
			 "=sentence.has('skyrim:fine')" }) {
		INFO(refused);
		for (const auto& error : errors(refused)) {
			CHECK_FALSE(error.empty());
		}
	}
}
