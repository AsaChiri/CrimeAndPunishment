// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kVigilant = 0xC1;

	using JurisdictionRules = std::vector<std::pair<FormID, Id>>;

	JurisdictionRules ApplyingRuleIds(const World& a_world)
	{
		JurisdictionRules result;
		for (const auto& [faction, rule] : a_world.core.ApplyingRules()) {
			result.emplace_back(faction, rule->id);
		}
		return result;
	}

	Npc& FindNpc(World& a_world, FormID a_id)
	{
		const auto it = std::ranges::find(a_world.game.npcs, a_id, &Npc::id);
		REQUIRE(it != a_world.game.npcs.end());
		return *it;
	}

	// The enforcer is made busy, so that the encounter doesn't begin again with it.
	void Cancel(World& a_world)
	{
		FindNpc(a_world, a_world.Enforcer()).available = false;
		a_world.core.CancelEncounter(a_world.core.GetRunningEncounter());
	}

	void ResistAndCancel(World& a_world)
	{
		REQUIRE(a_world.core.ChooseResponse(a_world.core.GetRunningEncounter(), "guards:resist"));
		Cancel(a_world);
	}

	void LeaveMurderJailDue(World& a_world)
	{
		a_world.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(a_world.core.AcceptSentence(a_world.Sentence(kWhiterun)));
		REQUIRE(a_world.core.CurrentPunishment() == "skyrim:jail");
		a_world.Done(false);
	}

	void FailWhiterunFine(SpecWorld& a_world)
	{
		REQUIRE(a_world.core.AcceptSentence(a_world.Sentence(kWhiterun)));
		a_world.core.PunishmentDone("skyrim:confiscation", true);
		a_world.core.PunishmentDone("skyrim:fine", false);
	}

	std::string WhiterunGuardRule(std::string_view a_name, int a_order, std::string_view a_match = {})
	{
		return std::format(R"("{}": {{ "order": {}, {} "who": {{ "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1"] }}, "encounter": "guards:arrest" }})",
			a_name, a_order, a_match.empty() ? std::string() : std::format(R"("match": {},)", a_match));
	}

	void AddWhiterunRules(World& a_world, std::string_view a_rules)
	{
		a_world.Law(std::format(R"({{ "jurisdictions": {{ "skyrim:whiterun": {{ "enforcement": {{ {} }} }} }} }})", a_rules), true);
	}
}

TEST_CASE("a jurisdiction uses its own enforcement rules; one without enforcement charges, and no rule applies to it", "[enforcement]")
{
	World world(LawFile::kRealism);
	SECTION("Whiterun uses its rules kill, resisted, hunt, arrest and vigilants")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.ReportCrime("talos:worship", kWhiterun);
		world.Advance(8);
		world.game.npcs.push_back(Npc{ .id = kVigilant, .factions = { kVigilants } });
		world.core.Update();
		REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
		ResistAndCancel(world);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		CHECK(world.Rules() == std::vector<Id>{ "kill", "resisted", "hunt", "arrest", "vigilants" });
	}
	SECTION("Eastmarch, without enforcement, charges incidents, and no rule applies to it")
	{
		world.ReportCrime("skyrim:murder", kEastmarch);
		CHECK(world.Charged(kEastmarch) == 1);
		CHECK(world.Rules().empty());
	}
}

TEST_CASE("a rule without match applies to any charge or punishment due, and not when there is neither", "[enforcement]")
{
	SECTION("a charge")
	{
		SpecWorld world;
		world.Steal(kWhiterun, 10);
		CHECK(world.Applies("arrest"));
	}
	SECTION("a punishment due")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 30);
		CHECK(world.Applies("arrest"));
	}
	SECTION("neither: resisted doesn't apply, even right after guards:resist")
	{
		World world(LawFile::kRealism);
		world.game.AddGuard(kGuard, kWhiterun);
		const auto unchargedPickpocket = world.ReportCrime("skyrim:pickpocket", kWhiterun);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
		ResistAndCancel(world);
		REQUIRE(world.Applies("resisted"));
		world.core.Pardon(kWhiterun, "skyrim:theft");
		REQUIRE(world.Knows(kWhiterun, unchargedPickpocket));
		REQUIRE(world.core.StateOf(kWhiterun)->log.contains("guards:resist"));
		CHECK_FALSE(world.Applies("resisted"));
	}
}

