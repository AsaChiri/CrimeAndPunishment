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
