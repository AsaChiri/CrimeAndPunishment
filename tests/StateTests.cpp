// SPDX-License-Identifier: GPL-3.0-or-later
// Law changes and running state, saving and loading, events, when CnP works things out again, and the API's reads.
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
	constexpr double kHour = 1.0 / 24.0;
	constexpr double kSecond = kHour / 3600.0;
	constexpr FormID kGuard = 0xA1;      // a guard of Whiterun
	constexpr FormID kRiftGuard = 0xB1;  // a guard of the Rift
	constexpr FormID kHunter = 0xC1;     // one of example-hunters' hunters

	constexpr EventType kEveryEvent[] = { EventType::kIncidentRecorded, EventType::kEnforcementChanged, EventType::kEncounterBegan,
		EventType::kEncounterEnded, EventType::kResponseChosen, EventType::kSentenceAccepted, EventType::kPunishmentEnded,
		EventType::kSentenceDone, EventType::kLawChanged };

	std::vector<std::uint32_t> Sorted(std::vector<std::uint32_t> a_ids)
	{
		std::ranges::sort(a_ids);
		return a_ids;
	}

	std::size_t Occurrences(const std::vector<std::uint32_t>& a_ids, std::uint32_t a_id)
	{
		return static_cast<std::size_t>(std::ranges::count(a_ids, a_id));
	}

	// A new game that loads what this one saved. The game's own save brings back its NPCs and what its aliases hold.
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

	void CheckSameRecord(const RecordEntry& a_saved, const RecordEntry& a_loaded)
	{
		CHECK(a_loaded.crime == a_saved.crime);
		CHECK(a_loaded.statute == a_saved.statute);
		CHECK(a_loaded.day == a_saved.day);
		CHECK(a_loaded.sentenced == a_saved.sentenced);
		CHECK(a_loaded.jurisdiction == a_saved.jurisdiction);
	}

	// What a save keeps, read from the core that saved and from the one that loaded: the same.
	void CheckSameState(const Core& a_saved, const Core& a_loaded)
	{
		CHECK(a_loaded.LawSource() == a_saved.LawSource());

		// Incidents, who knows of them since which day with the days counted toward forgetting, the response log and punishments due.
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

	// One arrest in the Rift, from the report to the punishments, then a law change: every kind of event is sent.
	void ArrestInRift(SpecWorld& a_world)
	{
		a_world.game.AddGuard(kRiftGuard, kRift);
		a_world.Steal(kRift, 10);
		REQUIRE(a_world.core.ChooseResponse("guards:arrest", "guards:resist"));
		REQUIRE(a_world.core.SubmitTo(kRiftGuard));
		REQUIRE(a_world.core.AcceptSentence(a_world.core.GetSentence({})));
		while (!a_world.core.CurrentPunishment().empty()) {
			a_world.Done();
		}
		REQUIRE(a_world.core.SetLaw("/statutes/s:theft/title", R"("$Theft")").empty());
		for (const auto type : kEveryEvent) {
			INFO(EventName(type));
			REQUIRE(a_world.game.CountEvents(type) > 0);
		}
	}

	// A C++ function the law can call, whose value changes without a signal.
	double g_signal = 0.0;

	void RegisterSignal()
	{
		if (!IsExprFunctionRegistered("statetests.signal")) {
			RegisterExprFunction("statetests.signal", [](const std::vector<double>&, const ExprContext&) { return g_signal; });
		}
	}

	// What a C++ listener is sent, kept.
	struct Received
	{
		std::uint32_t type = 0;
		FormID sender = 0;
		std::string text;
		double number = 0.0;

		bool operator==(const Received&) const = default;
	};

	struct Listener final : CnP::API::IListener
	{
		void OnEvent(const CnP::API::Event& a_event) noexcept override
		{
			received.push_back({ static_cast<std::uint32_t>(a_event.type), a_event.sender, a_event.text ? a_event.text : "", a_event.number });
		}

		std::vector<Received> received;
	};

	struct ErrorSink final : CnP::API::IErrorSink
	{
		void Error(const char* a_text) noexcept override { texts.emplace_back(a_text ? a_text : ""); }

		std::vector<std::string> texts;
	};

	// Two worlds alike, each with a theft and an assault in Whiterun and a guard to submit to: one is called through the C++ API,
	// the other through the core's calls that Papyrus makes.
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

		SpecWorld papyrus;
		SpecWorld cpp;
		cnp::Api api{ cpp.core };
	};
}

