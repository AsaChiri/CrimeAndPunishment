// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <vector>

using namespace cnp;
using namespace cnp::test;

namespace
{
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
}

TEST_CASE("a new save's law is empty and takes no report; once a law is imported or set up, its jurisdictions take them", "[law]")
{
	World w(LawFile::kNone);
	CHECK(w.core.ListLaw("").empty());
	CHECK(w.ReportCrime("skyrim:assault", kWhiterun) == 0);
	CHECK(w.Known(kWhiterun) == 0);
	SECTION("a law imported")
	{
		w.Law(kSpecLaw);
	}
	SECTION("a law set up")
	{
		REQUIRE(w.core.SetLaw("", kSpecLaw).empty());
	}
	const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);
	CHECK(w.Knows(kWhiterun, assault));
	CHECK(w.Charged(kWhiterun) == 1);
}

TEST_CASE("GetLaw(path) returns that part as JSON, or \"\" if nothing is there", "[law]")
{
	World w(LawFile::kRealism);
	SECTION("a part")
	{
		CHECK(SameIgnoringKeyOrder(Parsed(w.core.GetLaw("/statutes/realism:murder")),
			Parsed(R"({ "match": { "crimes": ["skyrim:murder"] }, "punishments": { "cell": { "punishment": "skyrim:jail", "params": { "days": 5 } } } })")));
	}
	SECTION("/jurisdictions/talos:thalmor before the Talos import")
	{
		CHECK(w.core.GetLaw("/jurisdictions/talos:thalmor").empty());
	}
}

TEST_CASE("GetLaw of an existing empty object returns \"{}\"", "[law]")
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

TEST_CASE("GetLaw and GetDefinition return a string value as JSON, with its quotes, exactly as set", "[law]")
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

TEST_CASE("ListLaw(path) returns the names in that part", "[law]")
{
	SECTION("ListLaw(\"/jurisdictions\") on Realism")
	{
		World w(LawFile::kRealism);
		CHECK(Sorted(w.core.ListLaw("/jurisdictions")) ==
			  std::vector<std::string>{ "skyrim:eastmarch", "skyrim:falkreath", "skyrim:haafingar", "skyrim:raven_rock", "skyrim:reach", "skyrim:rift", "skyrim:whiterun" });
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

TEST_CASE("SetLaw(path, json) replaces that part and returns \"\"; the empty path is the whole law", "[law]")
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
		CHECK(SameIgnoringKeyOrder(Parsed(w.core.GetLaw("")), Parsed(kSpecLaw)));
	}
}

TEST_CASE("SetLaw creates missing objects on the way; the result is checked whole", "[law]")
{
	SpecWorld w;
	SECTION("on a law without /encounters, it creates encounters/guards:arrest/responses")
	{
		REQUIRE(w.core.SetLaw("/encounters", "null").empty());
		CHECK(w.core.SetLaw("/encounters/guards:arrest/responses/guards:influence", "{}").empty());
		CHECK(SameIgnoringKeyOrder(Parsed(w.core.GetLaw("/encounters")), Parsed(R"({ "guards:arrest": { "responses": { "guards:influence": {} } } })")));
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

TEST_CASE("SetLaw(path, \"null\") removes only that key; in the siege example the empty objects above it stay and change nothing", "[law]")
{
	World w(LawFile::kRealism);
	w.Necklace();
	REQUIRE(w.Fine(kWhiterun) == 150);
	REQUIRE(w.core.GetLaw(kSiegeFine).empty());
	REQUIRE(w.core.SetLaw(kSiegeFine, kTripled).empty());
	CHECK(w.core.SetLaw(kSiegeFine, "null").empty());
	CHECK(w.core.GetLaw(kSiegeFine).empty());
	CHECK(SameIgnoringKeyOrder(Parsed(w.core.GetLaw("/codes/realism:whiterun/statutes/realism:theft")), Parsed(R"({ "punishments": { "fine": { "params": {} } } })")));
	CHECK(w.Fine(kWhiterun) == 150);
}

TEST_CASE("PatchLaw(path, patch) merges an RFC 7396 merge patch into that part", "[law]")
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

TEST_CASE("a snapshot of the law taken before a change is unaltered after it", "[law]")
{
	SpecWorld w;
	const auto snapshot = w.core.Law();
	REQUIRE(snapshot);
	REQUIRE(w.core.SetLaw("/jurisdictions/s:haafingar", "null").empty());
	CHECK(w.core.Law()->ById("s:haafingar") == nullptr);
	CHECK(snapshot->ById("s:haafingar") != nullptr);
}

TEST_CASE("each accepted change sends CnP_LawChanged once, with the changed path; a rejected change sends nothing", "[law]")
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
		REQUIRE(w.core.ImportLawFile(LawPath("Whole.json"), false).empty());
		CHECK(w.game.CountEvents(EventType::kLawChanged) == sent + 1);
		CHECK(lastPath().empty());
	}
	SECTION("a rejected change")
	{
		REQUIRE_FALSE(w.core.SetLaw("/statutes/s:theft/match/crimes", R"(["other:crime"])").empty());
		CHECK(w.game.CountEvents(EventType::kLawChanged) == sent);
	}
}

