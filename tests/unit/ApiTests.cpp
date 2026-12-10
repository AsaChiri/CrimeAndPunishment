// SPDX-License-Identifier: GPL-3.0-or-later
#include "MenuWorld.h"
#include "SpecLaw.h"

#include "core/Api.h"
#include "ui/Client.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <iterator>

using namespace cnp;
using namespace cnp::test;

namespace
{
	std::size_t Occurrences(const std::vector<std::uint32_t>& a_ids, std::uint32_t a_id)
	{
		return static_cast<std::size_t>(std::ranges::count(a_ids, a_id));
	}

	struct ErrorSink final : CnP::API::IErrorSink
	{
		void Error(const char* a_text) noexcept override { texts.emplace_back(a_text ? a_text : ""); }

		std::vector<std::string> texts;
	};

	struct Twins
	{
		Twins()
		{
			for (auto* world : { &papyrus, &cpp }) {
				world->game.AddGuard(kGuard, kWhiterun).available = false;
				world->Steal(kWhiterun, 10);
				world->ReportCrime("skyrim:assault", kWhiterun);
			}
		}

		// A modifier, for sentencing.
		static constexpr std::string_view kHalf = R"({ "modifiers": { "m:half": { "label": "$Half", "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } } })";
		SpecWorld papyrus{ kHalf };
		SpecWorld cpp{ kHalf };
		cnp::Api api{ cpp.core };
	};
}

