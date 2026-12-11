// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <vector>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr std::string_view kLaborServiceQuest = "0x800~labor.esp";

	bool IsDue(const World& a_world, FormID a_jurisdiction, std::string_view a_punishment)
	{
		const auto* state = a_world.core.StateOf(a_jurisdiction);
		return state && std::ranges::any_of(state->due, [&](const Due& a_due) { return a_due.part.punishment == a_punishment; });
	}

	bool LoadStops(World& a_world, const Json& a_saved)
	{
		Problems problems;
		a_world.core.Load(a_saved, problems);
		return a_world.core.Stopped() && !a_world.core.Errors().empty();
	}

	Json* SavedLaw(Json& a_saved, const Json& a_law)
	{
		if (a_saved == a_law) {
			return &a_saved;
		}
		if (a_saved.is_structured()) {
			for (auto& item : a_saved) {
				if (auto* found = SavedLaw(item, a_law)) {
					return found;
				}
			}
		}
		return nullptr;
	}
}

TEST_CASE("a change, import or merge whose result names something that doesn't resolve is refused, with the path", "[load-checks]")
{
	SpecWorld w;
	const std::vector<std::tuple<std::string, std::string, std::string>> unresolved{
		{ "a statute no jurisdiction has, in a rule's match", R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "match": { "statutes": ["s:none"] } } } } } })",
			"/jurisdictions/s:whiterun/enforcement/arrest/match/statutes" },
		{ "a statute no jurisdiction has, in a modifier's match", R"({ "modifiers": { "s:m": { "label": "$M", "match": { "statutes": ["s:none"] } } } })",
			"/modifiers/s:m/match/statutes" },
		{ "a share's with", R"({ "jurisdictions": { "s:whiterun": { "share": { "a": { "with": ["s:none"] } } } } })", "/jurisdictions/s:whiterun/share/a/with" },
		{ "an uninstalled crime", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "match": { "crimes": ["other:crime"] } } } } } })",
			"/jurisdictions/s:whiterun/statutes/s:theft/match/crimes" },
		{ "an uninstalled encounter", R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "encounter": "other:arrest" } } } } })",
			"/jurisdictions/s:whiterun/enforcement/arrest/encounter" },
		{ "an uninstalled punishment", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "goods": { "punishment": "other:goods" } } } } } } })",
			"/jurisdictions/s:whiterun/statutes/s:theft/punishments/goods/punishment" },
		{ "an uninstalled presenter", R"({ "jurisdictions": { "s:whiterun": { "presenter": "other:presenter" } } })", "/jurisdictions/s:whiterun/presenter" },
		{ "a response the encounter doesn't define", R"({ "encounters": { "guards:arrest": { "responses": { "guards:sing": {} } } } })",
			"/encounters/guards:arrest/responses/guards:sing" },
		{ "another encounter's response", R"({ "encounters": { "guards:arrest": { "responses": { "ambush:run": {} } } } })",
			"/encounters/guards:arrest/responses/ambush:run" },
		{ "an unregistered function", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": "=loadchecktests.unregistered(1) > 0" } } } } })",
			"/jurisdictions/s:whiterun/statutes/s:theft/when" },
		{ "a form that doesn't resolve", R"({ "jurisdictions": { "s:rift": { "faction": "0x800~Missing.esp" } } })", "/jurisdictions/s:rift/faction" },
		{ "a form created in play", R"({ "jurisdictions": { "s:rift": { "faction": "SpawnedThing" } } })", "/jurisdictions/s:rift/faction" },
		{ "days_since('x:y')", R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "when": "=days_since('x:y') < 1" } } } } })x",
			"/jurisdictions/s:whiterun/enforcement/arrest/when" },
		{ "incidents('x:y')", R"x({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": "=incidents('x:y') > 0" } } } } })x",
			"/jurisdictions/s:whiterun/statutes/s:theft/when" }
	};
	for (const auto& [name, patch, path] : unresolved) {
		DYNAMIC_SECTION(name << " is refused by a merge")
		{
			const auto error = w.Try(patch);
			INFO(error);
			CHECK(error.find(path) != std::string::npos);
		}
	}
	SECTION("a change")
	{
		const auto error = w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft/match/crimes", R"(["other:crime"])");
		INFO(error);
		CHECK(error.find("/jurisdictions/s:whiterun/statutes/s:theft/match/crimes") != std::string::npos);
	}
	SECTION("an import")
	{
		const auto error = w.core.ImportLawFile(LawPath("Unresolved.json"), false);
		INFO(error);
		CHECK(error.find("/jurisdictions/w:whiterun/statutes/w:other/match/crimes") != std::string::npos);
	}
	SECTION("a statute that a modifier names")
	{
		REQUIRE(w.Try(R"({ "modifiers": { "s:m": { "label": "$M", "match": { "statutes": ["s:assault"] } } } })").empty());
		for (const auto id : kSpecJurisdictions) {
			if (id != "s:whiterun") {
				REQUIRE(w.core.SetLaw(std::format("/jurisdictions/{}/statutes/s:assault", id), "null").empty());
			}
		}
		SECTION("can't be deleted from the last jurisdiction that has it")
		{
			const auto error = w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:assault", "null");
			INFO(error);
			CHECK(error.find("s:assault") != std::string::npos);
		}
		SECTION("can be deleted from it together with the modifier in one change")
		{
			CHECK(w.core.PatchLaw("", R"({ "modifiers": { "s:m": null }, "jurisdictions": { "s:whiterun": { "statutes": { "s:assault": null } } } })").empty());
		}
	}
}

