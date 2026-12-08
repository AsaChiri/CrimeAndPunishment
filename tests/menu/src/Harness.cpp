// SPDX-License-Identifier: GPL-3.0-or-later
#include "Harness.h"

#include "Framework.h"
#include "pages/Pages.h"

#include "backends/imgui_impl_dx11.h"
#include "imgui_test_engine/imgui_te_coroutine.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <ranges>
#include <stdexcept>

namespace cnp::menu_tests
{
	namespace
	{
		// The framework's window, about as wide as in the game at 1920 by 1080, and taller, to show more of a page.
		constexpr UINT kWidth = 1280;
		constexpr UINT kHeight = 1000;
		constexpr float kListWidth = 260.0f;

		void Check(HRESULT a_result, const char* a_what)
		{
			if (FAILED(a_result)) {
				throw std::runtime_error(std::format("{} failed: {:#x}", a_what, static_cast<unsigned long>(a_result)));
			}
		}
	}

	Harness::Harness()
	{
		auto& framework = TheFramework();
		framework = Framework();

		// WARP: Direct3D 11 in software, so that no window or GPU is needed.
		Check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &_device, nullptr, &_context), "D3D11CreateDevice");
		D3D11_TEXTURE2D_DESC desc{ .Width = kWidth,
			.Height = kHeight,
			.MipLevels = 1,
			.ArraySize = 1,
			.Format = DXGI_FORMAT_R8G8B8A8_UNORM,
			.SampleDesc = { 1, 0 },
			.Usage = D3D11_USAGE_DEFAULT,
			.BindFlags = D3D11_BIND_RENDER_TARGET };
		Check(_device->CreateTexture2D(&desc, nullptr, &_target), "CreateTexture2D");
		Check(_device->CreateRenderTargetView(_target.Get(), nullptr, &_view), "CreateRenderTargetView");
		desc.Usage = D3D11_USAGE_STAGING;
		desc.BindFlags = 0;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		Check(_device->CreateTexture2D(&desc, nullptr, &_staging), "CreateTexture2D");

		ImGui::CreateContext();
		auto& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.DisplaySize = ImVec2(static_cast<float>(kWidth), static_cast<float>(kHeight));
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		// A font about the size of the framework's in the game.
		std::wstring windows(MAX_PATH, L' ');
		windows.resize(GetWindowsDirectoryW(windows.data(), MAX_PATH));
		if (const auto font = std::filesystem::path(windows) / "Fonts" / "segoeui.ttf"; std::filesystem::exists(font)) {
			io.Fonts->AddFontFromFileTTF(font.string().c_str(), 18.0f);
		}
		ImGui::StyleColorsDark();
		ImGui_ImplDX11_Init(_device.Get(), _context.Get());

		_engine = ImGuiTestEngine_CreateContext();
		auto& test = ImGuiTestEngine_GetIO(_engine);
		test.CoroutineFuncs = Coroutine_ImplStdThread_GetInterface();
		test.ConfigRunSpeed = ImGuiTestRunSpeed_Fast;
		test.ConfigNoThrottle = true;
		test.ConfigSavedSettings = false;
		test.ConfigMouseDrawCursor = false;
		test.ConfigVerboseLevel = ImGuiTestVerboseLevel_Warning;
		test.ConfigVerboseLevelOnError = ImGuiTestVerboseLevel_Info;
		test.ScreenCaptureFunc = Capture;
		test.ScreenCaptureUserData = this;
		ImGuiTestEngine_Start(_engine, ImGui::GetCurrentContext());
	}

	Harness::~Harness()
	{
		ImGuiTestEngine_Stop(_engine);
		ImGui_ImplDX11_Shutdown();
		ImGui::DestroyContext();
		ImGuiTestEngine_DestroyContext(_engine);
	}

	void Harness::Post(std::function<void()> a_task)
	{
		const std::scoped_lock lock(_lock);
		_tasks.push_back(std::move(a_task));
	}

	void Harness::Install(ui::Menu& a_menu)
	{
		pages::Install(a_menu);
		const auto& framework = TheFramework();
		_page = framework.pages.empty() ? std::string() : framework.pages.front().path;
		// The framework's menu opens.
		for (const auto& callback : framework.events | std::views::values) {
			callback(1);
		}
		Frame();
	}

	bool Harness::Run(const char* a_name, std::function<void(ImGuiTestContext*)> a_test, std::string& a_log)
	{
		auto* test = ImGuiTestEngine_RegisterTest(_engine, "menu", a_name);
		test->TestFunc = std::move(a_test);
		ImGuiTestEngine_QueueTest(_engine, test);
		while (!ImGuiTestEngine_IsTestQueueEmpty(_engine)) {
			Frame();
		}
		const bool passed = test->Output.Status == ImGuiTestStatus_Success;
		ImGuiTextBuffer log;
		test->Output.Log.ExtractLinesForVerboseLevels(ImGuiTestVerboseLevel_Error, passed ? ImGuiTestVerboseLevel_Warning : ImGuiTestVerboseLevel_Info, &log);
		a_log = log.c_str();
		return passed;
	}

	std::vector<std::string> Harness::Assertions() const { return TheFramework().assertions; }

	std::filesystem::path Harness::Captures() { return std::filesystem::current_path() / "captures"; }

	void Harness::Frame()
	{
		ImGui_ImplDX11_NewFrame();
		ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
		ImGui::NewFrame();
		DrawFramework();
		ImGui::Render();
		constexpr float kBackground[4]{ 0.08f, 0.08f, 0.08f, 1.0f };
		_context->OMSetRenderTargets(1, _view.GetAddressOf(), nullptr);
		_context->ClearRenderTargetView(_view.Get(), kBackground);
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
		ImGuiTestEngine_PostSwap(_engine);

		std::deque<std::function<void()>> tasks;
		{
			const std::scoped_lock lock(_lock);
			tasks.swap(_tasks);
		}
		for (auto& task : tasks) {
			task();
		}
	}

	void Harness::DrawFramework()
	{
		const auto& pages = TheFramework().pages;
		ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
		ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
		ImGui::Begin(kWindow, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

		// The mods' pages, by section.
		ImGui::BeginChild("Mods", ImVec2(kListWidth, 0.0f), ImGuiChildFlags_Border);
		std::string section;
		bool open = false;
		for (const auto& page : pages) {
			const auto slash = page.path.find('/');
			const auto name = page.path.substr(0, slash);
			if (name != section) {
				if (open) {
					ImGui::TreePop();
				}
				section = name;
				open = ImGui::TreeNodeEx(name.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
			}
			if (open && ImGui::Selectable(page.path.substr(slash + 1).c_str(), page.path == _page)) {
				_page = page.path;
			}
		}
		if (open) {
			ImGui::TreePop();
		}
		ImGui::EndChild();

		ImGui::SameLine();
		ImGui::BeginChild(kPage, ImVec2(0.0f, 0.0f), ImGuiChildFlags_Border);
		if (const auto page = std::ranges::find(pages, _page, &Page::path); page != pages.end()) {
			page->render();
		}
		ImGui::EndChild();
		ImGui::End();
	}

	bool Harness::Capture(ImGuiID, int a_x, int a_y, int a_width, int a_height, unsigned int* a_pixels, void* a_harness)
	{
		auto& self = *static_cast<Harness*>(a_harness);
		self._context->CopyResource(self._staging.Get(), self._target.Get());
		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (FAILED(self._context->Map(self._staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
			return false;
		}
		for (int row = 0; row < a_height; ++row) {
			const auto* source = static_cast<const unsigned char*>(mapped.pData) + static_cast<std::size_t>(a_y + row) * mapped.RowPitch + static_cast<std::size_t>(a_x) * 4;
			std::memcpy(a_pixels + static_cast<std::size_t>(row) * a_width, source, static_cast<std::size_t>(a_width) * 4);
		}
		self._context->Unmap(self._staging.Get(), 0);
		std::for_each(a_pixels, a_pixels + static_cast<std::size_t>(a_width) * a_height, [](unsigned int& a_pixel) { a_pixel |= 0xFF000000u; });
		return true;
	}
}