// ---- Law changes and running state (CHL) ----

TEST_CASE("CHL-01: open incidents are charged by the law in force, whenever the crime happened; pardoned ones stay closed", "[law-changes]")
{
	SECTION("a statute added on day 50 charges an incident of day 1 at once")
	{
		SpecWorld w;
		w.game.now = 1;
		const auto pickpocket = w.ReportCrime("skyrim:pickpocket", kWhiterun);
		w.Advance(49);
		REQUIRE(w.Charged(kWhiterun) == 0);
		CHECK(w.core.PatchLaw("", R"({ "statutes": { "s:pick": { "match": { "crimes": ["skyrim:pickpocket"] },
		                                 "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 25 } } } } },
		                                 "codes": { "s:code": { "statutes": { "s:pick": {} } } } })")
				  .empty());
		CHECK(w.core.GetCharges(kWhiterun) == std::vector{ pickpocket });
	}

	SECTION("the theft fine's factor from 0.5 to 1.0 takes the Necklace from 150 to 300, with no new report")
	{
		World w(LawFile::kRealism);
		w.Necklace();
		REQUIRE(w.Fine(kWhiterun) == 150);
		CHECK(w.core.SetLaw("/statutes/realism:theft/punishments/fine/params/gold", R"x("=floor(incident.count * incident.unitValue * 1.0)")x").empty());
		CHECK(w.Fine(kWhiterun) == 300);
	}

	SECTION("taking a statute out of the code removes its charges; putting it back brings them back")
	{
		SpecWorld w;
		const auto theft = w.Steal(kWhiterun, 10);
		w.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(w.core.SetLaw("/codes/s:code/statutes/s:theft", "null").empty());
		CHECK(w.Charged(kWhiterun, "skyrim:theft") == 0);
		CHECK(w.core.SetLaw("/codes/s:code/statutes/s:theft", "{}").empty());
		CHECK(w.core.GetCharges(kWhiterun, "skyrim:theft") == std::vector{ theft });
	}

	SECTION("a pardoned incident stays closed when its statute is put back")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 10);
		w.core.Pardon(kWhiterun, "skyrim:theft");
		CHECK(w.core.SetLaw("/codes/s:code/statutes/s:theft", "null").empty());
		CHECK(w.core.SetLaw("/codes/s:code/statutes/s:theft", "{}").empty());
		CHECK(w.Known(kWhiterun, "skyrim:theft") == 0);
		CHECK(w.Charged(kWhiterun, "skyrim:theft") == 0);
	}
}

TEST_CASE("CHL-12: forgetting and sharing follow the new law; what was forgotten stays forgotten, and what was shared stays known", "[law-changes]")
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

TEST_CASE("CHL-04: a law change applies to the running encounter at the next read; removing the rule that began it doesn't cancel it", "[law-changes]")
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
		CHECK(w.core.SetLaw("/enforcement/realism:whiterun/arrest", "null").empty());
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		CHECK(w.game.CountEvents(EventType::kEncounterEnded) == 0);
	}
}

