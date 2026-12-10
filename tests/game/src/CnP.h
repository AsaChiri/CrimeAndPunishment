// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

// CnP's API and what it sends, which the tests count from the run's start on.
namespace cnp_game_tests
{
	CnP::API::IAPI1& Api();

	class ErrorText : public CnP::API::IErrorSink
	{
	public:
		void Error(const char* a_text) noexcept override { text += std::string(a_text ? a_text : "") + "\n"; }

		std::string text;
	};

	struct Recorded
	{
		CnP::API::EventType type;
		RE::FormID sender;
		std::string text;
		double number;
	};

	std::size_t EventMark();
	std::vector<Recorded> EventsSince(std::size_t a_mark, CnP::API::EventType a_type, std::string_view a_text = {});
	std::size_t ModEventCount(std::string_view a_name);

	// On the main thread: the open incidents a jurisdiction charges, or those of a crime, tag or statute.
	std::vector<std::uint32_t> Charges(RE::FormID a_jurisdiction, const char* a_name = "");

	// On the test thread: imports a law file, or merges it into the law, and checks that it is in force.
	void ImportLaw(const std::string& a_file, bool a_merge = false);
	// On the test thread: a part of the law as JSON, "" if there is nothing.
	std::string GetLaw(const char* a_path);
	// On the test thread: sets a part of the law, which must pass its checks.
	void SetLaw(const char* a_path, const char* a_json);
	// On the test thread: reports a crime through the C++ API, and waits until it is recorded; its incident.
	std::uint32_t Report(const char* a_crime, RE::FormID a_jurisdiction, RE::FormID a_victim = 0);
	// On the test thread: pardons every incident a jurisdiction knows of, and clears its punishments due.
	void Pardon(RE::FormID a_jurisdiction);

	// On the main thread: a crime faction.
	inline RE::TESFaction* Faction(RE::FormID a_faction) { return RE::TESForm::LookupByID<RE::TESFaction>(a_faction); }

	inline constexpr auto kCnPLog = "CrimeAndPunishment.log";
	// How often CnP's log holds a text, whatever its case: names in the log are the virtual machine's, whose case can differ.
	std::size_t CountInLog(std::string_view a_text);
	// Checks that CnP's log has each of these hooks seeing a call.
	void CheckHooksSee(std::initializer_list<const char*> a_hooks);
	// On the test thread: runs a line in the console as ConsoleUtil Extended does.
	inline void RunInConsole(const std::string& a_line)
	{
		SkyrimTestFramework::OnMain([a_line] {
			SkyrimTestFramework::CallPapyrusGlobal("ConsoleUtil", "ExecuteCommand", RE::BSFixedString(a_line));
			return true;
		});
	}

	// The test plugin, built from tests/game/plugin and tests/game/papyrus, and its forms by local ID.
	inline constexpr auto kTestPlugin = "CnPGameTests.esp";

	template <class T>
	T* TestForm(RE::FormID a_localId)
	{
		return SkyrimTestFramework::PluginForm<T>(a_localId, kTestPlugin);
	}

	// On the main thread: a global of the test plugin.
	inline double Global(RE::FormID a_localId) { return TestForm<RE::TESGlobal>(a_localId)->value; }

	// The test plugin's script whose global functions call the engine's crime functions (tests/game/papyrus/CnPGT_ScriptCalls.psc).
	inline constexpr auto kScriptCalls = "CnPGT_ScriptCalls";

	// On the test thread: a script calls a_function of the test script, which calls the engine's native function a_native; CnP's log has a new
	// line that names both, for a call it ignores or that pardons.
	template <class... Args>
	void ScriptCalls(const char* a_function, const char* a_native, Args... a_args)
	{
		INFO(std::format("{}.{}", kScriptCalls, a_function));
		const auto line = std::format("from the script function {}, called by {}.{}", a_native, kScriptCalls, a_function);
		const auto before = CountInLog(line);
		SkyrimTestFramework::OnMain([=] {
			SkyrimTestFramework::CallPapyrusGlobal(kScriptCalls, a_function, a_args...);
			return true;
		});
		const bool logged = SkyrimTestFramework::WaitFor([&] { return CountInLog(line) > before; }, SkyrimTestFramework::kScriptsCatchUp);
		UNSCOPED_INFO(std::format("CnP's log should list a line ending \"{}\"", line));
		CHECK(logged);
	}
}
