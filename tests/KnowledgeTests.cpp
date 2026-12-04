// SPDX-License-Identifier: GPL-3.0-or-later
// What jurisdictions know: forgetting, sharing, pardons, and the global variables the law reads.
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kGuard = 0xA1;

	std::vector<std::uint32_t> Sorted(std::vector<std::uint32_t> a_ids)
	{
		std::ranges::sort(a_ids);
		return a_ids;
	}

	// The jurisdiction's open incidents, as GetIncidents gives them, in order.
	std::vector<std::uint32_t> Open(const World& a_world, FormID a_jurisdiction)
	{
		return Sorted(a_world.core.GetIncidents(a_jurisdiction));
	}

	// The gold of the jurisdiction's fines due.
	double DueGold(const World& a_world, FormID a_jurisdiction)
	{
		double gold = 0.0;
		if (const auto* state = a_world.core.StateOf(a_jurisdiction)) {
			for (const auto& due : state->due) {
				if (due.part.punishment == "skyrim:fine" && due.part.original) {
					gold += due.part.original->Number("gold");
				}
			}
		}
		return gold;
	}

	// The punishments due in the jurisdiction, in order.
	std::vector<Id> DuePunishments(const World& a_world, FormID a_jurisdiction)
	{
		std::vector<Id> punishments;
		if (const auto* state = a_world.core.StateOf(a_jurisdiction)) {
			for (const auto& due : state->due) {
				punishments.push_back(due.part.punishment);
			}
		}
		std::ranges::sort(punishments);
		return punishments;
	}
}

// ---- Forgetting ----

TEST_CASE("FGT-01: an incident that no forget entry matches is never forgotten", "[forgetting]")
{
	World world(LawFile::kRealism);  // Whiterun forgets only by `petty` and `brawl`
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(365);
	CHECK(world.Knows(kWhiterun, murder));
}

TEST_CASE("FGT-02: a matching entry forgets the incident once afterDays days have counted", "[forgetting]")
{
	SECTION("brawl: 30 days")
	{
		World world(LawFile::kRealism);
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		world.Advance(29.9);
		CHECK(world.Knows(kWhiterun, assault));
		world.Advance(0.1);
		CHECK_FALSE(world.Knows(kWhiterun, assault));
	}
	SECTION("afterDays 0: at the next recompute")
	{
		SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 0 } } } } })");
		const auto theft = world.Steal(kWhiterun, 10);
		world.core.Update();
		CHECK_FALSE(world.Knows(kWhiterun, theft));
	}
}

TEST_CASE("FGT-03: while says when the days count", "[forgetting]")
{
	// Realism's `petty`: 7 days, counted while the player is away from Whiterun.
	World world(LawFile::kRealism);
	const auto theft = world.Necklace();
	world.game.present.insert(kWhiterun);
	world.Advance(10);
	world.game.present.clear();
	world.Advance(6);
	CHECK(world.Knows(kWhiterun, theft));
	world.Advance(1);
	CHECK_FALSE(world.Knows(kWhiterun, theft));
}

TEST_CASE("FGT-08: learning of an incident starts again the days of the incidents under the same forget entry", "[forgetting]")
{
	SECTION("a new theft starts petty again, not brawl")
	{
		World world(LawFile::kRealism);  // the player is away, so `petty` counts
		const auto theft = world.Necklace();
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		world.Advance(6);
		world.Necklace();
		world.Advance(1);  // day 7 of the first theft
		CHECK(world.Knows(kWhiterun, theft));
		world.Advance(23);  // day 30 of the assault
		CHECK_FALSE(world.Knows(kWhiterun, assault));
	}
	SECTION("learning by sharing: from when the jurisdiction learned")
	{
		World world(LawFile::kRealism);
		world.Law(R"({ "jurisdictions": { "skyrim:haafingar": { "forget": { "brawl": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 30 } } } } })", true);
		const double day0 = world.game.now - 1;  // now is day 1
		const auto day = [&](double a_day) {
			world.game.now = day0 + a_day;
			world.core.Update();
		};
		const auto own = world.ReportCrime("skyrim:assault", kHaafingar);
		day(18);
		const auto shared = world.ReportCrime("skyrim:assault", kWhiterun);
		day(20);  // Whiterun shares it with Haafingar
		REQUIRE(world.Knows(kHaafingar, shared));
		day(49);  // 30 days after Whiterun's report, 29 after the share
		CHECK(world.Knows(kHaafingar, own));
		day(50);  // 30 days after the share
		CHECK_FALSE(world.Knows(kHaafingar, own));
	}
}

