// SPDX-License-Identifier: GPL-3.0-or-later
// Changing the law: reading and changing it, its checks, everything it names resolving, the check at load, import and export, and codes.
#include "SpecLaw.h"

#include "core/Schema.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kGuard = 0xA1;

	// A name and what goes with it, such as a patch of the law.
	using Cases = std::vector<std::pair<std::string, std::string>>;

	// A file or folder of tests/data/LawTests.
	std::string File(std::string_view a_name)
	{
		return Data("tests/data/LawTests/" + std::string(a_name));
	}

	Json Parsed(std::string_view a_text)
	{
		std::string error;
		const auto value = json::Parse(a_text, error);
		INFO(error);
		REQUIRE(value);
		return *value;
	}

	// The JSON a file holds, comments left out.
	Json Content(const std::filesystem::path& a_file)
	{
		std::ifstream stream(a_file, std::ios::binary);
		REQUIRE(stream);
		std::stringstream text;
		text << stream.rdbuf();
		return Parsed(text.str());
	}

	// The same content, whatever the order of keys.
	bool Same(const Json& a_left, const Json& a_right)
	{
		return nlohmann::json::parse(a_left.dump()) == nlohmann::json::parse(a_right.dump());
	}

	std::vector<std::string> Sorted(std::vector<std::string> a_names)
	{
		std::ranges::sort(a_names);
		return a_names;
	}

	// The punishments the jurisdiction's charges impose, sorted.
	std::vector<Id> Imposed(const World& a_world, FormID a_jurisdiction)
	{
		std::vector<Id> punishments;
		for (const auto& charge : a_world.core.Charges(a_jurisdiction)) {
			for (const auto& item : charge.items) {
				punishments.push_back(item.punishment);
			}
		}
		return Sorted(std::move(punishments));
	}

	// Whether a punishment of this ID is due in the jurisdiction.
	bool IsDue(const World& a_world, FormID a_jurisdiction, std::string_view a_punishment)
	{
		const auto* state = a_world.core.StateOf(a_jurisdiction);
		return state && std::ranges::any_of(state->due, [&](const Due& a_due) { return a_due.part.punishment == a_punishment; });
	}

	// Loads a save into the world; whether CnP stopped, with errors to show.
	bool LoadStops(World& a_world, const Json& a_saved)
	{
		Problems problems;
		a_world.core.Load(a_saved, problems);
		return a_world.core.Stopped() && !a_world.core.Errors().empty();
	}

	// The law in a save, wherever the save keeps it: the part equal to the law the core had.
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

	// An empty folder of its own in the temporary folder, removed afterwards.
	struct TempFolder
	{
		explicit TempFolder(std::string_view a_name) :
			path(std::filesystem::temp_directory_path() / ("cnp-law-tests-" + std::string(a_name)))
		{
			std::error_code error;
			std::filesystem::remove_all(path, error);
			std::filesystem::create_directories(path);
		}
		~TempFolder()
		{
			std::error_code error;
			std::filesystem::remove_all(path, error);
		}
		TempFolder(const TempFolder&) = delete;
		TempFolder& operator=(const TempFolder&) = delete;

		std::filesystem::path path;
	};

	// realism's fine for a theft in Whiterun's code, which the siege changes.
	constexpr std::string_view kSiegeFine = "/codes/realism:whiterun/statutes/realism:theft/punishments/fine/params/gold";
	constexpr std::string_view kTripled = R"x("=floor(incident.count * incident.unitValue * 1.5)")x";
}

// ---- Changing the law: calls, checks, atomicity (LAW) ----

TEST_CASE("LAW-01: a new save's law is empty: reports are recorded, and charged once a law is imported or set up", "[law]")
{
	World w(LawFile::kNone);
	CHECK(w.core.ListLaw("").empty());
	const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);
	CHECK(w.Knows(kWhiterun, assault));
	CHECK(w.Charged(kWhiterun) == 0);
	SECTION("a law imported")
	{
		w.Law(kSpecLaw);
		CHECK(w.Charged(kWhiterun) == 1);
	}
	SECTION("a law set up")
	{
		REQUIRE(w.core.SetLaw("", kSpecLaw).empty());
		CHECK(w.Charged(kWhiterun) == 1);
	}
}

TEST_CASE("LAW-03: GetLaw(path) returns that part as JSON, or \"\" if nothing is there", "[law]")
{
	World w(LawFile::kRealism);
	SECTION("a part")
	{
		CHECK(Same(Parsed(w.core.GetLaw("/statutes/realism:murder")),
			Parsed(R"({ "match": { "crimes": ["skyrim:murder"] }, "punishments": { "cell": { "punishment": "skyrim:jail", "params": { "days": 5 } } } })")));
	}
	SECTION("/jurisdictions/talos:thalmor before the Talos import")
	{
		CHECK(w.core.GetLaw("/jurisdictions/talos:thalmor").empty());
	}
}

