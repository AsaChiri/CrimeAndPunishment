// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cnp::ui
{
	// Player-visible text by its $KEY, from translation files in the game's format: a `$KEY<TAB>text` line each, in UTF-16 LE with a BOM.
	// The files of English are added first, then those of the game's language over them, so that a key a language lacks shows its
	// English text.
	class Text
	{
	public:
		// Adds a translation file's keys, over those added before. False, adding nothing, if a_bytes don't begin with the BOM.
		bool Add(std::string_view a_bytes);
		// The text of a $KEY; the key itself if no file has it. Any other text is its own text.
		std::string operator()(std::string_view a_text) const;
		std::size_t Size() const { return _texts.size(); }

	private:
		std::unordered_map<std::string, std::string> _texts;
	};

	// A text the player reads: a $KEY with the values of its {}, or text that is its own text. Empty: none.
	struct Words
	{
		std::string key;
		std::vector<std::string> args;

		bool Empty() const { return key.empty(); }
	};

	// a_text with each {} replaced by the next of a_args and each {N} by the Nth, from 0, so that a language can put them in its own order.
	// Any other brace stays as it is.
	std::string Fill(std::string_view a_text, const std::vector<std::string>& a_args);
}
