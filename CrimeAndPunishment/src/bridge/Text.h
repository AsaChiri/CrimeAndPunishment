// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace cnp::bridge
{
	// At kDataLoaded: reads the translation files of CnP, of each folder of definitions and of each law file in a_folder, those of English
	// and then those of the game's language.
	void LoadTexts(const std::filesystem::path& a_folder);
	// Player-visible text: a $KEY in the game's language, its {} filled by a_args. Any thread.
	std::string Tr(std::string_view a_key, const std::vector<std::string>& a_args = {});
	// The same in English, for the log.
	std::string TrInEnglish(std::string_view a_key, const std::vector<std::string>& a_args = {});
}
