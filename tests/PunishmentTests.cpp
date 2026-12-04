// SPDX-License-Identifier: GPL-3.0-or-later
// Conversions, requirements, accepting a sentence, and carrying out its punishments.
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

namespace
{
	// Under Realism, Whiterun's assault gives 5 days of jail and nothing else.
	constexpr std::string_view kJail5 = R"({ "statutes": { "realism:assault": { "punishments": {
	    "fine": null, "cell": { "punishment": "skyrim:jail", "params": { "days": 5 } } } } } })";
	// Under Realism, Whiterun's assault gives 5 days of jail and a fine of 100.
	constexpr std::string_view kJail5Fine100 = R"({ "statutes": { "realism:assault": { "punishments": {
	    "fine": { "params": { "gold": 100 } }, "cell": { "punishment": "skyrim:jail", "params": { "days": 5 } } } } } })";

	using Outcomes = std::vector<std::pair<std::string, double>>;

	bool Has(const std::vector<Id>& a_ids, std::string_view a_id)
	{
		return std::ranges::find(a_ids, Id(a_id)) != a_ids.end();
	}

	double ValueOf(const World& a_world, std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_param)
	{
		return a_world.core.GetSentenceValue(a_sentence, a_punishment, a_param);
	}

	// Merges a patch into the law, reports an assault in Whiterun, and gives Whiterun's sentence.
	std::uint32_t AssaultSentence(World& a_world, std::string_view a_patch)
	{
		a_world.Law(a_patch, true);
		a_world.ReportCrime("skyrim:assault", kWhiterun);
		return a_world.Sentence(kWhiterun);
	}

	// A test:vandalism incident in Whiterun with this damage.
	void Vandalism(World& a_world, double a_damage)
	{
		Params fields;
		fields.Set("damage", a_damage);
		a_world.ReportCrime("test:vandalism", kWhiterun, fields);
	}

	// Realism, with this file's definitions installed besides (tests/data/PunishmentTests): test:execution, test:pledge, a:fine and b:labor.
	struct PunishmentWorld : World
	{
		PunishmentWorld() :
			World(LawFile::kRealism, Installed{ .folders = { "tests/data/PunishmentTests/Definitions" } })
		{}
	};

	// Accepts Whiterun's sentence and carries out its punishments, checking that one handler is told at a time; gives the punishments in the
	// order their handlers were told.
	std::vector<std::string> CarryOut(World& a_world)
	{
		REQUIRE(a_world.core.AcceptSentence(a_world.Sentence(kWhiterun)));
		std::vector<std::string> told;
		while (!a_world.core.CurrentPunishment().empty()) {
			const auto calls = a_world.game.CallsOf("punishment");
			REQUIRE(calls.size() == told.size() + 1);
			told.push_back(calls.back().text);
			a_world.Done();
		}
		return told;
	}

	// Under the small test law (SpecLaw.h), Whiterun's sentence for an assault and a theft, accepted: confiscation, then a fine, then jail.
	void AcceptThree(SpecWorld& a_world)
	{
		a_world.ReportCrime("skyrim:assault", kWhiterun);
		a_world.Steal(kWhiterun, 10);
		REQUIRE(a_world.core.AcceptSentence(a_world.Sentence(kWhiterun)));
	}

	// The punishments due in the jurisdiction, by ID, sorted.
	std::vector<Id> DueIn(const World& a_world, FormID a_jurisdiction)
	{
		std::vector<Id> ids;
		if (const auto* state = a_world.core.StateOf(a_jurisdiction)) {
			for (const auto& due : state->due) {
				ids.push_back(due.part.punishment);
			}
		}
		std::ranges::sort(ids);
		return ids;
	}

	// Each CnP_PunishmentEnded sent: the punishment and the number.
	Outcomes Ended(const FakeGame& a_game)
	{
		Outcomes outcomes;
		for (const auto& event : a_game.events) {
			if (event.type == EventType::kPunishmentEnded) {
				outcomes.emplace_back(event.text, event.number);
			}
		}
		return outcomes;
	}

	// The last event of this type; one with the text "(none)" if none was sent.
	Event Last(const FakeGame& a_game, EventType a_type)
	{
		const auto* event = a_game.LastEvent(a_type);
		return event ? *event : Event{ .type = a_type, .text = "(none)" };
	}

	// The last call of this kind to a handler; an empty one if there was none.
	Call LastCall(const FakeGame& a_game, std::string_view a_what)
	{
		const auto calls = a_game.CallsOf(a_what);
		return calls.empty() ? Call{} : calls.back();
	}
}