TEST_CASE("a change that fails any check returns an error and leaves the whole law as it was", "[law]")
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
		const TempFolder folder("missing");
		CHECK_FALSE(w.core.ImportLawFile(folder.path / "Missing.json", false).empty());
		CHECK(unchanged());
	}
	SECTION("a file to import that isn't valid JSON")
	{
		CHECK_FALSE(w.core.ImportLawFile(LawPath("NotJson.json"), true).empty());
		CHECK(unchanged());
	}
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

TEST_CASE("a failing change of the law is logged with its validation report", "[law]")
{
	SpecWorld w;
	const auto logged = w.game.logs.size();
	const auto error = w.core.SetLaw("/statutes/s:theft/match/crimes", R"(["other:crime"])");
	REQUIRE_FALSE(error.empty());
	CHECK(w.game.logs.size() > logged);
	CHECK(w.game.Logged(error.substr(0, error.find('\n'))));
}

TEST_CASE("a crime the law turns off isn't registered: its reports are refused, and what was recorded before stays", "[law]")
{
	World w;
	const auto before = w.Necklace();
	CHECK(w.core.Registered("skyrim:theft"));
	REQUIRE(w.core.SetLaw("/crimes/skyrim:theft", R"({ "off": true })").empty());
	CHECK_FALSE(w.core.Registered("skyrim:theft"));
	CHECK(w.core.ReserveReport("skyrim:theft", kWhiterun) == 0);
	CHECK(w.Necklace() == 0);
	const auto assault = w.ReportCrime("skyrim:assault", kWhiterun);
	CHECK(assault != 0);
	CHECK(w.Knows(kWhiterun, before));
	CHECK(w.Knows(kWhiterun, assault));
	CHECK(w.Known(kWhiterun, "skyrim:theft") == 1);
	SECTION("turned on again, it is registered")
	{
		REQUIRE(w.core.SetLaw("/crimes/skyrim:theft/off", "false").empty());
		CHECK(w.core.Registered("skyrim:theft"));
		CHECK(w.Knows(kWhiterun, w.Necklace()));
	}
	SECTION("a crime no mod defines isn't registered")
	{
		CHECK_FALSE(w.core.Registered("mod:unknown"));
		CHECK(w.core.ReserveReport("mod:unknown", kWhiterun) == 0);
	}
}

TEST_CASE("the law names only installed crimes in crimes", "[law]")
{
	World w;
	const auto error = w.core.SetLaw("/crimes/mod:unknown", R"({ "off": true })");
	CHECK(error.find("crime 'mod:unknown' isn't installed") != std::string::npos);
	CHECK(w.core.GetLaw("/crimes").empty());
}

TEST_CASE("a jurisdiction applies only the statutes its code lists", "[law]")
{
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

TEST_CASE("a code's entry for a statute is a merge patch on it that applies in that code only", "[law]")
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

TEST_CASE("a report waiting to be recorded is dropped when the law turns its crime off before it is recorded", "[law]")
{
	World w;
	w.core.QueueReport({ .crime = "skyrim:theft", .jurisdiction = kWhiterun, .fields = Theft(1, 300) });
	REQUIRE(w.core.SetLaw("/crimes/skyrim:theft", R"({ "off": true })").empty());
	w.core.Flush();
	CHECK(w.core.GetIncidents(kWhiterun).empty());
	CHECK(w.core.GetCrimeGold(kWhiterun).Total() == 0);
}