TEST_CASE("CHL-06: punishments due and the criminal record stay as they are: a due fine stays 150 after fines are doubled", "[law-changes]")
{
	SpecWorld w;
	w.DueFine(kWhiterun, 150);
	REQUIRE(w.Fine(kWhiterun) == 150);
	REQUIRE(w.core.CriminalRecord().size() == 1);
	const auto entry = w.core.CriminalRecord()[0];
	CHECK(w.core.SetLaw("/statutes/s:theft/punishments/fine/params/gold", R"("=incident.unitValue * 2")").empty());
	CHECK(w.Fine(kWhiterun) == 150);
	REQUIRE(w.core.CriminalRecord().size() == 1);
	CheckSameRecord(entry, w.core.CriminalRecord()[0]);
}

// ---- Saving and loading (SAVE) ----

TEST_CASE("SAVE-01: the law, what jurisdictions know, the record, custody, the running encounter, the log and punishments are saved and restored equal", "[save]")
{
	SpecWorld w(R"({ "jurisdictions": { "s:whiterun": {
	    "forget": { "all": { "afterDays": 30 } },
	    "share": { "violent": { "match": { "tags": ["violent"] }, "with": ["s:rift"], "afterDays": 1 } } } } })");
	w.DueFine(kRift, 30);  // a sentence in the record, and a fine due in the Rift
	w.Steal(kWhiterun, 10);
	w.ReportCrime("skyrim:assault", kWhiterun);
	w.Advance(1);  // the Rift learns of the assault on day 11; Whiterun has counted a day toward forgetting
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
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence({})));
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

TEST_CASE("SAVE-04: each saved record has its own version number, and a record saved at an older version loads", "[save]")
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
		// Each file is CnP's saved state written by an earlier version of the core, kept when a record's version changes.
		const std::filesystem::path folder = Data("tests/data/StateTests/Saves");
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

TEST_CASE("SAVE-05: forms are saved as plugin name plus local ID, so the same form is found after the load order changes", "[save]")
{
	SpecWorld w;
	const auto assault = w.core.ReportNow({ .crime = "skyrim:assault", .victim = kHunters, .jurisdiction = kWhiterun });
	const auto saved = w.core.Save();
	CHECK(saved.dump().find("hunters.esp|0x805") != std::string::npos);

	World moved(LawFile::kNone);
	moved.game.forms["hunters.esp|0x805"] = 0x06000805;  // Hunters.esp now loads one place later
	Problems problems;
	REQUIRE(moved.core.Load(saved, problems));
	REQUIRE(moved.core.FindIncident(assault));
	CHECK(moved.core.FindIncident(assault)->victim == 0x06000805);
}

TEST_CASE("SAVE-06: a saved form that no longer exists, such as a victim from a removed plugin, is read as none", "[save]")
{
	SpecWorld w;
	const auto assault = w.core.ReportNow({ .crime = "skyrim:assault", .victim = kHunters, .jurisdiction = kWhiterun });

	World removed(LawFile::kNone);
	removed.game.forms.erase("hunters.esp|0x805");  // Hunters.esp is uninstalled
	Problems problems;
	REQUIRE(removed.core.Load(w.core.Save(), problems));
	REQUIRE(removed.core.FindIncident(assault));
	CHECK(removed.core.FindIncident(assault)->victim == 0);
}

TEST_CASE("SAVE-09: after a load, the law is compiled, state restored and checked, then charges are calculated and enforcement worked out", "[save]")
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
		w.ReportCrime("test:vandalism", kWhiterun);  // a crime the law doesn't name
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

TEST_CASE("SAVE-11: encounter and custody timeouts count game time across a load", "[save]")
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

TEST_CASE("SAVE-13: incident IDs aren't reused after a load", "[save]")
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

// ---- Events (EVT) ----