TEST_CASE("LAW-04: GetLaw of an existing empty object returns \"{}\"", "[law]")
{
	SECTION("GetLaw(\"\") on the empty law")
	{
		World w(LawFile::kNone);
		CHECK(w.core.GetLaw("") == "{}");
	}
	SECTION("the responses of an encounter that the law lists with no responses")
	{
		SpecWorld w;
		REQUIRE(w.core.SetLaw("/encounters/guards:arrest/responses", "{}").empty());
		CHECK(w.core.GetLaw("/encounters/guards:arrest/responses") == "{}");
	}
}

TEST_CASE("LAW-05: GetLaw and GetDefinition return a string value as JSON, with its quotes, exactly as set", "[law]")
{
	World w(LawFile::kRealism);
	SECTION("a modifier's label")
	{
		CHECK(w.core.GetLaw("/modifiers/vanilla:guild_influence/label") == R"("$Vanilla_Guild")");
	}
	SECTION("a conversion's label")
	{
		CHECK(w.core.GetLaw("/punishments/skyrim:fine/conversions/serve/label") == R"("$Vanilla_Serve")");
	}
	SECTION("a definition's title")
	{
		CHECK(w.core.GetDefinition("/punishments/skyrim:fine/title") == R"("$CnP_Fine")");
	}
	SECTION("a response's label")
	{
		CHECK(w.core.GetDefinition("/encounters/guards:arrest/responses/guards:bribe/label") == R"("$Guards_Bribe")");
	}
	SECTION("a value set, as the siege sets it")
	{
		REQUIRE(w.core.SetLaw(kSiegeFine, kTripled).empty());
		CHECK(w.core.GetLaw(kSiegeFine) == kTripled);
	}
}

TEST_CASE("LAW-31: ListLaw(path) returns the names in that part", "[law]")
{
	SECTION("ListLaw(\"/jurisdictions\") on Realism")
	{
		World w(LawFile::kRealism);
		CHECK(Sorted(w.core.ListLaw("/jurisdictions")) ==
			  std::vector<std::string>{ "skyrim:haafingar", "skyrim:others", "skyrim:raven_rock", "skyrim:reach", "skyrim:whiterun" });
	}
	SECTION("ListLaw(\"\") is empty for the empty law")
	{
		World w(LawFile::kNone);
		CHECK(w.core.ListLaw("").empty());
	}
	SECTION("ListLaw(\"\") lists the sections once a law is set")
	{
		World w(LawFile::kRealism);
		CHECK(Sorted(w.core.ListLaw("")) ==
			  std::vector<std::string>{ "codes", "encounters", "enforcement", "jurisdictions", "modifiers", "punishments", "statutes" });
	}
	SECTION("a missing path gives an empty list")
	{
		World w(LawFile::kRealism);
		CHECK(w.core.ListLaw("/nothing/here").empty());
	}
}

TEST_CASE("LAW-07: SetLaw(path, json) replaces that part and returns \"\"; the empty path is the whole law", "[law]")
{
	World w(LawFile::kRealism);
	SECTION("a part is replaced")
	{
		CHECK(w.core.SetLaw("/statutes/realism:assault/punishments", R"({ "cell": { "punishment": "skyrim:jail", "params": { "days": 1 } } })").empty());
		CHECK(w.core.ListLaw("/statutes/realism:assault/punishments") == std::vector<std::string>{ "cell" });
	}
	SECTION("the empty path is the whole law")
	{
		CHECK(w.core.SetLaw("", kSpecLaw).empty());
		CHECK(Same(Parsed(w.core.GetLaw("")), Parsed(kSpecLaw)));
	}
}

TEST_CASE("LAW-09: SetLaw creates missing objects on the way; the result is checked whole", "[law]")
{
	SpecWorld w;
	SECTION("on a law without /encounters, it creates encounters/guards:arrest/responses")
	{
		REQUIRE(w.core.SetLaw("/encounters", "null").empty());
		CHECK(w.core.SetLaw("/encounters/guards:arrest/responses/guards:influence", "{}").empty());
		CHECK(Same(Parsed(w.core.GetLaw("/encounters")), Parsed(R"({ "guards:arrest": { "responses": { "guards:influence": {} } } })")));
	}
	SECTION("a path below a string returns an error")
	{
		CHECK_FALSE(w.core.SetLaw("/statutes/s:theft/punishments/fine/punishment/x", "1").empty());
	}
	SECTION("a punishment entry made without punishment is refused")
	{
		CHECK_FALSE(w.core.SetLaw("/statutes/new:x/punishments/fine/params/gold", "1").empty());
	}
}

