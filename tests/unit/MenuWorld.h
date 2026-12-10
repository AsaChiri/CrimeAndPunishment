// SPDX-License-Identifier: GPL-3.0-or-later
// CnP's menu over the API, with the Vanilla law or none: for the unit tests and the menu tests.
#pragma once

#include "FakeGame.h"

#include "core/Api.h"
#include "ui/Menu.h"
#include "ui/Text.h"

#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>

namespace cnp::test
{
	// A folder of law files of its own, removed at the end.
	struct LawFolder
	{
		LawFolder()
		{
			static int count = 0;
			path = std::filesystem::temp_directory_path() / std::format("cnp-menu-tests-{}-{}", std::chrono::steady_clock::now().time_since_epoch().count(), ++count);
			std::filesystem::create_directories(path);
			std::filesystem::copy_file(Data(std::string(kVanillaLawFolder) + "/Laws/Vanilla.json"), path / "Vanilla.json");
		}
		~LawFolder()
		{
			std::error_code error;
			std::filesystem::remove_all(path, error);
		}
		LawFolder(const LawFolder&) = delete;
		LawFolder& operator=(const LawFolder&) = delete;

		void Write(std::string_view a_name, std::string_view a_text) const { std::ofstream(path / a_name, std::ios::binary) << a_text; }

		std::filesystem::path path;
	};

	// CnP's texts from its English translation file, as the menu shows them in a game in English.
	inline ui::Translate EnglishTexts()
	{
		auto texts = std::make_shared<ui::Text>();
		std::ifstream file(Data("CrimeAndPunishment/Interface/Translations/CrimeAndPunishment_ENGLISH.txt"), std::ios::binary);
		texts->Add(std::string(std::istreambuf_iterator<char>(file), {}));
		return [texts](std::string_view a_key) { return (*texts)(a_key); };
	}

	inline std::string EnglishOf(const ui::Words& a_words)
	{
		return English({ a_words.key, a_words.args });
	}

	// CnP's menu over the C++ API, as the DLL builds it. Its tasks run at once, as on the main thread, unless a_post runs them.
	struct MenuWorld
	{
		static void RunAtOnce(const std::function<void()>& a_task) { a_task(); }

		explicit MenuWorld(LawFile a_law = LawFile::kVanilla, ui::Translate a_translate = {}, ui::Menu::Post a_post = RunAtOnce) :
			world(a_law),
			api(world.core, laws.path),
			menu(api, std::move(a_post), std::move(a_translate), Forms())
		{
			menu.Refresh();
		}

		// The fake game's forms; a form is named by its names, the console's selected reference is `selected`, and the game's crime factions
		// are `crimeFactions`.
		ui::Forms Forms()
		{
			return { .decode = [this](std::string_view a_text) { return world.game.DecodeForm(a_text); },
				.name = [this](FormID a_id) { return names.contains(a_id) ? names.at(a_id) : std::string(); },
				.selected = [this] { return selected; },
				.encode = [this](FormID a_id) { return world.game.EncodeForm(a_id); },
				.crimeFactions = [this] { return crimeFactions; } };
		}

		ui::LawView View() const { return menu.View(); }
		ui::Node Describe(std::string_view a_path) const { return View().Describe(a_path); }

		std::map<FormID, std::string> names;
		std::string selected;
		std::vector<FormID> crimeFactions{ kWhiterun, kRift, kThalmor };
		World world;
		LawFolder laws;
		Api api;
		ui::Menu menu;
	};

	inline std::vector<std::string> Ids(const std::vector<ui::Choice>& a_choices)
	{
		std::vector<std::string> ids;
		ids.reserve(a_choices.size());
		for (const auto& choice : a_choices) {
			ids.push_back(choice.id);
		}
		return ids;
	}
}
