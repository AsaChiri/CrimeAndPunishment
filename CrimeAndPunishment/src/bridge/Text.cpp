// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Text.h"

#include "ui/Text.h"

namespace cnp::bridge
{
	namespace
	{
		constexpr std::string_view kEnglish = "ENGLISH";

		// Read once, before the menu is added; read on any thread after.
		std::atomic<std::shared_ptr<const ui::Text>> texts{ std::make_shared<const ui::Text>() };
		std::atomic<std::shared_ptr<const ui::Text>> englishTexts{ std::make_shared<const ui::Text>() };

		// The game's language, as its translation files are named.
		std::string Language()
		{
			auto* ini = RE::INISettingCollection::GetSingleton();
			const auto* setting = ini ? ini->GetSetting("sLanguage:General") : nullptr;
			std::string language = setting && setting->GetType() == RE::Setting::Type::kString && setting->data.s ? setting->data.s : std::string(kEnglish);
			std::ranges::transform(language, language.begin(), [](unsigned char a_char) { return static_cast<char>(std::toupper(a_char)); });
			return language;
		}

		// A file of the game's data, loose or in an archive.
		std::optional<std::string> ReadData(const std::string& a_path)
		{
			RE::BSResourceNiBinaryStream stream(a_path);
			if (!stream.good()) {
				return std::nullopt;
			}
			std::string bytes;
			std::array<char, 4096> buffer{};
			std::uint64_t read = 0;
			do {
				stream.stream->DoRead(buffer.data(), buffer.size(), read);
				bytes.append(buffer.data(), static_cast<std::size_t>(read));
			} while (read == buffer.size());
			return bytes;
		}

		// The names of the translation files CnP reads: its own, each folder of definitions', and each law file's.
		std::vector<std::string> Names(const std::filesystem::path& a_folder)
		{
			std::vector<std::string> names{ "CrimeAndPunishment" };
			std::error_code error;
			for (const auto& entry : std::filesystem::directory_iterator(a_folder / "Definitions", error)) {
				if (entry.is_directory()) {
					names.push_back(entry.path().filename().string());
				}
			}
			for (const auto& entry : std::filesystem::directory_iterator(a_folder / "Laws", error)) {
				if (entry.is_regular_file() && entry.path().extension() == ".json") {
					names.push_back(entry.path().stem().string());
				}
			}
			return names;
		}
	}

	void LoadTexts(const std::filesystem::path& a_folder)
	{
		const auto language = Language();
		const auto names = Names(a_folder);
		const auto add = [&](ui::Text& a_texts, std::string_view a_language) {
			for (const auto& name : names) {
				const auto path = std::format("Interface\\Translations\\{}_{}.txt", name, a_language);
				if (const auto bytes = ReadData(path)) {
					if (a_texts.Add(*bytes)) {
						logger::info("read the translation file {}", path);
					} else {
						logger::warn("{} isn't a translation file: it begins without the BOM of UTF-16 LE", path);
					}
				}
			}
		};
		auto english = std::make_shared<ui::Text>();
		add(*english, kEnglish);
		auto loaded = std::make_shared<ui::Text>(*english);
		if (language != kEnglish) {
			add(*loaded, language);
		}
		logger::info("texts in {}: {}", language, loaded->Size());
		englishTexts.store(std::move(english));
		texts.store(std::move(loaded));
	}

	std::string Tr(std::string_view a_key, const std::vector<std::string>& a_args)
	{
		const auto text = (*texts.load())(a_key);
		return a_args.empty() ? text : ui::Fill(text, a_args);
	}

	std::string TrInEnglish(std::string_view a_key, const std::vector<std::string>& a_args)
	{
		const auto text = (*englishTexts.load())(a_key);
		return a_args.empty() ? text : ui::Fill(text, a_args);
	}
}