TEST_CASE("LAW-12: PatchLaw(path, patch) merges an RFC 7396 merge patch into that part", "[law]")
{
	World w(LawFile::kRealism);
	SECTION("objects merge recursively: patching goods leaves fine and cell unchanged")
	{
		const auto fine = w.core.GetLaw("/statutes/realism:theft/punishments/fine");
		const auto cell = w.core.GetLaw("/statutes/realism:theft/punishments/cell");
		CHECK(w.core.PatchLaw("/statutes/realism:theft/punishments/goods", R"({ "when": "=false" })").empty());
		CHECK(w.core.GetLaw("/statutes/realism:theft/punishments/goods/punishment") == R"("skyrim:confiscation")");
		CHECK(w.core.GetLaw("/statutes/realism:theft/punishments/fine") == fine);
		CHECK(w.core.GetLaw("/statutes/realism:theft/punishments/cell") == cell);
	}
	SECTION("null deletes a key")
	{
		CHECK(w.core.PatchLaw("/statutes/realism:theft/punishments", R"({ "cell": null })").empty());
		CHECK(Sorted(w.core.ListLaw("/statutes/realism:theft/punishments")) == std::vector<std::string>{ "fine", "goods" });
	}
	SECTION("lists are replaced whole: [\"violent\",\"heresy\"] merged with [\"violent\"] gives [\"violent\"]")
	{
		REQUIRE(w.core.SetLaw("/jurisdictions/skyrim:whiterun/share/allies/match/tags", R"(["violent", "heresy"])").empty());
		CHECK(w.core.PatchLaw("/jurisdictions/skyrim:whiterun/share/allies", R"({ "match": { "tags": ["violent"] } })").empty());
		CHECK(Parsed(w.core.GetLaw("/jurisdictions/skyrim:whiterun/share/allies/match/tags")) == Json::array({ "violent" }));
	}
}

