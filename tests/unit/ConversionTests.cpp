// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeGame.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr std::string_view kAssaultJail5Fine100 = R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:assault": { "punishments": {
	    "fine": { "params": { "gold": 100 } }, "cell": { "punishment": "skyrim:jail", "params": { "days": 5 } } } } } } } })";

	std::uint32_t AssaultSentence(World& a_world, std::string_view a_patch)
	{
		a_world.Law(a_patch, true);
		a_world.ReportCrime("skyrim:assault", kWhiterun);
		return a_world.Sentence(kWhiterun);
	}

	double JailDaysForServingFine(double a_fineGold)
	{
		World world(LawFile::kRealism);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, a_fineGold * 2));  // fined half its value
		return ValueOf(world, world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0), "skyrim:jail", "days");
	}
}

TEST_CASE("GetConversions gives a punishment's conversions, and nothing for one without", "[conversions]")
{
	PunishmentWorld world;
	world.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:vandalism": { "match": { "crimes": ["test:vandalism"] }, "punishments": {
	                   "m": { "punishment": "test:mixed" }, "death": { "punishment": "test:execution" } } } } } },
	               "punishments": { "test:execution": { "order": 50 } } })",
		true);
	world.Necklace();
	Vandalism(world, kWhiterun, 1);
	const auto sentence = world.Sentence(kWhiterun);

	SECTION("skyrim:fine: serve")
	{
		CHECK(world.core.GetConversions(sentence, "skyrim:fine") == std::vector<Id>{ "serve" });
	}
	SECTION("skyrim:confiscation: none")
	{
		CHECK(world.core.GetConversions(sentence, "skyrim:confiscation").empty());
	}
	SECTION("a punishment with no entry in /punishments: none")
	{
		CHECK(world.core.GetConversions(sentence, "test:mixed").empty());
	}
	SECTION("execution: none, and it stays execution")
	{
		CHECK(world.core.GetConversions(sentence, "test:execution").empty());
		CHECK(Has(world.core.GetPunishments(sentence), "test:execution"));
	}
}

TEST_CASE("serving a fine of 150 with confiscation gives 1 day of jail with skillLoss 15, and confiscation, and no fine", "[conversions]")
{
	World world(LawFile::kRealism);
	world.Necklace();
	const auto served = world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0);
	CHECK(world.core.GetPunishments(served) == std::vector<Id>{ "skyrim:confiscation", "skyrim:jail" });
	CHECK(ValueOf(world, served, "skyrim:jail", "days") == 1);
	CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == 15);
}

TEST_CASE("serve gives clamp(1, trunc(gold / 100), 7) days", "[conversions]")
{
	SECTION("fine 50: 1 day")
	{
		CHECK(JailDaysForServingFine(50) == 1);
	}
	SECTION("fine 150: 1 day")
	{
		CHECK(JailDaysForServingFine(150) == 1);
	}
	SECTION("fine 250: 2 days")
	{
		CHECK(JailDaysForServingFine(250) == 2);
	}
	SECTION("fine 1000: 7 days")
	{
		CHECK(JailDaysForServingFine(1000) == 7);
	}
}

TEST_CASE("buying off 2 of 5 days of jail gives 3 days of jail and a fine of 400", "[conversions]")
{
	World world(LawFile::kRealism);
	const auto bought = world.core.Convert(AssaultSentence(world, kAssaultJail5), "skyrim:jail", "buy_off", 2);
	CHECK(ValueOf(world, bought, "skyrim:jail", "days") == 3);
	CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 400);
}

TEST_CASE("Convert returns a new sentence and leaves the one it was given unchanged", "[conversions]")
{
	World world(LawFile::kRealism);
	world.Necklace();
	const auto sentence = world.Sentence(kWhiterun);
	const auto served = world.core.Convert(sentence, "skyrim:fine", "serve", 0);
	CHECK(served != 0);
	CHECK(served != sentence);
	CHECK(world.core.GetPunishments(sentence) == std::vector<Id>{ "skyrim:confiscation", "skyrim:fine" });
	CHECK(ValueOf(world, sentence, "skyrim:fine", "gold") == 150);
}

TEST_CASE("what a conversion gives merges with that punishment: a fine of 100 and a buy-off of 2 days give a fine of 500", "[conversions]")
{
	World world(LawFile::kRealism);
	const auto bought = world.core.Convert(AssaultSentence(world, kAssaultJail5Fine100), "skyrim:jail", "buy_off", 2);
	CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 500);
}

TEST_CASE("modifiers apply before conversions: the guild halves the fine to 75, and serving that gives 1 day with skillLoss 7", "[conversions]")
{
	World world(LawFile::kRealism);
	world.game.globals[kTGWhiterun] = 1;
	world.Necklace();
	const auto halved = world.Sentence(kWhiterun, { "vanilla:guild_influence" });
	CHECK(ValueOf(world, halved, "skyrim:fine", "gold") == 75);
	const auto served = world.core.Convert(halved, "skyrim:fine", "serve", 0);
	CHECK(ValueOf(world, served, "skyrim:jail", "days") == 1);
	CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == 7);
}

