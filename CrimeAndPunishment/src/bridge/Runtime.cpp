// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Runtime.h"

#include "bridge/Text.h"

#include <CLIBUtil/simpleINI.hpp>
#include <MergeMapperPluginAPI.h>

namespace cnp::bridge
{
	namespace
	{
		const std::filesystem::path kFolder = "Data/SKSE/Plugins/CrimeAndPunishment";
		const std::filesystem::path kSettings = "Data/SKSE/Plugins/CrimeAndPunishment.ini";

		constexpr std::uint32_t kStateRecordType = 'CNPR';
		constexpr float kUpdateSeconds = 0.25f;

		template <class T>
		bool Write(const SKSE::SerializationInterface& a_save, const T* a_data, std::size_t a_count)
		{
			const auto size = static_cast<std::uint32_t>(a_count);
			return a_save.WriteRecordData(size) && (size == 0 || a_save.WriteRecordData(a_data, size * static_cast<std::uint32_t>(sizeof(T))));
		}

		template <class T>
		bool Read(const SKSE::SerializationInterface& a_load, std::vector<T>& a_data)
		{
			std::uint32_t size = 0;
			if (a_load.ReadRecordData(size) != sizeof(size)) {
				return false;
			}
			a_data.resize(size);
			const auto bytes = size * static_cast<std::uint32_t>(sizeof(T));
			return size == 0 || a_load.ReadRecordData(a_data.data(), bytes) == bytes;
		}
	}

	Runtime& Runtime::Get()
	{
		static Runtime runtime;
		return runtime;
	}

	Runtime::Runtime() :
		_api(_core, kFolder / "Laws")
	{
		_game.SetBuiltinHandlers(_builtin);
		// CnP's own settings, read when the game starts; without the file, the defaults.
		CSimpleIniA settings;
		settings.SetUnicode();
		settings.LoadFile(kSettings.c_str());
		bool shadow = false;
		_core.SetShadow(clib_util::ini::get_value(settings, shadow, "Diagnostics", "bShadowMode"));
	}

	// Sets g_mergeMapperInterface, which the condition parser and Game::ResolveForm ask.
	void Runtime::OnPostPostLoad()
	{
		if (MergeMapperPluginAPI::GetMergeMapperInterface001()) {
			logger::info("MergeMapper {} found", g_mergeMapperInterface->GetBuildNumber());
		}
	}

	void Runtime::OnDataLoaded()
	{
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESFormDeleteEvent>(this);
		Problems problems;
		LoadTexts(kFolder);
		_core.GetDefinitions().LoadDirectory(kFolder / "Definitions", problems);
		_game.FindStoryEventKeywords();
		logger::info("definitions read: {} crimes, {} encounters, {} punishments, {} presenters", _core.GetDefinitions().Crimes().size(),
			_core.GetDefinitions().Encounters().size(), _core.GetDefinitions().Punishments().size(), _core.GetDefinitions().Presenters().size());
	}

	void Runtime::OnNewGame()
	{
		{
			const std::lock_guard lock(_reportsLock);
			_reports.clear();
		}
		_core.NewGame();
		_loaded = true;
		_builtin.Resume();
		ShowErrors();
	}

	void Runtime::OnPostLoadGame()
	{
		const bool savedWithoutCnP = !_loaded;
		if (savedWithoutCnP) {
			Problems problems;
			_core.Load(Json::object(), problems);
			_loaded = true;
		}
		_builtin.Resume();
		ShowErrors();
	}

	void Runtime::Revert()
	{
		_loaded = false;
		const std::lock_guard lock(_reportsLock);
		_reports.clear();
	}

	void Runtime::Save(const SKSE::SerializationInterface& a_save)
	{
		const Json saved = _core.Save();
		if (!saved.is_object()) {
			return;
		}
		for (const auto& [name, record] : saved.items()) {
			const auto version = record.is_object() ? record.value("version", 1u) : 1u;
			const auto cbor = Json::to_cbor(record);
			if (!a_save.OpenRecord(kStateRecordType, version) || !Write(a_save, name.data(), name.size()) || !Write(a_save, cbor.data(), cbor.size())) {
				logger::error("could not write the record {} to the co-save", name);
			}
		}
	}

	void Runtime::Load(const SKSE::SerializationInterface& a_load)
	{
		Json saved = Json::object();
		std::uint32_t type = 0, version = 0, length = 0;
		while (a_load.GetNextRecordInfo(type, version, length)) {
			if (type != kStateRecordType) {
				continue;
			}
			std::vector<char> name;
			std::vector<std::uint8_t> cbor;
			if (!Read(a_load, name) || !Read(a_load, cbor)) {
				logger::error("a record of the co-save is cut short");
				continue;
			}
			saved[std::string(name.begin(), name.end())] = Json::from_cbor(cbor, true, false);
		}
		Problems problems;
		_core.Load(saved, problems);
		_loaded = true;
	}

	RE::BSEventNotifyControl Runtime::ProcessEvent(const RE::TESFormDeleteEvent* a_event, RE::BSTEventSource<RE::TESFormDeleteEvent>*)
	{
		if (a_event && (a_event->formID >> 24) == 0xFF) {
			_core.FormDeleted(a_event->formID);
		}
		return RE::BSEventNotifyControl::kContinue;
	}

	void Runtime::Tick(float a_seconds)
	{
		_sinceUpdate += a_seconds;
		if (_sinceUpdate >= kUpdateSeconds) {
			_sinceUpdate = 0.0f;
			_core.Update();
		}
	}

	std::uint32_t Runtime::BeginReport(std::string_view a_crime, FormID a_victim, FormID a_jurisdiction)
	{
		Report report{ .crime = std::string(a_crime), .victim = a_victim, .jurisdiction = a_jurisdiction };
		report.jurisdiction = _core.MadeTo(report);
		const auto id = _core.ReserveReport(a_crime, report.jurisdiction);
		if (id) {
			const std::lock_guard lock(_reportsLock);
			_reports[id] = std::move(report);
		}
		return id;
	}

	void Runtime::SetField(std::uint32_t a_report, std::string_view a_field, Value a_value)
	{
		const std::lock_guard lock(_reportsLock);
		if (const auto it = _reports.find(a_report); it != _reports.end()) {
			it->second.fields.Set(a_field, std::move(a_value));
		}
	}

	void Runtime::SendReport(std::uint32_t a_report)
	{
		std::optional<Report> report;
		{
			const std::lock_guard lock(_reportsLock);
			if (const auto it = _reports.find(a_report); it != _reports.end()) {
				report = std::move(it->second);
				_reports.erase(it);
			}
		}
		if (report) {
			_core.QueueReport(a_report, std::move(*report));
		}
	}

	void Runtime::ShowErrors() const
	{
		if (!_core.Stopped()) {
			return;
		}
		const auto errors = _core.Say(_core.Errors());
		logger::error("CnP stopped for this session:\n{}", _core.Logged(_core.Errors()));
		constexpr std::size_t kShown = 900;
		std::string text = Tr("$CnP_StoppedForSession") + "\n\n" + errors.substr(0, kShown);
		if (errors.size() > kShown) {
			text += "\n...\n" + Tr("$CnP_RestInLog");
		}
		RE::DebugMessageBox(text.c_str());
	}
}
