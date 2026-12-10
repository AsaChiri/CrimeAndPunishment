// SPDX-License-Identifier: GPL-3.0-or-later
// The example mods: their law files, merged into the Vanilla law.
#include "FakeGame.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::string ExampleLaw(std::string_view a_mod, std::string_view a_file)
	{
		return Data(std::format("mods/{}/SKSE/Plugins/CrimeAndPunishment/Laws/{}.json", a_mod, a_file));
	}

	// The Vanilla law with example-vigilants merged in, and a Vigilant who sees the player.
	struct VigilantsWorld : World
	{
		VigilantsWorld()
		{
			const auto error = core.ImportLawFile(ExampleLaw("ExampleVigilants", "Vigilants"), true);
			if (!error.empty()) {
				throw std::runtime_error(error);
			}
			game.npcs.push_back(Npc{ .id = 0xC1, .factions = { kVigilants }, .distance = 3000 });
		}
	};
}

TEST_CASE("example-vigilants: a Vigilant who sees the player charged with heresy begins the guards' arrest, and the hold's presenter takes the "
		  "player into custody",
	"[examples]")
{
	VigilantsWorld w;
	w.ReportCrime("talos:worship", kWhiterun);
	REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
	CHECK(w.Enforcer() == 0xC1);
	CHECK(w.core.SubmitTo(0xC1));
	CHECK(w.core.GetCustody() == "guards:conversation");
	CHECK(w.core.GetJurisdiction(w.core.GetCustody()) == kWhiterun);
}

TEST_CASE("example-vigilants: heresy is fined 500 gold, with confiscation, in the holds and the Reach", "[examples]")
{
	for (const auto hold : { kWhiterun, kReach }) {
		CAPTURE(hold);
		VigilantsWorld w;
		w.ReportCrime("talos:worship", hold);
		const auto sentence = w.Sentence(hold);
		CHECK(w.core.GetSentenceValue(sentence, "skyrim:fine", "gold") == 500);
		CHECK(Has(w.core.GetPunishments(sentence), "skyrim:confiscation"));
	}
}

TEST_CASE("example-vigilants: a Vigilant doesn't come for other crimes, nor without seeing the player, and the hold's guards come first", "[examples]")
{
	VigilantsWorld w;
	SECTION("a theft: no")
	{
		w.Necklace();
		CHECK(w.core.GetRunningEncounter().empty());
	}
	SECTION("not seeing the player: no")
	{
		w.game.npcs.back().seesPlayer = false;
		w.ReportCrime("talos:worship", kWhiterun);
		CHECK(w.core.GetRunningEncounter().empty());
	}
	SECTION("a guard within 4000 units: the guard")
	{
		w.game.AddGuard(0xA1, kWhiterun, 3500);
		w.ReportCrime("talos:worship", kWhiterun);
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		CHECK(w.Enforcer() == 0xA1);
	}
}

namespace
{
	// The Vanilla law with example-ambush merged in, and a hunter of example-hunters far from the player; no guard is near.
	struct AmbushWorld : World
	{
		AmbushWorld()
		{
			const auto error = core.ImportLawFile(ExampleLaw("ExampleAmbush", "Ambush"), true);
			if (!error.empty()) {
				throw std::runtime_error(error);
			}
			game.npcs.push_back(Npc{ .id = kHunter, .factions = { kHunters }, .distance = 3000 });
		}
	};
}

TEST_CASE("example-ambush: a hunter of example-hunters ambushes the player charged with a murder for a week; fighting and running can be "
		  "chosen",
	"[examples]")
{
	AmbushWorld w;
	const double day = w.game.now;
	w.ReportCrime("skyrim:murder", kWinterhold);
	w.game.now = day + 6.9;
	w.core.Update();
	CHECK(w.core.GetRunningEncounter().empty());
	w.game.now = day + 7;
	w.core.Update();
	REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
	CHECK(w.Enforcer() == kHunter);
	CHECK(w.core.GetResponses("ambush:roadside") == std::vector<Id>{ "ambush:fight", "ambush:run" });
}

TEST_CASE("example-ambush: once an ambush ends, the hunters come again a day later", "[examples]")
{
	AmbushWorld w;
	w.ReportCrime("skyrim:murder", kWinterhold);
	w.Advance(7);
	REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
	w.core.CancelEncounter("ambush:roadside");
	const double ended = w.game.now;
	w.game.now = ended + 0.9;
	w.core.Update();
	CHECK(w.core.GetRunningEncounter().empty());
	w.game.now = ended + 1;
	w.core.Update();
	CHECK(w.core.GetRunningEncounter() == "ambush:roadside");
}