TEST_CASE("EVT-02: CnP_EnforcementChanged is sent when the rules that apply change, and when enforcement begins or stops waiting", "[events]")
{
	SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "forget": { "all": { "afterDays": 1 } } } } })");
	auto& guard = w.game.AddGuard(kGuard, kWhiterun);
	guard.available = false;
	w.Steal(kWhiterun, 10);
	REQUIRE(w.Rules() == std::vector<Id>{ "arrest" });
	const auto changes = [&] { return w.game.CountEvents(EventType::kEnforcementChanged); };
	const auto before = changes();

	SECTION("a law change")
	{
		CHECK(w.core.SetLaw("/enforcement/s:rules/arrest/when", R"("=false")").empty());
		REQUIRE(w.Rules().empty());
		CHECK(changes() > before);
	}

	SECTION("an incident forgotten")
	{
		w.Advance(1);
		REQUIRE(w.Rules().empty());
		CHECK(changes() > before);
	}

	SECTION("enforcement begins waiting, then stops")
	{
		guard.available = true;
		w.core.Update();
		REQUIRE(w.core.IsWaiting());
		const auto waiting = changes();
		CHECK(waiting > before);
		guard.available = false;
		w.core.CancelEncounter("guards:arrest");
		REQUIRE_FALSE(w.core.IsWaiting());
		CHECK(changes() > waiting);
	}
}

TEST_CASE("EVT-10: every event's sender is the jurisdiction's faction, except CnP_LawChanged and CnP_EnforcementChanged, which have none", "[events]")
{
	SpecWorld w;
	ArrestInRift(w);
	for (const auto& event : w.game.events) {
		INFO(EventName(event.type));
		const bool none = event.type == EventType::kLawChanged || event.type == EventType::kEnforcementChanged;
		CHECK(event.jurisdiction == (none ? 0 : kRift));
	}
}

TEST_CASE("EVT-11: handlers are told once when their encounter, custody or punishment begins, and once when it ends, however it ends", "[events]")
{
	SpecWorld w(MixedStatute("=1"));  // vandalism imposes test:mixed, whose handler is a quest
	auto& guard = w.game.AddGuard(kGuard, kWhiterun);
	w.ReportCrime("test:vandalism", kWhiterun);
	const auto& definitions = w.core.GetDefinitions();
	const auto encounterQuest = FakeGame::Key(definitions.Encounter("guards:arrest")->handler);
	const auto presenterQuest = FakeGame::Key(definitions.Presenter("guards:conversation")->handler);
	const auto punishmentQuest = FakeGame::Key(definitions.Punishment("test:mixed")->handler);

	SECTION("OnCnPEncounter when the alias is filled, OnCnPEncounterEnded when it ends")
	{
		const auto begun = w.game.CallsOf("encounter");
		REQUIRE(begun.size() == 1);
		CHECK(begun[0].handler == encounterQuest);
		CHECK(begun[0].text == "guards:arrest");
		const auto filled = std::ranges::find_if(w.game.calls, [](const Call& a_call) { return a_call.what == "fill"; });
		const auto told = std::ranges::find_if(w.game.calls, [](const Call& a_call) { return a_call.what == "encounter"; });
		REQUIRE(filled != w.game.calls.end());
		CHECK(filled->npc == kGuard);
		CHECK(filled < told);

		SECTION("the player submitted")
		{
			REQUIRE(w.core.SubmitTo(kGuard));
		}
		SECTION("cancelled by its mod")
		{
			guard.available = false;
			w.core.CancelEncounter("guards:arrest");
			w.core.CancelEncounter("guards:arrest");
		}
		SECTION("cancelled by CnP when its timeout runs out")
		{
			guard.available = false;
			w.Advance(2 * kHour);
		}
		const auto ended = w.game.CallsOf("encounter ended");
		REQUIRE(ended.size() == 1);
		CHECK(ended[0].handler == encounterQuest);
		CHECK(ended[0].text == "guards:arrest");
	}

	SECTION("OnCnPCustody when custody begins, OnCnPCustodyEnded when it ends")
	{
		REQUIRE(w.core.SubmitTo(kGuard));
		guard.available = false;
		const auto begun = w.game.CallsOf("sentencing");
		REQUIRE(begun.size() == 1);
		CHECK(begun[0].handler == presenterQuest);
		CHECK(begun[0].id == kWhiterun);
		CHECK(begun[0].npc == kGuard);

		SECTION("the sentence accepted")
		{
			REQUIRE(w.core.AcceptSentence(w.core.GetSentence({})));
		}
		SECTION("EndCustody")
		{
			w.core.EndCustody("guards:conversation");
			w.core.EndCustody("guards:conversation");
		}
		SECTION("its timeout")
		{
			w.Advance(2 * kHour);
		}
		SECTION("nothing left to sentence")
		{
			w.core.Pardon(kWhiterun, "");
		}
		const auto ended = w.game.CallsOf("custody ended");
		REQUIRE(ended.size() == 1);
		CHECK(ended[0].handler == presenterQuest);
		CHECK(ended[0].id == kWhiterun);
	}

	SECTION("OnCnPPunishment when its turn comes, OnCnPPunishmentEnded when it ends")
	{
		guard.available = false;
		REQUIRE(w.core.SubmitTo(kGuard));
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence({})));
		const auto begun = w.game.CallsOf("punishment");
		REQUIRE(begun.size() == 1);
		CHECK(begun[0].handler == punishmentQuest);
		CHECK(begun[0].text == "test:mixed");

		SECTION("done")
		{
			w.core.PunishmentDone("test:mixed", true);
			w.core.PunishmentDone("test:mixed", true);
		}
		SECTION("failed")
		{
			w.core.PunishmentDone("test:mixed", false);
			w.core.PunishmentDone("test:mixed", false);
		}
		SECTION("cleared")
		{
			w.core.ClearPunishmentsDue(kWhiterun, "test:mixed");
			w.core.ClearPunishmentsDue(kWhiterun, "test:mixed");
		}
		const auto ended = w.game.CallsOf("punishment ended");
		REQUIRE(ended.size() == 1);
		CHECK(ended[0].handler == punishmentQuest);
		CHECK(ended[0].text == "test:mixed");
		CHECK(w.game.CallsOf("punishment").size() == 1);
	}
}