TEST_CASE("FGT-10: with several matching entries, the one with the longest afterDays applies, with its own while", "[forgetting]")
{
	// The player stays in Whiterun: `short` would never count; `long` counts anywhere.
	SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "forget": {
	    "short": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" },
	    "long":  { "match": { "crimes": ["skyrim:theft"] }, "afterDays": 30 } } } } })x");
	world.game.present.insert(kWhiterun);
	const auto theft = world.Steal(kWhiterun, 10);
	world.Advance(29);
	CHECK(world.Knows(kWhiterun, theft));
	world.Advance(1);
	CHECK_FALSE(world.Knows(kWhiterun, theft));
}

TEST_CASE("FGT-12: an incident that no jurisdiction knows of any more is dropped", "[forgetting]")
{
	// A theft's fine counts the assaults Whiterun knows of.
	SpecWorld world(R"x({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 1 } } } },
	                      "statutes": { "s:theft": { "punishments": { "fine": { "params": { "gold": "=incident.unitValue + incidents('skyrim:assault') * 1000" } } } } } })x");
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	world.Advance(1);
	CHECK(world.core.FindIncident(assault) == nullptr);
	world.Steal(kWhiterun, 1);
	CHECK(world.ChargeValue(kWhiterun, "skyrim:theft", "skyrim:fine", "gold") == 1);  // incidents() doesn't find it
	world.Settle(kWhiterun);
	CHECK(std::ranges::none_of(world.core.CriminalRecord(), [](const RecordEntry& a_entry) { return a_entry.crime == "skyrim:assault"; }));
}

TEST_CASE("FGT-14: forgetting is per jurisdiction", "[forgetting]")
{
	// Whiterun forgets an assault after 30 days and shares it with Haafingar after 2; Haafingar forgets nothing.
	World world(LawFile::kRealism);
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	world.Advance(2);
	REQUIRE(world.Knows(kHaafingar, assault));
	world.Advance(28);
	CHECK_FALSE(world.Knows(kWhiterun, assault));
	CHECK(world.Knows(kHaafingar, assault));
}

// ---- Sharing ----

TEST_CASE("SHR-01: a share entry makes the incidents it matches known to the with jurisdictions after afterDays, or at once without it", "[sharing]")
{
	World world(LawFile::kRealism);

	SECTION("after afterDays: a murder at day 2, not at day 1.9")
	{
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(1.9);
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK_FALSE(world.Knows(kReach, murder));
		world.Advance(0.1);
		CHECK(world.Knows(kHaafingar, murder));
		CHECK(world.Knows(kReach, murder));
	}
	SECTION("only what it matches: a theft isn't violent")
	{
		const auto theft = world.Necklace();
		world.Advance(2);
		CHECK_FALSE(world.Knows(kHaafingar, theft));
		CHECK_FALSE(world.Knows(kReach, theft));
	}
	SECTION("without afterDays: at once")
	{
		world.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "share": { "allies": { "afterDays": null } } } } })", true);
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.core.Update();
		CHECK(world.Knows(kHaafingar, murder));
		CHECK(world.Knows(kReach, murder));
	}
}

TEST_CASE("SHR-02: a share whose when is false shares nothing", "[sharing]")
{
	World world(LawFile::kRealism);  // allies share while CivilWar.esp|0x801 is 0
	world.game.globals[kCivilWarOver] = 1;
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(3);
	CHECK_FALSE(world.Knows(kHaafingar, murder));
	world.game.globals[kCivilWarOver] = 0;
	world.Advance(1.0 / 24);
	CHECK(world.Knows(kHaafingar, murder));
}

