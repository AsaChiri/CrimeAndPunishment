// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr double kHour = 1.0 / 24.0;
	constexpr FormID kGuard = 0xA1;
	constexpr FormID kOtherGuard = 0xA2;
	constexpr FormID kRavenRockGuard = 0xB1;
	constexpr FormID kRiftGuard = 0xB2;
	constexpr FormID kHunter = 0xD1;
	constexpr FormID kVigilant = 0xC1;
	constexpr FormID kWhiterunTownsman = 0xF1;
	constexpr FormID kNpcWithKeyword = 0xF2;
	constexpr FormID kEnforcersKeyword = 0x09000801;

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

	Npc& AddHunter(World& a_world, FormID a_id, double a_distance = 1000.0)
	{
		return a_world.game.npcs.emplace_back(Npc{ .id = a_id, .factions = { kHunters }, .distance = a_distance });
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

	std::string AliasKeyOf(const World& a_world, std::string_view a_encounter)
	{
		return FakeGame::Key(a_world.core.GetDefinitions().Encounter(a_encounter)->handler);
	}

	std::string WhiterunGuardRule(std::string_view a_name, int a_order, std::string_view a_match = {})
	{
		return std::format(R"("{}": {{ "order": {}, {} "who": {{ "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1"] }}, "encounter": "guards:arrest" }})",
			a_name, a_order, a_match.empty() ? std::string() : std::format(R"("match": {},)", a_match));
	}

	void AddWhiterunRules(World& a_world, std::string_view a_rules)
	{
		a_world.Law(std::format(R"({{ "enforcement": {{ "realism:whiterun": {{ {} }} }} }})", a_rules), true);
	}
}

TEST_CASE("ENF-01: a jurisdiction uses the rule set its enforcement names; one without enforcement charges, and no rule applies to it", "[enforcement]")
{
	World world(LawFile::kRealism);
	SECTION("Whiterun, with realism:whiterun, uses kill, resisted, hunt, arrest and vigilants")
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
	SECTION("skyrim:others, without enforcement, charges incidents, and no rule applies to it")
	{
		world.ReportCrime("skyrim:murder", kEastmarch);
		CHECK(world.Charged(kEastmarch) == 1);
		CHECK(world.Rules().empty());
	}
}

TEST_CASE("ENF-04: a rule's match selects charges by crimes, statutes and the punishments they impose", "[enforcement]")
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
		SpecWorld world(R"({ "enforcement": { "s:rules": { "by_statute": { "order": 20, "match": { "statutes": ["s:assault"] },
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } })");
		world.Steal(kWhiterun, 10);
		CHECK_FALSE(world.Applies("by_statute"));
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(world.Applies("by_statute"));
	}
	SECTION("punishments: charges that impose those punishments")
	{
		SpecWorld world(R"({ "enforcement": { "s:rules": { "by_punishment": { "order": 20, "match": { "punishments": ["skyrim:jail"] },
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } })");
		world.Steal(kWhiterun, 10);
		CHECK_FALSE(world.Applies("by_punishment"));
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(world.Applies("by_punishment"));
	}
}

TEST_CASE("ENF-20: match.due selects punishments due, apart from the charge fields", "[enforcement]")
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

TEST_CASE("ENF-06: a rule without match applies to any charge or punishment due, and not when there is neither", "[enforcement]")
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

TEST_CASE("ENF-07: resisted applies for two hours after guards:resist was chosen", "[enforcement]")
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

TEST_CASE("ENF-10: arrest applies a day after the last arrest ended, and within an hour of a report", "[enforcement]")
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

