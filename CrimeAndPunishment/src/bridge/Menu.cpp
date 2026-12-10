// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Menu.h"

#include "bridge/Game.h"

#include "pages/Pages.h"
#include "ui/Menu.h"

namespace cnp::bridge
{
	namespace
	{
		std::string Translate(std::string_view a_key)
		{
			std::string text;
			return SKSE::Translation::Translate(std::string(a_key), text) ? text : std::string(a_key);
		}

	}

	ui::Forms MenuForms()
	{
		static const Game game;
		return { .decode = [](std::string_view a_text) { return game.DecodeForm(a_text); },
			.name =
				[](CnP::API::FormID a_id) {
					auto* form = a_id ? RE::TESForm::LookupByID(a_id) : nullptr;
					auto* reference = form ? form->AsReference() : nullptr;
					return std::string(reference ? reference->GetDisplayFullName() : form ? form->GetName()
																						  : "");
				},
			.selected =
				[] {
					const auto reference = RE::Console::GetSelectedRef();
					return reference ? game.EncodeForm(reference->GetFormID()) : std::string();
				},
			.encode = [](CnP::API::FormID a_id) { return game.EncodeForm(a_id); },
			.crimeFactions =
				[] {
					using Flag = RE::FACTION_DATA::Flag;
					constexpr std::uint32_t ignoresEvery = Flag::kIgnoresCrimes_Murder | Flag::kIgnoresCrimes_Assult | Flag::kIgnoresCrimes_Stealing |
														   Flag::kIngoresCrimes_Trespass | Flag::kIgnoresCrimes_Pickpocket | Flag::kIgnoresCrimes_Werewolf;
					std::vector<CnP::API::FormID> factions;
					if (auto* handler = RE::TESDataHandler::GetSingleton()) {
						for (const auto* faction : handler->GetFormArray<RE::TESFaction>()) {
							const auto flags = static_cast<std::uint32_t>(faction->data.flags);
							if ((flags & Flag::kTrackCrime) != 0 && (flags & ignoresEvery) != ignoresEvery) {
								factions.push_back(faction->GetFormID());
							}
						}
					}
					return factions;
				} };
	}

	void InstallMenu(CnP::API::IAPI1& a_api)
	{
		// For the session: never destroyed, as the framework may draw the pages until the game exits.
		static auto* menu = new ui::Menu(
			a_api, [](std::function<void()> a_task) { SKSE::GetTaskInterface()->AddTask(std::move(a_task)); }, Translate, MenuForms());

		if (!pages::Install(*menu)) {
			logger::info("SKSE Menu Framework isn't installed: CnP's menu isn't shown");
			return;
		}
		menu->Listen();
		logger::info("menu added to SKSE Menu Framework");
	}
}