TEST_CASE("a rule's match selects charges by crimes, statutes and the punishments they impose", "[enforcement]")
{
	SECTION("crimes: kill applies with a murder charge")
	{
		World world(LawFile::kRealism);
		world.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(world.Applies("kill"));
	}
	SECTION("crimes: kill doesn't apply with only a theft")
	{
		World world(LawFile::kRealism);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		CHECK_FALSE(world.Applies("kill"));
	}
	SECTION("statutes: charges from those statutes")
	{
		SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "by_statute": { "order": 20, "match": { "statutes": ["s:assault"] },
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } } })");
		world.Steal(kWhiterun, 10);
		CHECK_FALSE(world.Applies("by_statute"));
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(world.Applies("by_statute"));
	}
	SECTION("punishments: charges that impose those punishments")
	{
		SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "by_punishment": { "order": 20, "match": { "punishments": ["skyrim:jail"] },
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } } })");
		world.Steal(kWhiterun, 10);
		CHECK_FALSE(world.Applies("by_punishment"));
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(world.Applies("by_punishment"));
	}
}

TEST_CASE("match.due selects punishments due, apart from the charge fields", "[enforcement]")
{
	World world(LawFile::kRealism);
	AddWhiterunRules(world, WhiterunGuardRule("jailed", 50, R"({ "due": ["skyrim:jail"] })") + ", " +
								WhiterunGuardRule("both", 60, R"({ "crimes": ["skyrim:murder"], "due": ["skyrim:jail"] })"));
	SECTION("due applies while that punishment is due")
	{
		LeaveMurderJailDue(world);
		CHECK(world.Applies("jailed"));
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:jail");
		CHECK_FALSE(world.Applies("jailed"));
	}
	SECTION("due doesn't apply to a murder charge that imposes jail")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		CHECK_FALSE(world.Applies("jailed"));
	}
	SECTION("kill doesn't apply with only a jail due")
	{
		LeaveMurderJailDue(world);
		CHECK_FALSE(world.Applies("kill"));
	}
	SECTION("crimes and due together apply to a murder charge alone")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(world.Applies("both"));
	}
	SECTION("crimes and due together apply to a jail due alone")
	{
		LeaveMurderJailDue(world);
		CHECK(world.Applies("both"));
	}
}

TEST_CASE("a rule's when is tested for each charge; for a punishment due, charge.days counts from when it became due and the rest reads 0", "[enforcement]")
{
	SECTION("the rule applies if one of the charges it matches passes")
	{
		SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "dear": { "order": 20, "match": { "crimes": ["skyrim:theft"] }, "when": "=charge.unitValue > 100",
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } } })x");
		world.Steal(kWhiterun, 50);
		CHECK_FALSE(world.Applies("dear"));
		world.Steal(kWhiterun, 150);
		CHECK(world.Applies("dear"));
	}
	SECTION("for a punishment due, charge.days counts from when it became due")
	{
		SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "late": { "order": 20, "match": { "due": ["skyrim:fine"] }, "when": "=charge.days >= 1",
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } } })x");
		world.Steal(kWhiterun, 30);
		world.Advance(2);
		FailWhiterunFine(world);
		CHECK_FALSE(world.Applies("late"));
		world.Advance(1);
		CHECK(world.Applies("late"));
	}
	SECTION("for a punishment due, the rest of charge reads 0")
	{
		SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "zero": { "order": 20, "match": { "due": ["skyrim:fine"] },
		    "when": "=charge.count == 0 and charge.unitValue == 0",
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } } })x");
		world.Steal(kWhiterun, 30);
		FailWhiterunFine(world);
		CHECK(world.Applies("zero"));
	}
}

TEST_CASE("resisted applies for two hours after guards:resist was chosen", "[enforcement]")
{
	World world(LawFile::kRealism);
	const auto resisted = [&] {
		world.game.AddGuard(kGuard, kWhiterun);
		world.ReportCrime("skyrim:assault", kWhiterun);
		REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
		ResistAndCancel(world);
	};
	SECTION("chosen 1 hour ago: it applies")
	{
		resisted();
		world.Advance(kHour);
		CHECK(world.Applies("resisted"));
	}
	SECTION("chosen 3 hours ago: it doesn't")
	{
		resisted();
		world.Advance(3 * kHour);
		CHECK_FALSE(world.Applies("resisted"));
	}
	SECTION("never chosen: it doesn't")
	{
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK_FALSE(world.Applies("resisted"));
	}
}

TEST_CASE("arrest applies a day after the last arrest ended, and within an hour of a report", "[enforcement]")
{
	World world(LawFile::kRealism);
	const auto arrestAndEnd = [&] {
		world.game.AddGuard(kGuard, kWhiterun);
		world.ReportCrime("skyrim:assault", kWhiterun);
		REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
		Cancel(world);
	};
	SECTION("ended 5 hours ago, with a theft reported 30 minutes ago: it applies")
	{
		arrestAndEnd();
		world.Advance(4.5 * kHour);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		world.Advance(0.5 * kHour);
		CHECK(world.Applies("arrest"));
	}
	SECTION("ended 5 hours ago, with the theft reported 2 hours ago: it doesn't")
	{
		arrestAndEnd();
		world.Advance(3 * kHour);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		world.Advance(2 * kHour);
		CHECK_FALSE(world.Applies("arrest"));
	}
	SECTION("ended 25 hours ago: it applies")
	{
		arrestAndEnd();
		world.Advance(25 * kHour);
		CHECK(world.Applies("arrest"));
	}
	SECTION("no arrest ever: it applies")
	{
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.Advance(2 * kHour);
		CHECK(world.Applies("arrest"));
	}
}