TEST_CASE("LAW-14: a change that fails any check returns an error and leaves the whole law as it was", "[law]")
{
	SpecWorld w;
	const auto before = w.core.GetLaw("");
	const auto version = w.core.LawVersion();
	const auto unchanged = [&] { return w.core.GetLaw("") == before && w.core.LawVersion() == version; };
	SECTION("JSON that isn't valid, given to SetLaw")
	{
		CHECK_FALSE(w.core.SetLaw("/statutes/s:theft/title", "{").empty());
		CHECK(unchanged());
	}
	SECTION("JSON that isn't valid, given to PatchLaw")
	{
		CHECK_FALSE(w.core.PatchLaw("", "{").empty());
		CHECK(unchanged());
	}
	SECTION("a file to import that doesn't exist")
	{
		const TempFolder folder("LAW-14");
		CHECK_FALSE(w.core.ImportLawFile(folder.path / "Missing.json", false).empty());
		CHECK(unchanged());
	}
	SECTION("a file to import that isn't valid JSON")
	{
		CHECK_FALSE(w.core.ImportLawFile(File("NotJson.json"), true).empty());
		CHECK(unchanged());
	}
	// A PatchLaw that changes a statute, a punishment and a rule, the rule's change failing the schema, what it names, or compiling.
	const Cases rules{
		{ "the schema", R"("colour": "red")" },
		{ "a name that doesn't resolve", R"("encounter": "other:arrest")" },
		{ "an expression that doesn't compile", R"("when": "=1 +")" }
	};
	for (const auto& [name, rule] : rules) {
		DYNAMIC_SECTION("a PatchLaw over three sections, one part failing: " << name)
		{
			const auto patch = R"({ "statutes": { "s:theft": { "title": "$Theft" } }, "punishments": { "skyrim:fine": { "order": 25 } },
			                        "enforcement": { "s:rules": { "arrest": { )" +
			                   rule + " } } } }";
			CHECK_FALSE(w.core.PatchLaw("", patch).empty());
			CHECK(unchanged());
		}
	}
}

TEST_CASE("LAW-16: a snapshot of the law taken before a change is unaltered after it", "[law]")
{
	SpecWorld w;
	const auto snapshot = w.core.Law();
	REQUIRE(snapshot);
	REQUIRE(w.core.SetLaw("/jurisdictions/s:others", "null").empty());
	CHECK(w.core.Law()->ById("s:others") == nullptr);
	CHECK(snapshot->ById("s:others") != nullptr);
}

TEST_CASE("LAW-17: each accepted change sends CnP_LawChanged once, with the changed path; a rejected change sends nothing", "[law]")
{
	SpecWorld w;
	const auto sent = w.game.CountEvents(EventType::kLawChanged);
	const auto lastPath = [&] { return w.game.LastEvent(EventType::kLawChanged)->text; };
	SECTION("SetLaw")
	{
		REQUIRE(w.core.SetLaw("/statutes/s:assault/punishments/fine/params/gold", "50").empty());
		CHECK(w.game.CountEvents(EventType::kLawChanged) == sent + 1);
		CHECK(lastPath() == "/statutes/s:assault/punishments/fine/params/gold");
	}
	SECTION("PatchLaw")
	{
		REQUIRE(w.core.PatchLaw("/statutes/s:assault", R"({ "title": "$Assault" })").empty());
		CHECK(w.game.CountEvents(EventType::kLawChanged) == sent + 1);
		CHECK(lastPath() == "/statutes/s:assault");
	}
	SECTION("the whole law, set: \"\"")
	{
		REQUIRE(w.core.SetLaw("", kSpecLaw).empty());
		CHECK(w.game.CountEvents(EventType::kLawChanged) == sent + 1);
		CHECK(lastPath().empty());
	}
	SECTION("the whole law, imported: \"\"")
	{
		REQUIRE(w.core.ImportLawFile(File("Whole.json"), false).empty());
		CHECK(w.game.CountEvents(EventType::kLawChanged) == sent + 1);
		CHECK(lastPath().empty());
	}
	SECTION("a rejected change")
	{
		REQUIRE_FALSE(w.core.SetLaw("/statutes/s:theft/match/crimes", R"(["other:crime"])").empty());
		CHECK(w.game.CountEvents(EventType::kLawChanged) == sent);
	}
}

TEST_CASE("LAW-27: SetLaw(path, \"null\") removes only that key; in the siege example the empty objects above it stay and change nothing", "[law]")
{
	World w(LawFile::kRealism);
	w.Necklace();
	REQUIRE(w.Fine(kWhiterun) == 150);
	REQUIRE(w.core.GetLaw(kSiegeFine).empty());  // Whiterun's code has no value of its own
	REQUIRE(w.core.SetLaw(kSiegeFine, kTripled).empty());
	CHECK(w.core.SetLaw(kSiegeFine, "null").empty());
	CHECK(w.core.GetLaw(kSiegeFine).empty());
	CHECK(Same(Parsed(w.core.GetLaw("/codes/realism:whiterun/statutes/realism:theft")), Parsed(R"({ "punishments": { "fine": { "params": {} } } })")));
	CHECK(w.Fine(kWhiterun) == 150);
}

TEST_CASE("LAW-30: a failing change of the law is logged with its validation report", "[law]")
{
	SpecWorld w;
	const auto logged = w.game.logs.size();
	const auto error = w.core.SetLaw("/statutes/s:theft/match/crimes", R"(["other:crime"])");
	REQUIRE_FALSE(error.empty());
	CHECK(w.game.logs.size() > logged);
	CHECK(w.game.Logged(error.substr(0, error.find('\n'))));
}

// ---- Everything resolves, and the check at load (MISS) ----

TEST_CASE("MISS-01: a change, import or merge whose result names something that doesn't resolve is refused, with the path", "[resolve]")
{
	SpecWorld w;
	// Each patch is merged into SpecWorld's law; the error names where in the law the name is.
	const std::vector<std::tuple<std::string, std::string, std::string>> unresolved{
		{ "a jurisdiction's code", R"({ "jurisdictions": { "s:whiterun": { "code": "s:none" } } })", "/jurisdictions/s:whiterun/code" },
		{ "a jurisdiction's enforcement", R"({ "jurisdictions": { "s:whiterun": { "enforcement": "s:none" } } })", "/jurisdictions/s:whiterun/enforcement" },
		{ "a code's statutes key", R"({ "codes": { "s:code": { "statutes": { "s:none": {} } } } })", "/codes/s:code/statutes/s:none" },
		{ "a share's with", R"({ "jurisdictions": { "s:whiterun": { "share": { "a": { "with": ["s:none"] } } } } })", "/jurisdictions/s:whiterun/share/a/with" },
		{ "an uninstalled crime", R"({ "statutes": { "s:theft": { "match": { "crimes": ["other:crime"] } } } })", "/statutes/s:theft/match/crimes" },
		{ "an uninstalled encounter", R"({ "enforcement": { "s:rules": { "arrest": { "encounter": "other:arrest" } } } })", "/enforcement/s:rules/arrest/encounter" },
		{ "an uninstalled punishment", R"({ "statutes": { "s:theft": { "punishments": { "goods": { "punishment": "other:goods" } } } } })",
			"/statutes/s:theft/punishments/goods/punishment" },
		{ "an uninstalled presenter", R"({ "jurisdictions": { "s:whiterun": { "presenter": "other:presenter" } } })", "/jurisdictions/s:whiterun/presenter" },
		{ "a response the encounter doesn't define", R"({ "encounters": { "guards:arrest": { "responses": { "guards:sing": {} } } } })",
			"/encounters/guards:arrest/responses/guards:sing" },
		{ "another encounter's response", R"({ "encounters": { "guards:arrest": { "responses": { "ambush:run": {} } } } })",
			"/encounters/guards:arrest/responses/ambush:run" },
		{ "an unregistered function", R"({ "statutes": { "s:theft": { "when": "=lawtests.unregistered(1) > 0" } } })", "/statutes/s:theft/when" },
		{ "a form that doesn't resolve", R"({ "jurisdictions": { "s:rift": { "faction": "Missing.esp|0x800" } } })", "/jurisdictions/s:rift/faction" },
		{ "a form created in play", R"({ "jurisdictions": { "s:rift": { "faction": "SpawnedThing" } } })", "/jurisdictions/s:rift/faction" },
		{ "days_since('x:y')", R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=days_since('x:y') < 1" } } } })x", "/enforcement/s:rules/arrest/when" },
		{ "incidents('x:y')", R"x({ "statutes": { "s:theft": { "when": "=incidents('x:y') > 0" } } })x", "/statutes/s:theft/when" }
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
		const auto error = w.core.SetLaw("/statutes/s:theft/match/crimes", R"(["other:crime"])");
		INFO(error);
		CHECK(error.find("/statutes/s:theft/match/crimes") != std::string::npos);
	}
	SECTION("an import")
	{
		const auto error = w.core.ImportLawFile(File("Unresolved.json"), false);
		INFO(error);
		CHECK(error.find("/statutes/w:other/match/crimes") != std::string::npos);
	}
	SECTION("a statute that a code lists can't be deleted")
	{
		const auto error = w.core.SetLaw("/statutes/s:assault", "null");
		INFO(error);
		CHECK(error.find("s:assault") != std::string::npos);
	}
	SECTION("deleting a statute and taking it out of the code in one change is accepted")
	{
		CHECK(w.core.PatchLaw("", R"({ "statutes": { "s:assault": null }, "codes": { "s:code": { "statutes": { "s:assault": null } } } })").empty());
	}
}

TEST_CASE("MISS-10: a statute with the ID of an installed crime is refused, and stops CnP at load", "[resolve]")
{
	SECTION("on a change")
	{
		SpecWorld w;
		CHECK_FALSE(w.Try(R"({ "statutes": { "skyrim:theft": { "match": { "crimes": ["skyrim:theft"] } } } })").empty());
	}
	SECTION("at load")
	{
		// Saved where skyrim:theft wasn't installed, and loaded where Vanilla Reports defines it.
		World before(LawFile::kNone, Installed{ .vanillaReports = false });
		before.Law(R"({ "statutes": { "skyrim:theft": { "match": { "crimes": ["skyrim:jail_escape"] } } } })");
		World after(LawFile::kNone);
		CHECK(LoadStops(after, before.core.Save()));
	}
}

TEST_CASE("MISS-03: a law that uses a punishment whose requires names a form that doesn't resolve is refused", "[resolve]")
{
	// law:exile requires the player in Exile.esp|0x801, which isn't loaded. Its definition is installed after the check of the new game, so
	// that the law's own check is what refuses it.
	SpecWorld w;
	Problems problems;
	w.core.GetDefinitions().LoadDirectory(File("ExileRequirement"), problems);
	REQUIRE(w.core.GetDefinitions().Punishment("law:exile"));
	CHECK_FALSE(w.core.SetLaw("/statutes/s:theft/punishments/exile", R"({ "punishment": "law:exile" })").empty());
}

TEST_CASE("MISS-04: a saved law that doesn't pass its checks at load stops CnP, with the law's errors", "[resolve]")
{
	SECTION("a plugin is gone")
	{
		SpecWorld w;  // its Rift is Skyrim.esm|0x2816B
		World loaded(LawFile::kNone);
		loaded.game.forms.erase("skyrim.esm|0x2816b");
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("a handler is gone")
	{
		SpecWorld w(R"({ "jurisdictions": { "s:others": { "presenter": "test:notice" } } })");  // Notice.esp|0x800
		World loaded(LawFile::kNone);
		loaded.game.missingHandlers.insert("notice.esp|0x800");
		CHECK(LoadStops(loaded, w.core.Save()));
	}
	SECTION("a function is gone")
	{
		SpecWorld w;
		auto saved = w.core.Save();
		auto* law = SavedLaw(saved, w.core.LawSource());
		REQUIRE(law);
		(*law)["statutes"]["s:theft"]["when"] = "=lawtests.gone(1) == 1";  // no mod registers it in this session
		World loaded(LawFile::kNone);
		CHECK(LoadStops(loaded, saved));
		CHECK(Describe(loaded.core.Errors()).find("lawtests.gone") != std::string::npos);
	}
}

TEST_CASE("MISS-06: what the save has running is checked at load", "[resolve]")
{
	// Each save is made with a law that doesn't name the example definitions, and loaded where they aren't installed.
	const Installed withoutExamples{ .examples = false };
	SECTION("a running encounter whose definition is gone")
	{
		SpecWorld w(R"({ "enforcement": { "s:rules": { "arrest": { "encounter": "ambush:roadside" } } } })");
		w.game.AddGuard(kGuard, kWhiterun);
		w.Steal(kWhiterun, 30);
		w.core.Update();
		REQUIRE(w.core.GetRunningEncounter() == "ambush:roadside");
		REQUIRE(w.core.SetLaw("/enforcement/s:rules/arrest/encounter", R"("guards:arrest")").empty());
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
		SpecWorld w(R"({ "statutes": { "s:theft": { "punishments": { "m": { "punishment": "test:mixed" } } } }, "punishments": { "test:mixed": { "order": 1 } } })");
		w.Steal(kWhiterun, 30);
		REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
		REQUIRE(w.core.CurrentPunishment() == "test:mixed");
		const auto removeFromLaw = [&] {
			REQUIRE(w.core.PatchLaw("", R"({ "statutes": { "s:theft": { "punishments": { "m": null } } }, "punishments": { "test:mixed": null } })").empty());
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

TEST_CASE("MISS-07: a stopped CnP does nothing, and its errors can be read", "[resolve]")
{
	// A save with a theft charged in Whiterun, loaded while labor:service's quest is gone.
	SpecWorld w;
	w.Steal(kWhiterun, 30);
	const auto saved = w.core.Save();
	World stopped(LawFile::kNone);
	stopped.game.missingHandlers.insert("labor.esp|0x800");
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
		CHECK(core.GetSentence({}) == 0);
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
		CHECK_FALSE(core.SetLaw("/statutes", "{}").empty());
		CHECK_FALSE(core.PatchLaw("", "{}").empty());
		CHECK_FALSE(core.ImportLaw(Json::object(), true).empty());
		CHECK_FALSE(core.ImportLawFile(File("Whole.json"), false).empty());
	}
}

TEST_CASE("MISS-08: saving while stopped writes back what was loaded; once the cause is fixed, the save loads as it was", "[resolve]")
{
	// A fine due in Whiterun, and custody in the Rift over a theft there.
	SpecWorld w;
	w.DueFine(kWhiterun, 30);
	w.Steal(kRift, 10);
	REQUIRE(w.Custody(kRift));
	const auto saved = w.core.Save();

	// Loaded while labor:service's quest is gone; the game keeps its NPCs and aliases.
	World loaded(LawFile::kNone);
	loaded.game.npcs = w.game.npcs;
	loaded.game.aliases = w.game.aliases;
	loaded.game.missingHandlers.insert("labor.esp|0x800");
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

TEST_CASE("MISS-09: a law that calls a function a C++ mod registers at kPostLoad passes the check at load", "[resolve]")
{
	// Registered once for the whole run, as a mod does at kPostLoad.
	static const bool registered = RegisterExprFunction("lawtests.one", [](const std::vector<double>&, const ExprContext&) { return 1.0; });
	(void)registered;
	REQUIRE(IsExprFunctionRegistered("lawtests.one"));
	SpecWorld w(R"({ "statutes": { "s:theft": { "when": "=lawtests.one(0) == 1" } } })");
	World loaded(LawFile::kNone);
	Problems problems;
	CHECK(loaded.core.Load(w.core.Save(), problems));
	CHECK_FALSE(loaded.core.Stopped());
	CHECK(loaded.core.Errors().empty());
}

TEST_CASE("MISS-11: a mod can be uninstalled once the law, its incidents and its punishments due are cleared of it", "[resolve]")
{
	// The example definitions are the mod: s:vandal charges its crime test:vandalism with its punishment test:mixed. One vandalism is
	// sentenced, and its test:mixed failed, so it is due; another is open. The mod's content is then taken out of the law.
	SpecWorld w(R"({ "statutes": { "s:vandal": { "match": { "crimes": ["test:vandalism"] }, "punishments": { "m": { "punishment": "test:mixed" } } } },
	                 "codes": { "s:code": { "statutes": { "s:vandal": {} } } } })");
	w.ReportCrime("test:vandalism", kWhiterun);
	REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));
	REQUIRE(w.core.CurrentPunishment() == "test:mixed");
	w.core.PunishmentDone("test:mixed", false);
	REQUIRE(IsDue(w, kWhiterun, "test:mixed"));
	REQUIRE(w.ReportCrime("test:vandalism", kWhiterun) != 0);
	REQUIRE(w.core.PatchLaw("", R"({ "statutes": { "s:vandal": null }, "codes": { "s:code": { "statutes": { "s:vandal": null } } } })").empty());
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

TEST_CASE("MISS-13: tags need no installed crime", "[resolve]")
{
	SpecWorld w;
	REQUIRE(std::ranges::none_of(w.core.GetDefinitions().Crimes(), [](const auto& a_crime) { return std::ranges::find(a_crime.second.tags, "arson") != a_crime.second.tags.end(); }));
	SECTION("match.tags [\"arson\"] in a statute")
	{
		CHECK(w.Try(R"({ "statutes": { "s:arson": { "match": { "tags": ["arson"] }, "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 1 } } } } } })").empty());
	}
	SECTION("incidents('arson') in a rule")
	{
		CHECK(w.Try(R"x({ "enforcement": { "s:rules": { "arrest": { "when": "=incidents('arson') > 0" } } } })x").empty());
	}
}