// ---- Conversions ----

TEST_CASE("CNV-01: GetConversions gives a punishment's conversions, and nothing for one without", "[conversions]")
{
	PunishmentWorld world;
	world.Law(R"({ "statutes": { "realism:vandalism": { "match": { "crimes": ["test:vandalism"] }, "punishments": {
	                   "m": { "punishment": "test:mixed" }, "death": { "punishment": "test:execution" } } } },
	               "codes": { "realism:whiterun": { "statutes": { "realism:vandalism": {} } } },
	               "punishments": { "test:execution": { "order": 50 } } })",
		true);
	world.Necklace();
	Vandalism(world, 1);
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

TEST_CASE("CNV-03: serving a fine of 150 with confiscation gives 1 day of jail with skillLoss 15, and confiscation, and no fine", "[conversions]")
{
	World world(LawFile::kRealism);
	world.Necklace();
	const auto served = world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0);
	CHECK(world.core.GetPunishments(served) == std::vector<Id>{ "skyrim:confiscation", "skyrim:jail" });
	CHECK(ValueOf(world, served, "skyrim:jail", "days") == 1);
	CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == 15);
}

namespace
{
	// The days of jail that serving a fine of this gold gives, under Realism: a theft in Whiterun whose fine is that gold.
	double ServedDays(double a_gold)
	{
		World world(LawFile::kRealism);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, a_gold * 2));
		return ValueOf(world, world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0), "skyrim:jail", "days");
	}
}

TEST_CASE("CNV-04: serve gives clamp(1, trunc(gold / 100), 7) days", "[conversions]")
{
	SECTION("fine 50: 1 day")
	{
		CHECK(ServedDays(50) == 1);
	}
	SECTION("fine 150: 1 day")
	{
		CHECK(ServedDays(150) == 1);
	}
	SECTION("fine 250: 2 days")
	{
		CHECK(ServedDays(250) == 2);
	}
	SECTION("fine 1000: 7 days")
	{
		CHECK(ServedDays(1000) == 7);
	}
}

TEST_CASE("CNV-05: buying off 2 of 5 days of jail gives 3 days of jail and a fine of 400", "[conversions]")
{
	World world(LawFile::kRealism);
	const auto bought = world.core.Convert(AssaultSentence(world, kJail5), "skyrim:jail", "buy_off", 2);
	CHECK(ValueOf(world, bought, "skyrim:jail", "days") == 3);
	CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 400);
}

TEST_CASE("CNV-07: a conversion whose when is false isn't available: no buying off while there is a murder charge", "[conversions]")
{
	World world(LawFile::kRealism);
	world.ReportCrime("skyrim:murder", kWhiterun);
	const auto sentence = world.Sentence(kWhiterun);
	CHECK_FALSE(Has(world.core.GetConversions(sentence, "skyrim:jail"), "buy_off"));
	CHECK(world.core.Convert(sentence, "skyrim:jail", "buy_off", 0) == 0);
}

TEST_CASE("CNV-08: what a conversion gives merges with that punishment: a fine of 100 and a buy-off of 2 days give a fine of 500", "[conversions]")
{
	World world(LawFile::kRealism);
	const auto bought = world.core.Convert(AssaultSentence(world, kJail5Fine100), "skyrim:jail", "buy_off", 2);
	CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 500);
}

TEST_CASE("CNV-10: Convert returns a new sentence and leaves the one it was given unchanged", "[conversions]")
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

TEST_CASE("CNV-15: modifiers apply before conversions: the guild halves the fine to 75, and serving that gives 1 day with skillLoss 7", "[conversions]")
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