TEST_CASE("a partial conversion splits params merged by sum in proportion, and keeps the others whole on both sides", "[conversions]")
{
	World world(LawFile::kRealism);
	constexpr std::string_view kPatch = R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:assault": { "punishments": {
	                                         "fine": null, "cell": { "punishment": "skyrim:jail", "params": { "days": 5, "skillLoss": 10 } } } } } } },
	                                     "punishments": { "skyrim:jail": { "conversions": { "buy_off": { "params": { "gold": "=from.skillLoss" } } } } } })";

	SECTION("skillLoss merged by sum: 6 stays, and from.skillLoss is 4")
	{
		const auto bought = world.core.Convert(AssaultSentence(world, kPatch), "skyrim:jail", "buy_off", 2);
		CHECK(ValueOf(world, bought, "skyrim:jail", "days") == 3);
		CHECK(ValueOf(world, bought, "skyrim:jail", "skillLoss") == 6);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 4);
	}
	SECTION("skillLoss merged by max: 10 stays, and from.skillLoss is 10")
	{
		world.Law(kPatch, true);
		const auto bought = world.core.Convert(AssaultSentence(world, R"({ "punishments": { "skyrim:jail": { "merge": { "skillLoss": "max" } } } })"),
			"skyrim:jail", "buy_off", 2);
		CHECK(ValueOf(world, bought, "skyrim:jail", "days") == 3);
		CHECK(ValueOf(world, bought, "skyrim:jail", "skillLoss") == 10);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 10);
	}
}

TEST_CASE("a conversion reads the merged punishment as params, and the part converted as from", "[conversions]")
{
	World world(LawFile::kRealism);

	SECTION("from.gold is 150 in serve")
	{
		world.Law(R"({ "punishments": { "skyrim:fine": { "conversions": { "serve": { "params": { "skillLoss": "=from.gold" } } } } } })", true);
		world.Necklace();
		const auto served = world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0);
		CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == 150);
	}
	SECTION("from.days is 2 in a partial buy_off of 2 days")
	{
		world.Law(R"({ "punishments": { "skyrim:jail": { "conversions": { "buy_off": { "params": { "gold": "=from.days" } } } } } })", true);
		const auto bought = world.core.Convert(AssaultSentence(world, kAssaultJail5), "skyrim:jail", "buy_off", 2);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 2);
	}
	SECTION("params.days is the merged jail of two assaults, 10, in a buy_off of 2 days")
	{
		world.Law(R"({ "punishments": { "skyrim:jail": { "conversions": { "buy_off": { "params": { "gold": "=params.days" } } } } } })", true);
		world.ReportCrime("skyrim:assault", kWhiterun);
		const auto bought = world.core.Convert(AssaultSentence(world, kAssaultJail5), "skyrim:jail", "buy_off", 2);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 10);
	}
}

TEST_CASE("an amount above what there is, or of 0 or less, converts all; on a whole conversion the amount is ignored", "[conversions]")
{
	World world(LawFile::kRealism);
	auto buyOffAll = [&](double a_amount) {
		const auto bought = world.core.Convert(AssaultSentence(world, kAssaultJail5), "skyrim:jail", "buy_off", a_amount);
		CHECK_FALSE(Has(world.core.GetPunishments(bought), "skyrim:jail"));
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 1000);
	};

	SECTION("9 days, more than there are")
	{
		buyOffAll(9);
	}
	SECTION("0")
	{
		buyOffAll(0);
	}
	SECTION("-1")
	{
		buyOffAll(-1);
	}
	SECTION("an amount on serve, a whole conversion, is ignored: the whole fine of 150 is served")
	{
		world.Necklace();
		const auto served = world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 50);
		CHECK_FALSE(Has(world.core.GetPunishments(served), "skyrim:fine"));
		CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == 15);
	}
}

TEST_CASE("only what didn't come from a conversion can be converted; what remains after a partial conversion can be again", "[conversions]")
{
	World world(LawFile::kRealism);

	SECTION("the jail that serve gave can't be bought off")
	{
		world.Necklace();
		const auto served = world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0);
		CHECK_FALSE(Has(world.core.GetConversions(served, "skyrim:jail"), "buy_off"));
	}
	SECTION("a buy-off fine of 400 merged with a fine of 100: serve converts the 100 only")
	{
		const auto bought = world.core.Convert(AssaultSentence(world, kAssaultJail5Fine100), "skyrim:jail", "buy_off", 2);
		REQUIRE(ValueOf(world, bought, "skyrim:fine", "gold") == 500);
		const auto served = world.core.Convert(bought, "skyrim:fine", "serve", 0);
		CHECK(ValueOf(world, served, "skyrim:fine", "gold") == 400);
		CHECK(ValueOf(world, served, "skyrim:jail", "days") == 3 + 1);
		CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == std::trunc(100.0 / 10));
	}
	SECTION("the 3 days left after buying off 2 can be bought off")
	{
		const auto bought = world.core.Convert(AssaultSentence(world, kAssaultJail5Fine100), "skyrim:jail", "buy_off", 2);
		CHECK(Has(world.core.GetConversions(bought, "skyrim:jail"), "buy_off"));
		const auto again = world.core.Convert(bought, "skyrim:jail", "buy_off", 0);
		CHECK_FALSE(Has(world.core.GetPunishments(again), "skyrim:jail"));
		CHECK(ValueOf(world, again, "skyrim:fine", "gold") == 100 + 400 + 600);
	}
}

TEST_CASE("a conversion whose when is false isn't available: no buying off while there is a murder charge", "[conversions]")
{
	World world(LawFile::kRealism);
	world.ReportCrime("skyrim:murder", kWhiterun);
	const auto sentence = world.Sentence(kWhiterun);
	CHECK_FALSE(Has(world.core.GetConversions(sentence, "skyrim:jail"), "buy_off"));
	CHECK(world.core.Convert(sentence, "skyrim:jail", "buy_off", 0) == 0);
}