TEST_CASE("tags need no installed crime", "[load-checks]")
{
	SpecWorld w;
	REQUIRE(std::ranges::none_of(w.core.GetDefinitions().Crimes(), [](const auto& a_crime) { return std::ranges::find(a_crime.second.tags, "arson") != a_crime.second.tags.end(); }));
	SECTION("match.tags [\"arson\"] in a statute")
	{
		CHECK(w.Try(R"({ "jurisdictions": { "s:whiterun": { "statutes": {
		                 "s:arson": { "match": { "tags": ["arson"] }, "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } } } } })")
				  .empty());
	}
	SECTION("incidents('arson') in a rule")
	{
		CHECK(w.Try(R"x({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "when": "=incidents('arson') > 0" } } } } })x").empty());
	}
}

TEST_CASE("a law that uses a punishment whose requires names a form that doesn't resolve is refused", "[load-checks]")
{
	// Installed after the new game's check, so that the law's check is what refuses it.
	SpecWorld w;
	Problems problems;
	w.core.GetDefinitions().LoadDirectory(DefinitionsPath("ExileRequirement"), problems);
	REQUIRE(w.core.GetDefinitions().Punishment("law:exile"));
	CHECK_FALSE(w.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft/punishments/exile", R"({ "punishment": "law:exile" })").empty());
}

TEST_CASE("a statute with the ID of an installed crime is refused, and stops CnP at load", "[load-checks]")
{
	SECTION("on a change")
	{
		SpecWorld w;
		const auto error = w.Try(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "skyrim:theft": { "match": { "crimes": ["skyrim:theft"] } } } } } })");
		INFO(error);
		CHECK(error.find("/jurisdictions/s:whiterun/statutes/skyrim:theft") != std::string::npos);
	}
	SECTION("at load")
	{
		World withoutVanillaReports(LawFile::kNone, Installed{ .vanillaReports = false });
		withoutVanillaReports.Law(R"({ "jurisdictions": { "s:whiterun": { "faction": "0x267EA~Skyrim.esm", "presenter": "guards:conversation",
		                             "statutes": { "skyrim:theft": { "match": { "crimes": ["skyrim:jail_escape"] } } } } } })");
		World withVanillaReports(LawFile::kNone);
		CHECK(LoadStops(withVanillaReports, withoutVanillaReports.core.Save()));
	}
}

