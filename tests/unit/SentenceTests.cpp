// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

TEST_CASE("GetSentence gives a sentence ID, or 0 if there is nothing to sentence", "[sentences]")
{
	SpecWorld w(R"x({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": "=global('0x801~Favor.esp') == 0" } } } } })x");
	w.Steal(kWhiterun, 150);
	REQUIRE(w.Custody(kWhiterun));
	CHECK(w.core.GetSentence() != 0);
	w.game.globals[kFavorDone] = 1;
	CHECK(w.core.GetSentence() == 0);
}

TEST_CASE("punishments merge, crimes don't: each report is its own incident and charge, and the sentence merges the charges' punishments per ID", "[sentences]")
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
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:assault": { "punishments": { "fine": { "params": { "gold": 100 } }, "jail": null,
		                 "penalty": { "punishment": "realism:penalty", "params": { "gold": 50 } } } } } } } })");
		w.ReportCrime("skyrim:assault", kWhiterun);
		const auto sentence = w.Sentence(kWhiterun);
		CHECK(Has(w.core.GetPunishments(sentence), "skyrim:fine"));
		CHECK(Has(w.core.GetPunishments(sentence), "realism:penalty"));
		CHECK(w.Value(sentence, "skyrim:fine", "gold") == 100);
		CHECK(w.Value(sentence, "realism:penalty", "gold") == 50);
	}
}

TEST_CASE("charges are numbered from 0; GetChargeCrime, GetChargeStatute and GetChargeValue read each, its value after modifiers that match charges", "[sentences]")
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

TEST_CASE("GetSentenceValue gives the merged value, and 0 for a punishment or param not in the sentence", "[sentences]")
{
	SpecWorld w;
	w.Steal(kWhiterun, 150);
	w.Steal(kWhiterun, 50);
	const auto sentence = w.Sentence(kWhiterun);
	CHECK(w.Value(sentence, "skyrim:fine", "gold") == 200);
	CHECK(w.Value(sentence, "skyrim:jail", "days") == 0);
	CHECK(w.Value(sentence, "skyrim:fine", "days") == 0);
}

TEST_CASE("every value keeps where it came from: the jail served for two halved thefts keeps both charges, the modifier and the conversion", "[sentences]")
{
	World w(LawFile::kRealism);
	const auto first = w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300));
	const auto second = w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));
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

TEST_CASE("a sentence can be asked for as often as needed, with other modifiers and conversions; each call gives a new one, and those asked before stay readable", "[sentences]")
{
	SpecWorld w(R"({ "modifiers": { "m:half": { "label": "$Half", "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);
	const auto plain = w.Sentence(kWhiterun);
	const auto halved = w.core.ApplyModifier(plain, "m:half");
	const auto served = w.core.Convert(plain, "skyrim:fine", "serve", 0);
	const auto again = w.core.GetSentence();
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

TEST_CASE("MeetsRequirement is the punishment's requires", "[sentences]")
{
	World world(LawFile::kRealism);
	world.Necklace();
	world.ReportCrime("talos:worship", kWhiterun);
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

TEST_CASE("requires reads the sentence's values after modifiers and conversions", "[sentences]")
{
	// test:pledge requires offender.gold >= sentence.value('skyrim:fine', 'gold').
	PunishmentWorld world;
	world.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:theft": { "punishments": { "pledge": { "punishment": "test:pledge" } } } } } } })", true);
	world.game.globals[kTGWhiterun] = 1;
	world.game.actorValues[{ kPlayer, "gold" }] = 80;
	world.Necklace();

	SECTION("with the fine halved by the guild, the value is 75, and 80 gold meets it")
	{
		CHECK_FALSE(world.core.MeetsRequirement(world.Sentence(kWhiterun), "test:pledge"));
		CHECK(world.core.MeetsRequirement(world.Sentence(kWhiterun, { "vanilla:guild_influence" }), "test:pledge"));
	}
	SECTION("after a buy-off of 1 day adds 200 to the halved fine, 80 gold doesn't meet it")
	{
		world.Law(kAssaultJail5, true);
		world.ReportCrime("skyrim:assault", kWhiterun);
		const auto halved = world.Sentence(kWhiterun, { "vanilla:guild_influence" });
		REQUIRE(world.core.MeetsRequirement(halved, "test:pledge"));
		CHECK_FALSE(world.core.MeetsRequirement(world.core.Convert(halved, "skyrim:jail", "buy_off", 1), "test:pledge"));
	}
}

TEST_CASE("a sentence whose requirement isn't met can be accepted, and the handler is told anyway", "[sentences]")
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

TEST_CASE("accepting a valid sentence settles its incidents everywhere, makes its punishments due and ends custody", "[sentences]")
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
	CHECK(PunishmentsDue(world, kHaafingar) == std::vector<Id>{ "skyrim:jail" });
	CHECK(world.core.GetCustody().empty());
	CHECK(world.game.CountEvents(EventType::kSentenceAccepted) == 1);
}

TEST_CASE("incidents the jurisdiction knows but doesn't charge stay open after its sentence", "[sentences]")
{
	World world(LawFile::kRealism);
	const auto worthless = world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 0));  // realism:theft's when is false
	world.Necklace();
	REQUIRE(world.Charged(kWhiterun) == 1);
	world.Settle(kWhiterun);
	CHECK(world.Knows(kWhiterun, worthless));
}

TEST_CASE("a sentenced incident keeps only its crime, statute, days, and the jurisdiction that sentenced it", "[sentences]")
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
	CHECK(world.core.FindIncident(necklace) == nullptr);
}

TEST_CASE("the accepted sentence becomes the punishments due: a fine of 25 due and a theft of 150 give one fine of 175", "[sentences]")
{
	SpecWorld world;
	world.DueFine(kWhiterun, 25);
	world.Steal(kWhiterun, 150);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	CHECK(std::ranges::count(PunishmentsDue(world, kWhiterun), Id("skyrim:fine")) == 1);
	CHECK(world.Fine(kWhiterun) == 175);
}

TEST_CASE("sentencing works only during custody; a sentence of a custody that has ended, or from before a load, reads nothing and can't be accepted", "[sentences]")
{
	SpecWorld w(R"({ "modifiers": { "m:half": { "label": "$Half", "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })");
	w.Steal(kWhiterun, 150);

	SECTION("outside custody")
	{
		CHECK(w.core.GetModifiers().empty());
		CHECK(w.core.GetSentence() == 0);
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
		REQUIRE(w.Custody(kWhiterun));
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

TEST_CASE("AcceptSentence refuses a sentence that is out of date", "[sentences]")
{
	World world(LawFile::kRealism);
	world.Necklace();

	SECTION("the law changed: the siege's SetLaw(Fine, Tripled); asked again, the fine is 450")
	{
		const auto sentence = world.Sentence(kWhiterun);
		REQUIRE(world.core.SetLaw(kSiegeFine, kTripled).empty());
		CHECK_FALSE(world.core.AcceptSentence(sentence));
		CHECK(ValueOf(world, world.core.GetSentence(), "skyrim:fine", "gold") == 450);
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
		world.Law(R"x({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:theft": { "punishments": { "fine": { "params": { "gold": "=150 + global('0x801~Favor.esp')" } } } } } } } })x",
			true);
		const auto sentence = world.Sentence(kWhiterun);
		world.game.globals[kFavorDone] = 1;
		CHECK_FALSE(world.core.AcceptSentence(sentence));
	}
	SECTION("the punishments due changed")
	{
		REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
		world.Done();       // confiscation
		world.Done(false);  // the fine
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
