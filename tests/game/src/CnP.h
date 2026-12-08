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

	// On the test thread: imports a law file and checks that it is in force.
	void ImportLaw(const std::string& a_file);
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

	// New games of a large load order keep the scripts busy for minutes.
	inline constexpr auto kScriptsCatchUp = std::chrono::minutes(3);

	// The test plugin, built from tests/game/plugin and tests/game/papyrus, and its forms by local ID.
	inline constexpr auto kTestPlugin = "CnPGameTests.esp";

	template <class T>
	T* TestForm(RE::FormID a_localId)
	{
		auto* form = RE::TESDataHandler::GetSingleton()->LookupForm<T>(a_localId, kTestPlugin);
		if (!form) {
			throw SkyrimTestFramework::Failure(std::format("{} has no form {:X}", kTestPlugin, a_localId));
		}
		return form;
	}

	// On the main thread: a global of the test plugin.
	inline double Global(RE::FormID a_localId) { return TestForm<RE::TESGlobal>(a_localId)->value; }

	// On the test thread: what a global Papyrus function returns, once the virtual machine has run it.
	template <class... Args>
	RE::BSScript::Variable CallGlobal(const char* a_class, const char* a_function, Args... a_args)
	{
		class Result final : public RE::BSScript::IStackCallbackFunctor
		{
		public:
			void operator()(RE::BSScript::Variable a_result) override { value.set_value(std::move(a_result)); }
			bool CanSave() const override { return false; }
			void SetObject(const RE::BSTSmartPointer<RE::BSScript::Object>&) override {}

			std::promise<RE::BSScript::Variable> value;
		};
		auto callback = RE::make_smart<Result>();
		auto result = callback->value.get_future();
		SkyrimTestFramework::OnMain([=] {
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> functor{ callback };
			if (!vm || !vm->DispatchStaticCall(a_class, a_function, RE::MakeFunctionArguments(Args(a_args)...), functor)) {
				throw SkyrimTestFramework::Failure(std::format("can't call {}.{}", a_class, a_function));
			}
			return true;
		});
		if (result.wait_for(kScriptsCatchUp) != std::future_status::ready) {
			throw SkyrimTestFramework::Failure(std::format("{}.{} returned nothing", a_class, a_function));
		}
		return result.get();
	}
}