// ---- Import, merge, export (IO) ----

TEST_CASE("IO-01: ImportLaw(file, false) replaces the whole law, and the result is checked as any change", "[io]")
{
	SpecWorld w;
	SECTION("the file replaces the whole law")
	{
		CHECK(w.core.ImportLawFile(File("Whole.json"), false).empty());
		CHECK(Same(Parsed(w.core.GetLaw("")), Content(File("Whole.json"))));
	}
	SECTION("a file whose law names what isn't installed is refused, and the law stays")
	{
		const auto before = w.core.GetLaw("");
		CHECK_FALSE(w.core.ImportLawFile(File("Unresolved.json"), false).empty());
		CHECK(w.core.GetLaw("") == before);
	}
}

TEST_CASE("IO-02: ImportLaw(file, true) merges the file into the law as an RFC 7396 merge patch", "[io]")
{
	SECTION("into the empty law it gives the file's content")
	{
		World w(LawFile::kNone);
		CHECK(w.core.ImportLawFile(File("Whole.json"), true).empty());
		CHECK(Same(Parsed(w.core.GetLaw("")), Content(File("Whole.json"))));
	}
	SECTION("{\"jurisdictions\": {\"skyrim:reach\": null}} removes that jurisdiction")
	{
		// A law in which nothing else names the Reach: Vanilla's guild modifier names it.
		World w(LawFile::kNone);
		REQUIRE(w.core.ImportLawFile(File("Whole.json"), false).empty());
		REQUIRE(w.core.SetLaw("/jurisdictions/skyrim:reach", R"({ "faction": "CrimeFactionReach", "code": "w:code", "presenter": "guards:conversation" })").empty());
		CHECK(w.core.ImportLawFile(File("NoReach.json"), true).empty());
		CHECK(w.core.GetLaw("/jurisdictions/skyrim:reach").empty());
	}
	SECTION("a file that only changes one amount, merged into Vanilla, changes only that value")
	{
		World w;
		auto expected = Parsed(w.core.GetLaw(""));
		CHECK(w.core.ImportLawFile(File("OneAmount.json"), true).empty());
		expected["statutes"]["vanilla:theft"]["punishments"]["fine"]["params"]["gold"] = "=incident.count * incident.unitValue";
		CHECK(Same(Parsed(w.core.GetLaw("")), expected));
	}
}