TEST_CASE("CNV-16: an amount above what there is, or of 0 or less, converts all; on a whole conversion the amount is ignored", "[conversions]")
{
	World world(LawFile::kRealism);
	// Buying off with this amount 5 days of jail: the jail is gone and the fine is 1000.
	auto buyOffAll = [&](double a_amount) {
		const auto bought = world.core.Convert(AssaultSentence(world, kJail5), "skyrim:jail", "buy_off", a_amount);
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

TEST_CASE("CNV-17: a partial conversion splits params merged by sum in proportion, and keeps the others whole on both sides", "[conversions]")
{
	World world(LawFile::kRealism);
	// An assault gives 5 days of jail with skillLoss 10; buying them off gives a fine of from.skillLoss.
	constexpr std::string_view kPatch = R"({ "statutes": { "realism:assault": { "punishments": {
	                                         "fine": null, "cell": { "punishment": "skyrim:jail", "params": { "days": 5, "skillLoss": 10 } } } } },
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

TEST_CASE("CNV-18: only what didn't come from a conversion can be converted; what remains after a partial conversion can be again", "[conversions]")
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
		const auto bought = world.core.Convert(AssaultSentence(world, kJail5Fine100), "skyrim:jail", "buy_off", 2);
		REQUIRE(ValueOf(world, bought, "skyrim:fine", "gold") == 500);
		const auto served = world.core.Convert(bought, "skyrim:fine", "serve", 0);
		CHECK(ValueOf(world, served, "skyrim:fine", "gold") == 400);
		CHECK(ValueOf(world, served, "skyrim:jail", "days") == 3 + 1);
		CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == 10);  // trunc(100 / 10)
	}
	SECTION("the 3 days left after buying off 2 can be bought off")
	{
		const auto bought = world.core.Convert(AssaultSentence(world, kJail5Fine100), "skyrim:jail", "buy_off", 2);
		CHECK(Has(world.core.GetConversions(bought, "skyrim:jail"), "buy_off"));
		const auto again = world.core.Convert(bought, "skyrim:jail", "buy_off", 0);
		CHECK_FALSE(Has(world.core.GetPunishments(again), "skyrim:jail"));
		CHECK(ValueOf(world, again, "skyrim:fine", "gold") == 100 + 400 + 600);
	}
}

TEST_CASE("CNV-20: a conversion reads the merged punishment as params, and the part converted as from", "[conversions]")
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
		const auto bought = world.core.Convert(AssaultSentence(world, kJail5), "skyrim:jail", "buy_off", 2);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 2);
	}
	SECTION("params.days is the merged jail of two assaults, 10, in a buy_off of 2 days")
	{
		world.Law(R"({ "punishments": { "skyrim:jail": { "conversions": { "buy_off": { "params": { "gold": "=params.days" } } } } } })", true);
		world.ReportCrime("skyrim:assault", kWhiterun);
		const auto bought = world.core.Convert(AssaultSentence(world, kJail5), "skyrim:jail", "buy_off", 2);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 10);
	}
}

// ---- Requirements ----

TEST_CASE("REQ-01: MeetsRequirement is the punishment's requires", "[requirements]")
{
	World world(LawFile::kRealism);
	world.Necklace();                                // a fine of 150
	world.ReportCrime("talos:worship", kWhiterun);   // labor
	auto meets = [&](std::string_view a_punishment) { return world.core.MeetsRequirement(world.Sentence(kWhiterun), a_punishment); };

	SECTION("skyrim:fine of 150 with 149 gold: false")
	{
		world.game.actorValues[{ kPlayer, "gold" }] = 149;
		CHECK_FALSE(meets("skyrim:fine"));
	}
	SECTION("skyrim:fine of 150 with 150 gold: true")
	{
		world.game.actorValues[{ kPlayer, "gold" }] = 150;
		CHECK(meets("skyrim:fine"));
	}
	SECTION("labor:service at Health 49: false")
	{
		world.game.actorValues[{ kPlayer, "health" }] = 49;
		CHECK_FALSE(meets("labor:service"));
	}
	SECTION("labor:service at Health 50: true")
	{
		world.game.actorValues[{ kPlayer, "health" }] = 50;
		CHECK(meets("labor:service"));
	}
	SECTION("skyrim:confiscation, without requires: true")
	{
		world.game.actorValues[{ kPlayer, "gold" }] = 0;
		world.game.actorValues[{ kPlayer, "health" }] = 0;
		CHECK(meets("skyrim:confiscation"));
	}
}

