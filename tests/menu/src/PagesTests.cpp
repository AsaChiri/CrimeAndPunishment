// SPDX-License-Identifier: GPL-3.0-or-later
// CnP's menu pages, drawn and used as in the game. Items are named by the law's path, as the pages give their IDs.
#include "Harness.h"
#include "MenuWorld.h"

#include "imgui_internal.h"
#include "imgui_test_engine/imgui_capture_tool.h"
#include "imgui_test_engine/imgui_te_context.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>

using namespace cnp;
using namespace cnp::test;
using cnp::menu_tests::Harness;

namespace
{
	// CnP's pages in the stand-in framework, in English, over a menu with the Vanilla law or none.
	struct Pages
	{
		explicit Pages(LawFile a_law = LawFile::kVanilla) :
			world(a_law, EnglishTexts(), [this](std::function<void()> a_task) { harness.Post(std::move(a_task)); })
		{
			harness.Install(world.menu);
		}

		void Run(const char* a_name, std::function<void(ImGuiTestContext*)> a_test)
		{
			std::string log;
			const bool passed = harness.Run(a_name, std::move(a_test), log);
			INFO(log);
			CHECK(passed);
			CHECK(harness.Assertions().empty());
		}

		// The law at a_path, once the menu's changes are done.
		std::string Law(ImGuiTestContext* a_context, const std::string& a_path) const
		{
			(a_context->Yield)(2);  // Yield is also a macro of windows.h
			return world.world.core.GetLaw(a_path);
		}

		Harness harness;
		MenuWorld world;
	};

	// Writes the framework's window, and the popup open over it if any, to captures/<a_name>.png.
	void Capture(ImGuiTestContext* a_context, const std::string& a_name, bool a_popup = false)
	{
		std::filesystem::create_directories(Harness::Captures());
		a_context->CaptureReset();
		a_context->CaptureAddWindow((std::string("//") + Harness::kWindow).c_str());
		if (a_popup) {
			a_context->CaptureAddWindow("//$FOCUSED");
		}
		const auto file = (Harness::Captures() / (a_name + ".png")).string();
		ImStrncpy(a_context->CaptureArgs->InOutputFile, file.c_str(), IM_ARRAYSIZE(a_context->CaptureArgs->InOutputFile));
		a_context->CaptureScreenshot();
	}

	std::string Any(std::string_view a_label) { return "**/" + std::string(a_label); }

	// Opens one of CnP's pages, and a tab of its tab bar: items are then named by their path in the tab, which is the law's.
	// (Wildcards find only items that report their labels to the test engine, which combos don't.)
	void Open(ImGuiTestContext* a_context, std::string_view a_page, std::string_view a_tabBar = {}, std::string_view a_tab = {})
	{
		a_context->SetRef(Harness::kWindow);
		a_context->ItemClick(Any(a_page).c_str());
		a_context->SetRef(a_context->WindowInfo((std::string("//") + Harness::kWindow + "/" + Harness::kPage).c_str()).Window);
		if (!a_tab.empty()) {
			const auto tab = std::string(a_tabBar) + "/" + std::string(a_tab);
			a_context->ItemClick(tab.c_str());
			a_context->SetRef(a_context->GetID(tab.c_str()));
		}
	}

	// Picks a choice of the combo or popup that is open.
	void Pick(ImGuiTestContext* a_context, std::string_view a_id) { a_context->ItemClick(("//$FOCUSED/###" + std::string(a_id)).c_str()); }

	// Opens Whiterun's entry on the Law page's Jurisdictions tab, and a_parts of it, each inside the one before; returns the path of the last.
	std::string OpenWhiterun(ImGuiTestContext* a_context, std::initializer_list<std::string_view> a_parts = {})
	{
		Open(a_context, "Law", "law", "Jurisdictions");
		std::string path = "skyrim:whiterun";
		a_context->ItemOpen(path.c_str());
		for (const auto part : a_parts) {
			path += "/" + std::string(part);
			a_context->ItemOpen(path.c_str());
		}
		return path;
	}

	std::string TitleOf(std::string_view a_name)
	{
		std::string title(a_name);
		title.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(title.front())));
		return title;
	}
}