TEST_CASE("a law that calls a function a C++ mod registers at kPostLoad passes the check at load", "[load-checks]")
{
	// Once for the whole run, as a mod registers at kPostLoad.
	static const bool registered = RegisterExprFunction("loadchecktests.one", [](const std::vector<double>&, const ExprContext&) { return 1.0; });
	(void)registered;
	REQUIRE(IsExprFunctionRegistered("loadchecktests.one"));
	SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "when": "=loadchecktests.one(0) == 1" } } } } })");
	World loaded(LawFile::kNone);
	Problems problems;
	CHECK(loaded.core.Load(w.core.Save(), problems));
	CHECK_FALSE(loaded.core.Stopped());
	CHECK(loaded.core.Errors().empty());
}

TEST_CASE("a saved law that doesn't pass its checks at load stops CnP, with the law's errors", "[load-checks]")
{
	SECTION("a plugin is gone")
	{
		SpecWorld w;
		const std::string specLawRift = "0x2816B~Skyrim.esm";
		World loaded(LawFile::kNone);
		loaded.game.forms.erase(specLawRift);
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("a handler is gone")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:haafingar": { "presenter": "test:notice" } } })");
		const std::string noticeQuest = "0x800~notice.esp";
		World loaded(LawFile::kNone);
		loaded.game.missingHandlers.insert(noticeQuest);
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("a function is gone")
	{
		SpecWorld w;
		auto saved = w.core.Save();
		auto* law = SavedLaw(saved, w.core.LawSource());
		REQUIRE(law);
		(*law)["jurisdictions"]["s:whiterun"]["statutes"]["s:theft"]["when"] = "=loadchecktests.gone(1) == 1";
		World loaded(LawFile::kNone);
		CHECK(LoadStops(loaded, saved));
		CHECK(Describe(loaded.core.Errors()).find("loadchecktests.gone") != std::string::npos);
	}
}

TEST_CASE("what the save has running is checked at load", "[load-checks]")
{
	// Each save's law names none of the example definitions; only what runs does.
	const Installed withoutExamples{ .examples = false };
	SECTION("a running encounter whose definition is gone")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "enforcement": { "arrest": { "encounter": "ambush:roadside" } } } } })");
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 30);
		w.core.Update();
		REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
		REQUIRE(w.core.SetLaw("/jurisdictions/s:whiterun/enforcement/arrest/encounter", R"("guards:arrest")").empty());
		REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
		World loaded(LawFile::kNone, withoutExamples);
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("custody whose presenter is gone")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "presenter": "test:notice" } } })");
		w.Steal(kWhiterun, 30);
		REQUIRE(w.Custody(kWhiterun));
		REQUIRE(w.core.SetLaw("/jurisdictions/s:whiterun/presenter", R"("guards:conversation")").empty());
		REQUIRE(w.core.GetCustody() == "test:notice");
		World loaded(LawFile::kNone, withoutExamples);
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("a punishment whose definition is gone")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "m": { "punishment": "test:mixed" } } } } } },
		                 "punishments": { "test:mixed": { "order": 1 } } })");
		w.Steal(kWhiterun, 30);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE(w.core.CurrentPunishment() == "test:mixed");
		const auto removeFromLaw = [&] {
			REQUIRE(w.core.PatchLaw("", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "punishments": { "m": null } } } } },
			                                 "punishments": { "test:mixed": null } })")
						.empty());
		};
		SECTION("being carried out")
		{
			removeFromLaw();
			REQUIRE(w.core.CurrentPunishment() == "test:mixed");
		}
		SECTION("due")
		{
			w.core.PunishmentDone("test:mixed", false);
			removeFromLaw();
			REQUIRE(IsDue(w, kWhiterun, "test:mixed"));
		}
		World loaded(LawFile::kNone, withoutExamples);
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("an open incident whose crime isn't installed")
	{
		SpecWorld w;
		REQUIRE(w.ReportCrime("test:vandalism", kWhiterun) != 0);
		World loaded(LawFile::kNone, withoutExamples);
		CHECK(LoadStops(loaded, w.core.Save()));
	}
}