TEST_CASE("IO-06: ExportLaw(file) writes the law; importing it with replace gives the same law, and the file validates against law.schema.json", "[io]")
{
	const TempFolder folder("IO-06");
	const auto file = folder.path / "Exported.json";
	SECTION("Realism")
	{
		World w(LawFile::kRealism);
		CHECK(w.core.ExportLawFile(file).empty());
		REQUIRE(std::filesystem::exists(file));
		World imported(LawFile::kNone);
		CHECK(imported.core.ImportLawFile(file, false).empty());
		CHECK(Same(Parsed(imported.core.GetLaw("")), Parsed(w.core.GetLaw(""))));
	}
	SECTION("the empty law")
	{
		World w(LawFile::kNone);
		CHECK(w.core.ExportLawFile(file).empty());
		REQUIRE(std::filesystem::exists(file));
		SpecWorld imported;
		CHECK(imported.core.ImportLawFile(file, false).empty());
		CHECK(imported.core.GetLaw("") == "{}");
	}
	SECTION("the file validates against law.schema.json")
	{
		World w(LawFile::kRealism);
		REQUIRE(w.core.ExportLawFile(file).empty());
		Problems problems;
		CHECK(schema::Validate(schema::Kind::kLaw, Content(file), problems));
		CAPTURE(Describe(problems));
		CHECK(problems.empty());
	}
}

