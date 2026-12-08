// SPDX-License-Identifier: GPL-3.0-or-later
#include "Hud.h"

namespace cnp_game_tests
{
	namespace
	{
		std::mutex lock;
		std::vector<std::string> lines;

		struct ProcessMessage
		{
			static constexpr std::size_t kSlot = 0x4;

			static RE::UI_MESSAGE_RESULTS Thunk(RE::HUDMenu* a_menu, RE::UIMessage& a_message)
			{
				const auto* data = a_message.type == RE::UI_MESSAGE_TYPE::kUpdate ? skyrim_cast<RE::HUDData*>(a_message.data) : nullptr;
				if (data && data->type == RE::HUD_MESSAGE_TYPE::kNotification) {
					const std::lock_guard guard(lock);
					lines.emplace_back(data->text.c_str());
				}
				return func(a_menu, a_message);
			}
			static inline REL::Relocation<decltype(Thunk)> func;
		};
	}

	void ObserveHud()
	{
		REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_HUDMenu[0] };
		ProcessMessage::func = vtable.write_vfunc(ProcessMessage::kSlot, ProcessMessage::Thunk);
	}

	std::size_t HudMark()
	{
		const std::lock_guard guard(lock);
		return lines.size();
	}

	std::vector<std::string> HudLinesSince(std::size_t a_mark)
	{
		const std::lock_guard guard(lock);
		return a_mark < lines.size() ? std::vector<std::string>(lines.begin() + static_cast<std::ptrdiff_t>(a_mark), lines.end()) : std::vector<std::string>{};
	}
}
