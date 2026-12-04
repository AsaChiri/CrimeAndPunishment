// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Core.h"

namespace cnp
{
	namespace
	{
		// Each record of the saved state has its own version, raised when its format changes; a record of an older version is read as
		// it was written.
		struct RecordVersion
		{
			const char* name;
			int version;
		};
		constexpr RecordVersion kRecords[] = { { "state", 1 }, { "law", 1 }, { "incidents", 1 }, { "queue", 1 }, { "jurisdictions", 1 },
			{ "record", 1 }, { "running", 1 } };

		int VersionOf(std::string_view a_record)
		{
			for (const auto& record : kRecords) {
				if (a_record == record.name) {
					return record.version;
				}
			}
			return 0;
		}

		Json Versioned(std::string_view a_record, Json a_body)
		{
			Json record{ { "version", VersionOf(a_record) } };
			record.update(a_body);
			return record;
		}

		double NumberOr(const Json& a_object, const char* a_key, double a_default = 0.0)
		{
			const auto it = a_object.find(a_key);
			return it != a_object.end() && it->is_number() ? it->get<double>() : a_default;
		}

		std::string StringOr(const Json& a_object, const char* a_key)
		{
			const auto it = a_object.find(a_key);
			return it != a_object.end() && it->is_string() ? it->get<std::string>() : std::string();
		}
	}

	// ---- Values: numbers, strings, and forms as {"form": "Plugin.esp|0x123"} ----

	namespace
	{
		struct Codec
		{
			const IGame& game;

			Json Form(FormID a_form) const { return Json{ { "form", game.EncodeForm(a_form) } }; }

			FormID Form(const Json& a_value) const
			{
				if (a_value.is_object() && a_value.contains("form") && a_value["form"].is_string()) {
					return game.DecodeForm(a_value["form"].get<std::string>());
				}
				return 0;
			}

			Json Params(const cnp::Params& a_params, const std::function<bool(const std::string&)>& a_isForm) const
			{
				Json result = Json::object();
				for (const auto& [name, value] : a_params.Entries()) {
					if (const auto* text = std::get_if<std::string>(&value)) {
						result[name] = *text;
					} else if (a_isForm(name)) {
						result[name] = Form(static_cast<FormID>(std::get<double>(value)));
					} else {
						result[name] = std::get<double>(value);
					}
				}
				return result;
			}

			cnp::Params Params(const Json& a_json) const
			{
				cnp::Params params;
				if (!a_json.is_object()) {
					return params;
				}
				for (const auto& [name, value] : a_json.items()) {
					if (value.is_string()) {
						params.Set(name, value.get<std::string>());
					} else if (value.is_number()) {
						params.Set(name, value.get<double>());
					} else if (value.is_object()) {
						params.Set(name, static_cast<double>(Form(value)));
					}
				}
				return params;
			}
		};
	}

