// SPDX-License-Identifier: GPL-3.0-or-later
// Dear ImGui's configuration in the menu tests: ImGui, cimgui and Dear ImGui Test Engine are built into the stand-in for SKSE Menu
// Framework's DLL, and the tests use them from it.
#pragma once

#ifdef CNP_MENU_FRAMEWORK
#	define IMGUI_API __declspec(dllexport)
#else
#	define IMGUI_API __declspec(dllimport)
#endif

#define IMGUI_ENABLE_TEST_ENGINE
#define IMGUI_TEST_ENGINE_ENABLE_CAPTURE 1
#define IMGUI_TEST_ENGINE_ENABLE_STD_FUNCTION 1
#define IMGUI_TEST_ENGINE_ENABLE_COROUTINE_STDTHREAD_IMPL 1
#define IMGUI_TEST_ENGINE_ENABLE_IMPLOT 0
#define IM_DEBUG_BREAK() __debugbreak()

// A failed assertion of ImGui fails the running test, or else the harness's check after the frame.
IMGUI_API void CnpImGuiAssert(const char* a_expression, const char* a_file, int a_line);
#define IM_ASSERT(_EXPR)                                \
	do {                                                \
		if (!(_EXPR)) {                                 \
			CnpImGuiAssert(#_EXPR, __FILE__, __LINE__); \
		}                                               \
	} while (0)