TEST_CASE("the C++ API has each call of the Papyrus API, whose functions call it, and each does what the core does; the law calls return true, or false with the error written to the IErrorSink", "[api]")
{
	Twins t;
	ErrorSink errors;
	auto& api = t.api;
	auto& core = t.papyrus.core;
	const ui::Client client(api);

	SECTION("Pardon")
	{
		t.papyrus.core.Pardon(kWhiterun, "skyrim:theft");
		t.api.Pardon(kWhiterun, "skyrim:theft");
		CHECK(t.cpp.Known(kWhiterun, "skyrim:theft") == 0);
		CHECK(t.cpp.core.Save() == t.papyrus.core.Save());
	}

	SECTION("SubmitTo")
	{
		const bool papyrus = t.papyrus.core.SubmitTo(kGuard);
		CHECK(t.api.SubmitTo(kGuard) == papyrus);
		CHECK(t.cpp.InCustody(kWhiterun));
		CHECK(t.cpp.core.Save() == t.papyrus.core.Save());
		const bool whileInCustody = t.papyrus.core.SubmitTo(kGuard);
		CHECK(t.api.SubmitTo(kGuard) == whileInCustody);
	}

	SECTION("an encounter: IsEnforcerWanted, RequestEncounter, GetRunningEncounter, GetEnforcer, GetJurisdiction, GetResponses, ChooseResponse, CancelEncounter")
	{
		CHECK(api.IsEnforcerWanted(kGuard) == core.IsEnforcerWanted(kGuard));
		const auto encounter = core.RequestEncounter(kGuard);
		REQUIRE_FALSE(encounter.empty());
		CHECK(ui::TextOf([&](auto& a_scratch) { return api.RequestEncounter(kGuard, a_scratch); }) == encounter);
		CHECK(client.GetRunningEncounter() == encounter);
		CHECK(api.GetEnforcer(encounter.c_str()) == kGuard);
		CHECK(api.GetJurisdiction(encounter.c_str()) == kWhiterun);
		const auto responses = core.GetResponses(encounter);
		REQUIRE_FALSE(responses.empty());
		CHECK(ui::NamesOf([&](auto& a_names) { api.GetResponses(encounter.c_str(), a_names); }) == responses);
		const bool chosen = core.ChooseResponse(encounter, responses.front());
		CHECK(api.ChooseResponse(encounter.c_str(), responses.front().c_str()) == chosen);
		core.CancelEncounter(encounter);
		api.CancelEncounter(encounter.c_str());
		CHECK(client.GetRunningEncounter().empty());
		CHECK(t.cpp.core.Save() == t.papyrus.core.Save());
	}

	SECTION("custody: GetCustody, GetJurisdiction, EndCustody")
	{
		REQUIRE(core.SubmitTo(kGuard));
		REQUIRE(api.SubmitTo(kGuard));
		const auto presenter = core.GetCustody();
		REQUIRE_FALSE(presenter.empty());
		CHECK(client.GetCustody() == presenter);
		CHECK(api.GetJurisdiction(presenter.c_str()) == kWhiterun);
		core.EndCustody(presenter);
		api.EndCustody(presenter.c_str());
		CHECK(client.GetCustody().empty());
		CHECK(t.cpp.core.Save() == t.papyrus.core.Save());
	}

	SECTION("sentencing, then the punishment carried out: the sentence's calls, AcceptSentence, the params, PunishmentDone")
	{
		REQUIRE(core.SubmitTo(kGuard));
		REQUIRE(api.SubmitTo(kGuard));
		const auto modifiers = core.GetModifiers();
		CHECK(ui::NamesOf([&](auto& a_names) { api.GetModifiers(a_names); }) == modifiers);
		REQUIRE_FALSE(modifiers.empty());
		const auto plain = core.GetSentence();
		REQUIRE(plain != 0);
		CHECK(api.GetSentence() == plain);
		const auto sentence = core.ApplyModifier(plain, modifiers.front());
		REQUIRE(sentence != 0);
		CHECK(api.ApplyModifier(plain, modifiers.front().c_str()) == sentence);

		const auto punishments = core.GetPunishments(sentence);
		REQUIRE(std::ranges::contains(punishments, "skyrim:fine"));
		CHECK(ui::NamesOf([&](auto& a_names) { api.GetPunishments(sentence, a_names); }) == punishments);
		CHECK(api.GetSentenceValue(sentence, "skyrim:fine", "gold") == core.GetSentenceValue(sentence, "skyrim:fine", "gold"));
		CHECK(api.MeetsRequirement(sentence, "skyrim:fine") == core.MeetsRequirement(sentence, "skyrim:fine"));
		const auto conversions = core.GetConversions(sentence, "skyrim:fine");
		REQUIRE_FALSE(conversions.empty());
		CHECK(ui::NamesOf([&](auto& a_names) { api.GetConversions(sentence, "skyrim:fine", a_names); }) == conversions);
		const auto charges = core.GetSentenceCharges(sentence);
		REQUIRE(charges > 0);
		CHECK(api.GetSentenceCharges(sentence) == charges);
		for (std::uint32_t charge = 0; charge < charges; ++charge) {
			CHECK(ui::TextOf([&](auto& a_scratch) { return api.GetChargeCrime(sentence, charge, a_scratch); }) == core.GetChargeCrime(sentence, charge));
			CHECK(ui::TextOf([&](auto& a_scratch) { return api.GetChargeStatute(sentence, charge, a_scratch); }) == core.GetChargeStatute(sentence, charge));
			CHECK(api.GetChargeValue(sentence, charge, "skyrim:fine", "gold") == core.GetChargeValue(sentence, charge, "skyrim:fine", "gold"));
		}
		const auto converted = core.Convert(sentence, "skyrim:fine", conversions.front(), 0);
		REQUIRE(converted != 0);
		CHECK(api.Convert(sentence, "skyrim:fine", conversions.front().c_str(), 0) == converted);
		REQUIRE(core.AcceptSentence(converted));
		CHECK(api.AcceptSentence(converted));

		const auto punishment = core.CurrentPunishment();
		REQUIRE_FALSE(punishment.empty());
		CHECK(api.GetJurisdiction(punishment.c_str()) == kWhiterun);
		CHECK(api.GetParamFloat(punishment.c_str(), "days") == core.GetParamFloat(punishment, "days"));
		core.PunishmentDone(punishment, true);
		api.PunishmentDone(punishment.c_str(), true);
		CHECK(t.cpp.core.Save() == t.papyrus.core.Save());
	}

	SECTION("GetParamFloat, GetParamString and GetParamForm, by the type of the param")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:mixed": { "match": { "crimes": ["test:vandalism"] },
		    "punishments": { "m": { "punishment": "test:mixed", "params": { "x": 2.5, "text": "abc", "item": "0x58F72~Skyrim.esm" } } } } } } } })");
		w.ReportCrime("test:vandalism", kWhiterun);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		cnp::Api mixed(w.core);
		CHECK(mixed.GetParamFloat("test:mixed", "x") == 2.5);
		CHECK(ui::TextOf([&](auto& a_scratch) { return mixed.GetParamString("test:mixed", "text", a_scratch); }) == "abc");
		CHECK(mixed.GetParamForm("test:mixed", "item") == kBribery);
	}

	SECTION("SetLaw")
	{
		CHECK(t.papyrus.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft/title", R"("$Theft")").empty());
		CHECK(t.api.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft/title", R"("$Theft")", &errors));
		CHECK(errors.texts.empty());
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());

		const auto error = t.papyrus.core.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft/match/crimes", R"(["no:such"])");
		REQUIRE_FALSE(error.empty());
		CHECK_FALSE(t.api.SetLaw("/jurisdictions/s:whiterun/statutes/s:theft/match/crimes", R"(["no:such"])", &errors));
		CHECK(errors.texts == std::vector{ error });
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());
	}

	SECTION("PatchLaw")
	{
		CHECK(t.papyrus.core.PatchLaw("/jurisdictions/s:whiterun/statutes/s:theft", R"({ "title": "$Theft" })").empty());
		CHECK(t.api.PatchLaw("/jurisdictions/s:whiterun/statutes/s:theft", R"({ "title": "$Theft" })", &errors));
		CHECK(errors.texts.empty());
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());

		const auto error = t.papyrus.core.PatchLaw("/jurisdictions/s:whiterun/statutes/s:theft", R"({ "punishments": { "fine": { "punishment": "no:such" } } })");
		REQUIRE_FALSE(error.empty());
		CHECK_FALSE(t.api.PatchLaw("/jurisdictions/s:whiterun/statutes/s:theft", R"({ "punishments": { "fine": { "punishment": "no:such" } } })", &errors));
		CHECK(errors.texts == std::vector{ error });
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());
	}

	SECTION("ImportLaw")
	{
		const auto title = LawPath("Title.json");
		CHECK(t.papyrus.core.ImportLawFile(title, true).empty());
		CHECK(t.api.ImportLaw(title.c_str(), true, &errors));
		CHECK(errors.texts.empty());
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());

		const auto broken = LawPath("Broken.json");
		const auto error = t.papyrus.core.ImportLawFile(broken, true);
		REQUIRE_FALSE(error.empty());
		CHECK_FALSE(t.api.ImportLaw(broken.c_str(), true, &errors));
		CHECK(errors.texts == std::vector{ error });
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());
	}
}

