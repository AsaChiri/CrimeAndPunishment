// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bridge/BuiltinHandlers.h"
#include "bridge/Game.h"
#include "core/Api.h"
#include "core/Core.h"

namespace cnp::bridge
{
	class Runtime final : public RE::BSTEventSink<RE::TESFormDeleteEvent>
	{
	public:
		static Runtime& Get();

		Core& GetCore() { return _core; }
		Game& GetGame() { return _game; }
		CnP::API::IAPI1& GetApi() { return _api; }

		void OnPostPostLoad();
		void OnDataLoaded();
		void OnNewGame();
		void OnPostLoadGame();
		void Revert();
		void Save(const SKSE::SerializationInterface& a_save);
		void Load(const SKSE::SerializationInterface& a_load);

		void Tick(float a_seconds);

		std::uint32_t BeginReport(std::string_view a_crime, FormID a_victim, FormID a_jurisdiction);
		void SetField(std::uint32_t a_report, std::string_view a_field, Value a_value);
		void SendReport(std::uint32_t a_report);

		// The game deletes a form. One created in play gives its ID to forms the game creates later.
		RE::BSEventNotifyControl ProcessEvent(const RE::TESFormDeleteEvent* a_event, RE::BSTEventSource<RE::TESFormDeleteEvent>* a_source) override;

	private:
		Runtime();

		void ShowErrors() const;

		Game _game;
		Core _core{ _game };
		BuiltinHandlers _builtin{ _core };
		Api _api;
		bool _loaded = false;
		float _sinceUpdate = 0.0f;
		std::mutex _reportsLock;
		std::map<std::uint32_t, Report> _reports;
	};
}