TEST_CASE("rules with equal order are taken by the jurisdiction's ID, then the rule's name", "[enforcement]")
{
	World world(LawFile::kRealism);
	SECTION("both at 30: skyrim:raven_rock's arrest before skyrim:whiterun's")
	{
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		world.ReportCrime("skyrim:theft", kRavenRock, Theft(1, 300));
		CHECK(ApplyingRuleIds(world) == JurisdictionRules{ { kRavenRock, "arrest" }, { kWhiterun, "arrest" } });
	}
	SECTION("a_arrest before b_arrest, written b_arrest first")
	{
		AddWhiterunRules(world, WhiterunGuardRule("b_arrest", 30) + ", " + WhiterunGuardRule("a_arrest", 30));
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		CHECK(ApplyingRuleIds(world) == JurisdictionRules{ { kWhiterun, "a_arrest" }, { kWhiterun, "arrest" }, { kWhiterun, "b_arrest" } });
	}
	SECTION("a_arrest before b_arrest, b_arrest merged first")
	{
		AddWhiterunRules(world, WhiterunGuardRule("b_arrest", 30));
		AddWhiterunRules(world, WhiterunGuardRule("a_arrest", 30));
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		CHECK(ApplyingRuleIds(world) == JurisdictionRules{ { kWhiterun, "a_arrest" }, { kWhiterun, "arrest" }, { kWhiterun, "b_arrest" } });
	}
}

TEST_CASE("one encounter at a time, for all jurisdictions", "[enforcement]")
{
	SpecWorld world;
	world.game.AddGuard(kGuard, kWhiterun);
	world.game.AddGuard(kRiftGuard, kRift);
	world.Steal(kWhiterun, 10);
	REQUIRE(world.core.GetJurisdiction(world.core.GetRunningEncounter()) == kWhiterun);
	world.Steal(kRift, 10);
	world.core.Update();
	CHECK(world.game.CallsOf("fill").size() == 1);
	CHECK(world.core.GetJurisdiction(world.core.GetRunningEncounter()) == kWhiterun);
}

TEST_CASE("from submitting until custody and the punishments are over, no encounter begins for any jurisdiction", "[enforcement]")
{
	SpecWorld world;
	world.game.AddGuard(kGuard, kWhiterun);
	world.game.AddGuard(kRiftGuard, kRift);
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.Enforcer() == kGuard);
	REQUIRE(world.core.SubmitTo(kGuard));
	world.Steal(kRift, 10);
	world.core.Update();
	REQUIRE(world.InCustody(kWhiterun));
	CHECK(world.core.GetRunningEncounter().empty());
	REQUIRE(world.core.AcceptSentence(world.core.GetSentence()));
	world.core.Update();
	REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
	CHECK(world.core.GetRunningEncounter().empty());
	world.Done();
	world.core.Update();
	REQUIRE(world.core.CurrentPunishment() == "skyrim:jail");
	CHECK(world.core.GetRunningEncounter().empty());
	world.Done();
	world.core.Update();
	CHECK(world.core.GetRunningEncounter() == "guards:arrest");
	CHECK(world.Enforcer() == kRiftGuard);
}

TEST_CASE("custody that ends without a sentence, and punishments that end with a failure, end the wait; charges and punishments due stay", "[enforcement]")
{
	SpecWorld world;
	world.game.AddGuard(kGuard, kWhiterun);
	SECTION("the presenter ends custody: enforcement goes on, and the charges stay")
	{
		world.Steal(kWhiterun, 10);
		REQUIRE(world.core.SubmitTo(kGuard));
		world.core.EndCustody(world.core.GetCustody());
		world.core.Update();
		CHECK(world.Charged(kWhiterun) == 1);
		CHECK(world.core.GetRunningEncounter() == "guards:arrest");
	}
	SECTION("a punishment fails: enforcement goes on, and it and those after it stay due")
	{
		world.ReportCrime("skyrim:assault", kWhiterun);
		REQUIRE(world.core.SubmitTo(kGuard));
		REQUIRE(world.core.AcceptSentence(world.core.GetSentence()));
		REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
		world.Done(false);
		world.core.Update();
		CHECK(world.Fine(kWhiterun) == 40);
		CHECK(world.Total(kWhiterun, "skyrim:jail", "days") == 2);
		CHECK(world.core.GetRunningEncounter() == "guards:arrest");
	}
}