TEST_CASE("IO-12: only the resulting law is checked; a file meant for merging needn't validate alone", "[io]")
{
	// A statute patch whose fine has no punishment of its own.
	SECTION("alone, it isn't a law")
	{
		World w(LawFile::kNone);
		CHECK_FALSE(w.core.ImportLawFile(File("FinePatch.json"), false).empty());
	}
	SECTION("merged into a statute that has the punishment, it is accepted")
	{
		SpecWorld w;
		CHECK(w.core.ImportLawFile(File("FinePatch.json"), true).empty());
		CHECK(w.core.GetLaw("/statutes/s:theft/punishments/fine/params/gold") == "7");
	}
}

// ---- Codes (CODE) ----

TEST_CASE("CODE-01: a jurisdiction applies only the statutes its code lists", "[codes]")
{
	// Whiterun's code doesn't list s:theft; the Rift's code does.
	SpecWorld w(R"({ "codes": { "s:code": { "statutes": { "s:theft": null } }, "s:rift_code": { "statutes": { "s:theft": {} } } },
	                 "jurisdictions": { "s:rift": { "code": "s:rift_code" } } })");
	SECTION("a statute the code doesn't list charges nothing there")
	{
		w.Steal(kWhiterun, 30);
		w.Steal(kRift, 30);
		CHECK(w.Charged(kWhiterun) == 0);
		CHECK(w.Charged(kRift) == 1);
	}
	SECTION("an incident no statute of the code matches isn't charged, but the jurisdiction knows it")
	{
		const auto theft = w.Steal(kWhiterun, 30);
		CHECK(w.core.GetCharges(kWhiterun, "skyrim:theft").empty());
		CHECK(w.Knows(kWhiterun, theft));
	}
}