TEST_CASE("ENF-14: a rule's when is tested for each charge; for a punishment due, charge.days counts from when it became due and the rest reads 0", "[enforcement]")
{
	SECTION("the rule applies if one of the charges it matches passes")
	{
		SpecWorld world(R"x({ "enforcement": { "s:rules": { "dear": { "order": 20, "match": { "crimes": ["skyrim:theft"] }, "when": "=charge.unitValue > 100",
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } })x");
		world.Steal(kWhiterun, 50);
		CHECK_FALSE(world.Applies("dear"));
		world.Steal(kWhiterun, 150);
		CHECK(world.Applies("dear"));
	}
	SECTION("for a punishment due, charge.days counts from when it became due")
	{
		SpecWorld world(R"x({ "enforcement": { "s:rules": { "late": { "order": 20, "match": { "due": ["skyrim:fine"] }, "when": "=charge.days >= 1",
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } })x");
		world.Steal(kWhiterun, 30);
		world.Advance(2);
		FailWhiterunFine(world);
		CHECK_FALSE(world.Applies("late"));
		world.Advance(1);
		CHECK(world.Applies("late"));
	}
	SECTION("for a punishment due, the rest of charge reads 0")
	{
		SpecWorld world(R"x({ "enforcement": { "s:rules": { "zero": { "order": 20, "match": { "due": ["skyrim:fine"] },
		    "when": "=charge.count == 0 and charge.unitValue == 0",
		    "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" } } } })x");
		world.Steal(kWhiterun, 30);
		FailWhiterunFine(world);
		CHECK(world.Applies("zero"));
	}
}

TEST_CASE("ENF-18: rules with equal order are taken by the jurisdiction's ID, then the rule's name", "[enforcement]")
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

TEST_CASE("CHO-01: CnP takes the lowest-order rule, in any jurisdiction, that has a usable NPC, and begins its encounter with the nearest", "[choosing]")
{
	World world(LawFile::kRealism);
	SECTION("a murderer near guards is attacked: kill (10) before arrest (30)")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(world.Rules() == std::vector<Id>{ "kill", "arrest" });
		world.game.AddGuard(kGuard, kWhiterun, 800);
		world.game.AddGuard(kOtherGuard, kWhiterun, 400);
		world.core.Update();
		CHECK(world.core.GetRunningEncounter() == "guards:attack");
		CHECK(world.core.GetJurisdiction("guards:attack") == kWhiterun);
		CHECK(world.Enforcer() == kOtherGuard);
	}
	SECTION("Raven Rock's kill (10) before Whiterun's arrest (30)")
	{
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
		world.ReportCrime("skyrim:murder", kRavenRock);
		world.game.AddGuard(kGuard, kWhiterun, 400);
		world.game.AddGuard(kRavenRockGuard, kRavenRock, 900);
		world.core.Update();
		CHECK(world.core.GetRunningEncounter() == "guards:attack");
		CHECK(world.core.GetJurisdiction("guards:attack") == kRavenRock);
		CHECK(world.Enforcer() == kRavenRockGuard);
	}
}

TEST_CASE("CHO-03: a rule without a usable NPC is passed over, and the next one is tried", "[choosing]")
{
	World world(LawFile::kRealism);
	world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(8);
	AddHunter(world, kHunter);
	SECTION("no guards loaded, a hunter loaded: hunt begins ambush:roadside")
	{
		world.core.Update();
		REQUIRE(world.Running());
		CHECK(world.core.GetRunningEncounter() == "ambush:roadside");
		CHECK(world.Running()->rule == "hunt");
		CHECK(world.Enforcer() == kHunter);
	}
	SECTION("guards loaded: kill begins guards:attack")
	{
		world.game.AddGuard(kGuard, kWhiterun);
		world.core.Update();
		REQUIRE(world.Running());
		CHECK(world.core.GetRunningEncounter() == "guards:attack");
		CHECK(world.Running()->rule == "kill");
		CHECK(world.Enforcer() == kGuard);
	}
}

TEST_CASE("CHO-04: a usable NPC is alive, not in combat or a scene, and not the player's follower", "[choosing]")
{
	SpecWorld world;
	world.game.AddGuard(kOtherGuard, kWhiterun, 900);
	SECTION("guard A at 500 in combat or in a scene, guard B at 900: B")
	{
		world.game.AddGuard(kGuard, kWhiterun, 500).available = false;
		world.Steal(kWhiterun, 10);
		CHECK(world.Enforcer() == kOtherGuard);
	}
	SECTION("a dead NPC is skipped")
	{
		world.game.AddGuard(kGuard, kWhiterun, 500).alive = false;
		world.Steal(kWhiterun, 10);
		CHECK(world.Enforcer() == kOtherGuard);
	}
	SECTION("the player's follower is skipped")
	{
		world.game.AddGuard(kGuard, kWhiterun, 500).follower = true;
		world.Steal(kWhiterun, 10);
		CHECK(world.Enforcer() == kOtherGuard);
	}
}