TEST_CASE("GetJurisdiction and the params, by the ID of the running encounter, its responses, the custody's presenter or the punishment carried out", "[api]")
{
	SECTION("the running encounter")
	{
		World w(LawFile::kRealism);
		w.game.npcs.push_back(Npc{ .id = kHunter, .factions = { kHunters } });
		w.ReportCrime("skyrim:murder", kWhiterun);
		w.Advance(7);
		REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
		CHECK(w.core.GetJurisdiction("ambush:roadside") == kWhiterun);
		CHECK(w.core.GetParamFloat("ambush:roadside", "gang") == 1);
	}

	SECTION("one of the running encounter's responses")
	{
		World w(LawFile::kRealism);
		w.game.AddGuard(kGuard, kWhiterun);
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 300);
	}

	SECTION("the custody's presenter")
	{
		World w(LawFile::kRealism);
		w.Necklace();
		REQUIRE(w.Custody(kWhiterun));
		CHECK(w.core.GetJurisdiction("magistrate:court") == kWhiterun);
		CHECK(w.core.GetParamForm("magistrate:court", "courtroom") == kCourtroom);
	}

	SECTION("guards:conversation during custody gives the jurisdiction in custody")
	{
		World w(LawFile::kRealism);
		w.ReportCrime("skyrim:assault", kHaafingar);
		REQUIRE(w.Custody(kHaafingar));
		CHECK(w.core.GetJurisdiction("guards:conversation") == kHaafingar);
	}

	SECTION("the punishment being carried out, with a param of each type")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:mixed": { "match": { "crimes": ["test:vandalism"] },
		    "punishments": { "m": { "punishment": "test:mixed",
		                            "params": { "x": 2.5, "text": "abc", "item": "0x58F72~Skyrim.esm", "flag": true, "n": 3 } } } } } } } })");
		w.ReportCrime("test:vandalism", kWhiterun);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE(w.core.CurrentPunishment() == "test:mixed");
		CHECK(w.core.GetJurisdiction("test:mixed") == kWhiterun);
		CHECK(w.core.GetParamFloat("test:mixed", "x") == 2.5);
		CHECK(w.core.GetParamString("test:mixed", "text") == "abc");
		CHECK(w.core.GetParamForm("test:mixed", "item") == kBribery);
		CHECK(w.core.GetParamFloat("test:mixed", "flag") == 1);
		CHECK(w.core.GetParamFloat("test:mixed", "n") == 3);
	}

	SECTION("any other ID gives none or the empty value")
	{
		World w(LawFile::kRealism);
		w.game.AddGuard(kGuard, kWhiterun);
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		struct Other
		{
			std::string_view what;
			std::string_view id;
			std::string_view param;
		};
		const Other others[] = {
			{ "nothing", "no:such", "x" },
			{ "an encounter not running", "guards:attack", "x" },
			{ "a response of an encounter not running", "ambush:fight", "x" },
			{ "a presenter, outside custody", "magistrate:court", "courtroom" },
			{ "a punishment not being carried out", "skyrim:fine", "gold" },
		};
		for (const auto& [what, id, param] : others) {
			INFO(id << ", " << what);
			CHECK(w.core.GetJurisdiction(id) == 0);
			CHECK(w.core.GetParamFloat(id, param) == 0);
			CHECK(w.core.GetParamString(id, param).empty());
			CHECK(w.core.GetParamForm(id, param) == 0);
		}
	}
}

