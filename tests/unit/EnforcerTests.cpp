// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kOtherGuard = 0xA2;
	constexpr FormID kRavenRockGuard = 0xB1;
	constexpr FormID kWhiterunTownsman = 0xF1;
	constexpr FormID kNpcWithKeyword = 0xF2;

	Npc& AddHunter(World& a_world, FormID a_id, double a_distance = 1000.0)
	{
		return a_world.game.npcs.emplace_back(Npc{ .id = a_id, .factions = { kHunters }, .distance = a_distance });
	}

	std::string AliasKeyOf(const World& a_world, std::string_view a_encounter)
	{
		return FakeGame::Key(a_world.core.GetDefinitions().Encounter(a_encounter)->handler);
	}
}

TEST_CASE("CnP takes the lowest-order rule, in any jurisdiction, that has a usable NPC, and begins its encounter with the nearest", "[enforcers]")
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

TEST_CASE("a rule without a usable NPC is passed over, and the next one is tried", "[enforcers]")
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

TEST_CASE("a usable NPC is alive, not in combat or a scene, and not the player's follower", "[enforcers]")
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

TEST_CASE("who picks NPCs that match its faction, its keyword and its conditions", "[enforcers]")
{
	SpecWorld world;
	world.game.forms["0x801~enforcers.esp"] = kEnforcersKeyword;
	world.Law(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "who": { "faction": "0x267EA~Skyrim.esm", "keyword": "0x801~Enforcers.esp",
	    "conditions": ["Self IsGuard NONE == 1"] } } } } } })",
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

TEST_CASE("CnP begins the encounter once its alias is free, if the rule still applies", "[enforcers]")
{
	SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "ambush": { "order": 20, "who": { "faction": "0x805~CnPExampleHunters.esp" }, "encounter": "ambush:roadside" } } } } })");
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

TEST_CASE("IsEnforcerWanted is true for an NPC that a rule that applies names by faction or keyword, not conditions; false while enforcement waits", "[enforcers]")
{
	SpecWorld world;
	world.game.forms["0x801~enforcers.esp"] = kEnforcersKeyword;
	world.Law(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "marked": { "order": 20, "who": { "keyword": "0x801~Enforcers.esp", "conditions": ["Self IsGuard NONE == 1"] },
	    "encounter": "guards:arrest" } } } } })",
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

TEST_CASE("RequestEncounter begins now, with this NPC, the encounter of the lowest-order rule that applies and picks it", "[enforcers]")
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

TEST_CASE("RequestEncounter gives \"\" while enforcement waits, and works for an NPC in combat or in a scene", "[enforcers]")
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
