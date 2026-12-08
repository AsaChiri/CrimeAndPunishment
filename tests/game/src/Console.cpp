// SPDX-License-Identifier: GPL-3.0-or-later
// The console command cnp, which ConsoleUtil Extended runs from CnP's SKSE/CustomConsole/CrimeAndPunishment.yaml (docs/design/02 §11): each of its
// commands, as a player types it, and what the console prints.
#include "CnP.h"
#include "CrimeHelpers.h"

#include "ui/Client.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

#include <regex>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;
	constexpr RE::FormID kRift = 0x2816B;

	// Runs a line in the console as ConsoleUtil Extended does; what the console prints for it. ConsoleUtil Extended prints what a command's function
	// returns as one message, which the console keeps as its last (ConsoleUtil.ReadMessage reads it too).
	std::string Run(const std::string& a_line)
	{
		const auto lastMessage = [] {
			const auto* log = RE::ConsoleLog::GetSingleton();
			return log ? std::string(log->lastMessage) : std::string();
		};
		OnMain([] {
			if (auto* log = RE::ConsoleLog::GetSingleton()) {
				log->lastMessage[0] = '\0';
			}
			return true;
		});
		RunInConsole(a_line);
		std::string text;
		WaitFor([&] { return !(text = OnMain(lastMessage)).empty() && text != a_line; }, 10s);
		UNSCOPED_INFO(std::format("\"{}\" prints \"{}\"", a_line, text));
		return text;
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

	bool Charged(std::uint32_t a_incident)
	{
		return std::ranges::contains(OnMain([] { return Charges(kWhiterun); }), a_incident);
	}

	// An NPC of a hold's crime faction, the console's selected reference.
	RE::ObjectRefHandle SelectNpc(const HoldNpcs& a_hold)
	{
		const auto npc = PlaceNpc(a_hold, 0.0f);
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
	GodMode();
	ImportLaw("Vanilla");
	Pardon(kWhiterun);
	Pardon(kRift);
	const auto holds = OnMain([] { return FindNpcs(); });
	const auto selected = SelectNpc(holds[0]);      // of Whiterun's crime faction
	const auto other = PlaceNpc(holds[1], 200.0f);  // of the Rift's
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

	OnMain([selected, other] {
		Remove(selected);
		Remove(other);
		return true;
	});
	Pardon(kWhiterun);
	Pardon(kRift);
}

TEST_CASE("cnp incidents and cnp charges print a jurisdiction's open incidents and charges: all of them, or those of a crime, tag or statute", "[console]")
{
	GodMode();
	ImportLaw("Vanilla");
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
	GodMode();
	ImportLaw("Vanilla");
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

// The test accepts the sentence, as the presenter would. The built-in handlers leave the punishments due: confiscation is carried out first, then the
// fine.
TEST_CASE("cnp submit has the player submit to the selected NPC, and prints whether CnP took them into custody; cnp clearpunishments clears a "
		  "jurisdiction's punishments due of a punishment, or all of them",
	"[console]")
{
	GodMode();
	ImportLaw("Vanilla");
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
		const auto printed = Run("cnp submit");
		CHECK(Says(printed, "true"));
		const auto [presenter, jurisdiction] = custody();
		REQUIRE_FALSE(presenter.empty());
		CHECK(jurisdiction == kWhiterun);
		const bool accepted = OnMain([cnp] { return cnp->AcceptSentence(cnp->GetSentence(nullptr, 0)); });
		REQUIRE(accepted);
		CHECK(custody().first.empty());
		CHECK(CrimeGold(kWhiterun) > 0);  // punishments due
	};

	CHECK(Says(Run("cnp submit"), "false"));  // nothing to sentence
	CHECK(custody().first.empty());

	SECTION("cnp clearpunishments of a punishment clears it: once confiscation is done, nothing is due")
	{
		sentenced();
		const auto mark = EventMark();
		RunInConsole("cnp clearpunishments 0x267ea skyrim:fine");
		std::this_thread::sleep_for(3s);
		OnMain([cnp] {
			cnp->PunishmentDone("skyrim:confiscation", true);
			return true;
		});
		CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kSentenceDone).empty(); }, 10s));
		CHECK(WaitFor([] { return CrimeGold(kWhiterun) == 0; }, 10s));
	}
	SECTION("cnp clearpunishments without a punishment clears them all, the one carried out included")
	{
		sentenced();
		const auto mark = EventMark();
		RunInConsole("cnp clearpunishments 0x267ea");
		CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kPunishmentEnded, "skyrim:confiscation").empty(); }, 10s));
		CHECK(WaitFor([] { return CrimeGold(kWhiterun) == 0; }, 10s));
	}

	OnMain([selected] {
		Remove(selected);
		return true;
	});
	Pardon(kWhiterun);
}