TEST_CASE("REQ-04: requires reads the sentence's values after modifiers and conversions", "[requirements]")
{
	// test:pledge requires offender.gold >= sentence.value('skyrim:fine', 'gold'); the Necklace's theft imposes it.
	PunishmentWorld world;
	world.Law(R"({ "statutes": { "realism:theft": { "punishments": { "pledge": { "punishment": "test:pledge" } } } } })", true);
	world.game.globals[kTGWhiterun] = 1;
	world.game.actorValues[{ kPlayer, "gold" }] = 80;
	world.Necklace();

	SECTION("with the fine halved by the guild, the value is 75, and 80 gold meets it")
	{
		CHECK_FALSE(world.core.MeetsRequirement(world.Sentence(kWhiterun), "test:pledge"));  // 150
		CHECK(world.core.MeetsRequirement(world.Sentence(kWhiterun, { "vanilla:guild_influence" }), "test:pledge"));
	}
	SECTION("after a buy-off of 1 day adds 200 to the halved fine, 80 gold doesn't meet it")
	{
		world.Law(kJail5, true);
		world.ReportCrime("skyrim:assault", kWhiterun);
		const auto halved = world.Sentence(kWhiterun, { "vanilla:guild_influence" });
		REQUIRE(world.core.MeetsRequirement(halved, "test:pledge"));
		CHECK_FALSE(world.core.MeetsRequirement(world.core.Convert(halved, "skyrim:jail", "buy_off", 1), "test:pledge"));
	}
}

TEST_CASE("REQ-05: a sentence whose requirement isn't met can be accepted, and the handler is told anyway", "[requirements]")
{
	World world(LawFile::kRealism);
	world.game.actorValues[{ kPlayer, "gold" }] = 10;
	world.Necklace();
	const auto sentence = world.Sentence(kWhiterun);
	REQUIRE_FALSE(world.core.MeetsRequirement(sentence, "skyrim:fine"));
	CHECK(world.core.AcceptSentence(sentence));
	world.Done();  // confiscation
	CHECK(LastCall(world.game, "punishment").text == "skyrim:fine");
}

// ---- Accepting a sentence ----

TEST_CASE("ACC-01: accepting a valid sentence settles its incidents everywhere, makes its punishments due and ends custody", "[accept]")
{
	World world(LawFile::kRealism);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(3);  // Whiterun shares it with Haafingar and the Reach after 2 days
	REQUIRE(world.Charged(kWhiterun) == 1);
	REQUIRE(world.Charged(kHaafingar) == 1);

	CHECK(world.core.AcceptSentence(world.Sentence(kHaafingar)));
	CHECK(world.core.FindIncident(murder) == nullptr);
	CHECK(world.Charged(kWhiterun) == 0);
	CHECK(world.Known(kWhiterun) == 0);
	CHECK(world.Known(kReach) == 0);
	REQUIRE(world.core.CriminalRecord().size() == 1);
	CHECK(world.core.CriminalRecord().front().crime == "skyrim:murder");
	CHECK(world.core.CriminalRecord().front().jurisdiction == kHaafingar);
	CHECK(DueIn(world, kHaafingar) == std::vector<Id>{ "skyrim:jail" });
	CHECK(world.core.GetCustody().empty());
	CHECK(world.game.CountEvents(EventType::kSentenceAccepted) == 1);
}