TEST_CASE("CODE-04: a code's entry for a statute is a merge patch on it that applies in that code only", "[codes]")
{
	// Whiterun's code is realism:whiterun; Haafingar's is realism:hold. Both list realism:theft and realism:assault as {}.
	World w(LawFile::kRealism);
	SECTION("{} applies the statute as it is")
	{
		w.Necklace();
		CHECK(w.Fine(kWhiterun) == 150);
		CHECK(Imposed(w, kWhiterun) == std::vector<Id>{ "skyrim:confiscation", "skyrim:fine" });
	}
	SECTION("{\"punishments\":{\"goods\":null}} removes that punishment there")
	{
		REQUIRE(w.core.SetLaw("/codes/realism:whiterun/statutes/realism:theft", R"({ "punishments": { "goods": null } })").empty());
		w.Necklace();
		w.ReportCrime("skyrim:theft", kHaafingar, Theft(1, 300));
		CHECK(Imposed(w, kWhiterun) == std::vector<Id>{ "skyrim:fine" });
		CHECK(Imposed(w, kHaafingar) == std::vector<Id>{ "skyrim:confiscation", "skyrim:fine" });
	}
	SECTION("lists such as match.crimes are replaced whole")
	{
		REQUIRE(w.core.SetLaw("/codes/realism:whiterun/statutes/realism:assault", R"({ "match": { "crimes": ["skyrim:murder"] } })").empty());
		w.ReportCrime("skyrim:assault", kWhiterun);
		const auto murder = w.ReportCrime("skyrim:murder", kWhiterun);
		const auto elsewhere = w.ReportCrime("skyrim:assault", kHaafingar);
		CHECK(w.core.GetCharges(kWhiterun, "realism:assault") == std::vector<std::uint32_t>{ murder });
		CHECK(w.core.GetCharges(kHaafingar, "realism:assault") == std::vector<std::uint32_t>{ elsewhere });
	}
}