TEST_CASE("each page, and each tab with its first entry open, draws with the Vanilla law", "[pages]")
{
	Pages pages;
	const auto view = pages.world.menu.View();
	pages.Run("pages", [&](ImGuiTestContext* a_context) {
		for (const auto kind : ui::kInstalled) {
			const auto title = TitleOf(kind);
			Open(a_context, "Installed", "installed", title);
			if (const auto definitions = view.Installed(kind); !definitions.empty()) {
				a_context->ItemOpen(definitions.front().id.c_str());
			}
			Capture(a_context, "Installed - " + title);
		}
		for (const auto section : ui::kLaw) {
			const auto title = TitleOf(section);
			Open(a_context, "Law", "law", title);
			if (const auto entries = view.Describe(ui::Append("", section)).fields; !entries.empty()) {
				a_context->ItemOpen(entries.front().key.c_str());
			}
			Capture(a_context, "Law - " + title);
		}
		for (const auto* page : { "Import and export", "Status", "Debug" }) {
			Open(a_context, page);
			Capture(a_context, page);
		}
	});
}

TEST_CASE("a crime's checkbox on the Installed page turns it off, and on again", "[pages]")
{
	Pages pages;
	pages.Run("crime", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Installed", "installed", "Crimes");
		a_context->ItemUncheck("###skyrim:theft");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/crimes/skyrim:theft").c_str(), R"({"off":true})");
		Capture(a_context, "Installed - a crime off");
		a_context->ItemCheck("###skyrim:theft");
		IM_CHECK(pages.Law(a_context, "/crimes/skyrim:theft").empty());
	});
}

TEST_CASE("an encounter shows what starts it, and a response's checkbox says whether it can be used", "[pages]")
{
	Pages pages;
	pages.Run("encounter", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Installed", "installed", "Encounters");
		a_context->ItemOpen("guards:attack");
		a_context->ItemOpen("guards:arrest");
		Capture(a_context, "Installed - responses of an encounter");
		const auto* response = "guards:arrest/guards:never_mind/###on";
		a_context->ItemUncheck(response);
		IM_CHECK(pages.Law(a_context, "/encounters/guards:arrest/responses/guards:never_mind").empty());
		a_context->ItemCheck(response);
		IM_CHECK_STR_EQ(pages.Law(a_context, "/encounters/guards:arrest/responses/guards:never_mind").c_str(), "{}");
	});
}

TEST_CASE("a statute's punishment and crimes are chosen from what is installed", "[pages]")
{
	Pages pages;
	pages.Run("choose", [&](ImGuiTestContext* a_context) {
		const auto theft = OpenWhiterun(a_context, { "statutes", "vanilla:theft", "punishments" });
		a_context->ItemClick((theft + "/New...").c_str());
		a_context->ItemClick("//$FOCUSED/##choice");
		Pick(a_context, "skyrim:jail");
		Capture(a_context, "Law - a new punishment of a statute", true);
		a_context->ItemClick("//$FOCUSED/Create");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/jail").c_str(), R"({"punishment":"skyrim:jail"})");

		a_context->ItemOpen("skyrim:whiterun/statutes/vanilla:theft/match");
		a_context->ItemClick("skyrim:whiterun/statutes/vanilla:theft/match/crimes/##add");
		Pick(a_context, "skyrim:pickpocket");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/match/crimes").c_str(), R"(["skyrim:theft","skyrim:pickpocket"])");
		a_context->ItemClick("skyrim:whiterun/statutes/vanilla:theft/match/crimes/skyrim:theft/x");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/match/crimes").c_str(), R"(["skyrim:pickpocket"])");
	});
}

TEST_CASE("a part that isn't set is added from a list, and shown once it is", "[pages]")
{
	Pages pages;
	pages.Run("part", [&](ImGuiTestContext* a_context) {
		const auto theft = OpenWhiterun(a_context, { "statutes", "vanilla:theft" });
		IM_CHECK(a_context->ItemExists((theft + "/when/##value").c_str()) == false);
		a_context->ItemClick((theft + "/Add...").c_str());
		a_context->ItemClick("//$FOCUSED/when");
		a_context->ItemInputValue((theft + "/when/##value").c_str(), "=1");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/when").c_str(), R"("=1")");
		a_context->ItemClick((theft + "/when/x").c_str());
		IM_CHECK(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/when").empty());
	});
}

TEST_CASE("removing an entry asks first", "[pages]")
{
	Pages pages;
	pages.Run("remove", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Law", "law", "Modifiers");
		a_context->ItemOpen("vanilla:guild_influence");
		a_context->ItemClick("vanilla:guild_influence/x");
		Capture(a_context, "Law - removing an entry", true);
		a_context->ItemClick("//$FOCUSED/Cancel");
		IM_CHECK(!pages.Law(a_context, "/modifiers/vanilla:guild_influence").empty());
		a_context->ItemClick("vanilla:guild_influence/x");
		a_context->ItemClick("//$FOCUSED/Remove");
		IM_CHECK(pages.Law(a_context, "/modifiers/vanilla:guild_influence").empty());
	});
}

