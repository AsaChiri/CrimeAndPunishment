// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include "core/Api.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>

using namespace cnp;
using namespace cnp::test;

namespace
{
	// The game's own save brings back its NPCs and what its aliases hold.
	std::unique_ptr<World> Reload(const World& a_from)
	{
		auto to = std::make_unique<World>(LawFile::kNone);
		to->game.now = a_from.game.now;
		to->game.npcs = a_from.game.npcs;
		to->game.aliases = a_from.game.aliases;
		Problems problems;
		const bool loaded = to->core.Load(a_from.core.Save(), problems);
		INFO(Describe(problems));
		REQUIRE(loaded);
		return to;
	}

	void CheckSameState(const Core& a_saved, const Core& a_loaded)
	{
		CHECK(a_loaded.LawSource() == a_saved.LawSource());

		const auto jurisdictions = a_saved.KnownJurisdictions();
		REQUIRE(Sorted(a_loaded.KnownJurisdictions()) == Sorted(jurisdictions));
		for (const auto jurisdiction : jurisdictions) {
			const auto& saved = *a_saved.StateOf(jurisdiction);
			const auto* loaded = a_loaded.StateOf(jurisdiction);
			REQUIRE(loaded);
			REQUIRE(loaded->known.size() == saved.known.size());
			for (const auto& [id, knowledge] : saved.known) {
				REQUIRE(loaded->known.contains(id));
				CHECK(loaded->known.at(id).since == knowledge.since);
				CHECK(loaded->known.at(id).counted == knowledge.counted);
				const auto* incident = a_saved.FindIncident(id);
				const auto* restored = a_loaded.FindIncident(id);
				REQUIRE(restored);
				CHECK(restored->crime == incident->crime);
				CHECK(restored->origin == incident->origin);
				CHECK(restored->victim == incident->victim);
				CHECK(restored->day == incident->day);
				CHECK(restored->fields == incident->fields);
			}
			CHECK(loaded->log == saved.log);
			REQUIRE(loaded->due.size() == saved.due.size());
			for (std::size_t i = 0; i < saved.due.size(); ++i) {
				CHECK(loaded->due[i].id == saved.due[i].id);
				CHECK(loaded->due[i].day == saved.due[i].day);
				CHECK(loaded->due[i].part.punishment == saved.due[i].part.punishment);
				CHECK(loaded->due[i].part.original == saved.due[i].part.original);
				CHECK(loaded->due[i].part.converted == saved.due[i].part.converted);
			}
		}

		REQUIRE(a_loaded.CriminalRecord().size() == a_saved.CriminalRecord().size());
		for (std::size_t i = 0; i < a_saved.CriminalRecord().size(); ++i) {
			CheckSameRecord(a_saved.CriminalRecord()[i], a_loaded.CriminalRecord()[i]);
		}

		CHECK(a_loaded.GetRunningEncounter() == a_saved.GetRunningEncounter());
		if (const auto* encounter = a_saved.FindEncounter(a_saved.GetRunningEncounter())) {
			const auto* running = a_loaded.FindEncounter(a_loaded.GetRunningEncounter());
			REQUIRE(running);
			CHECK(running->definition == encounter->definition);
			CHECK(running->jurisdiction == encounter->jurisdiction);
			CHECK(running->began == encounter->began);
			CHECK(running->set == encounter->set);
			CHECK(running->rule == encounter->rule);
		}

		REQUIRE(a_loaded.CustodyState().has_value() == a_saved.CustodyState().has_value());
		if (a_saved.CustodyState()) {
			CHECK(a_loaded.CustodyState()->jurisdiction == a_saved.CustodyState()->jurisdiction);
			CHECK(a_loaded.CustodyState()->enforcer == a_saved.CustodyState()->enforcer);
			CHECK(a_loaded.CustodyState()->presenter == a_saved.CustodyState()->presenter);
			CHECK(a_loaded.CustodyState()->began == a_saved.CustodyState()->began);
		}

		CHECK(a_loaded.CurrentPunishment() == a_saved.CurrentPunishment());
		REQUIRE(a_loaded.GetStage().has_value() == a_saved.GetStage().has_value());
		if (a_saved.GetStage()) {
			CHECK(a_loaded.GetStage()->jurisdiction == a_saved.GetStage()->jurisdiction);
			CHECK(a_loaded.GetStage()->queue == a_saved.GetStage()->queue);
			CHECK(a_loaded.GetStage()->next == a_saved.GetStage()->next);
			CHECK(a_loaded.GetStage()->current == a_saved.GetStage()->current);
		}
	}
}