TEST_CASE("example-ambush: the gang is as large as the murders charged, from one up to five", "[examples]")
{
	for (const auto [murders, gang] : { std::pair{ 1, 1 }, std::pair{ 3, 3 }, std::pair{ 7, 5 } }) {
		CAPTURE(murders);
		AmbushWorld w;
		for (int i = 0; i < murders; ++i) {
			w.ReportCrime("skyrim:murder", kWinterhold);
		}
		w.Advance(7);
		REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
		CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == gang);
	}
}

namespace
{
	// What example-war's script does when the siege of Whiterun begins and ends (mods/ExampleWar/Source/Scripts/CnPExampleWarScript.psc).
	constexpr std::string_view kWhiterunTheft = "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft";
	constexpr std::string_view kMartialTheft = "/jurisdictions/skyrim:whiterun/statutes/war:theft";
	constexpr std::string_view kTripled =
		R"x({ "punishments": { "fine": { "params": { "gold": "=max(1, floor(incident.count * incident.unitValue * 1.5))" } } } })x";

	std::string SiegeBegins(World& a_world)
	{
		const auto statute = a_world.core.GetLaw(kWhiterunTheft);
		REQUIRE_FALSE(statute.empty());
		REQUIRE(a_world.core.GetLaw(kMartialTheft).empty());
		REQUIRE(a_world.core.SetLaw(kMartialTheft, statute).empty());
		REQUIRE(a_world.core.PatchLaw(kMartialTheft, kTripled).empty());
		REQUIRE(a_world.core.SetLaw(kWhiterunTheft, "null").empty());
		return statute;
	}

	void SiegeEnds(World& a_world, const std::string& a_before)
	{
		if (!a_world.core.GetLaw(kMartialTheft).empty() && a_world.core.GetLaw(kWhiterunTheft).empty()) {
			REQUIRE(a_world.core.SetLaw(kWhiterunTheft, a_before).empty());
			REQUIRE(a_world.core.SetLaw(kMartialTheft, "null").empty());
		}
	}
}