TEST_CASE("ACC-03: AcceptSentence refuses a sentence that is out of date", "[accept]")
{
	World world(LawFile::kRealism);
	world.Necklace();

	SECTION("the law changed: the siege's SetLaw(Fine, Tripled); asked again, the fine is 450")
	{
		const auto sentence = world.Sentence(kWhiterun);
		REQUIRE(world.core.SetLaw("/codes/realism:whiterun/statutes/realism:theft/punishments/fine/params/gold",
					R"x("=floor(incident.count * incident.unitValue * 1.5)")x")
					.empty());
		CHECK_FALSE(world.core.AcceptSentence(sentence));
		CHECK(ValueOf(world, world.core.GetSentence({}), "skyrim:fine", "gold") == 450);
	}
	SECTION("a new incident was reported in the jurisdiction")
	{
		const auto sentence = world.Sentence(kWhiterun);
		world.ReportCrime("skyrim:assault", kWhiterun);
		CHECK_FALSE(world.core.AcceptSentence(sentence));
	}
	SECTION("an incident was forgotten")
	{
		world.ReportCrime("skyrim:assault", kWhiterun);  // still charged once the theft is forgotten
		world.Advance(6.9);
		const auto sentence = world.Sentence(kWhiterun);
		world.Advance(0.2);  // Whiterun forgets petty theft after 7 days away
		REQUIRE(world.Known(kWhiterun, "skyrim:theft") == 0);
		CHECK_FALSE(world.core.AcceptSentence(sentence));
	}
	SECTION("an incident was pardoned")
	{
		world.ReportCrime("skyrim:assault", kWhiterun);
		const auto sentence = world.Sentence(kWhiterun);
		world.core.Pardon(kWhiterun, "skyrim:theft");
		CHECK_FALSE(world.core.AcceptSentence(sentence));
	}
	SECTION("a global variable changed a charge's value")
	{
		world.Law(R"x({ "statutes": { "realism:theft": { "punishments": { "fine": { "params": { "gold": "=150 + global('Favor.esp|0x801')" } } } } } })x", true);
		const auto sentence = world.Sentence(kWhiterun);
		world.game.globals[kFavorDone] = 1;
		CHECK_FALSE(world.core.AcceptSentence(sentence));
	}
	SECTION("the punishments due changed")
	{
		REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
		world.Done();       // confiscation
		world.Done(false);  // the fine fails and stays due
		world.ReportCrime("skyrim:assault", kWhiterun);
		const auto sentence = world.Sentence(kWhiterun);
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:fine");
		CHECK_FALSE(world.core.AcceptSentence(sentence));
	}
	SECTION("a chosen modifier stopped being available")
	{
		world.game.globals[kTGWhiterun] = 1;
		const auto sentence = world.Sentence(kWhiterun, { "vanilla:guild_influence" });
		world.game.globals[kTGWhiterun] = 0;
		CHECK_FALSE(world.core.AcceptSentence(sentence));
	}
}

TEST_CASE("ACC-06: incidents the jurisdiction knows but doesn't charge stay open after its sentence", "[accept]")
{
	World world(LawFile::kRealism);
	const auto worthless = world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 0));  // realism:theft's when is false
	world.Necklace();
	REQUIRE(world.Charged(kWhiterun) == 1);
	world.Settle(kWhiterun);
	CHECK(world.Knows(kWhiterun, worthless));
}

TEST_CASE("ACC-07: a sentenced incident keeps only its crime, statute, days, and the jurisdiction that sentenced it", "[accept]")
{
	World world(LawFile::kRealism);
	world.game.now = 12;
	const auto necklace = world.Necklace();
	world.game.now = 13;
	world.Settle(kWhiterun);
	REQUIRE(world.core.CriminalRecord().size() == 1);
	const auto& entry = world.core.CriminalRecord().front();
	CHECK(entry.crime == "skyrim:theft");
	CHECK(entry.statute == "realism:theft");
	CHECK(entry.day == 12);
	CHECK(entry.sentenced == 13);
	CHECK(entry.jurisdiction == kWhiterun);
	CHECK(world.core.FindIncident(necklace) == nullptr);  // its fields are gone with it
}

TEST_CASE("ACC-13: the accepted sentence becomes the punishments due: a fine of 25 due and a theft of 150 give one fine of 175", "[accept]")
{
	SpecWorld world;
	world.DueFine(kWhiterun, 25);
	world.Steal(kWhiterun, 150);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	CHECK(std::ranges::count(DueIn(world, kWhiterun), Id("skyrim:fine")) == 1);
	CHECK(world.Fine(kWhiterun) == 175);
}

// ---- The punishment stage ----