TEST_CASE("SHR-05: only the jurisdiction an incident was reported to shares it", "[sharing]")
{
	// Haafingar shares every incident of its own with Raven Rock at once.
	World world(LawFile::kRealism);
	world.Law(R"({ "jurisdictions": { "skyrim:haafingar": { "share": { "onward": { "with": ["skyrim:raven_rock"] } } } } })", true);
	const auto own = world.ReportCrime("skyrim:murder", kHaafingar);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(2);
	world.Advance(1);
	REQUIRE(world.Knows(kRavenRock, own));  // Haafingar's entry matches murders
	REQUIRE(world.Knows(kHaafingar, murder));
	CHECK_FALSE(world.Knows(kRavenRock, murder));
}

TEST_CASE("SHR-07: the receiver judges a shared incident by its own statutes", "[sharing]")
{
	World world(LawFile::kRealism);

	SECTION("Haafingar's code charges murder: its violent part of crime gold is 1 from day 2")
	{
		world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(1.9);
		CHECK(world.core.GetCrimeGold(kHaafingar).violent == 0);
		world.Advance(0.1);
		CHECK(world.core.GetCrimeGold(kHaafingar).violent == 1);
	}
	SECTION("Haafingar's code has no murder statute: not charged, and the violent part stays 0")
	{
		world.Law(R"({ "codes": { "t:no_murder": { "statutes": { "realism:theft": {}, "realism:assault": {}, "realism:heresy": {} } } },
		               "jurisdictions": { "skyrim:haafingar": { "code": "t:no_murder" } } })", true);
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);
		REQUIRE(world.Knows(kHaafingar, murder));
		CHECK(world.Charged(kHaafingar) == 0);
		CHECK(world.core.GetCrimeGold(kHaafingar).violent == 0);
	}
}

TEST_CASE("SHR-11: an incident the origin forgot before the share's afterDays isn't shared", "[sharing]")
{
	SpecWorld world(R"({ "jurisdictions": { "s:whiterun": {
	    "forget": { "f": { "afterDays": 1 } },
	    "share": { "s": { "with": ["s:rift"], "afterDays": 2 } } } } })");
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	world.Advance(1);
	REQUIRE_FALSE(world.Knows(kWhiterun, assault));
	world.Advance(1);
	CHECK_FALSE(world.Knows(kRift, assault));
}

// ---- Pardons ----

TEST_CASE("PAR-01: Pardon(j, \"\") closes every incident j knows of without a sentence", "[pardons]")
{
	SpecWorld world;
	world.Steal(kWhiterun, 10);
	world.ReportCrime("skyrim:assault", kWhiterun);
	world.ReportCrime("skyrim:murder", kWhiterun);  // known, not charged
	world.core.Pardon(kWhiterun, "");
	CHECK(world.core.GetIncidents(kWhiterun).empty());
	CHECK(world.core.CriminalRecord().empty());
}

TEST_CASE("PAR-02: Pardon(j, name) closes only the incidents of that crime, tag or statute", "[pardons]")
{
	SECTION("a crime")
	{
		SpecWorld world;
		world.Steal(kWhiterun, 10);
		const auto pickpocket = world.ReportCrime("skyrim:pickpocket", kWhiterun);
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Pardon(kWhiterun, "skyrim:theft");
		CHECK(Open(world, kWhiterun) == Sorted({ pickpocket, assault }));
	}
	SECTION("a tag")
	{
		SpecWorld world;
		const auto theft = world.Steal(kWhiterun, 10);
		const auto pickpocket = world.ReportCrime("skyrim:pickpocket", kWhiterun);
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Pardon(kWhiterun, "violent");
		CHECK(Open(world, kWhiterun) == Sorted({ theft, pickpocket }));
	}
	SECTION("a statute, whether or not its when holds")
	{
		World world(LawFile::kRealism);
		world.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 0));  // realism:theft's when is false for it
		world.Necklace();
		const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
		world.core.Pardon(kWhiterun, "realism:theft");
		CHECK(Open(world, kWhiterun) == std::vector<std::uint32_t>{ assault });
	}
	SECTION("a statute, as j's code changes it")
	{
		// Whiterun's code makes realism:theft match pickpockets, not thefts.
		World world(LawFile::kRealism);
		world.Law(R"({ "codes": { "realism:whiterun": { "statutes": { "realism:theft": { "match": { "crimes": ["skyrim:pickpocket"] } } } } } })", true);
		const auto theft = world.Necklace();
		world.ReportCrime("skyrim:pickpocket", kWhiterun);
		world.core.Pardon(kWhiterun, "realism:theft");
		CHECK(Open(world, kWhiterun) == std::vector<std::uint32_t>{ theft });
	}
}