TEST_CASE("example-war: during the siege, war:theft, a copy of Whiterun's theft statute with its fine tripled, takes theft's place among Whiterun's "
		  "statutes, and the other holds keep theirs",
	"[examples]")
{
	World w;
	SiegeBegins(w);
	w.Necklace();
	w.ReportCrime("skyrim:theft", kRift, Theft(1, 300));
	CHECK(w.Fine(kWhiterun) == 450);
	CHECK(w.Fine(kRift) == 150);
	CHECK_FALSE(w.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/vanilla:murder").empty());
	CHECK(w.core.GetLaw(kWhiterunTheft).empty());
	CHECK_FALSE(w.core.GetLaw("/jurisdictions/skyrim:rift/statutes/vanilla:theft").empty());
	CHECK(w.core.GetLaw("/jurisdictions/skyrim:rift/statutes/war:theft").empty());
}

TEST_CASE("example-war: when the siege ends, Whiterun's theft statute is put back and war:theft removed, unless the player has changed either since",
	"[examples]")
{
	World w;
	const auto before = SiegeBegins(w);

	SECTION("the player hasn't changed them")
	{
		SiegeEnds(w, before);
		CHECK(w.core.GetLaw(kWhiterunTheft) == before);
		CHECK(w.core.GetLaw(kMartialTheft).empty());
		w.Necklace();
		CHECK(w.Fine(kWhiterun) == 150);
	}

	SECTION("the player has put a theft statute back since: it stays, with war:theft")
	{
		REQUIRE(w.core.SetLaw(kWhiterunTheft, before).empty());
		REQUIRE(w.core.PatchLaw(kWhiterunTheft, R"({ "punishments": { "fine": { "params": { "gold": 7 } } } })").empty());
		const auto theirs = w.core.GetLaw(kWhiterunTheft);
		SiegeEnds(w, before);
		CHECK(w.core.GetLaw(kWhiterunTheft) == theirs);
		CHECK_FALSE(w.core.GetLaw(kMartialTheft).empty());
	}

	SECTION("the player has taken war:theft out since: theft isn't put back")
	{
		REQUIRE(w.core.SetLaw(kMartialTheft, "null").empty());
		SiegeEnds(w, before);
		CHECK(w.core.GetLaw(kWhiterunTheft).empty());
		CHECK(w.core.GetLaw(kMartialTheft).empty());
	}
}

namespace
{
	// The Vanilla law with example-magistrate merged in.
	struct MagistrateWorld : World
	{
		MagistrateWorld()
		{
			const auto error = core.ImportLawFile(ExampleLaw("ExampleMagistrate", "Magistrate"), true);
			if (!error.empty()) {
				throw std::runtime_error(error);
			}
		}
	};
}

TEST_CASE("example-magistrate: the player who submits in Whiterun is in the court's custody, which sits before the Jarl's throne; the other holds keep "
		  "the guards' conversation",
	"[examples]")
{
	MagistrateWorld w;
	w.Necklace();
	REQUIRE(w.Custody(kWhiterun));
	CHECK(w.core.GetCustody() == "magistrate:court");
	CHECK(w.core.GetParamForm("magistrate:court", "courtroom") == kCourtroom);
	w.ReportCrime("skyrim:theft", kRift, Theft(1, 300));
	REQUIRE(w.Custody(kRift));
	CHECK(w.core.GetCustody() == "guards:conversation");
}

TEST_CASE("example-magistrate: fleeing the court is fined 100 in Whiterun, where the court sits, and not charged in the other holds", "[examples]")
{
	MagistrateWorld w;
	w.ReportCrime("magistrate:flight", kWhiterun);
	w.ReportCrime("magistrate:flight", kReach);
	CHECK(w.Fine(kWhiterun) == 100);
	CHECK(w.Charged(kReach) == 0);
}

TEST_CASE("example-magistrate: the court's mercy, for a Speech of 50, halves the fine", "[examples]")
{
	MagistrateWorld w;
	w.Necklace();
	REQUIRE(w.Custody(kWhiterun));
	const auto sentence = w.core.GetSentence();
	w.game.actorValues[{ kPlayer, "speechcraft" }] = 49;
	CHECK(w.core.ApplyModifier(sentence, "magistrate:mercy") == 0);
	w.game.actorValues[{ kPlayer, "speechcraft" }] = 50;
	const auto merciful = w.core.ApplyModifier(sentence, "magistrate:mercy");
	REQUIRE(merciful != 0);
	CHECK(w.core.GetSentenceValue(sentence, "skyrim:fine", "gold") == 150);
	CHECK(w.core.GetSentenceValue(merciful, "skyrim:fine", "gold") == 75);
}

namespace
{
	constexpr FormID kRaiseZombie = 0x65BD6;  // ReanimateFFAimed0, Skyrim.esm: Raise Zombie's effect, a Novice spell
	constexpr FormID kDreadZombie = 0x16C3D;  // ReanimateFFTargetActor75: Dread Zombie's, an Expert spell

	// The Vanilla law with example-cpp's merged in, and necromancy.skill as its DLL gives it for these two effects.
	struct NecromancyWorld : World
	{
		NecromancyWorld()
		{
			static const bool registered = RegisterExprFunction("necromancy.skill", [](const std::vector<double>& a_args, const ExprContext&) {
				return !a_args.empty() && a_args[0] == static_cast<double>(kDreadZombie) ? 75.0 : 0.0;
			});
			if (!registered) {
				throw std::runtime_error("necromancy.skill is taken");
			}
			const auto error = core.ImportLawFile(ExampleLaw("ExampleCpp", "Necromancy"), true);
			if (!error.empty()) {
				throw std::runtime_error(error);
			}
		}

		void Raise(FormID a_jurisdiction, FormID a_effect)
		{
			Params fields;
			fields.Set("effect", static_cast<double>(a_effect));
			ReportCrime("necromancy:raising", a_jurisdiction, fields);
		}
	};
}

TEST_CASE("example-cpp: raising the dead is fined 100, and 4 more for each skill level the spell needs, in the holds and the Reach", "[examples]")
{
	NecromancyWorld w;
	w.Raise(kWhiterun, kRaiseZombie);
	w.Raise(kReach, kDreadZombie);
	CHECK(w.Fine(kWhiterun) == 100);
	CHECK(w.Fine(kReach) == 400);
}