TEST_CASE("a mod can be uninstalled once the law, its incidents and its punishments due are cleared of it", "[load-checks]")
{
	// The example definitions play the mod.
	SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": {
	                 "s:vandal": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "m": { "punishment": "test:mixed" } } } } } } })");
	w.ReportCrime("test:vandalism", kWhiterun);
	REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
	REQUIRE(w.core.CurrentPunishment() == "test:mixed");
	w.core.PunishmentDone("test:mixed", false);
	REQUIRE(IsDue(w, kWhiterun, "test:mixed"));
	REQUIRE(w.ReportCrime("test:vandalism", kWhiterun) != 0);
	REQUIRE(w.core.PatchLaw("", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:vandal": null } } } })").empty());
	World loaded(LawFile::kNone, Installed{ .examples = false });
	SECTION("its incidents pardoned and its punishments due cleared: the save loads, and the record keeps its sentenced incidents")
	{
		w.core.Pardon(kWhiterun, "test:vandalism");
		w.core.ClearPunishmentsDue(kWhiterun, "test:mixed");
		Problems problems;
		CHECK(loaded.core.Load(w.core.Save(), problems));
		CHECK_FALSE(loaded.core.Stopped());
		CHECK(std::ranges::any_of(loaded.core.CriminalRecord(), [](const RecordEntry& a_entry) { return a_entry.crime == "test:vandalism"; }));
	}
	SECTION("with an open incident of its crime, the load stops CnP")
	{
		w.core.ClearPunishmentsDue(kWhiterun, "test:mixed");
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("with one of its punishments due, the load stops CnP")
	{
		w.core.Pardon(kWhiterun, "test:vandalism");
		CHECK(LoadStops(loaded, w.core.Save()));
	}
}

TEST_CASE("a stopped CnP does nothing, and its errors can be read", "[load-checks]")
{
	SpecWorld w;
	w.Steal(kWhiterun, 30);
	const auto saved = w.core.Save();
	World stopped(LawFile::kNone);
	stopped.game.missingHandlers.insert(std::string(kLaborServiceQuest));
	stopped.game.AddGuard(kGuard, kWhiterun);
	REQUIRE(LoadStops(stopped, saved));
	auto& core = stopped.core;
	SECTION("its errors can be read")
	{
		CHECK_FALSE(core.Errors().empty());
	}
	SECTION("reports aren't recorded")
	{
		CHECK(stopped.ReportCrime("skyrim:assault", kWhiterun) == 0);
		CHECK(core.QueueReport({ .crime = "skyrim:assault", .jurisdiction = kWhiterun }) == 0);
		core.Flush();
		CHECK(core.Save() == saved);
	}
	SECTION("crime gold is 0")
	{
		CHECK(core.GetCrimeGold(kWhiterun).Total() == 0);
	}
	SECTION("no encounter begins")
	{
		core.Update();
		CHECK(core.GetRunningEncounter().empty());
		CHECK(stopped.game.CallsOf("fill").empty());
	}
	SECTION("every API call does nothing and returns 0, false or \"\"")
	{
		CHECK(core.GetLaw("").empty());
		CHECK(core.ListLaw("").empty());
		CHECK(core.GetDefinition("/crimes").empty());
		CHECK(core.ListDefinitions("/crimes").empty());
		CHECK(core.GetIncidents(kWhiterun).empty());
		CHECK(core.GetCharges(kWhiterun).empty());
		CHECK_FALSE(core.IsEnforcerWanted(kGuard));
		CHECK(core.RequestEncounter(kGuard).empty());
		CHECK(core.GetRunningEncounter().empty());
		CHECK(core.GetResponses("guards:arrest").empty());
		CHECK_FALSE(core.ChooseResponse("guards:arrest", "guards:resist"));
		CHECK(core.GetEnforcer("guards:arrest") == 0);
		CHECK_FALSE(core.SubmitTo(kGuard));
		CHECK(core.GetCustody().empty());
		CHECK(core.GetModifiers().empty());
		CHECK(core.GetSentence() == 0);
		CHECK(core.GetPunishments(1).empty());
		CHECK(core.GetSentenceValue(1, "skyrim:fine", "gold") == 0);
		CHECK_FALSE(core.MeetsRequirement(1, "skyrim:fine"));
		CHECK(core.GetConversions(1, "skyrim:fine").empty());
		CHECK(core.Convert(1, "skyrim:fine", "serve", 0) == 0);
		CHECK(core.GetSentenceCharges(1) == 0);
		CHECK(core.GetChargeCrime(1, 0).empty());
		CHECK(core.GetChargeStatute(1, 0).empty());
		CHECK(core.GetChargeValue(1, 0, "skyrim:fine", "gold") == 0);
		CHECK_FALSE(core.AcceptSentence(1));
		CHECK(core.GetJurisdiction("guards:arrest") == 0);
		CHECK(core.CurrentPunishment().empty());
		CHECK(core.GetParamFloat("skyrim:fine", "gold") == 0);
		CHECK(core.GetParamString("skyrim:fine", "gold").empty());
		CHECK(core.GetParamForm("skyrim:fine", "gold") == 0);
		core.Pardon(kWhiterun, "");
		core.PardonIncident(1);
		core.ClearPunishmentsDue(kWhiterun);
		core.CancelEncounter("guards:arrest");
		core.EndCustody("guards:conversation");
		core.PunishmentDone("skyrim:fine", true);
		core.Flush();
		CHECK(core.Save() == saved);
	}
	SECTION("law changes and imports are refused")
	{
		CHECK_FALSE(core.SetLaw("/jurisdictions/s:whiterun/statutes", "{}").empty());
		CHECK_FALSE(core.PatchLaw("", "{}").empty());
		CHECK_FALSE(core.ImportLaw(Json::object(), true).empty());
		CHECK_FALSE(core.ImportLawFile(LawPath("Whole.json"), false).empty());
	}
}