TEST_CASE("EVT-12: C++ listeners get every event in full, filtered by their EventMask", "[events]")
{
	SpecWorld w;
	cnp::Api api(w.core);
	Listener all;
	Listener some;
	api.Listen(&all, CnP::API::kAllEvents);
	api.Listen(&some, CnP::API::MaskOf(CnP::API::EventType::kIncidentRecorded) | CnP::API::MaskOf(CnP::API::EventType::kLawChanged));
	const auto from = w.game.events.size();
	ArrestInRift(w);

	std::vector<Received> sent;
	std::vector<Received> wanted;
	for (std::size_t i = from; i < w.game.events.size(); ++i) {
		const auto& event = w.game.events[i];
		const Received received{ static_cast<std::uint32_t>(event.type), event.jurisdiction, event.text, event.number };
		sent.push_back(received);
		if (event.type == EventType::kIncidentRecorded || event.type == EventType::kLawChanged) {
			wanted.push_back(received);
		}
	}
	CHECK(all.received == sent);
	CHECK(some.received == wanted);
}

// ---- When CnP works things out again (THR) ----

TEST_CASE("THR-05: charges and enforcement are worked out again when an incident or the law changes, when a mod asks, and on the tick", "[threading]")
{
	SECTION("an incident reported, then pardoned")
	{
		SpecWorld w;
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		CHECK(w.Charged(kWhiterun) == 1);
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		w.core.Pardon(kWhiterun, "");
		CHECK(w.Charged(kWhiterun) == 0);
		CHECK(w.core.GetRunningEncounter().empty());
	}

	SECTION("the law changed")
	{
		SpecWorld w;
		w.Steal(kWhiterun, 10);
		REQUIRE(w.Applies("arrest"));
		CHECK(w.core.SetLaw("/codes/s:code/statutes/s:theft", "null").empty());
		CHECK(w.Charged(kWhiterun) == 0);
		CHECK(w.Rules().empty());
	}

	SECTION("a mod asks: for the charges, and for an encounter")
	{
		SpecWorld w(R"x({ "statutes": { "s:theft": { "when": "=global('TGCrimeWhiterunTaken') == 1" } } })x");
		w.game.AddGuard(kGuard, kWhiterun).available = false;
		w.Steal(kWhiterun, 10);
		REQUIRE(w.Charged(kWhiterun) == 0);
		w.game.globals[kTGWhiterun] = 1;
		CHECK(w.Charged(kWhiterun) == 1);
		CHECK(w.core.RequestEncounter(kGuard) == "guards:arrest");
	}

	SECTION("on the tick: days_since(...) crossing 1")
	{
		SpecWorld w(R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=days_since('guards:arrest') >= 1" } } } })x");
		auto& guard = w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter() == "guards:arrest");
		guard.available = false;
		w.core.CancelEncounter("guards:arrest");
		guard.available = true;
		w.Advance(0.99);
		CHECK(w.core.GetRunningEncounter().empty());
		w.Advance(0.02);
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}

	SECTION("on the tick: away() turning true")
	{
		SpecWorld w(R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=away()" } } } })x");
		w.game.present.insert(kWhiterun);
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());
		w.game.present.clear();  // the player leaves the hold
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}

	SECTION("on the tick: afterDays passing")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:whiterun": { "forget": { "all": { "afterDays": 1 } } } } })");
		w.Steal(kWhiterun, 10);
		w.Advance(0.99);
		REQUIRE(w.Charged(kWhiterun) == 1);
		w.Advance(0.02);
		CHECK(w.Charged(kWhiterun) == 0);
		CHECK(w.Rules().empty());
	}

	SECTION("on the tick: a C++ function's value changing")
	{
		RegisterSignal();
		g_signal = 0.0;
		SpecWorld w(R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=statetests.signal() > 0" } } } })x");
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());
		g_signal = 1.0;
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
		g_signal = 0.0;
	}

	SECTION("on the tick: a global variable changing")
	{
		SpecWorld w(R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=global('TGCrimeWhiterunTaken') == 1" } } } })x");
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 10);
		REQUIRE(w.core.GetRunningEncounter().empty());
		w.game.globals[kTGWhiterun] = 1;
		w.core.Update();
		CHECK(w.core.GetRunningEncounter() == "guards:arrest");
	}
}