	Json Core::Save() const
	{
		if (_stopped) {
			return _loaded;
		}
		const Codec codec{ _game };
		auto punishmentForm = [&](const Id& a_punishment) {
			return [this, a_punishment](const std::string& a_name) {
				const auto* definition = _definitions.Punishment(a_punishment);
				const auto* param = definition ? definition->Param(a_name) : nullptr;
				return param && param->type == ValueType::kForm;
			};
		};
		auto savePart = [&](const Part& a_part) {
			Json sources = Json::array();
			for (const auto& source : a_part.sources) {
				sources.push_back({ { "kind", static_cast<int>(source.kind) }, { "incident", source.incident }, { "id", source.id } });
			}
			return Json{ { "punishment", a_part.punishment },
				{ "original", a_part.original ? codec.Params(*a_part.original, punishmentForm(a_part.punishment)) : Json() },
				{ "converted", a_part.converted ? codec.Params(*a_part.converted, punishmentForm(a_part.punishment)) : Json() },
				{ "violent", a_part.violent }, { "sources", std::move(sources) } };
		};

		Json saved = Json::object();
		saved["state"] = Versioned("state", { { "nextId", _nextId.load() }, { "lastUpdate", _lastUpdate } });
		saved["law"] = Versioned("law", { { "law", _lawSource } });

		auto crimeForm = [this](const Id& a_crime) {
			return [crime = _definitions.Crime(a_crime)](const std::string& a_name) {
				return crime && std::ranges::any_of(crime->fields, [&](const auto& a_field) { return a_field.first == a_name && a_field.second == ValueType::kForm; });
			};
		};

		Json incidents = Json::array();
		for (const auto& [id, incident] : _incidents) {
			incidents.push_back({ { "id", id }, { "crime", incident.crime }, { "origin", codec.Form(incident.origin) },
				{ "victim", codec.Form(incident.victim) }, { "day", incident.day }, { "fields", codec.Params(incident.fields, crimeForm(incident.crime)) } });
		}
		saved["incidents"] = Versioned("incidents", { { "items", std::move(incidents) } });

		// Reports not processed yet are saved as they are, and queued again on load.
		std::vector<Queued> queue;
		{
			const std::lock_guard lock(_queueLock);
			queue = _queue;
		}
		// Reports and pardons of one incident not yet applied, in order.
		Json queued = Json::array();
		for (const auto& item : queue) {
			if (!item.report) {
				queued.push_back({ { "pardon", item.id } });
				continue;
			}
			const auto& report = *item.report;
			queued.push_back({ { "id", item.id }, { "crime", Lower(report.crime) }, { "victim", codec.Form(report.victim) },
				{ "jurisdiction", codec.Form(report.jurisdiction) }, { "fields", codec.Params(report.fields, crimeForm(Lower(report.crime))) } });
		}
		saved["queue"] = Versioned("queue", { { "items", std::move(queued) } });

		Json states = Json::array();
		for (const auto& [faction, state] : _states) {
			Json known = Json::array();
			for (const auto& [id, knowledge] : state.known) {
				known.push_back(Json::array({ id, knowledge.since, knowledge.counted }));
			}
			Json due = Json::array();
			for (const auto& item : state.due) {
				due.push_back({ { "id", item.id }, { "day", item.day }, { "part", savePart(item.part) } });
			}
			Json log = Json::object();
			for (const auto& [id, day] : state.log) {
				log[id] = day;
			}
			states.push_back({ { "faction", codec.Form(faction) }, { "known", std::move(known) }, { "forgotten", state.forgotten },
				{ "log", std::move(log) }, { "due", std::move(due) } });
		}
		saved["jurisdictions"] = Versioned("jurisdictions", { { "items", std::move(states) } });

		Json record = Json::array();
		for (const auto& entry : _record) {
			record.push_back({ { "crime", entry.crime }, { "statute", entry.statute }, { "day", entry.day }, { "sentenced", entry.sentenced },
				{ "jurisdiction", codec.Form(entry.jurisdiction) } });
		}
		saved["record"] = Versioned("record", { { "items", std::move(record) } });

		Json running = Json::object();
		if (_encounter) {
			running["encounter"] = { { "definition", _encounter->definition }, { "jurisdiction", codec.Form(_encounter->jurisdiction) },
				{ "began", _encounter->began }, { "set", _encounter->set }, { "rule", _encounter->rule } };
		}
		if (_custody) {
			running["custody"] = { { "jurisdiction", codec.Form(_custody->jurisdiction) }, { "enforcer", codec.Form(_custody->enforcer) },
				{ "presenter", _custody->presenter }, { "began", _custody->began } };
		}
		if (_stage) {
			running["stage"] = { { "jurisdiction", codec.Form(_stage->jurisdiction) }, { "queue", _stage->queue }, { "next", _stage->next },
				{ "current", _stage->current } };
		}
		saved["running"] = Versioned("running", std::move(running));
		return saved;
	}

