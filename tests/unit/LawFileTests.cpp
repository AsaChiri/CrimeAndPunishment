// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpecLaw.h"

#include "core/Schema.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace cnp;
using namespace cnp::test;

namespace
{
	Json Content(const std::filesystem::path& a_file)
	{
		std::ifstream stream(a_file, std::ios::binary);
		REQUIRE(stream);
		std::stringstream text;
		text << stream.rdbuf();
		return Parsed(text.str());
	}
}

TEST_CASE("ImportLaw(file, false) replaces the whole law, and the result is checked as any change", "[law-files]")
{
	SpecWorld w;
	SECTION("the file replaces the whole law")
	{
		CHECK(w.core.ImportLawFile(LawPath("Whole.json"), false).empty());
		CHECK(SameIgnoringKeyOrder(Parsed(w.core.GetLaw("")), Content(LawPath("Whole.json"))));
	}
	SECTION("a file whose law names what isn't installed is refused, and the law stays")
	{
		const auto before = w.core.GetLaw("");
		CHECK_FALSE(w.core.ImportLawFile(LawPath("Unresolved.json"), false).empty());
		CHECK(w.core.GetLaw("") == before);
	}
}

TEST_CASE("ImportLaw(file, true) merges the file into the law as an RFC 7396 merge patch", "[law-files]")
{
	SECTION("into the empty law it gives the file's content")
	{
		World w(LawFile::kNone);
		CHECK(w.core.ImportLawFile(LawPath("Whole.json"), true).empty());
		CHECK(SameIgnoringKeyOrder(Parsed(w.core.GetLaw("")), Content(LawPath("Whole.json"))));
	}
	SECTION("{\"jurisdictions\": {\"skyrim:reach\": null}} removes that jurisdiction")
	{
		// Not the Vanilla law, whose guild modifier names the Reach.
		World w(LawFile::kNone);
		REQUIRE(w.core.ImportLawFile(LawPath("Whole.json"), false).empty());
		REQUIRE(w.core.SetLaw("/jurisdictions/skyrim:reach", R"({ "faction": "CrimeFactionReach", "presenter": "guards:conversation" })").empty());
		CHECK(w.core.ImportLawFile(LawPath("NoReach.json"), true).empty());
		CHECK(w.core.GetLaw("/jurisdictions/skyrim:reach").empty());
	}
	SECTION("a file that only changes one amount, merged into Vanilla, changes only that value")
	{
		World w;
		auto expected = Parsed(w.core.GetLaw(""));
		CHECK(w.core.ImportLawFile(LawPath("OneAmount.json"), true).empty());
		expected["jurisdictions"]["skyrim:whiterun"]["statutes"]["vanilla:theft"]["punishments"]["fine"]["params"]["gold"] = "=incident.count * incident.unitValue";
		CHECK(SameIgnoringKeyOrder(Parsed(w.core.GetLaw("")), expected));
	}
}

TEST_CASE("only the resulting law is checked; a file meant for merging needn't validate alone", "[law-files]")
{
	// A statute patch whose fine has no punishment of its own.
	SECTION("alone, it isn't a law")
	{
		World w(LawFile::kNone);
		CHECK_FALSE(w.core.ImportLawFile(LawPath("FinePatch.json"), false).empty());
	}
	SECTION("merged into a statute that has the punishment, it is accepted")
	{
		SpecWorld w;
		CHECK(w.core.ImportLawFile(LawPath("FinePatch.json"), true).empty());
		CHECK(w.core.GetLaw("/jurisdictions/s:whiterun/statutes/s:theft/punishments/fine/params/gold") == "7");
	}
}

TEST_CASE("ExportLaw(file) writes the law; importing it with replace gives the same law, and the file validates against law.schema.json", "[law-files]")
{
	const TempFolder folder("export");
	const auto file = folder.path / "Exported.json";
	SECTION("Realism")
	{
		World w(LawFile::kRealism);
		CHECK(w.core.ExportLawFile(file).empty());
		REQUIRE(std::filesystem::exists(file));
		World imported(LawFile::kNone);
		CHECK(imported.core.ImportLawFile(file, false).empty());
		CHECK(SameIgnoringKeyOrder(Parsed(imported.core.GetLaw("")), Parsed(w.core.GetLaw(""))));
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
