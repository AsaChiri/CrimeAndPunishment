// SPDX-License-Identifier: GPL-3.0-or-later
// The console command cnp, which ConsoleUtil Extended runs from CnP's SKSE/CustomConsole/CrimeAndPunishment.yaml: each of its
// commands, as a player types it, and what the console prints.
#include "CnP.h"
#include "CrimeHelpers.h"

#include "ui/Client.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

#include <regex>
#include <sstream>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;
	constexpr RE::FormID kRift = 0x2816B;

	// Runs a line in the console as ConsoleUtil Extended does; what the console prints for it. ConsoleUtil Extended prints what a command's function
	// returns as a message of its own: for cnp's commands, a number, a list of numbers, or true or false. Other mods print theirs in between, so
	// the test reads the console's text since the line, and its last message.
	std::string Run(const std::string& a_line)
	{
		const auto printedSince = [] {
			auto* log = RE::ConsoleLog::GetSingleton();
			const char* text = log ? log->buffer.c_str() : nullptr;
			return std::format("{}\n{}", text ? text : "", log ? log->lastMessage : "");
		};
		OnMain([] {
			if (auto* log = RE::ConsoleLog::GetSingleton()) {
				log->buffer = "";
				log->lastMessage[0] = '\0';
			}
			return true;
		});
		RunInConsole(a_line);
		static const std::regex result(R"(\s*(true|false|-?\d+|\[[\d,\s]*\])\s*)", std::regex::icase);
		std::string text;
		std::string printed;
		WaitFor([&] {
			text = OnMain(printedSince);
			std::istringstream lines(text);
			for (std::string line; std::getline(lines, line);) {
				if (std::regex_match(line, result)) {
					printed = line;
					return true;
				}
			}
			return false;
		},
			10s);
		UNSCOPED_INFO(std::format("\"{}\" prints \"{}\"; the console's text since: \"{}\"", a_line, printed, text));
		return printed;
	}

	// Whether the console's text lists a number, as a word.
	bool Lists(const std::string& a_printed, std::uint32_t a_number)
	{
		return std::regex_search(a_printed, std::regex(std::format(R"((^|\D){}(\D|$))", a_number)));
	}

	bool Says(const std::string& a_printed, std::string_view a_word)
	{
		return std::regex_search(a_printed, std::regex(std::format(R"(\b{}\b)", a_word), std::regex::icase));
	}

	// The player at the start of the run, out of any conversation, away from the NPCs of an earlier test, which could begin an encounter for its
	// charges; and the Vanilla law.
	void Start()
	{
		EndConversation();
		ReturnToStart();
		GodMode();
		ImportLaw("Vanilla");
	}

	bool Charged(std::uint32_t a_incident)
	{
		return std::ranges::contains(OnMain([] { return Charges(kWhiterun); }), a_incident);
	}

	// ConsoleUtil Extended passes a form to a command's function as a script object the game has made for it already, of the parameter's type or
	// one that extends it; the game makes one as a script gets the form. An NPC the test places gets its Actor object here, as from a script.
	void GiveScriptObject(RE::ObjectRefHandle a_npc)
	{
		const bool given = OnMain([a_npc] {
			RE::BSScript::Variable object;
			RE::BSScript::PackValue(&object, ActorOf(a_npc));
			return object.IsObject();
		});
		REQUIRE(given);
	}

	// An NPC of a hold's crime faction, the console's selected reference.
	RE::ObjectRefHandle SelectNpc(const HoldNpcs& a_hold)
	{
		const auto npc = PlaceNpc(a_hold, 0.0f);
		GiveScriptObject(npc);
		const auto id = OnMain([npc] { return ActorOf(npc)->GetFormID(); });
		RunInConsole(std::format("prid {:x}", id));
		const bool selected = WaitOnMain([id] {
			const auto selectedRef = RE::Console::GetSelectedRef();
			return selectedRef && selectedRef->GetFormID() == id;
		},
			10s);
		REQUIRE(selected);
		return npc;
	}

	double CrimeGold(RE::FormID a_faction)
	{
		return OnMain([a_faction] { return static_cast<double>(Player()->GetCrimeGoldValue(Faction(a_faction))); });
	}
}