TEST_CASE("a new enforcement rule starts from its encounter, and stays a draft until it names its NPCs", "[pages]")
{
	Pages pages;
	pages.Run("draft", [&](ImGuiTestContext* a_context) {
		const auto rules = OpenWhiterun(a_context, { "enforcement" });
		a_context->ItemClick((rules + "/New...").c_str());
		a_context->ItemClick("//$FOCUSED/##choice");
		Pick(a_context, "ambush:roadside");
		a_context->ItemClick("//$FOCUSED/Create");
		IM_CHECK(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/enforcement/roadside").empty());
		a_context->ItemOpen((rules + "/roadside/who").c_str());
		Capture(a_context, "Law - a draft");
		a_context->ItemClick((rules + "/roadside/who/conditions/##value").c_str());
		a_context->KeyCharsAppend("Self IsGuard NONE == 1");
		a_context->KeyPress(ImGuiKey_Tab);
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/enforcement/roadside/who/conditions").c_str(), R"(["Self IsGuard NONE == 1"])");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/enforcement/roadside/encounter").c_str(), R"("ambush:roadside")");
	});
}

TEST_CASE("the Law page says when an encounter's responses can be used, and a punishment's order; an installed one is added by choosing it", "[pages]")
{
	Pages pages;
	pages.Run("installed in the law", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Law", "law", "Encounters");
		a_context->ItemOpen("guards:arrest");
		a_context->ItemOpen("guards:arrest/guards:resist");
		a_context->ItemClick("guards:arrest/guards:resist/Add...");
		a_context->ItemClick("//$FOCUSED/when");
		a_context->ItemInputValue("guards:arrest/guards:resist/when/##value", "=1");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/encounters/guards:arrest/responses/guards:resist").c_str(), R"({"when":"=1"})");
		Capture(a_context, "Law - when a response can be used");

		Open(a_context, "Law", "law", "Punishments");
		a_context->ItemClick("##add");
		Pick(a_context, "labor:service");
		a_context->ItemOpen("labor:service");
		a_context->ItemClick("labor:service/Add...");
		a_context->ItemClick("//$FOCUSED/order");
		a_context->ItemInputValue("labor:service/order/##value", "40");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/punishments/labor:service").c_str(), R"({"order":40.0})");
	});
}

TEST_CASE("while the law is empty, the Law page offers the law files; one imports, replacing the law or merged into it; the law exports to a file", "[pages]")
{
	Pages pages(LawFile::kNone);
	pages.world.laws.Write("Dearer.json",
		R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "vanilla:theft": { "punishments": { "fine": { "params": { "gold": 1000 } } } } } } } })");
	pages.world.menu.Refresh();
	pages.Run("files", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Law");
		IM_CHECK(!a_context->ItemExists("law/Jurisdictions"));
		Capture(a_context, "Law - the law empty");
		a_context->ItemClick("##file");
		a_context->ItemClick("//$FOCUSED/Vanilla");
		a_context->ItemClick("Import");
		IM_CHECK(!pages.Law(a_context, "/jurisdictions/skyrim:whiterun").empty());

		Open(a_context, "Import and export");
		a_context->ItemClick("##file");
		a_context->ItemClick("//$FOCUSED/Dearer");
		a_context->ItemCheck("Merge into the law");
		a_context->ItemClick("Import");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine/params/gold").c_str(), "1000");
		IM_CHECK(!pages.Law(a_context, "/jurisdictions/skyrim:whiterun").empty());

		a_context->ItemInputValue("##export", "Mine");
		a_context->ItemClick("Export");
		(a_context->Yield)(2);
		IM_CHECK(std::filesystem::exists(pages.world.laws.path / "Mine.json"));
		Capture(a_context, "Import and export");
	});
}

