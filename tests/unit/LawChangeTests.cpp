// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include "core/Api.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;

TEST_CASE("open incidents are charged by the law in force, whenever the crime happened; pardoned ones stay closed", "[law-changes]")
{
	SECTION("a statute added on day 50 charges an incident of day 1 at once")
	{
		SpecWorld w;
		w.game.now = 1;
		const auto pickpocket = w.ReportCrime("skyrim:pickpocket", kWhiterun);
		w.Advance(49);
		REQUIRE(w.Charged(kWhiterun) == 0);
		CHECK(w.core.PatchLaw("", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:pick": { "match": { "crimes": ["skyrim:pickpocket"] },
		                                 "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 25 } } } } } } } })")
				  .empty());
		CHECK(w.core.GetCharges(kWhiterun) == std::vector{ pickpocket });
	}

	SECTION("the theft fine's factor from 0.5 to 1.0 takes the Necklace from 150 to 300, with no new report")
	{
		World w(LawFile::kRealism);
		w.Necklace();
		REQUIRE(w.Fine(kWhiterun) == 150);
		CHECK(w.core.SetLaw("/jurisdictions/skyrim:whiterun/statutes/realism:theft/punishments/fine/params/gold", R"x("=floor(incident.count * incident.unitValue * 1.0)")x")
				  .empty());
		CHECK(w.Fine(kWhiterun) == 300);
	}

	SECTION("taking a statute out of the jurisdiction removes its charges; putting it back brings them back")
	{
		SpecWorld w;
		const auto theft = w.Steal(kWhiterun, 10);
		w.ReportCrime("skyrim:assault", kWhiterun);
		const auto statute = w.core.GetLaw("/jurisdictions/s:whiterun/statutes/s:theft");
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft", "null").empty());
		CHECK(w.Charged(kWhiterun, "skyrim:theft") == 0);
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft", statute).empty());
		CHECK(w.core.GetCharges(kWhiterun, "skyrim:theft") == std::vector{ theft });
	}

	SECTION("a pardoned incident stays closed when its statute is put back")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 10);
		w.core.Pardon(kWhiterun, "skyrim:theft");
		const auto statute = w.core.GetLaw("/jurisdictions/s:whiterun/statutes/s:theft");
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft", "null").empty());
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft", statute).empty());
		CHECK(w.Known(kWhiterun, "skyrim:theft") == 0);
		CHECK(w.Charged(kWhiterun, "skyrim:theft") == 0);
	}
}

TEST_CASE("forgetting and sharing follow the new law; what was forgotten stays forgotten, and what was shared stays known", "[law-changes]")
{
	SECTION("a share entry added on day 10 shares a murder of day 1 when CnP next works things out")
	{
		SpecWorld w;
		w.game.now = 1;
		const auto murder = w.ReportCrime("skyrim:murder", kWhiterun);
		w.Advance(9);
		REQUIRE_FALSE(w.Knows(kRift, murder));
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/share", R"({ "allies": { "match": { "crimes": ["skyrim:murder"] }, "with": ["s:rift"] } })").empty());
		w.core.Update();
		CHECK(w.Knows(kRift, murder));
	}

	SECTION("what was shared stays known after its share entry is removed")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "share": { "allies": { "with": ["s:rift"] } } } } })");
		const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);
		w.core.Update();
		REQUIRE(w.Knows(kRift, assault));
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/share", "null").empty());
		w.Advance(1);
		CHECK(w.Knows(kRift, assault));
	}

	SECTION("afterDays shortened below the days counted forgets at the next recompute; lengthened, it brings nothing back")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "forget": { "all": { "afterDays": 10 } } } } })");
		const auto theft = w.Steal(kWhiterun, 10);
		w.Advance(5);
		REQUIRE(w.Knows(kWhiterun, theft));
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/forget/all/afterDays", "3").empty());
		w.core.Update();
		CHECK_FALSE(w.Knows(kWhiterun, theft));
		CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/forget/all/afterDays", "30").empty());
		w.Advance(0.1);
		CHECK_FALSE(w.Knows(kWhiterun, theft));
	}
}

TEST_CASE("a law change applies to the running encounter at the next read; removing the rule that began it doesn't cancel it", "[law-changes]")
{
	World w(LawFile::kRealism);
	w.game.AddGuard(kGuard, kWhiterun);
	w.Necklace();
	REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
	REQUIRE(w.Running()->rule == "arrest");

	SECTION("a response the law adds can be used")
	{
		REQUIRE_FALSE(CanRespond(w.core, "guards:arrest", "guards:influence"));
		CHECK(w.core.SetLaw("/encounters/guards:arrest/responses/guards:influence", "{}").empty());
		CHECK(CanRespond(w.core, "guards:arrest", "guards:influence"));
	}

	SECTION("a response's param the law sets is read")
	{
		REQUIRE(w.core.GetParamFloat("guards:bribe", "price") == 300);
		CHECK(w.core.SetLaw("/encounters/guards:arrest/responses/guards:bribe/params/price", "100").empty());
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 100);
	}

	SECTION("the rule that began it removed, with something left to sentence")
	{
		CHECK(w.core.SetLaw("/jurisdictions/skyrim:whiterun/enforcement/arrest", "null").empty());
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		CHECK(w.game.CountEvents(EventType::kEncounterEnded) == 0);
	}
}

TEST_CASE("punishments due and the criminal record stay as they are: a due fine stays 150 after fines are doubled", "[law-changes]")
{
	SpecWorld w;
	w.DueFine(kWhiterun, 150);
	REQUIRE(w.Fine(kWhiterun) == 150);
	REQUIRE(w.core.CriminalRecord().size() == 1);
	const auto entry = w.core.CriminalRecord()[0];
	CHECK(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft/punishments/fine/params/gold", R"("=incident.unitValue * 2")").empty());
	CHECK(w.Fine(kWhiterun) == 150);
	REQUIRE(w.core.CriminalRecord().size() == 1);
	CheckSameRecord(entry, w.core.CriminalRecord()[0]);
}