	void Core::CheckSaved(Problems& a_errors) const
	{
		if (_encounter) {
			if (!_definitions.Encounter(_encounter->definition)) {
				a_errors.push_back({ "save/encounter", "the running encounter '" + _encounter->definition + "' isn't installed" });
			}
			if (!_encounter->jurisdiction) {
				a_errors.push_back({ "save/encounter", "the faction of the running encounter's jurisdiction isn't loaded" });
			}
		}
		if (_custody) {
			if (!_definitions.Presenter(_custody->presenter)) {
				a_errors.push_back({ "save/custody", "the presenter '" + _custody->presenter + "' of the custody isn't installed" });
			}
			if (!_custody->jurisdiction) {
				a_errors.push_back({ "save/custody", "the faction of the custody's jurisdiction isn't loaded" });
			}
		}
		if (_stage && !_stage->jurisdiction) {
			a_errors.push_back({ "save/stage", "the faction of the punishments' jurisdiction isn't loaded" });
		}
		for (const auto& [faction, state] : _states) {
			for (const auto& due : state.due) {
				if (!_definitions.Punishment(due.part.punishment)) {
					a_errors.push_back({ "save/due", "the punishment '" + due.part.punishment + "' still due isn't installed" });
				}
			}
		}
		std::set<Id> missing;
		for (const auto& [id, incident] : _incidents) {
			if (!_definitions.Crime(incident.crime) && missing.insert(incident.crime).second) {
				a_errors.push_back({ "save/incidents", "the crime '" + incident.crime + "' of an open incident isn't installed" });
			}
		}
	}