TEST_CASE("PUN-18: handlers are told one at a time, lowest order first, then by ID", "[punishments]")
{
	PunishmentWorld world;

	SECTION("confiscation (10), fine (20), labor (30), jail (40), then a punishment without an order")
	{
		world.Law(R"({ "statutes": { "realism:mixed": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "m": { "punishment": "test:mixed" } } } },
		               "codes": { "realism:whiterun": { "statutes": { "realism:mixed": {} } } } })",
			true);
		Vandalism(world, 1);
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.ReportCrime("talos:worship", kWhiterun);
		world.Necklace();
		CHECK(CarryOut(world) == std::vector<std::string>{ "skyrim:confiscation", "skyrim:fine", "labor:service", "skyrim:jail", "test:mixed" });
	}
	SECTION("a:fine and b:labor, both at 20: a:fine first, though the law and the sentence list b:labor first")
	{
		world.Law(R"({ "punishments": { "b:labor": { "order": 20 }, "a:fine": { "order": 20 } },
		               "statutes": { "realism:b": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "labor": { "punishment": "b:labor" } } },
		                             "realism:a": { "match": { "crimes": ["test:gold"] }, "punishments": { "fine": { "punishment": "a:fine" } } } },
		               "codes": { "realism:whiterun": { "statutes": { "realism:b": {}, "realism:a": {} } } } })",
			true);
		Vandalism(world, 1);
		world.ReportCrime("test:gold", kWhiterun);
		CHECK(CarryOut(world) == std::vector<std::string>{ "a:fine", "b:labor" });
	}
	SECTION("test:execution and test:mixed, both without an order: test:execution first, though listed and reported last")
	{
		world.Law(R"({ "statutes": { "realism:mixed": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "m": { "punishment": "test:mixed" } } },
		                             "realism:death": { "match": { "crimes": ["test:gold"] }, "punishments": { "death": { "punishment": "test:execution" } } } },
		               "codes": { "realism:whiterun": { "statutes": { "realism:mixed": {}, "realism:death": {} } } } })",
			true);
		Vandalism(world, 1);
		world.ReportCrime("test:gold", kWhiterun);
		CHECK(CarryOut(world) == std::vector<std::string>{ "test:execution", "test:mixed" });
	}
}

TEST_CASE("PUN-02: the next handler is told only after the current one's PunishmentDone", "[punishments]")
{
	World world(LawFile::kRealism);
	world.Necklace();
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	REQUIRE(world.game.CallsOf("punishment").size() == 1);  // confiscation
	world.Advance(1);
	CHECK(world.game.CallsOf("punishment").size() == 1);
	world.core.PunishmentDone("skyrim:confiscation", true);
	CHECK(world.game.CallsOf("punishment").size() == 2);
	CHECK(LastCall(world.game, "punishment").text == "skyrim:fine");
}

TEST_CASE("PUN-03: the handler is told, and reads the accepted terms with GetParamFloat, GetParamString and GetParamForm", "[punishments]")
{
	World world(LawFile::kRealism);
	world.Law(R"({ "statutes": { "realism:works": { "match": { "crimes": ["test:vandalism"] }, "punishments": {
	                   "labor": { "punishment": "labor:service", "params": { "days": "=incident.damage" } },
	                   "m": { "punishment": "test:mixed", "params": { "x": 2.5, "text": "abc", "item": "Skyrim.esm|0x58F72" } } } } },
	               "codes": { "realism:whiterun": { "statutes": { "realism:works": {} } } } })",
		true);
	Vandalism(world, 3);
	Vandalism(world, 4);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));

	SECTION("labor's handler is told, and reads the merged days: 3 and 4 under sum give 7")
	{
		const auto call = LastCall(world.game, "punishment");
		CHECK(call.handler == "labor.esp|0x800/");
		CHECK(call.text == "labor:service");
		CHECK(world.core.GetParamFloat("labor:service", "days") == 7);
	}
	SECTION("a float, a string and a form")
	{
		world.Done();  // labor
		REQUIRE(world.core.CurrentPunishment() == "test:mixed");
		CHECK(world.core.GetParamFloat("test:mixed", "x") == 2.5);
		CHECK(world.core.GetParamString("test:mixed", "text") == "abc");
		CHECK(world.core.GetParamForm("test:mixed", "item") == kBribery);
	}
}