// ---- API reads (API) ----

TEST_CASE("API-02: GetJurisdiction and the params, by the ID of the running encounter, its responses, the custody's presenter or the punishment carried out", "[api]")
{
	SECTION("the running encounter")
	{
		World w(LawFile::kRealism);
		w.game.npcs.push_back(Npc{ .id = kHunter, .factions = { kHunters } });
		w.ReportCrime("skyrim:murder", kWhiterun);
		w.Advance(7);  // realism's hunt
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
		SpecWorld w(R"({ "statutes": { "s:mixed": { "match": { "crimes": ["test:vandalism"] },
		    "punishments": { "m": { "punishment": "test:mixed",
		                            "params": { "x": 2.5, "text": "abc", "item": "Skyrim.esm|0x58F72", "flag": true, "n": 3 } } } } },
		  "codes": { "s:code": { "statutes": { "s:mixed": {} } } } })");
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
		const std::pair<std::string_view, std::string_view> others[] = {
			{ "no:such", "x" },                 // nothing
			{ "guards:attack", "x" },           // an encounter not running
			{ "ambush:fight", "x" },            // a response of an encounter not running
			{ "magistrate:court", "courtroom" },  // a presenter, outside custody
			{ "skyrim:fine", "gold" }           // a punishment not being carried out
		};
		for (const auto& [id, param] : others) {
			INFO(id);
			CHECK(w.core.GetJurisdiction(id) == 0);
			CHECK(w.core.GetParamFloat(id, param) == 0);
			CHECK(w.core.GetParamString(id, param).empty());
			CHECK(w.core.GetParamForm(id, param) == 0);
		}
	}
}