TEST_CASE("when CnP stopped at load, each page shows why, and nothing that changes the law", "[pages]")
{
	Pages pages(LawFile::kNone);
	pages.world.world.game.missingHandlers.insert("0x800~labor.esp");
	Problems problems;
	pages.world.world.core.Load(Json::object(), problems);
	REQUIRE(pages.world.world.core.Stopped());
	pages.world.menu.Refresh();
	pages.Run("stopped", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Installed");
		IM_CHECK(!a_context->ItemExists("installed/Crimes"));
		Capture(a_context, "CnP stopped");
		Open(a_context, "Law");
		IM_CHECK(!a_context->ItemExists("law/Jurisdictions"));
		IM_CHECK(!a_context->ItemExists("Import"));
		Open(a_context, "Import and export");
		IM_CHECK(!a_context->ItemExists("Import"));
	});
}

TEST_CASE("a new statute of a jurisdiction is named in a popup that checks the name", "[pages]")
{
	Pages pages;
	pages.Run("new statute", [&](ImGuiTestContext* a_context) {
		const auto statutes = OpenWhiterun(a_context, { "statutes" });
		a_context->ItemClick((statutes + "/New...").c_str());
		a_context->ItemInputValue("//$FOCUSED/##name", "heresy");
		IM_CHECK((a_context->ItemInfo("//$FOCUSED/Create").InFlags & ImGuiItemFlags_Disabled) != 0);
		Capture(a_context, "Law - a new statute, misnamed", true);
		a_context->ItemInputValue("//$FOCUSED/##name", "talos:heresy");
		a_context->ItemClick("//$FOCUSED/Create");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/talos:heresy").c_str(), "{}");
	});
}

TEST_CASE("a part that names a definition or an entry is chosen in a list; a param merges by sum, max or an expression", "[pages]")
{
	Pages pages;
	pages.Run("choices", [&](ImGuiTestContext* a_context) {
		const auto onSight = OpenWhiterun(a_context, { "enforcement", "on_sight" });
		a_context->ItemClick((onSight + "/encounter/##value").c_str());
		Pick(a_context, "guards:attack");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/enforcement/on_sight/encounter").c_str(), R"("guards:attack")");
		a_context->ItemOpen((onSight + "/match").c_str());
		a_context->ItemClick((onSight + "/match/Add...").c_str());
		a_context->ItemClick("//$FOCUSED/statutes");
		a_context->ItemClick((onSight + "/match/statutes/##add").c_str());
		Pick(a_context, "vanilla:murder");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/enforcement/on_sight/match/statutes").c_str(), R"(["vanilla:murder"])");

		Open(a_context, "Law", "law", "Punishments");
		a_context->ItemOpen("skyrim:fine");
		a_context->ItemOpen("skyrim:fine/merge");
		a_context->ItemClick("skyrim:fine/merge/gold/##merge");
		a_context->ItemClick("//$FOCUSED/max");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/punishments/skyrim:fine/merge/gold").c_str(), R"("max")");
		a_context->ItemClick("skyrim:fine/merge/gold/##merge");
		a_context->ItemClick("//$FOCUSED/an expression");
		a_context->ItemInputValue("skyrim:fine/merge/gold/##value", "=min(total, next)");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/punishments/skyrim:fine/merge/gold").c_str(), R"x("=min(total, next)")x");
		Capture(a_context, "Law - a merge by an expression");
	});
}