TEST_CASE("CHO-06: who picks NPCs that match its faction, its keyword and its conditions", "[choosing]")
{
	SpecWorld world;
	world.game.forms["0x801~enforcers.esp"] = kEnforcersKeyword;
	world.Law(R"({ "enforcement": { "s:rules": { "arrest": { "who": { "faction": "0x267EA~Skyrim.esm", "keyword": "0x801~Enforcers.esp",
	    "conditions": ["Self IsGuard NONE == 1"] } } } } })",
		true);
	world.game.AddGuard(kOtherGuard, kWhiterun, 900).factions.insert(kEnforcersKeyword);
	SECTION("an NPC outside the faction isn't picked")
	{
		world.game.AddGuard(kRiftGuard, kRift, 100).factions.insert(kEnforcersKeyword);
		world.Steal(kWhiterun, 10);
		CHECK(world.Enforcer() == kOtherGuard);
	}
	SECTION("an NPC without the keyword isn't picked")
	{
		world.game.AddGuard(kGuard, kWhiterun, 100);
		world.Steal(kWhiterun, 10);
		CHECK(world.Enforcer() == kOtherGuard);
	}
	SECTION("conditions are checked on the NPC, with the player as target")
	{
		world.game.npcs.push_back(Npc{ .id = kWhiterunTownsman, .crimeFaction = kWhiterun, .factions = { kWhiterun, kEnforcersKeyword }, .distance = 100 });
		world.Steal(kWhiterun, 10);
		CHECK(world.Enforcer() == kOtherGuard);
		const auto checkedOn = [&](FormID a_npc) {
			return std::ranges::any_of(world.game.checked, [&](const auto& a_check) {
				const auto& [texts, subject, target] = a_check;
				return texts == std::vector<std::string>{ "Self IsGuard NONE == 1" } && subject == a_npc && target == kPlayer;
			});
		};
		CHECK(checkedOn(kWhiterunTownsman));
		CHECK(checkedOn(kOtherGuard));
	}
}

TEST_CASE("CHO-08: CnP begins the encounter once its alias is free, if the rule still applies", "[choosing]")
{
	SpecWorld world(R"({ "enforcement": { "s:rules": { "ambush": { "order": 20, "who": { "faction": "0x805~Hunters.esp" }, "encounter": "ambush:roadside" } } } })");
	world.game.blockedAliases.insert(AliasKeyOf(world, "guards:arrest"));
	world.game.AddGuard(kGuard, kWhiterun);
	AddHunter(world, kHunter);
	world.Steal(kWhiterun, 10);
	SECTION("while the alias is filled, nothing begins")
	{
		CHECK(world.core.GetRunningEncounter().empty());
		CHECK(world.game.CallsOf("fill").empty());
	}
	SECTION("once it is free, the encounter begins")
	{
		world.game.blockedAliases.clear();
		world.core.Update();
		CHECK(world.core.GetRunningEncounter() == "guards:arrest");
		CHECK(world.Enforcer() == kGuard);
	}
	SECTION("unless the rule stopped applying in between")
	{
		world.core.Pardon(kWhiterun, "");
		world.game.blockedAliases.clear();
		world.core.Update();
		CHECK(world.core.GetRunningEncounter().empty());
		CHECK(world.game.CallsOf("fill").empty());
	}
}

TEST_CASE("CHO-09: IsEnforcerWanted is true for an NPC that a rule that applies names by faction or keyword, not conditions; false while enforcement waits", "[choosing]")
{
	SpecWorld world;
	world.game.forms["0x801~enforcers.esp"] = kEnforcersKeyword;
	world.Law(R"({ "enforcement": { "s:rules": { "marked": { "order": 20, "who": { "keyword": "0x801~Enforcers.esp", "conditions": ["Self IsGuard NONE == 1"] },
	    "encounter": "guards:arrest" } } } })",
		true);
	// Far away and not guards, so that no encounter begins with them.
	world.game.npcs.push_back(Npc{ .id = kWhiterunTownsman, .crimeFaction = kWhiterun, .factions = { kWhiterun }, .distance = 1e6 });
	world.game.npcs.push_back(Npc{ .id = kNpcWithKeyword, .factions = { kEnforcersKeyword }, .distance = 1e6 });
	world.game.AddGuard(kRiftGuard, kRift, 1e6).available = false;
	SECTION("no rule applies: false")
	{
		CHECK_FALSE(world.core.IsEnforcerWanted(kWhiterunTownsman));
	}
	SECTION("named by the faction of a rule that applies, whatever its conditions and wherever the NPC is")
	{
		world.Steal(kWhiterun, 10);
		CHECK(world.core.IsEnforcerWanted(kWhiterunTownsman));
	}
	SECTION("named by the keyword of a rule that applies")
	{
		world.Steal(kWhiterun, 10);
		CHECK(world.core.IsEnforcerWanted(kNpcWithKeyword));
	}
	SECTION("named only by a rule that doesn't apply: false")
	{
		world.Steal(kWhiterun, 10);
		CHECK_FALSE(world.core.IsEnforcerWanted(kRiftGuard));
	}
	SECTION("false while enforcement waits")
	{
		world.game.AddGuard(kGuard, kWhiterun);
		world.Steal(kWhiterun, 10);
		REQUIRE(world.core.GetRunningEncounter() == "guards:arrest");
		CHECK_FALSE(world.core.IsEnforcerWanted(kWhiterunTownsman));
	}
}

