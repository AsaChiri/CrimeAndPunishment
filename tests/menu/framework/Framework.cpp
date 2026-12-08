// SPDX-License-Identifier: GPL-3.0-or-later
// SKSE Menu Framework's own functions that CnP's pages use, exported by name as the framework's DLL exports them.
#include "Framework.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_test_engine/imgui_te_engine.h"
#include "imgui_test_engine/imgui_te_internal.h"

#include <format>

namespace cnp::menu_tests
{
	Framework& TheFramework()
	{
		static Framework framework;
		return framework;
	}
}

using cnp::menu_tests::TheFramework;

void CnpImGuiAssert(const char* a_expression, const char* a_file, int a_line)
{
	auto* context = ImGui::GetCurrentContext();
	auto* engine = context ? static_cast<ImGuiTestEngine*>(context->TestEngine) : nullptr;
	if (engine && engine->TestContext) {
		ImGuiTestEngine_Error(a_file, "", a_line, ImGuiTestCheckFlags_None, "ImGui's assertion failed: %s", a_expression);
	} else {
		TheFramework().assertions.push_back(std::format("{}:{}: {}", a_file, a_line, a_expression));
	}
}

extern "C"
{
	__declspec(dllexport) void AddSectionItem(const char* a_path, void(__stdcall* a_render)())
	{
		TheFramework().pages.push_back({ .path = a_path, .render = a_render });
	}

	__declspec(dllexport) std::int64_t RegisterEventPriority(void(__stdcall* a_callback)(int), float)
	{
		auto& events = TheFramework().events;
		const auto id = events.empty() ? 1 : events.rbegin()->first + 1;
		events[id] = a_callback;
		return id;
	}

	__declspec(dllexport) void UnregisterEvent(std::int64_t a_id) { TheFramework().events.erase(a_id); }
}