TEST_CASE("a part is typed as its kind: a number, a text, a value; a tag is chosen among the installed crimes' tags", "[pages]")
{
	Pages pages;
	pages.Run("kinds", [&](ImGuiTestContext* a_context) {
		const auto onSight = OpenWhiterun(a_context, { "enforcement", "on_sight" });
		a_context->ItemInputValue((onSight + "/order/##value").c_str(), "25");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/enforcement/on_sight/order").c_str(), "25.0");

		const auto theft = OpenWhiterun(a_context, { "statutes", "vanilla:theft" });
		a_context->ItemInputValue((theft + "/title/##value").c_str(), "Stealing");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/title").c_str(), R"("Stealing")");
		a_context->ItemOpen((theft + "/punishments").c_str());
		a_context->ItemOpen((theft + "/punishments/fine").c_str());
		a_context->ItemOpen((theft + "/punishments/fine/params").c_str());
		a_context->ItemInputValue((theft + "/punishments/fine/params/gold/##value").c_str(), "100");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine/params/gold").c_str(), "100.0");

		a_context->ItemOpen((theft + "/match").c_str());
		a_context->ItemClick((theft + "/match/Add...").c_str());
		a_context->ItemClick("//$FOCUSED/tags");
		a_context->ItemClick((theft + "/match/tags/##add").c_str());
		Pick(a_context, "property");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/match/tags").c_str(), R"(["property"])");
		Capture(a_context, "Law - parts of each kind");
	});
}

TEST_CASE("a change the law refuses shows why, and changes nothing", "[pages]")
{
	Pages pages;
	pages.Run("refused", [&](ImGuiTestContext* a_context) {
		const auto onSight = OpenWhiterun(a_context, { "enforcement", "on_sight" });
		a_context->ItemInputValue((onSight + "/order/##value").c_str(), "soon");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/skyrim:whiterun/enforcement/on_sight/order").c_str(), "20");
		const auto outcome = pages.world.menu.LastOutcome();
		IM_CHECK(outcome && outcome->error == "'soon' isn't a number");
		Capture(a_context, "Law - a refused change");
	});
}

TEST_CASE("a new entry of a part of the law is named in a popup, and stays a draft until it is complete: a form is typed by its plugin and ID, forms one a line", "[pages]")
{
	Pages pages;
	pages.Run("new entry", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Law", "law", "Jurisdictions");
		a_context->ItemClick("New jurisdiction");
		a_context->ItemInputValue("//$FOCUSED/##name", "my:thalmor");
		a_context->ItemClick("//$FOCUSED/Cancel");
		IM_CHECK(!a_context->ItemExists("my:thalmor"));

		a_context->ItemClick("New jurisdiction");
		a_context->ItemInputValue("//$FOCUSED/##name", "my:thalmor");
		a_context->ItemClick("//$FOCUSED/Create");
		IM_CHECK(pages.Law(a_context, "/jurisdictions/my:thalmor").empty());
		Capture(a_context, "Law - a new jurisdiction, a draft");
		a_context->ItemInputValue("my:thalmor/faction/##value", "0x39F26~Skyrim.esm");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/my:thalmor/faction").c_str(), R"("0x39F26~Skyrim.esm")");

		a_context->ItemClick("my:thalmor/Add...");
		a_context->ItemClick("//$FOCUSED/territory");
		a_context->ItemClick("my:thalmor/territory/##value");
		a_context->KeyCharsAppend("0x16E2A~Dragonborn.esm");
		a_context->KeyPress(ImGuiKey_Enter);
		a_context->KeyCharsAppend("0x2816F~Skyrim.esm");
		a_context->KeyPress(ImGuiKey_Tab);
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/my:thalmor/territory").c_str(), R"(["0x16E2A~Dragonborn.esm","0x2816F~Skyrim.esm"])");
		Capture(a_context, "Law - forms");
	});
}

TEST_CASE("a change a mod makes to the law shows on the page that is open", "[pages]")
{
	Pages pages;
	pages.world.menu.Listen();
	pages.Run("a mod's change", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Law", "law", "Modifiers");
		IM_CHECK(!a_context->ItemExists("my:lenient"));
		IM_CHECK(pages.world.api.SetLaw("/modifiers/my:lenient", R"({ "label": "Lenient" })", nullptr));
		(a_context->Yield)(2);
		IM_CHECK(a_context->ItemExists("my:lenient"));
	});
}

TEST_CASE("the Status page shows the running encounter, custody, and each jurisdiction that knows of open incidents, by its crime faction's name, and reads them again whenever CnP sends an event", "[pages]")
{
	Pages pages;
	auto& world = pages.world.world;
	pages.world.menu.Listen();
	pages.world.names[kWhiterun] = "Whiterun";
	pages.Run("status", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Status");
		IM_CHECK(!a_context->ItemExists("###skyrim:whiterun"));
		world.game.AddGuard(0xA1, kWhiterun);  // so that the guards' arrest runs
		world.Necklace();
		world.ReportCrime("skyrim:assault", kWhiterun);
		world.ReportCrime("skyrim:murder", kRift);
		(a_context->Yield)(2);
		IM_CHECK(a_context->ItemExists("###skyrim:whiterun"));
		IM_CHECK(a_context->ItemExists("###skyrim:rift"));
		Capture(a_context, "Status - incidents");
	});
}