TEST_CASE("CHO-11: RequestEncounter begins now, with this NPC, the encounter of the lowest-order rule that applies and picks it", "[choosing]")
{
	World world(LawFile::kRealism);
	SECTION("kill (10) before arrest (30), which both pick the guard: guards:attack")
	{
		world.game.AddGuard(kGuard, kWhiterun).available = false;  // so that CnP doesn't choose it by itself
		world.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(world.core.RequestEncounter(kGuard) == "guards:attack");
		CHECK(world.core.GetRunningEncounter() == "guards:attack");
		CHECK(world.Enforcer() == kGuard);
	}
	SECTION("hunt (20), the lowest that picks a hunter: ambush:roadside")
	{
		AddHunter(world, kHunter).available = false;
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(8);
		CHECK(world.core.RequestEncounter(kHunter) == "ambush:roadside");
		CHECK(world.core.GetRunningEncounter() == "ambush:roadside");
		CHECK(world.Enforcer() == kHunter);
	}
	SECTION("\"\" if no rule that applies picks the NPC")
	{
		world.game.AddGuard(kGuard, kWhiterun).available = false;
		world.game.AddGuard(kRiftGuard, kRift).available = false;
		CHECK(world.core.RequestEncounter(kGuard).empty());
		world.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(world.core.RequestEncounter(kRiftGuard).empty());
		CHECK(world.core.GetRunningEncounter().empty());
	}
}

TEST_CASE("CHO-12: RequestEncounter gives \"\" while enforcement waits, and works for an NPC in combat or in a scene", "[choosing]")
{
	SpecWorld world;
	world.game.AddGuard(kOtherGuard, kWhiterun, 2000).available = false;
	SECTION("\"\" while an encounter runs")
	{
		world.game.AddGuard(kGuard, kWhiterun);
		world.Steal(kWhiterun, 10);
		REQUIRE(world.Enforcer() == kGuard);
		CHECK(world.core.RequestEncounter(kOtherGuard).empty());
	}
	SECTION("\"\" during custody")
	{
		world.Steal(kWhiterun, 10);
		REQUIRE(world.Custody(kWhiterun));
		CHECK(world.core.RequestEncounter(kOtherGuard).empty());
	}
	SECTION("an NPC in combat or in a scene")
	{
		world.Steal(kWhiterun, 10);
		CHECK(world.core.RequestEncounter(kOtherGuard) == "guards:arrest");
		CHECK(world.Enforcer() == kOtherGuard);
	}
}

TEST_CASE("WAIT-01: one encounter at a time, for all jurisdictions", "[waiting]")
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

TEST_CASE("WAIT-02: from submitting until custody and the punishments are over, no encounter begins for any jurisdiction", "[waiting]")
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
	REQUIRE(world.core.AcceptSentence(world.core.GetSentence({})));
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

TEST_CASE("WAIT-03: custody that ends without a sentence, and punishments that end with a failure, end the wait; charges and punishments due stay", "[waiting]")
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
		REQUIRE(world.core.AcceptSentence(world.core.GetSentence({})));
		REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
		world.Done(false);
		world.core.Update();
		CHECK(world.Fine(kWhiterun) == 40);
		CHECK(world.Total(kWhiterun, "skyrim:jail", "days") == 2);
		CHECK(world.core.GetRunningEncounter() == "guards:arrest");
	}
}