TEST_CASE("PUN-04: PunishmentDone(p, true) marks it done; each punishment carried out sends CnP_PunishmentEnded once", "[punishments]")
{
	SpecWorld world;
	AcceptThree(world);
	REQUIRE(world.core.GetStage());

	SECTION("done: it isn't due, and CnP_PunishmentEnded with its ID and 1")
	{
		const auto confiscation = world.core.GetStage()->current;
		world.core.PunishmentDone("skyrim:confiscation", true);
		CHECK(world.core.FindDue(confiscation) == nullptr);
		CHECK(Ended(world.game) == Outcomes{ { "skyrim:confiscation", 1 } });
	}
	SECTION("once each: 1 if done, -1 if cleared, 0 if failed")
	{
		world.core.PunishmentDone("skyrim:confiscation", true);
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:fine");
		world.core.PunishmentDone("skyrim:jail", false);
		world.core.PunishmentDone("skyrim:jail", false);
		world.core.PunishmentDone("skyrim:confiscation", true);
		CHECK(Ended(world.game) == Outcomes{ { "skyrim:confiscation", 1 }, { "skyrim:fine", -1 }, { "skyrim:jail", 0 } });
	}
}

TEST_CASE("PUN-05: a failed punishment and those after it stay due, and the stage is over, failed", "[punishments]")
{
	SpecWorld world;
	AcceptThree(world);
	world.Done();  // confiscation
	world.core.PunishmentDone("skyrim:fine", false);
	CHECK(DueIn(world, kWhiterun) == std::vector<Id>{ "skyrim:fine", "skyrim:jail" });
	CHECK_FALSE(world.core.GetStage());
	CHECK(Last(world.game, EventType::kSentenceDone).text == "failed");
	CHECK(Ended(world.game).back() == std::pair<std::string, double>{ "skyrim:fine", 0 });
}

TEST_CASE("PUN-17: clearing the punishment carried out ends it and CnP goes on; clearing another one, or a pardon, leaves it running", "[punishments]")
{
	SpecWorld world;
	AcceptThree(world);
	world.Done();  // confiscation
	REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
	const auto ended = world.game.CallsOf("punishment ended").size();

	SECTION("the one carried out: it ends, and the next one due begins")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:fine");
		CHECK(LastCall(world.game, "punishment ended").text == "skyrim:fine");
		CHECK(Last(world.game, EventType::kPunishmentEnded).number == -1);
		CHECK(world.core.CurrentPunishment() == "skyrim:jail");
		CHECK(LastCall(world.game, "punishment").text == "skyrim:jail");
	}
	SECTION("another one: the one carried out goes on")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:jail");
		CHECK(world.core.CurrentPunishment() == "skyrim:fine");
		CHECK(world.game.CallsOf("punishment ended").size() == ended);
	}
	SECTION("a pardon: the one carried out goes on")
	{
		world.Steal(kWhiterun, 10);
		world.core.Pardon(kWhiterun, "");
		CHECK(world.core.CurrentPunishment() == "skyrim:fine");
		CHECK(world.game.CallsOf("punishment ended").size() == ended);
	}
}

TEST_CASE("PUN-16: clearing all of the jurisdiction's punishments due ends the one carried out, and the stage is over, done", "[punishments]")
{
	SpecWorld world;
	AcceptThree(world);
	world.Done();  // confiscation
	REQUIRE(world.core.CurrentPunishment() == "skyrim:fine");
	REQUIRE(world.core.IsWaiting());

	world.core.ClearPunishmentsDue(kWhiterun, "");
	const auto ended = LastCall(world.game, "punishment ended");
	CHECK(ended.text == "skyrim:fine");
	CHECK(ended.handler == "cnp:fine/");
	CHECK(Ended(world.game).back() == std::pair<std::string, double>{ "skyrim:fine", -1 });
	CHECK(DueIn(world, kWhiterun).empty());
	CHECK_FALSE(world.core.GetStage());
	CHECK(Last(world.game, EventType::kSentenceDone).text == "done");
	CHECK_FALSE(world.core.IsWaiting());

	const auto events = world.game.events.size();
	const auto calls = world.game.calls.size();
	world.core.PunishmentDone("skyrim:fine", true);
	CHECK(world.game.events.size() == events);
	CHECK(world.game.calls.size() == calls);
}