TEST_CASE("GetIncidents gives the open incidents a jurisdiction knows of; with a name, those incidents(name) counts", "[api]")
{
	World w(LawFile::kRealism);
	const auto necklace = w.Necklace();
	const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("by name")
	{
		CHECK(Sorted(w.core.GetIncidents(kWhiterun, "")) == Sorted({ necklace, assault }));
		CHECK(w.core.GetIncidents(kWhiterun, "property") == std::vector{ necklace });
		CHECK(w.core.GetIncidents(kWhiterun, "realism:theft") == std::vector{ necklace });
		CHECK(w.core.GetIncidents(kWhiterun, "skyrim:murder").empty());
	}

	SECTION("an incident shared to the jurisdiction is listed there")
	{
		w.Advance(2);
		CHECK(w.core.GetIncidents(kHaafingar, "") == std::vector{ assault });
	}

	SECTION("after PardonIncident of the theft, only the assault")
	{
		w.core.PardonIncident(necklace);
		w.core.Flush();
		CHECK(w.core.GetIncidents(kWhiterun, "") == std::vector{ assault });
	}
}

TEST_CASE("GetCharges gives the open incidents a jurisdiction charges, each once; with a name, those of the charges charges(name) counts", "[api]")
{
	World w(LawFile::kRealism);
	const auto necklace = w.Necklace();
	const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);

	SECTION("by name")
	{
		CHECK(Sorted(w.core.GetCharges(kWhiterun, "")) == Sorted({ necklace, assault }));
		CHECK(w.core.GetCharges(kWhiterun, "property") == std::vector{ necklace });
	}

	SECTION("a theft of unitValue 0, which realism:theft doesn't charge, is known but not charged")
	{
		const auto worthless = w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 0));
		CHECK(Occurrences(w.core.GetIncidents(kWhiterun, "realism:theft"), worthless) == 1);
		CHECK(Occurrences(w.core.GetCharges(kWhiterun, "realism:theft"), worthless) == 0);
	}

	SECTION("an incident two statutes charge is listed once")
	{
		w.Law(R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:larceny": { "match": { "crimes": ["skyrim:theft"] },
		                                              "punishments": { "goods": { "punishment": "skyrim:confiscation" } } } } } } })",
			true);
		REQUIRE(w.core.Charges(kWhiterun).size() == 3);
		CHECK(Occurrences(w.core.GetCharges(kWhiterun, ""), necklace) == 1);
	}
}

