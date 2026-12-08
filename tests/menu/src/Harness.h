// SPDX-License-Identifier: GPL-3.0-or-later
// CnP's pages drawn off the game as SKSE Menu Framework draws them: in its window, a page at a time, chosen in a list of the
// mods' pages. Dear ImGui Test Engine drives them, as a player would, and captures the window to images.
#pragma once

#include "imgui.h"
#include "imgui_test_engine/imgui_te_context.h"
#include "imgui_test_engine/imgui_te_engine.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>

namespace cnp::ui
{
	class Menu;
}

namespace cnp::menu_tests
{
	class Harness
	{
	public:
		// The framework's window, as the tests find it.
		static constexpr const char* kWindow = "SKSE Menu Framework";
		static constexpr const char* kPage = "Page";  // the child of kWindow that the page is drawn in

		// For one menu: it posts its tasks with Post.
		Harness();
		~Harness();
		Harness(const Harness&) = delete;
		Harness& operator=(const Harness&) = delete;

		// What the menu posts to the main thread: run between frames, as the game runs its tasks.
		void Post(std::function<void()> a_task);
		// Adds CnP's pages to the framework.
		void Install(ui::Menu& a_menu);

		// Runs a_test until it ends: true if it passed, else a_log has why.
		bool Run(const char* a_name, std::function<void(ImGuiTestContext*)> a_test, std::string& a_log);
		// ImGui's failed assertions outside a test.
		std::vector<std::string> Assertions() const;

		// Where the captures are written, by test name: the menu-tests folder of the build, the tests' working directory.
		static std::filesystem::path Captures();

	private:
		void Frame();
		void DrawFramework();
		static bool Capture(ImGuiID a_viewport, int a_x, int a_y, int a_width, int a_height, unsigned int* a_pixels, void* a_harness);

		Microsoft::WRL::ComPtr<ID3D11Device> _device;
		Microsoft::WRL::ComPtr<ID3D11DeviceContext> _context;
		Microsoft::WRL::ComPtr<ID3D11Texture2D> _target;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> _view;
		Microsoft::WRL::ComPtr<ID3D11Texture2D> _staging;
		ImGuiTestEngine* _engine = nullptr;
		std::string _page;  // the page shown, by its path

		std::mutex _lock;
		std::deque<std::function<void()>> _tasks;
	};
}