TEST_CASE("the law, what jurisdictions know, the record, custody, the running encounter, the log and punishments are saved and restored equal", "[saves]")
{
	SpecWorld w(R"({ "jurisdictions": { "s:whiterun": {
	    "forget": { "all": { "afterDays": 30 } },
	    "share": { "violent": { "match": { "tags": ["violent"] }, "with": ["s:rift"], "afterDays": 1 } } } } })");
	w.DueFine(kRift, 30);
	w.Steal(kWhiterun, 10);
	w.ReportCrime("skyrim:assault", kWhiterun);
	w.Advance(1);
	auto& guard = w.game.AddGuard(kGuard, kWhiterun);
	w.core.Update();
	REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
	REQUIRE(w.core.ChooseResponse("guards:arrest", "guards:resist"));
	guard.available = false;

	SECTION("with an encounter running")
	{
		const auto saved = w.core.Save();
		const auto other = Reload(w);
		CHECK(other->core.Save() == saved);
		CheckSameState(w.core, other->core);
	}

	SECTION("in custody")
	{
		REQUIRE(w.core.SubmitTo(kGuard));
		const auto saved = w.core.Save();
		const auto other = Reload(w);
		CHECK(other->core.Save() == saved);
		CheckSameState(w.core, other->core);
	}

	SECTION("while a punishment is carried out: its handler's PunishmentDone after the load counts")
	{
		REQUIRE(w.core.SubmitTo(kGuard));
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence()));
		REQUIRE(w.core.CurrentPunishment() == "skyrim:confiscation");
		const auto saved = w.core.Save();
		const auto other = Reload(w);
		CHECK(other->core.Save() == saved);
		CheckSameState(w.core, other->core);

		other->core.PunishmentDone("skyrim:confiscation", true);
		const auto* ended = other->game.LastEvent(EventType::kPunishmentEnded);
		REQUIRE(ended);
		CHECK(ended->text == "skyrim:confiscation");
		CHECK(ended->number == 1);
		const auto told = other->game.CallsOf("punishment");
		REQUIRE_FALSE(told.empty());
		CHECK(told.back().text == "skyrim:fine");
	}
}

TEST_CASE("after a load, the law is compiled, state restored and checked, then charges are calculated and enforcement worked out", "[saves]")
{
	SECTION("a save that passes its check: its charges, and an encounter begun from them")
	{
		SpecWorld w;
		const auto theft = w.Steal(kWhiterun, 10);
		World other(LawFile::kNone);
		other.game.AddGuard(kGuard, kWhiterun);
		Problems problems;
		REQUIRE(other.core.Load(w.core.Save(), problems));
		CHECK(other.core.GetCharges(kWhiterun) == std::vector{ theft });
		CHECK(other.core.GetRunningEncounter() == "guards:arrest");
		CHECK(other.Enforcer() == kGuard);
	}

	SECTION("a save that fails its check: nothing is charged and nothing begins")
	{
		SpecWorld w;
		w.ReportCrime("test:vandalism", kWhiterun);
		w.Steal(kWhiterun, 10);
		World other(LawFile::kNone, Installed{ .examples = false });
		other.game.AddGuard(kGuard, kWhiterun);
		Problems problems;
		CHECK_FALSE(other.core.Load(w.core.Save(), problems));
		CHECK(other.core.Stopped());
		CHECK(other.Charged(kWhiterun) == 0);
		CHECK(other.game.CallsOf("encounter").empty());
	}
}

TEST_CASE("encounter and custody timeouts count game time across a load", "[saves]")
{
	SpecWorld w;
	w.game.now = 10 * kHour;
	auto& guard = w.game.AddGuard(kGuard, kWhiterun);

	SECTION("an encounter begun at hour 10 with a 1 h timeout, saved at 10.5 and loaded, is cancelled at 11")
	{
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		guard.available = false;
		w.Advance(0.5 * kHour);
		const auto other = Reload(w);
		other->game.now = 11 * kHour - kSecond;
		other->core.Update();
		CHECK(other->core.GetRunningEncounter() == "guards:arrest");
		other->game.now = 11 * kHour + kSecond;
		other->core.Update();
		CHECK(other->core.GetRunningEncounter().empty());
	}

	SECTION("custody begun at hour 10 with a 1 h timeout, saved at 10.5 and loaded, ends at 11")
	{
		guard.available = false;
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.SubmitTo(kGuard));
		REQUIRE(w.core.GetCustody() == "guards:conversation");
		w.Advance(0.5 * kHour);
		const auto other = Reload(w);
		other->game.now = 11 * kHour - kSecond;
		other->core.Update();
		CHECK(other->core.GetCustody() == "guards:conversation");
		other->game.now = 11 * kHour + kSecond;
		other->core.Update();
		CHECK(other->core.GetCustody().empty());
	}
}

TEST_CASE("incident IDs aren't reused after a load", "[saves]")
{
	SpecWorld w;
	const auto recorded = w.Steal(kWhiterun, 10);
	const auto reserved = w.core.QueueReport({ .crime = "skyrim:theft", .jurisdiction = kWhiterun, .fields = Theft(1, 10) });
	const auto other = Reload(w);
	other->core.Flush();
	const auto next = other->ReportCrime("skyrim:theft", kWhiterun, Theft(1, 10));
	CHECK(next != 0);
	CHECK(next != recorded);
	CHECK(next != reserved);
}

