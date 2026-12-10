// SPDX-License-Identifier: GPL-3.0-or-later
// Player-visible text from translation files, in the game's format.
#include "FakeGame.h"

#include "ui/Text.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>

using namespace cnp;
using namespace cnp::test;

namespace
{
	// A translation file of a_lines, as the game reads them: UTF-16 LE with a BOM.
	std::string File(std::u16string_view a_lines)
	{
		std::string bytes = "\xFF\xFE";
		for (const char16_t unit : a_lines) {
			bytes += static_cast<char>(unit & 0xFF);
			bytes += static_cast<char>(unit >> 8);
		}
		return bytes;
	}

	std::string Read(const std::string& a_path)
	{
		std::ifstream file(a_path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}
}

TEST_CASE("a translation file gives the text of each $KEY line; other lines, other text and keys no file has stay as they are", "[text]")
{
	ui::Text text;
	REQUIRE(text.Add(File(u"; a comment\r\n$CnP_Done\tDone: {}\r\n$CnP_Lf\tlines may end in LF\n$CnP_NoTab\r\n$CnP_Tabs\ta\tb\r\n$CnP_Last\tno end")));
	CHECK(text("$CnP_Done") == "Done: {}");
	CHECK(text("$CnP_Lf") == "lines may end in LF");
	CHECK(text("$CnP_Tabs") == "a\tb");
	CHECK(text("$CnP_Last") == "no end");
	CHECK(text("$CnP_NoTab") == "$CnP_NoTab");
	CHECK(text("$CnP_Unknown") == "$CnP_Unknown");
	CHECK(text("Plain text") == "Plain text");
	CHECK(text.Size() == 4);
}

TEST_CASE("a later file's text of a key replaces an earlier one's, so that the game's language goes over English and English stays for the rest",
	"[text]")
{
	ui::Text text;
	REQUIRE(text.Add(File(u"$CnP_Fine\tFine\r\n$CnP_Jail\tJail\r\n")));
	REQUIRE(text.Add(File(u"$CnP_Fine\t罚金\r\n")));
	CHECK(text("$CnP_Fine") == "罚金");
	CHECK(text("$CnP_Jail") == "Jail");
}

TEST_CASE("text is read from UTF-16 into UTF-8, pairs of surrogates included; a file without the BOM adds nothing", "[text]")
{
	ui::Text text;
	REQUIRE(text.Add(File(u"$CnP_Wolf\t狼人 \U0001F43A\r\n")));
	CHECK(text("$CnP_Wolf") == "狼人 \U0001F43A");
	CHECK_FALSE(text.Add("$CnP_Utf8\tno BOM\r\n"));
	CHECK(text("$CnP_Utf8") == "$CnP_Utf8");
}

TEST_CASE("{} takes the next argument and {N} the Nth, so that a language can order them; any other brace stays", "[text]")
{
	CHECK(ui::Fill("{} and {}", { "a", "b" }) == "a and b");
	CHECK(ui::Fill("{1}, then {0}", { "a", "b" }) == "b, then a");
	CHECK(ui::Fill("{} {2} {x} {", { "a", "b" }) == "a {2} {x} {");
	CHECK(ui::Fill("{}:", {}) == "{}:");
}

TEST_CASE("CnP's own translation files are read whole: a text for each line", "[text]")
{
	for (const auto* language : { "ENGLISH", "CHINESE" }) {
		INFO(language);
		const auto bytes = Read(Data(std::string("CrimeAndPunishment/Interface/Translations/CrimeAndPunishment_") + language + ".txt"));
		ui::Text text;
		REQUIRE(text.Add(bytes));
		std::size_t lines = 0;  // UTF-16 line feeds
		for (std::size_t i = 2; i + 1 < bytes.size(); i += 2) {
			if (bytes[i] == '\n' && bytes[i + 1] == 0) {
				++lines;
			}
		}
		CHECK(text.Size() == lines);
		CHECK(text("$CnP_Section") != "$CnP_Section");
	}
}