TEST_CASE("cnp report reports a crime against the console's selected reference, to its crime faction, or with the victim or the jurisdiction given; "
		  "it prints the incident, or 0 for a crime that isn't registered",
	"[console]")
{
	Start();
	Pardon(kWhiterun);
	Pardon(kRift);
	const auto holds = OnMain([] { return FindNpcs(); });
	const auto selected = SelectNpc(holds[0]);      // of Whiterun's crime faction
	const auto other = PlaceNpc(holds[1], 200.0f);  // of the Rift's
	GiveScriptObject(other);
	const auto otherId = OnMain([other] { return ActorOf(other)->GetFormID(); });

	const auto reports = [](const std::string& a_line, const char* a_crime, RE::FormID a_jurisdiction) {
		INFO(a_line);
		const auto mark = EventMark();
		const auto printed = Run(a_line);
		const bool recorded = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_crime).empty(); }, 10s);
		REQUIRE(recorded);
		const auto incident = EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_crime).front();
		CHECK(incident.sender == a_jurisdiction);
		CHECK(Lists(printed, static_cast<std::uint32_t>(incident.number)));
	};
	reports("cnp report skyrim:trespass", "skyrim:trespass", kWhiterun);
	reports(std::format("cnp report skyrim:assault -v 0x{:x}", otherId), "skyrim:assault", kRift);
	reports("cnp report skyrim:pickpocket -j 0x2816b", "skyrim:pickpocket", kRift);

	const auto mark = EventMark();
	const auto refused = Run("cnp report no:such -j 0x267ea");
	CHECK(Lists(refused, 0));
	std::this_thread::sleep_for(3s);
	CHECK(EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty());

	Remove(selected);
	Remove(other);
	Pardon(kWhiterun);
	Pardon(kRift);
}

TEST_CASE("cnp incidents and cnp charges print a jurisdiction's open incidents and charges: all of them, or those of a crime, tag or statute", "[console]")
{
	Start();
	Pardon(kWhiterun);
	const auto trespass = Report("skyrim:trespass", kWhiterun);
	const auto assault = Report("skyrim:assault", kWhiterun);

	auto printed = Run("cnp incidents 0x267ea");
	CHECK(Lists(printed, trespass));
	CHECK(Lists(printed, assault));
	printed = Run("cnp incidents 0x267ea|skyrim.esm skyrim:trespass");
	CHECK(Lists(printed, trespass));
	CHECK_FALSE(Lists(printed, assault));

	printed = Run("cnp charges 0x267ea");
	CHECK(Lists(printed, trespass));
	CHECK(Lists(printed, assault));
	printed = Run("cnp charges 0x267ea violent");
	CHECK_FALSE(Lists(printed, trespass));
	CHECK(Lists(printed, assault));
	printed = Run("cnp charges 0x267ea vanilla:trespass");
	CHECK(Lists(printed, trespass));
	CHECK_FALSE(Lists(printed, assault));
	Pardon(kWhiterun);
}

TEST_CASE("cnp pardonincident pardons an incident, and cnp pardon a jurisdiction's incidents of a crime, tag or statute, or all of them", "[console]")
{
	Start();
	Pardon(kWhiterun);
	const auto trespass = Report("skyrim:trespass", kWhiterun);
	const auto assault = Report("skyrim:assault", kWhiterun);
	const auto pickpocket = Report("skyrim:pickpocket", kWhiterun);

	RunInConsole(std::format("cnp pardonincident {}", trespass));
	CHECK(WaitFor([&] { return !Charged(trespass); }, 10s));
	CHECK(Charged(assault));

	RunInConsole("cnp pardon 0x267ea skyrim:assault");
	CHECK(WaitFor([&] { return !Charged(assault); }, 10s));
	CHECK(Charged(pickpocket));

	RunInConsole("cnp pardon 0x267ea");
	CHECK(WaitFor([&] { return !Charged(pickpocket); }, 10s));
	CHECK(OnMain([] { return Charges(kWhiterun); }).empty());
}