TEST_CASE("API-04: C++ main-thread calls behave as their Papyrus versions; the law calls return true, or false with the error written to the IErrorSink", "[api]")
{
	Twins t;
	ErrorSink errors;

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
		const bool again = t.papyrus.core.SubmitTo(kGuard);  // already in custody
		CHECK(t.api.SubmitTo(kGuard) == again);
	}

	SECTION("SetLaw")
	{
		CHECK(t.papyrus.core.SetLaw("/statutes/s:theft/title", R"("$Theft")").empty());
		CHECK(t.api.SetLaw("/statutes/s:theft/title", R"("$Theft")", &errors));
		CHECK(errors.texts.empty());
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());

		const auto error = t.papyrus.core.SetLaw("/statutes/s:theft/match/crimes", R"(["no:such"])");
		REQUIRE_FALSE(error.empty());
		CHECK_FALSE(t.api.SetLaw("/statutes/s:theft/match/crimes", R"(["no:such"])", &errors));
		CHECK(errors.texts == std::vector{ error });
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());
	}

	SECTION("PatchLaw")
	{
		CHECK(t.papyrus.core.PatchLaw("/statutes/s:theft", R"({ "title": "$Theft" })").empty());
		CHECK(t.api.PatchLaw("/statutes/s:theft", R"({ "title": "$Theft" })", &errors));
		CHECK(errors.texts.empty());
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());

		const auto error = t.papyrus.core.PatchLaw("/statutes/s:theft", R"({ "punishments": { "fine": { "punishment": "no:such" } } })");
		REQUIRE_FALSE(error.empty());
		CHECK_FALSE(t.api.PatchLaw("/statutes/s:theft", R"({ "punishments": { "fine": { "punishment": "no:such" } } })", &errors));
		CHECK(errors.texts == std::vector{ error });
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());
	}

	SECTION("ImportLaw")
	{
		const auto title = Data("tests/data/StateTests/Laws/Title.json");
		CHECK(t.papyrus.core.ImportLawFile(title, true).empty());
		CHECK(t.api.ImportLaw(title.c_str(), true, &errors));
		CHECK(errors.texts.empty());
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());

		const auto broken = Data("tests/data/StateTests/Laws/Broken.json");
		const auto error = t.papyrus.core.ImportLawFile(broken, true);
		REQUIRE_FALSE(error.empty());
		CHECK_FALSE(t.api.ImportLaw(broken.c_str(), true, &errors));
		CHECK(errors.texts == std::vector{ error });
		CHECK(t.cpp.core.LawSource() == t.papyrus.core.LawSource());
	}
}

TEST_CASE("API-05: GetIncidents gives the open incidents a jurisdiction knows of; with a name, those incidents(name) counts", "[api]")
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
		w.Advance(2);  // Whiterun shares violent incidents with Haafingar after 2 days
		CHECK(w.core.GetIncidents(kHaafingar, "") == std::vector{ assault });
	}

	SECTION("after PardonIncident of the theft, only the assault")
	{
		w.core.PardonIncident(necklace);
		w.core.Flush();
		CHECK(w.core.GetIncidents(kWhiterun, "") == std::vector{ assault });
	}
}

TEST_CASE("API-06: GetCharges gives the open incidents a jurisdiction charges, each once; with a name, those of the charges charges(name) counts", "[api]")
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
		w.Law(R"({ "statutes": { "realism:larceny": { "match": { "crimes": ["skyrim:theft"] },
		                                              "punishments": { "goods": { "punishment": "skyrim:confiscation" } } } },
		           "codes": { "realism:whiterun": { "statutes": { "realism:larceny": {} } } } })",
			true);
		REQUIRE(w.core.Charges(kWhiterun).size() == 3);
		CHECK(Occurrences(w.core.GetCharges(kWhiterun, ""), necklace) == 1);
	}
}
