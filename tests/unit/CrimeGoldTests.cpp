// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

using namespace cnp;
using namespace cnp::test;

namespace
{
	CrimeGoldAnswer GoldOf(const World& a_world, FormID a_faction)
	{
		return a_world.core.GetCrimeGold(a_faction);
	}

	double WhiterunGoldAfterNecklace(std::string_view a_lawPatch)
	{
		SpecWorld world(a_lawPatch);
		world.Necklace();
		return GoldOf(world, kWhiterun).Total();
	}
}

TEST_CASE("the non-violent part is 1 while the jurisdiction has non-violent charges or punishments due, otherwise 0", "[crime-gold]")
{
	SpecWorld world;

	SECTION("the Necklace: 1")
	{
		world.Necklace();
		CHECK(GoldOf(world, kWhiterun).nonviolent == 1);
	}
	SECTION("a failed fine of 25 due alone: 1")
	{
		world.DueFine(kWhiterun, 25);
		REQUIRE(world.Charged(kWhiterun) == 0);
		CHECK(GoldOf(world, kWhiterun).nonviolent == 1);
	}
	SECTION("nothing charged or due: 0")
	{
		world.Necklace();
		world.Settle(kWhiterun);
		CHECK(GoldOf(world, kWhiterun).nonviolent == 0);
	}
}

TEST_CASE("the violent part is 1 while there is a violent charge, and crime gold is the two parts together", "[crime-gold]")
{
	SpecWorld world;
	world.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("a theft and an assault: violent 1, non-violent 1, crime gold 2")
	{
		world.Necklace();
		const auto gold = GoldOf(world, kWhiterun);
		CHECK(gold.violent == 1);
		CHECK(gold.nonviolent == 1);
		CHECK(gold.Total() == 2);
	}
	SECTION("an assault alone: violent 1, non-violent 0, crime gold 1")
	{
		const auto gold = GoldOf(world, kWhiterun);
		CHECK(gold.violent == 1);
		CHECK(gold.nonviolent == 0);
		CHECK(gold.Total() == 1);
	}
}

TEST_CASE("the punishments don't change crime gold: the Necklace gives 1 whatever its statute imposes", "[crime-gold]")
{
	SECTION("only 2 days of skyrim:jail")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": {
		                         "fine": null, "goods": null, "cell": { "punishment": "skyrim:jail", "params": { "days": 2 } } } } } } } })") == 1);
	}
	SECTION("only a second fine with cnp:fine, realism:penalty")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": {
		                         "fine": null, "goods": null, "penalty": { "punishment": "realism:penalty", "params": { "gold": 150 } } } } } } } })") == 1);
	}
	SECTION("no punishment: every entry's when is false")
	{
		CHECK(WhiterunGoldAfterNecklace(
				  R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": { "when": "=false" }, "goods": { "when": "=false" } } } } } } })") == 1);
	}
	SECTION("a fine of 150")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": 150 } } } } } } } })") == 1);
	}
	SECTION("a fine of 5000")
	{
		CHECK(WhiterunGoldAfterNecklace(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": 5000 } } } } } } } })") == 1);
	}
}

TEST_CASE("a crime faction the law gives no jurisdiction has crime gold 0: what it had due goes with its jurisdiction", "[crime-gold]")
{
	SECTION("the law loses Whiterun's jurisdiction, which had a fine due")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 25);
		REQUIRE(world.Try(R"({ "jurisdictions": { "s:whiterun": null } })").empty());
		CHECK(PunishmentsDue(world, kWhiterun).empty());
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
	}
	SECTION("the empty law: every faction, with charges or punishments due")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 25);
		world.ReportCrime("skyrim:assault", kRift);
		REQUIRE(world.core.ImportLaw(Json::object(), false).empty());
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
		CHECK(GoldOf(world, kRift).Total() == 0);
	}
	SECTION("the empty law from the start")
	{
		World world(LawFile::kNone);
		world.Necklace();
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
	}
}

// The engine reports a crime on its AI threads, and alarmed actors ask about crime gold before the main thread records it.
TEST_CASE("a report counts in crime gold at once, from any thread, until it is recorded; then its charges decide", "[crime-gold]")
{
	const auto reportFromAnotherThread = [](World& a_world, Report a_report) {
		std::thread([&] { a_world.core.QueueReport(std::move(a_report)); }).join();
	};
	SECTION("an assault in Whiterun: wanted at once, and violent once it is charged")
	{
		SpecWorld world;
		reportFromAnotherThread(world, { .crime = "skyrim:assault", .jurisdiction = kWhiterun });
		CHECK(GoldOf(world, kWhiterun).Total() == 1);
		CHECK(GoldOf(world, kRift).Total() == 0);
		world.core.Flush();
		CHECK(GoldOf(world, kWhiterun).violent == 1);
		CHECK(GoldOf(world, kWhiterun).nonviolent == 0);
	}
	SECTION("a theft no statute charges: wanted until it is recorded")
	{
		SpecWorld world;
		REQUIRE(world.Try(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": "=false" } } } } })").empty());
		reportFromAnotherThread(world, { .crime = "skyrim:theft", .jurisdiction = kWhiterun, .fields = Theft(1, 300) });
		CHECK(GoldOf(world, kWhiterun).Total() == 1);
		world.core.Flush();
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
	}
	SECTION("a crime faction the law gives no jurisdiction: 0 throughout")
	{
		World world(LawFile::kNone);
		reportFromAnotherThread(world, { .crime = "skyrim:assault", .jurisdiction = kWhiterun });
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
		world.core.Flush();
		CHECK(GoldOf(world, kWhiterun).Total() == 0);
	}
}

TEST_CASE("a report naming only its victim counts at once in the jurisdiction of the victim's crime faction", "[crime-gold]")
{
	SpecWorld world;
	world.game.victimFactions[kVictim] = kWhiterun;
	std::thread([&] { world.core.QueueReport({ .crime = "skyrim:assault", .victim = kVictim }); }).join();
	CHECK(GoldOf(world, kWhiterun).Total() == 1);
	world.core.Flush();
	CHECK(GoldOf(world, kWhiterun).violent == 1);
	CHECK(world.core.GetIncidents(kWhiterun).size() == 1);
}

TEST_CASE("a report CnP hasn't recorded yet makes its jurisdiction read 1 only while it would read 0: what it adds is known once it is recorded", "[crime-gold]")
{
	SpecWorld world;
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(GoldOf(world, kWhiterun).violent == 1);
	REQUIRE(GoldOf(world, kWhiterun).nonviolent == 0);
	world.core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kWhiterun });
	CHECK(GoldOf(world, kWhiterun).violent == 1);
	CHECK(GoldOf(world, kWhiterun).nonviolent == 0);
	world.core.Flush();
	CHECK(GoldOf(world, kWhiterun).violent == 1);
	CHECK(GoldOf(world, kWhiterun).nonviolent == 0);
}