TEST_CASE("PAR-03: a pardon by the jurisdiction an incident was reported to closes it everywhere; one it was shared with, only there", "[pardons]")
{
	World world(LawFile::kRealism);
	const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
	world.Advance(2);  // shared with Haafingar and the Reach
	REQUIRE(world.Knows(kHaafingar, murder));
	REQUIRE(world.Knows(kReach, murder));

	SECTION("by the jurisdiction it was reported to")
	{
		world.core.Pardon(kWhiterun, "");
		CHECK_FALSE(world.Knows(kWhiterun, murder));
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK_FALSE(world.Knows(kReach, murder));
	}
	SECTION("by one it was shared with")
	{
		world.core.Pardon(kHaafingar, "");
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK(world.Knows(kWhiterun, murder));
		CHECK(world.Knows(kReach, murder));
	}
}

TEST_CASE("PAR-09: pardons and forgetting leave punishments due", "[pardons]")
{
	SpecWorld world(R"({ "jurisdictions": { "s:whiterun": { "forget": { "f": { "afterDays": 1 } } } } })");
	world.DueFine(kWhiterun, 25);
	world.Steal(kWhiterun, 100);

	SECTION("Pardon(j, \"\")")
	{
		world.core.Pardon(kWhiterun, "");
	}
	SECTION("forgetting")
	{
		world.Advance(1);
	}
	REQUIRE(world.Known(kWhiterun) == 0);
	CHECK(DueGold(world, kWhiterun) == 25);
}

TEST_CASE("PAR-10: ClearPunishmentsDue removes punishments due, all of them or one punishment's; incidents stay", "[pardons]")
{
	SpecWorld world;
	world.ReportCrime("skyrim:assault", kWhiterun);
	REQUIRE(world.core.AcceptSentence(world.Sentence(kWhiterun)));
	world.Done(false);  // the fine fails: it and the jail after it stay due
	REQUIRE(DuePunishments(world, kWhiterun) == std::vector<Id>{ "skyrim:fine", "skyrim:jail" });
	const auto theft = world.Steal(kWhiterun, 10);

	SECTION("one punishment's")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "skyrim:jail");
		CHECK(DuePunishments(world, kWhiterun) == std::vector<Id>{ "skyrim:fine" });
	}
	SECTION("all")
	{
		world.core.ClearPunishmentsDue(kWhiterun, "");
		CHECK(DuePunishments(world, kWhiterun).empty());
	}
	CHECK(world.Knows(kWhiterun, theft));
}