TEST_CASE("PUN-07: the stage is over when every punishment is done; each stage sends CnP_SentenceDone once", "[punishments]")
{
	SpecWorld world;
	world.Steal(kWhiterun, 10);  // confiscation, then a fine
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	REQUIRE(world.core.IsWaiting());
	world.Done();
	REQUIRE(world.core.GetStage());
	CHECK(world.game.CountEvents(EventType::kSentenceDone) == 0);

	SECTION("done")
	{
		world.Done();
		CHECK_FALSE(world.core.GetStage());
		CHECK(world.game.CountEvents(EventType::kSentenceDone) == 1);
		CHECK(Last(world.game, EventType::kSentenceDone).text == "done");
		CHECK_FALSE(world.core.IsWaiting());
	}
	SECTION("failed")
	{
		world.Done(false);
		CHECK(world.game.CountEvents(EventType::kSentenceDone) == 1);
		CHECK(Last(world.game, EventType::kSentenceDone).text == "failed");
	}
	world.core.PunishmentDone("skyrim:fine", true);
	CHECK(world.game.CountEvents(EventType::kSentenceDone) == 1);
}

TEST_CASE("PUN-13: an accepted sentence with no punishments ends the stage at once, done", "[punishments]")
{
	SpecWorld world(R"({ "statutes": { "s:theft": { "punishments": { "fine": { "when": "=false" }, "goods": { "when": "=false" } } } } })");
	world.Steal(kWhiterun, 10);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	CHECK_FALSE(world.core.GetStage());
	CHECK(world.game.CallsOf("punishment").empty());
	CHECK(Last(world.game, EventType::kSentenceDone).text == "done");
}

TEST_CASE("PUN-14: punishments due join a later sentence with their terms, merge, are carried out in the order of the law in force, and what didn't come from a conversion can be converted", "[punishments]")
{
	SpecWorld world;

	SECTION("a fine due: it keeps its 25, merges with the new fine, and can be served")
	{
		world.DueFine(kWhiterun, 25);
		REQUIRE(world.core.SetLaw("/statutes/s:theft/punishments/fine/params/gold", R"("=incident.unitValue * 2")").empty());
		REQUIRE(world.core.SetLaw("/punishments/skyrim:fine/order", "5").empty());
		world.Steal(kWhiterun, 100);  // a fine of 200
		const auto sentence = world.Sentence(kWhiterun);
		CHECK(world.core.GetPunishments(sentence) == std::vector<Id>{ "skyrim:fine", "skyrim:confiscation" });
		CHECK(ValueOf(world, sentence, "skyrim:fine", "gold") == 25 + 200);
		CHECK(Has(world.core.GetConversions(sentence, "skyrim:fine"), "serve"));
		const auto served = world.core.Convert(sentence, "skyrim:fine", "serve", 0);
		CHECK_FALSE(Has(world.core.GetPunishments(served), "skyrim:fine"));
		CHECK(ValueOf(world, served, "skyrim:jail", "skillLoss") == 22);  // trunc(225 / 10)
	}
	SECTION("a jail due that came from a conversion: buying off converts the new jail only")
	{
		world.Steal(kWhiterun, 100);
		REQUIRE(world.core.AcceptSentence(world.core.Convert(world.Sentence(kWhiterun), "skyrim:fine", "serve", 0)));
		world.Done();       // confiscation
		world.Done(false);  // 1 day of jail fails and stays due
		world.ReportCrime("skyrim:assault", kWhiterun);  // a fine of 40, and 2 days of jail
		const auto sentence = world.Sentence(kWhiterun);
		REQUIRE(ValueOf(world, sentence, "skyrim:jail", "days") == 1 + 2);
		const auto bought = world.core.Convert(sentence, "skyrim:jail", "buy_off", 0);
		CHECK(ValueOf(world, bought, "skyrim:jail", "days") == 1);
		CHECK(ValueOf(world, bought, "skyrim:fine", "gold") == 40 + 400);
	}
}