TEST_CASE("saving while stopped writes back what was loaded; once the cause is fixed, the save loads as it was", "[load-checks]")
{
	SpecWorld w;
	w.DueFine(kWhiterun, 30);
	w.Steal(kRift, 10);
	REQUIRE(w.Custody(kRift));
	const auto saved = w.core.Save();

	World loaded(LawFile::kNone);
	loaded.game.npcs = w.game.npcs;
	loaded.game.aliases = w.game.aliases;
	loaded.game.missingHandlers.insert(std::string(kLaborServiceQuest));
	REQUIRE(LoadStops(loaded, saved));
	SECTION("saving while stopped writes back what was loaded")
	{
		CHECK(loaded.core.Save() == saved);
	}
	SECTION("once the cause is fixed, the law, incidents, custody and punishments due are as before")
	{
		const auto written = loaded.core.Save();
		loaded.game.missingHandlers.clear();
		Problems problems;
		REQUIRE(loaded.core.Load(written, problems));
		REQUIRE_FALSE(loaded.core.Stopped());
		CHECK(loaded.core.GetLaw("") == w.core.GetLaw(""));
		CHECK(loaded.core.GetIncidents(kRift) == w.core.GetIncidents(kRift));
		CHECK(loaded.InCustody(kRift));
		CHECK(loaded.Fine(kWhiterun) == 30);
	}
}

TEST_CASE("an error found when the game starts, such as an address this version of the game lacks, stops every new game and load", "[load-checks]")
{
	SpecWorld w;
	w.Steal(kWhiterun, 30);
	const auto saved = w.core.Save();
	World loaded(LawFile::kNone);
	loaded.core.FailAtStart({ { "", { "$CnP_Error_AddressesMissing", { "1.8.0.0", "PayFine, StartAlarm" } } } });
	SECTION("a load stops with it, and saving writes back what was loaded")
	{
		REQUIRE(LoadStops(loaded, saved));
		CHECK(Describe(loaded.core.Errors()).find("PayFine, StartAlarm") != std::string::npos);
		CHECK(loaded.core.Save() == saved);
	}
	SECTION("a new game stops with it")
	{
		loaded.core.NewGame();
		CHECK(loaded.core.Stopped());
		CHECK(Describe(loaded.core.Errors()).find("1.8.0.0") != std::string::npos);
	}
}