TEST_CASE("PAR-12: PardonIncident(id) closes that one open incident in every jurisdiction that knows of it", "[pardons]")
{
	SECTION("closed everywhere; the others stay open")
	{
		World world(LawFile::kRealism);
		const auto theft = world.Necklace();
		const auto murder = world.ReportCrime("skyrim:murder", kWhiterun);
		const auto other = world.ReportCrime("skyrim:murder", kWhiterun);
		world.Advance(2);  // both murders shared with Haafingar and the Reach
		REQUIRE(world.Knows(kReach, murder));
		world.core.PardonIncident(murder);
		world.core.Flush();
		CHECK_FALSE(world.Knows(kWhiterun, murder));
		CHECK_FALSE(world.Knows(kHaafingar, murder));
		CHECK_FALSE(world.Knows(kReach, murder));
		CHECK(world.Knows(kWhiterun, theft));
		CHECK(world.Knows(kWhiterun, other));
		CHECK(world.Knows(kReach, other));
	}
	SECTION("nothing for an incident already sentenced")
	{
		SpecWorld world;
		const auto sentenced = world.Steal(kWhiterun, 10);
		world.Settle(kWhiterun);
		const auto open = world.Steal(kWhiterun, 20);
		world.core.PardonIncident(sentenced);
		world.core.Flush();
		CHECK(world.core.CriminalRecord().size() == 1);
		CHECK(Open(world, kWhiterun) == std::vector<std::uint32_t>{ open });
	}
	SECTION("nothing for an incident already pardoned")
	{
		SpecWorld world;
		const auto pardoned = world.Steal(kWhiterun, 10);
		world.core.PardonIncident(pardoned);
		world.core.Flush();
		const auto open = world.Steal(kWhiterun, 20);
		world.core.PardonIncident(pardoned);
		world.core.Flush();
		CHECK(Open(world, kWhiterun) == std::vector<std::uint32_t>{ open });
	}
	SECTION("nothing for an ID that doesn't exist")
	{
		SpecWorld world;
		const auto open = world.Steal(kWhiterun, 10);
		world.core.PardonIncident(open + 1000);
		world.core.Flush();
		CHECK(Open(world, kWhiterun) == std::vector<std::uint32_t>{ open });
	}
	SECTION("punishments due stay as they are")
	{
		SpecWorld world;
		world.DueFine(kWhiterun, 25);
		const auto theft = world.Steal(kWhiterun, 100);
		world.core.PardonIncident(theft);
		world.core.Flush();
		REQUIRE_FALSE(world.Knows(kWhiterun, theft));
		CHECK(DueGold(world, kWhiterun) == 25);
	}
	SECTION("with nothing left to sentence, the encounter is cancelled")
	{
		SpecWorld world;
		world.game.AddGuard(kGuard, kWhiterun);
		const auto theft = world.Steal(kWhiterun, 10);
		REQUIRE(world.Running());
		world.core.PardonIncident(theft);
		world.core.Flush();
		CHECK_FALSE(world.Running());
		REQUIRE(world.game.LastEvent(EventType::kEncounterEnded));
		CHECK(world.game.LastEvent(EventType::kEncounterEnded)->number == 0);
	}
	SECTION("with nothing left to sentence, custody ends")
	{
		SpecWorld world;
		const auto theft = world.Steal(kWhiterun, 10);
		REQUIRE(world.Custody(kWhiterun));
		world.core.PardonIncident(theft);
		world.core.Flush();
		CHECK(world.core.GetCustody().empty());
	}
}

TEST_CASE("PAR-13: PardonIncident can be called from any thread and never overtakes the report of its incident", "[pardons]")
{
	SpecWorld world;
	std::uint32_t id = 0;
	std::thread([&] {
		id = world.core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kWhiterun });
		world.core.PardonIncident(id);
	}).join();
	REQUIRE(id != 0);
	world.core.Flush();
	REQUIRE(world.game.CountEvents(EventType::kIncidentRecorded) == 1);  // the report was handled first
	CHECK_FALSE(world.Knows(kWhiterun, id));
	CHECK(world.Charged(kWhiterun) == 0);
}

// ---- Global variables ----

TEST_CASE("GLB-01: global(form) is the value of that global variable; a form that doesn't resolve is refused", "[globals]")
{
	SECTION("its value")
	{
		SpecWorld world(MixedStatute("=global('CivilWar.esp|0x801')"));
		world.game.globals[kCivilWarOver] = 1;
		Params fields;
		fields.Set("damage", 0.0);
		world.ReportCrime("test:vandalism", kWhiterun, fields);
		CHECK(world.ChargeValue(kWhiterun, "test:vandalism", "test:mixed", "x") == 1);
	}
	SECTION("a form that doesn't resolve")
	{
		SpecWorld world;
		CHECK_FALSE(world.Try(MixedStatute("=global('Missing.esp|0x801')")).empty());
	}
}