TEST_CASE("the Debug page runs the console command's commands: it pardons a jurisdiction's incidents of a crime, tag or statute as Pardon does, and reports a crime against the console's selected reference", "[pages]")
{
	Pages pages;
	auto& world = pages.world.world;
	const auto necklace = world.Necklace();
	const auto assault = world.ReportCrime("skyrim:assault", kWhiterun);
	pages.world.selected = world.game.EncodeForm(0xB1);
	pages.Run("debug", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Debug");
		a_context->ItemOpen("pardon");
		a_context->ItemClick("pardon/##jurisdiction");
		Pick(a_context, "skyrim:whiterun");
		a_context->ItemClick("pardon/##name");
		Pick(a_context, "skyrim:theft");
		a_context->ItemClick("pardon/Run");
		(a_context->Yield)(2);
		IM_CHECK(!world.Knows(kWhiterun, necklace));
		IM_CHECK(world.Knows(kWhiterun, assault));
		IM_CHECK_STR_EQ(pages.world.menu.LastRun()->result.c_str(), "done");
		Capture(a_context, "Debug - pardon");

		a_context->ItemOpen("report");
		a_context->ItemClick("report/##crime");
		Pick(a_context, "skyrim:theft");
		a_context->ItemClick("report/##jurisdiction");
		Pick(a_context, "skyrim:whiterun");
		a_context->ItemClick("report/Run");
		(a_context->Yield)(2);
		const auto result = pages.world.menu.LastRun()->result;
		IM_CHECK(result.starts_with("incident "));
		world.core.Update();  // the API's reports are recorded at the next update
		const auto* incident = world.core.FindIncident(static_cast<std::uint32_t>(std::stoul(result.substr(9))));
		IM_CHECK(incident && incident->victim == 0xB1);
		Capture(a_context, "Debug - report");
	});
}

TEST_CASE("exporting over a law file asks first: Cancel leaves the file as it was, Replace writes the law over it", "[pages]")
{
	Pages pages;
	pages.world.laws.Write("Mine.json", "{}");
	pages.world.menu.Refresh();
	const auto file = pages.world.laws.path / "Mine.json";
	const auto text = [&] {
		std::stringstream read;
		read << std::ifstream(file, std::ios::binary).rdbuf();
		return read.str();
	};
	pages.Run("replace", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Import and export");
		a_context->ItemInputValue("##export", "Mine");
		a_context->ItemClick("Export");
		Capture(a_context, "Import and export - replacing a law file", true);
		a_context->ItemClick("//$FOCUSED/Cancel");
		(a_context->Yield)(2);
		IM_CHECK_STR_EQ(text().c_str(), "{}");
		a_context->ItemClick("Export");
		a_context->ItemClick("//$FOCUSED/Replace");
		(a_context->Yield)(2);
		IM_CHECK(text().contains("skyrim:whiterun"));
	});
}

TEST_CASE("a crime faction without a jurisdiction gets a new one from the jurisdictions tab, named in a popup, that starts from its faction", "[pages]")
{
	Pages pages;
	pages.world.names[kThalmor] = "Thalmor";
	pages.Run("faction without a jurisdiction", [&](ImGuiTestContext* a_context) {
		Open(a_context, "Law", "law", "Jurisdictions");
		Capture(a_context, "Law - crime factions without a jurisdiction");
		a_context->ItemClick("0x39F26~Skyrim.esm/New jurisdiction for it");
		a_context->ItemInputValue("//$FOCUSED/##name", "my:thalmor");
		a_context->ItemClick("//$FOCUSED/Create");
		IM_CHECK_STR_EQ(pages.Law(a_context, "/jurisdictions/my:thalmor/faction").c_str(), R"("0x39F26~Skyrim.esm")");
		IM_CHECK(!a_context->ItemExists("0x39F26~Skyrim.esm/New jurisdiction for it"));
	});
}