TEST_CASE("each saved record has its own version number, and a record saved at an older version loads", "[saves]")
{
	SECTION("each record of the saved state, one per member, has its own version")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 10);
		const auto saved = w.core.Save();
		REQUIRE(saved.is_object());
		REQUIRE_FALSE(saved.empty());
		for (const auto& [name, record] : saved.items()) {
			INFO(name);
			REQUIRE(record.is_object());
			REQUIRE(record.contains("version"));
			CHECK(record["version"].is_number_integer());
		}
	}

	SECTION("saves written before a record's version changed load")
	{
		const std::filesystem::path folder = Data("tests/unit/data/Saves");
		if (!std::filesystem::exists(folder) || std::filesystem::is_empty(folder)) {
			SKIP("no saves of an older version yet: one is added to this folder when a record's version changes");
		}
		for (const auto& file : std::filesystem::directory_iterator(folder)) {
			INFO(file.path().string());
			std::ifstream stream(file.path());
			std::stringstream text;
			text << stream.rdbuf();
			std::string error;
			const auto saved = json::Parse(text.str(), error);
			REQUIRE(saved);
			World w(LawFile::kNone);
			Problems problems;
			CHECK(w.core.Load(*saved, problems));
			CHECK(problems.empty());
		}
	}
}

TEST_CASE("forms are saved as plugin name plus local ID, so the same form is found after the load order changes", "[saves]")
{
	SpecWorld w;
	const auto assault = w.core.ReportNow({ .crime = "skyrim:assault", .victim = kHunters, .jurisdiction = kWhiterun });
	const auto saved = w.core.Save();
	CHECK(saved.dump().find("0x805~CnPExampleHunters.esp") != std::string::npos);

	World moved(LawFile::kNone);
	constexpr FormID kHuntersOnePlaceLater = 0x06000805;
	moved.game.forms["0x805~CnPExampleHunters.esp"] = kHuntersOnePlaceLater;
	Problems problems;
	REQUIRE(moved.core.Load(saved, problems));
	REQUIRE(moved.core.FindIncident(assault));
	CHECK(moved.core.FindIncident(assault)->victim == kHuntersOnePlaceLater);
}

TEST_CASE("a saved form that no longer exists, such as a victim from a removed plugin, is read as none", "[saves]")
{
	SpecWorld w;
	const auto assault = w.core.ReportNow({ .crime = "skyrim:assault", .victim = kHunters, .jurisdiction = kWhiterun });

	World removed(LawFile::kNone);
	removed.game.forms.erase("0x805~CnPExampleHunters.esp");
	Problems problems;
	REQUIRE(removed.core.Load(w.core.Save(), problems));
	REQUIRE(removed.core.FindIncident(assault));
	CHECK(removed.core.FindIncident(assault)->victim == 0);
}

TEST_CASE("a form created in play that the game deletes names none from then on, in an incident and its save; a report sent before names none too",
	"[saves]")
{
	SpecWorld w;
	constexpr FormID kSpawned = 0xFF000832;
	const auto assault = w.core.ReportNow({ .crime = "skyrim:assault", .victim = kSpawned, .jurisdiction = kWhiterun });
	Params fields;
	fields.Set("item", static_cast<double>(kSpawned));
	fields.Set("count", static_cast<double>(kSpawned));
	const auto theft = w.core.QueueReport({ .crime = "skyrim:theft", .victim = kSpawned, .jurisdiction = kWhiterun, .fields = fields });
	w.core.FormDeleted(kSpawned);
	w.core.Flush();
	REQUIRE(w.core.FindIncident(assault));
	REQUIRE(w.core.FindIncident(theft));
	CHECK(w.core.FindIncident(assault)->victim == 0);
	CHECK(w.core.FindIncident(theft)->victim == 0);
	CHECK(w.core.FindIncident(theft)->fields.Number("item") == 0.0);
	CHECK(w.core.FindIncident(theft)->fields.Number("count") == static_cast<double>(kSpawned));  // a number, not a form
	CHECK(w.core.Save().dump().find("0xFF000832") == std::string::npos);

	// The game gives the ID to a form it creates later.
	const auto later = w.core.ReportNow({ .crime = "skyrim:assault", .victim = kSpawned, .jurisdiction = kWhiterun });
	REQUIRE(w.core.FindIncident(later));
	CHECK(w.core.FindIncident(later)->victim == kSpawned);
}

TEST_CASE("a report waiting to be recorded is saved, and recorded after the load only if its crime is still registered then", "[saves]")
{
	World w;
	const auto id = w.core.QueueReport({ .crime = "skyrim:theft", .jurisdiction = kWhiterun, .fields = Theft(1, 300) });
	REQUIRE(id != 0);
	auto saved = w.core.Save();

	SECTION("registered: recorded")
	{
		const auto other = Reload(w);
		CHECK(other->core.GetCrimeGold(kWhiterun).Total() == 1);
		other->core.Flush();
		CHECK(other->Knows(kWhiterun, id));
	}
	SECTION("the law turns its crime off: dropped")
	{
		saved["law"]["law"]["crimes"]["skyrim:theft"] = { { "off", true } };
		World other(LawFile::kNone);
		Problems problems;
		REQUIRE(other.core.Load(saved, problems));
		other.core.Flush();
		CHECK(other.core.GetIncidents(kWhiterun).empty());
		CHECK(other.core.GetCrimeGold(kWhiterun).Total() == 0);
	}
}