	bool Core::Load(const Json& a_saved, Problems& a_problems)
	{
		Reset();
		_loaded = a_saved;
		LogDefinitionReports();
		Problems errors = _definitions.Check(_game);

		// A save without CnP's state: a new game.
		if (!a_saved.is_object() || a_saved.empty()) {
			if (errors.empty()) {
				_law = CompileLaw(_lawSource, _definitions, _game, errors);
				Refresh();
				return true;
			}
			a_problems.insert(a_problems.end(), errors.begin(), errors.end());
			Stop(std::move(errors));
			return false;
		}
		// Each record, if this CnP can read its version; a record that isn't there is empty.
		auto record = [&](const char* a_name) -> Json {
			const auto it = a_saved.find(a_name);
			if (it == a_saved.end() || !it->is_object()) {
				return Json::object();
			}
			const double version = NumberOr(*it, "version");
			if (version < 1 || version > VersionOf(a_name)) {
				errors.push_back({ std::string("save/") + a_name,
					"the record has version " + std::to_string(static_cast<int>(version)) + ", which this CnP can't read" });
				return Json::object();
			}
			return *it;
		};
		const Json saved = record("state");
		const Json law = record("law");
		const Json incidents = record("incidents");
		const Json queue = record("queue");
		const Json jurisdictions = record("jurisdictions");
		const Json criminalRecord = record("record");
		const Json running = record("running");

		const Codec codec{ _game };
		_nextId = static_cast<std::uint32_t>(NumberOr(saved, "nextId", 1));
		_lastUpdate = NumberOr(saved, "lastUpdate", Now());

		if (const auto it = law.find("law"); it != law.end() && it->is_object()) {
			_lawSource = *it;
		}
		_law = CompileLaw(_lawSource, _definitions, _game, errors);

		auto loadPart = [&](const Json& a_json) {
			Part part{ .punishment = Lower(StringOr(a_json, "punishment")), .violent = a_json.value("violent", false) };
			if (const auto it = a_json.find("original"); it != a_json.end() && it->is_object()) {
				part.original = codec.Params(*it);
			}
			if (const auto it = a_json.find("converted"); it != a_json.end() && it->is_object()) {
				part.converted = codec.Params(*it);
			}
			for (const auto& source : a_json.value("sources", Json::array())) {
				part.sources.push_back({ .kind = static_cast<Source::Kind>(source.value("kind", 0)), .incident = source.value("incident", 0u),
					.id = source.value("id", std::string()) });
			}
			return part;
		};

		// Forms that no longer exist are read as none: an incident or a jurisdiction's state without its faction is left out.
		for (const auto& item : incidents.value("items", Json::array())) {
			const FormID origin = codec.Form(item.value("origin", Json()));
			if (!origin) {
				continue;
			}
			Incident incident{ .id = item.value("id", 0u), .crime = Lower(StringOr(item, "crime")), .origin = origin,
				.victim = codec.Form(item.value("victim", Json())), .day = NumberOr(item, "day"), .fields = codec.Params(item.value("fields", Json())) };
			_incidents.emplace(incident.id, std::move(incident));
		}
		for (const auto& item : jurisdictions.value("items", Json::array())) {
			const FormID faction = codec.Form(item.value("faction", Json()));
			if (!faction) {
				continue;
			}
			auto& state = _states[faction];
			for (const auto& entry : item.value("known", Json::array())) {
				if (entry.is_array() && entry.size() == 3 && _incidents.contains(entry[0].get<std::uint32_t>())) {
					state.known[entry[0].get<std::uint32_t>()] = { .since = entry[1].get<double>(), .counted = entry[2].get<double>() };
				}
			}
			for (const auto& id : item.value("forgotten", Json::array())) {
				state.forgotten.insert(id.get<std::uint32_t>());
			}
			const Json log = item.value("log", Json::object());  // kept alive while its items are read
			for (const auto& [id, day] : log.items()) {
				state.log[Lower(id)] = day.get<double>();
			}
			for (const auto& due : item.value("due", Json::array())) {
				state.due.push_back({ .id = due.value("id", 0u), .day = NumberOr(due, "day"), .part = loadPart(due.value("part", Json::object())) });
			}
		}
		for (const auto& item : criminalRecord.value("items", Json::array())) {
			_record.push_back({ .crime = Lower(StringOr(item, "crime")), .statute = Lower(StringOr(item, "statute")), .day = NumberOr(item, "day"),
				.sentenced = NumberOr(item, "sentenced"), .jurisdiction = codec.Form(item.value("jurisdiction", Json())) });
		}
		{
			const std::lock_guard lock(_queueLock);
			for (const auto& item : queue.value("items", Json::array())) {
				if (item.contains("pardon")) {
					_queue.push_back({ .id = item.value("pardon", 0u) });
					continue;
				}
				_queue.push_back({ .id = item.value("id", 0u), .report = Report{ .crime = Lower(StringOr(item, "crime")),
					.victim = codec.Form(item.value("victim", Json())), .jurisdiction = codec.Form(item.value("jurisdiction", Json())),
					.fields = codec.Params(item.value("fields", Json())) } });
			}
		}

		if (const auto it = running.find("encounter"); it != running.end() && it->is_object()) {
			_encounter = Encounter{ .definition = Lower(StringOr(*it, "definition")),
				.jurisdiction = codec.Form(it->value("jurisdiction", Json())), .began = NumberOr(*it, "began"),
				.set = Lower(StringOr(*it, "set")), .rule = Lower(StringOr(*it, "rule")) };
		}
		if (const auto it = running.find("custody"); it != running.end() && it->is_object()) {
			_custody = Custody{ .jurisdiction = codec.Form(it->value("jurisdiction", Json())), .enforcer = codec.Form(it->value("enforcer", Json())),
				.presenter = Lower(StringOr(*it, "presenter")), .began = NumberOr(*it, "began") };
		}
		if (const auto it = running.find("stage"); it != running.end() && it->is_object()) {
			_stage = PunishmentStage{ .jurisdiction = codec.Form(it->value("jurisdiction", Json())),
				.queue = it->value("queue", std::vector<std::uint32_t>()), .next = it->value("next", std::size_t{ 0 }),
				.current = it->value("current", 0u) };
		}

		CheckSaved(errors);
		if (!errors.empty()) {
			a_problems.insert(a_problems.end(), errors.begin(), errors.end());
			Stop(std::move(errors));
			return false;
		}

		// Papyrus continues the rest from the save.
		_wasWaiting = IsWaiting();
		Invalidate();
		Refresh();
		return true;
	}
}
