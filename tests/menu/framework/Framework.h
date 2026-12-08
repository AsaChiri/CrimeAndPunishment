// SPDX-License-Identifier: GPL-3.0-or-later
// The stand-in for SKSE Menu Framework: what mods added to it, for the harness to draw.
#pragma once

#include "cnp_imconfig.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cnp::menu_tests
{
	struct Page
	{
		std::string path;  // section/item, as AddSectionItem gives it
		void(__stdcall* render)() = nullptr;
	};

	struct Framework
	{
		std::vector<Page> pages;
		std::map<std::int64_t, void(__stdcall*)(int)> events;  // by ID: kOpenMenu 1, kCloseMenu 2
		std::vector<std::string> assertions;                   // ImGui's failed assertions while no test ran
	};

	IMGUI_API Framework& TheFramework();
}
