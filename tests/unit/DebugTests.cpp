// SPDX-License-Identifier: GPL-3.0-or-later
// The menu's Debug page: the console command's commands, which call CnP's API.
#include "MenuWorld.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;
using ui::ArgKind;

namespace
{
	const ui::Command& CommandOf(std::string_view a_name)
	{
		const auto& commands = ui::ConsoleCommands();
		const auto found = std::ranges::find(commands, a_name, &ui::Command::name);
		INFO(a_name);
		REQUIRE(found != commands.end());
		return *found;
	}

	// Runs a command on the page, as the player does with its Run button, and gives what it shows.
	std::string Run(MenuWorld& a_world, std::string_view a_command, std::vector<std::string> a_values = {})
	{
		a_world.menu.Run(CommandOf(a_command), std::move(a_values));
		const auto run = a_world.menu.LastRun();
		REQUIRE(run);
		CHECK(run->command == a_command);
		CHECK_FALSE(a_world.menu.Busy());
		return run->result;
	}

	std::size_t DueCount(const World& a_world, FormID a_jurisdiction)
	{
		const auto* state = a_world.core.StateOf(a_jurisdiction);
		return state ? state->due.size() : 0;
	}
}

TEST_CASE("the Debug page has the console command's commands, from its file, in its order, and can run each; an argument takes what its type and name say", "[debug]")
{
	std::vector<std::string> names;
	for (const auto& command : ui::ConsoleCommands()) {
		names.push_back(command.name);
		INFO(command.name << " calls " << command.function);
		CHECK(ui::CanRun(command));
		CHECK_FALSE(command.help.empty());
	}
	CHECK(names == std::vector<std::string>{ "incidents", "charges", "report", "pardon", "pardonincident", "clearpunishments", "submit" });

	const auto& report = CommandOf("report");
	CHECK(report.function == "Report");
	REQUIRE(report.args.size() == 3);
	CHECK((report.args[0].name == "crime" && report.args[0].kind == ArgKind::kCrime && report.args[0].required));
	CHECK((report.args[1].kind == ArgKind::kReference && report.args[1].selected && !report.args[1].required));
	CHECK((report.args[2].kind == ArgKind::kJurisdiction && !report.args[2].required));
	CHECK(CommandOf("pardon").args[1].kind == ArgKind::kName);
	CHECK(CommandOf("pardonincident").args[0].kind == ArgKind::kIncident);
	CHECK(CommandOf("clearpunishments").args[1].kind == ArgKind::kPunishment);
	CHECK((CommandOf("submit").args[0].kind == ArgKind::kReference && CommandOf("submit").args[0].selected && CommandOf("submit").args[0].required));
}

TEST_CASE("an argument is chosen among the law's jurisdictions, the installed crimes and punishments, the crimes, tags and statutes, or the open incidents", "[debug]")
{
	MenuWorld w(LawFile::kVanilla, EnglishTexts());
	const auto necklace = w.world.Necklace();
	w.menu.Refresh();
	const auto view = w.View();
	const auto snapshot = w.menu.Current();
	const auto choices = [&](std::string_view a_command, std::size_t a_arg) { return Ids(ui::ChoicesFor(view, *snapshot, CommandOf(a_command).args[a_arg])); };

	const auto jurisdictions = choices("pardon", 0);
	CHECK(Has(jurisdictions, "skyrim:whiterun"));
	CHECK(Has(jurisdictions, "skyrim:raven_rock"));
	CHECK(Has(choices("report", 0), "skyrim:theft"));
	const auto names = choices("pardon", 1);
	CHECK(Has(names, "skyrim:theft"));
	CHECK(Has(names, "violent"));
	CHECK(std::ranges::count(names, std::string("vanilla:theft")) == 1);  // once, though every jurisdiction has it
	CHECK(Has(choices("clearpunishments", 1), "skyrim:fine"));
	CHECK(choices("pardonincident", 0) == std::vector<std::string>{ std::to_string(necklace) });
	CHECK(choices("report", 1).empty());
}