TEST_CASE("GetIncidents and GetCharges give each ID once; ListLawFiles the law files by name; ListErrors why CnP stopped", "[api]")
{
	struct Ids final : CnP::API::IIdSink
	{
		void Add(CnP::API::ID a_id) noexcept override { ids.push_back(a_id); }
		std::vector<std::uint32_t> ids;
	};
	const auto incidents = [](Api& a_api, FormID a_jurisdiction, const char* a_name, bool a_charged) {
		Ids sink;
		if (a_charged) {
			a_api.GetCharges(a_jurisdiction, a_name, sink);
		} else {
			a_api.GetIncidents(a_jurisdiction, a_name, sink);
		}
		return sink.ids;
	};
	MenuWorld w;
	const ui::Client client(w.api);
	const auto necklace = w.world.Necklace();
	const auto assault = w.world.ReportCrime("skyrim:assault", kWhiterun);
	CHECK(incidents(w.api, kWhiterun, "", false) == w.world.core.GetIncidents(kWhiterun));
	CHECK(incidents(w.api, kWhiterun, "skyrim:theft", true) == std::vector<std::uint32_t>{ necklace });
	CHECK(incidents(w.api, kWhiterun, "violent", true) == std::vector<std::uint32_t>{ assault });
	CHECK(incidents(w.api, kRift, "", true).empty());

	w.laws.Write("a.json", "{}");
	w.laws.Write("Notes.txt", "");
	std::filesystem::create_directories(w.laws.path / "Folder.json");
	CHECK(client.ListLawFiles() == std::vector<std::string>{ "a", "Vanilla" });
	CHECK(client.ListErrors().empty());

	World stopped(LawFile::kNone);
	stopped.game.missingHandlers.insert("0x800~labor.esp");
	Problems problems;
	stopped.core.Load(Json::object(), problems);
	REQUIRE(stopped.core.Stopped());
	Api api(stopped.core);
	const ui::Client stoppedClient(api);
	CHECK(stoppedClient.ListErrors().size() == stopped.core.Errors().size());
	CHECK(incidents(api, kWhiterun, "", false).empty());
}

TEST_CASE("ImportLaw and ExportLaw name a file in the law files' folder; a name with a folder is refused, and nothing is read or written", "[api]")
{
	SpecWorld world;
	const LawFolder outside;
	const auto folder = outside.path / "Laws";
	std::filesystem::create_directories(folder);
	Api api(world.core, folder);
	ErrorSink errors;
	outside.Write("Elsewhere.json", R"({ "jurisdictions": { "s:whiterun": { "statutes": { "s:theft": { "title": "$Elsewhere" } } } } })");
	const auto law = world.core.LawSource();

	for (const auto* name : { "../Elsewhere", "..\\Elsewhere", "Sub/Mine", "" }) {
		INFO(name);
		CHECK_FALSE(api.ImportLaw(name, true, &errors));
		CHECK(world.core.LawSource() == law);
		CHECK_FALSE(api.ExportLaw(name, &errors));
	}
	CHECK(errors.texts.size() == 8);
	CHECK(std::filesystem::is_empty(folder));
	CHECK(std::ranges::distance(std::filesystem::directory_iterator(outside.path)) == 3);  // Vanilla.json, Elsewhere.json and Laws

	CHECK(api.ExportLaw("Mine", &errors));
	CHECK(std::filesystem::exists(folder / "Mine.json"));
}
