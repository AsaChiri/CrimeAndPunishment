// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bridge/Game.h"
#include "core/Api.h"
#include "core/Core.h"

namespace cnp::bridge
{
	class Runtime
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

	private:
		Runtime();

		void ShowErrors() const;

		Game _game;
		Core _core{ _game };
		Api _api;
		bool _loaded = false;
		float _sinceUpdate = 0.0f;
		std::mutex _reportsLock;
		std::map<std::uint32_t, Report> _reports;
	};
}