TEST_CASE("a command calls the function of the API it names, as the console does, and the page shows what it returned", "[debug]")
{
	MenuWorld w(LawFile::kVanilla, EnglishTexts());
	w.menu.Listen();

	SECTION("report, against the console's selected reference or a form typed; incidents and charges")
	{
		CHECK(Run(w, "report") == "crime is required");
		CHECK(Run(w, "report", { "my:unknown", "", "skyrim:whiterun" }) == "0: the crime isn't registered");

		w.selected = w.world.game.EncodeForm(kVictim);
		const auto result = Run(w, "report", { "skyrim:assault", "", "skyrim:whiterun" });
		REQUIRE(result.starts_with("incident "));
		const auto assault = static_cast<std::uint32_t>(std::stoul(result.substr(9)));
		w.world.core.Update();  // the API's reports are recorded at the next update
		CHECK(w.world.Knows(kWhiterun, assault));
		CHECK(w.world.core.FindIncident(assault)->victim == kVictim);

		w.selected.clear();
		const auto theft = Run(w, "report", { "skyrim:theft", w.world.game.EncodeForm(kGuard), "skyrim:rift" });
		REQUIRE(theft.starts_with("incident "));
		w.world.core.Update();
		CHECK(w.world.core.FindIncident(static_cast<std::uint32_t>(std::stoul(theft.substr(9))))->victim == kGuard);

		CHECK(Run(w, "incidents", { "skyrim:whiterun" }) == std::format("{} skyrim:assault", assault));
		CHECK(Run(w, "charges", { "skyrim:whiterun", "violent" }) == std::format("{} skyrim:assault", assault));
		CHECK(Run(w, "charges", { "skyrim:whiterun", "skyrim:theft" }) == "none");
		CHECK(Run(w, "incidents") == "jurisdiction is required");
	}

	SECTION("pardon pardons a jurisdiction's incidents of a crime, tag or statute, as Pardon does; pardonincident an incident")
	{
		const auto necklace = w.world.Necklace();
		const auto assault = w.world.ReportCrime("skyrim:assault", kWhiterun);
		const auto murder = w.world.ReportCrime("skyrim:murder", kWhiterun);
		const auto riften = w.world.ReportCrime("skyrim:assault", kRift);
		CHECK(Run(w, "pardon", { "skyrim:whiterun", "skyrim:theft" }) == "done");
		CHECK_FALSE(w.world.Knows(kWhiterun, necklace));
		CHECK(w.world.Knows(kWhiterun, assault));
		CHECK(Run(w, "pardon", { "skyrim:whiterun", "vanilla:assault" }) == "done");
		CHECK_FALSE(w.world.Knows(kWhiterun, assault));
		CHECK(w.world.Knows(kRift, riften));
		CHECK(Run(w, "pardonincident", { std::to_string(murder) }) == "done");
		w.world.core.Update();  // queued with reports
		CHECK(w.world.Known(kWhiterun) == 0);
		w.world.ReportCrime("skyrim:murder", kRift);
		CHECK(Run(w, "pardon", { "skyrim:rift", "violent" }) == "done");
		CHECK(w.world.Known(kRift) == 0);
	}

	SECTION("clearpunishments clears a jurisdiction's punishments due of a punishment")
	{
		w.world.Necklace();
		REQUIRE(w.world.core.AcceptSentence(w.world.Sentence(kWhiterun)));
		w.world.Done(false);
		REQUIRE(w.world.Total(kWhiterun, "skyrim:fine", "gold") == 150);
		CHECK(Run(w, "clearpunishments", { "skyrim:whiterun", "skyrim:fine" }) == "done");
		CHECK(w.world.Total(kWhiterun, "skyrim:fine", "gold") == 0);
		CHECK(DueCount(w.world, kWhiterun) == 1);
		CHECK(Run(w, "clearpunishments", { "skyrim:whiterun" }) == "done");
		CHECK(DueCount(w.world, kWhiterun) == 0);
	}

	SECTION("submit: to the console's selected NPC or one typed; false when it does nothing")
	{
		w.world.game.AddGuard(kGuard, kWhiterun, 1e9);
		CHECK(Run(w, "submit") == "npc is required");
		w.selected = w.world.game.EncodeForm(kGuard);
		CHECK(Run(w, "submit") == "false");  // nothing to sentence
		w.world.Necklace();
		w.selected.clear();
		CHECK(Run(w, "submit", { w.world.game.EncodeForm(kGuard) }) == "true");
		CHECK(w.world.InCustody(kWhiterun));
	}
}