// The test accepts the sentence, as the presenter would. A statute of the test adds its own punishment to a pickpocketing, cnpgt:manual, which runs first
// and lasts until the test says it is done (tests/game/SKSE/Plugins/CrimeAndPunishment/Definitions): the Vanilla law's punishments wait their turn.
TEST_CASE("cnp submit has the player submit to the selected NPC, and prints whether CnP took them into custody; cnp clearpunishments clears a "
		  "jurisdiction's punishments due of a punishment, or all of them",
	"[console]")
{
	Start();
	SetLaw("/punishments/cnpgt:manual", R"({ "order": 0 })");
	SetLaw("/jurisdictions/skyrim:whiterun/statutes/cnpgt:manual",
		R"({ "title": "carried out by the test", "match": { "crimes": ["skyrim:pickpocket"] }, "punishments": { "manual": { "punishment": "cnpgt:manual" } } })");
	Pardon(kWhiterun);
	const auto holds = OnMain([] { return FindNpcs(); });
	const auto selected = SelectNpc(holds[0]);  // of Whiterun's crime faction
	auto* cnp = &Api();
	// The custody's presenter, and its jurisdiction.
	const auto custody = [cnp] {
		return OnMain([cnp] {
			const auto presenter = cnp::ui::Client(*cnp).GetCustody();
			return std::pair{ presenter, cnp->GetJurisdiction(presenter.c_str()) };
		});
	};
	const auto sentenced = [&] {
		Report("skyrim:pickpocket", kWhiterun);
		CHECK(Says(Run("cnp submit"), "true"));
		const auto [presenter, jurisdiction] = custody();
		REQUIRE_FALSE(presenter.empty());
		CHECK(jurisdiction == kWhiterun);
		const bool accepted = OnMain([cnp] { return cnp->AcceptSentence(cnp->GetSentence()); });
		REQUIRE(accepted);
		CHECK(custody().first.empty());
		CHECK(OnMain([cnp] { return cnp->GetJurisdiction("cnpgt:manual"); }) == kWhiterun);  // carried out
		CHECK(CrimeGold(kWhiterun) > 0);                                                     // punishments due
	};

	CHECK(Says(Run("cnp submit"), "false"));  // nothing to sentence
	CHECK(custody().first.empty());

	SECTION("cnp clearpunishments of a punishment clears it: once the test's is done, nothing is due, and the fine never ran")
	{
		sentenced();
		const auto mark = EventMark();
		RunInConsole("cnp clearpunishments 0x267ea skyrim:fine");
		std::this_thread::sleep_for(3s);
		OnMain([cnp] {
			cnp->PunishmentDone("cnpgt:manual", true);
			return true;
		});
		CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kSentenceDone).empty(); }, 10s));
		CHECK(WaitFor([] { return CrimeGold(kWhiterun) == 0; }, 10s));
		CHECK(EventsSince(mark, CnP::API::EventType::kPunishmentEnded, "skyrim:fine").empty());
	}
	SECTION("cnp clearpunishments without a punishment clears them all, the one carried out included")
	{
		sentenced();
		const auto mark = EventMark();
		RunInConsole("cnp clearpunishments 0x267ea");
		CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kPunishmentEnded, "cnpgt:manual").empty(); }, 10s));
		CHECK(WaitFor([] { return CrimeGold(kWhiterun) == 0; }, 10s));
		CHECK(EventsSince(mark, CnP::API::EventType::kPunishmentEnded, "skyrim:fine").empty());
	}

	Remove(selected);
	Pardon(kWhiterun);
}
