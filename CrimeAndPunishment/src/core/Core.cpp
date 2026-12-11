// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Core.h"

#include "core/JsonUtil.h"

#include <cmath>
#include <fstream>
#include <ranges>
#include <sstream>

#include <magic_enum/magic_enum.hpp>

namespace cnp
{
	namespace
	{
		Problems DuplicateKeys(const Json& a_value)
		{
			Problems problems;
			json::FindDuplicateKeys(a_value, "", problems);
			return problems;
		}

		Params DeclaredFields(const CrimeDef* a_crime, const Params& a_reported)
		{
			Params fields;
			if (!a_crime) {
				return fields;
			}
			for (const auto& [name, value] : a_reported.Entries()) {
				const auto key = Lower(name);
				const auto field = std::ranges::find_if(a_crime->fields, [&](const auto& a_field) { return a_field.first == key; });
				if (field == a_crime->fields.end()) {
					continue;
				}
				switch (field->second) {
				case ValueType::kInt:
					fields.Set(field->first, std::trunc(AsNumber(value)));
					break;
				case ValueType::kBool:
					fields.Set(field->first, AsNumber(value) != 0.0 ? 1.0 : 0.0);
					break;
				case ValueType::kString:
					fields.Set(field->first, std::holds_alternative<std::string>(value) ? value : Value(std::string()));
					break;
				default:
					fields.Set(field->first, AsNumber(value));
					break;
				}
			}
			return fields;
		}
	}

	std::string EventName(EventType a_type)
	{
		return "CnP_" + std::string(magic_enum::enum_name(a_type).substr(1));
	}

	Core::Core(IGame& a_game) :
		_game(a_game)
	{
		NewGame();
	}

	// ---- Lifecycle ----

	void Core::Reset()
	{
		_lawSource = Json::object();
		InForce(nullptr);
		++_lawVersion;
		_stopped = false;
		_errors.clear();
		_loaded = Json();
		_incidents.clear();
		_states.clear();
		_logsToClear.clear();
		_record.clear();
		_encounter.reset();
		_custody.reset();
		_stage.reset();
		_sentences.clear();
		_lastUpdate = Now();
		_nextId = 1;
		{
			const std::lock_guard lock(_queueLock);
			_queue.clear();
		}
		_applyingSignature.clear();
		_wasWaiting = false;
		Invalidate();
		const std::lock_guard lock(_goldLock);
		_gold.clear();
		_reported.clear();
		_recorded.clear();
	}

	void Core::Stop(Problems a_errors)
	{
		auto loaded = std::move(_loaded);
		Reset();
		_stopped = true;
		_errors = std::move(a_errors);
		_loaded = std::move(loaded);
	}

	void Core::LogNewDefinitionReports()
	{
		const auto& reports = _definitions.Reports();
		for (; _reportsLogged < reports.size(); ++_reportsLogged) {
			const auto& report = reports[_reportsLogged];
			_game.Log(report.problems.empty() ? "Definitions " + report.source + ": valid"
											  : "Definitions " + report.source + ": refused\n" + Logged(report.problems));
		}
	}

	Problems Core::CheckStart() const
	{
		Problems errors = _startErrors;
		auto definitions = _definitions.Check(_game);
		errors.insert(errors.end(), std::make_move_iterator(definitions.begin()), std::make_move_iterator(definitions.end()));
		return errors;
	}

	void Core::NewGame()
	{
		Reset();
		LogNewDefinitionReports();
		Problems errors = CheckStart();
		if (!errors.empty()) {
			Stop(std::move(errors));
			return;
		}
		InForce(CompileLaw(_lawSource, _definitions, _game, errors));
	}

	void Core::Update()
	{
		if (_stopped) {
			return;
		}
		ProcessQueue();
		const double now = Now();
		Forget(_lastUpdate >= 0.0 && now > _lastUpdate ? now - _lastUpdate : 0.0);
		_lastUpdate = now;
		Refresh();
	}

	void Core::Flush()
	{
		if (_stopped) {
			return;
		}
		ProcessQueue();
		Refresh();
	}

	void Core::Send(EventType a_type, FormID a_jurisdiction, std::string a_text, double a_number, bool a_success)
	{
		const Event event{ .type = a_type, .jurisdiction = a_jurisdiction, .text = std::move(a_text), .number = a_number, .success = a_success };
		_game.Send(event);
		for (const auto& [id, observer] : std::vector(_observers)) {
			observer(event);
		}
	}

	std::size_t Core::Observe(std::function<void(const Event&)> a_observer)
	{
		const auto id = _nextObserver++;
		_observers.emplace_back(id, std::move(a_observer));
		return id;
	}

	void Core::Unobserve(std::size_t a_observer)
	{
		std::erase_if(_observers, [&](const auto& a_entry) { return a_entry.first == a_observer; });
	}

	void Core::Invalidate() const
	{
		_charges.clear();
	}

	// ---- The law ----

	std::string Core::GetLaw(std::string_view a_path) const
	{
		if (_stopped) {
			return {};
		}
		const auto* value = json::Get(_lawSource, a_path);
		return value ? value->dump() : std::string();
	}

	std::vector<std::string> Core::ListLaw(std::string_view a_path) const
	{
		std::vector<std::string> result;
		if (_stopped) {
			return result;
		}
		const auto* value = json::Get(_lawSource, a_path);
		if (value && value->is_object()) {
			for (const auto& [key, item] : value->items()) {
				result.push_back(key);
			}
		}
		return result;
	}

	std::string Core::CommitLaw(Json a_candidate, std::string_view a_path)
	{
		if (_stopped) {
			return StoppedText();
		}
		Problems errors;
		auto compiled = CompileLaw(a_candidate, _definitions, _game, errors);
		if (!compiled) {
			return Refused(a_path, errors);
		}
		_lawSource = std::move(a_candidate);
		InForce(std::move(compiled));
		++_lawVersion;
		DropWithoutJurisdiction();
		Invalidate();
		Send(EventType::kLawChanged, 0, std::string(a_path));
		Refresh();
		return {};
	}

	std::string Core::Say(const Problems& a_problems) const
	{
		return Describe(a_problems, [this](const Message& a_message) { return _game.Say(a_message); });
	}

	std::string Core::Logged(const Problems& a_problems) const
	{
		return Describe(a_problems, [this](const Message& a_message) {
			const auto text = _game.SayInEnglish(a_message);
			return a_message.detail.empty() ? text : text + " (" + a_message.detail + ")";
		});
	}

	std::string Core::Refused(std::string_view a_path, const Problems& a_problems)
	{
		_game.Log("A change of the law at '" + std::string(a_path) + "' is refused\n" + Logged(a_problems));
		return Say(a_problems);
	}

	std::string Core::StoppedText() const
	{
		return _game.Say({ "$CnP_Error_Stopped", { Say(_errors) } });
	}

	std::string Core::SetLaw(std::string_view a_path, std::string_view a_json)
	{
		if (_stopped) {
			return StoppedText();
		}
		Message error;
		const auto value = json::Parse(a_json, error);
		if (!value) {
			return Refused(a_path, { { "", error } });
		}
		if (const auto duplicates = DuplicateKeys(*value); !duplicates.empty()) {
			return Refused(a_path, duplicates);
		}
		Json candidate = _lawSource;
		if (!json::Set(candidate, a_path, *value, error)) {
			return Refused(a_path, { { "", error } });
		}
		return CommitLaw(std::move(candidate), a_path);
	}

	std::string Core::PatchLaw(std::string_view a_path, std::string_view a_patch)
	{
		if (_stopped) {
			return StoppedText();
		}
		Message error;
		const auto patch = json::Parse(a_patch, error);
		if (!patch) {
			return Refused(a_path, { { "", error } });
		}
		if (const auto duplicates = DuplicateKeys(*patch); !duplicates.empty()) {
			return Refused(a_path, duplicates);
		}
		Json candidate = _lawSource;
		if (!json::Patch(candidate, a_path, *patch, error)) {
			return Refused(a_path, { { "", error } });
		}
		return CommitLaw(std::move(candidate), a_path);
	}

	std::string Core::ImportLaw(const Json& a_file, bool a_merge)
	{
		if (_stopped) {
			return StoppedText();
		}
		if (!a_file.is_object()) {
			return Refused("", { { "", { "$CnP_Error_LawFileNotObject" } } });
		}
		if (const auto duplicates = DuplicateKeys(a_file); !duplicates.empty()) {
			return Refused("", duplicates);
		}
		Json candidate = a_merge ? _lawSource : Json::object();
		json::MergePatch(candidate, a_file);
		if (auto* schema = json::FindKey(candidate, "$schema")) {
			(void)schema;
			candidate.erase("$schema");
		}
		return CommitLaw(std::move(candidate), "");
	}

	std::string Core::ImportLawFile(const std::filesystem::path& a_file, bool a_merge)
	{
		if (_stopped) {
			return StoppedText();
		}
		std::ifstream stream(a_file, std::ios::binary);
		if (!stream) {
			return Refused("", { { "", { "$CnP_Error_CantRead", { a_file.filename().string() } } } });
		}
		std::stringstream text;
		text << stream.rdbuf();
		Message error;
		const auto document = json::Parse(text.str(), error);
		if (!document) {
			return Refused("", { { a_file.filename().string(), error } });
		}
		return ImportLaw(*document, a_merge);
	}

	std::string Core::ExportLawFile(const std::filesystem::path& a_file) const
	{
		if (_stopped) {
			return StoppedText();
		}
		std::error_code error;
		std::filesystem::create_directories(a_file.parent_path(), error);
		std::ofstream stream(a_file, std::ios::binary | std::ios::trunc);
		if (!stream) {
			return _game.Say({ "$CnP_Error_CantWrite", { a_file.filename().string() } });
		}
		stream << _lawSource.dump(2) << '\n';
		return {};
	}

	// ---- Definitions ----

	std::string Core::GetDefinition(std::string_view a_path) const
	{
		if (_stopped) {
			return {};
		}
		const auto value = _definitions.Get(a_path);
		return value.is_null() ? std::string() : value.dump();
	}

	std::vector<std::string> Core::ListDefinitions(std::string_view a_path) const
	{
		return _stopped ? std::vector<std::string>() : _definitions.List(a_path);
	}

	// ---- Crimes ----

	std::uint32_t Core::QueueReport(Report a_report)
	{
		a_report.jurisdiction = MadeTo(a_report);
		const auto id = ReserveReport(a_report.crime, a_report.jurisdiction);
		if (id) {
			QueueReport(id, std::move(a_report));
		}
		return id;
	}

	FormID Core::MadeTo(const Report& a_report) const
	{
		return a_report.jurisdiction ? a_report.jurisdiction : _game.CrimeFactionOf(a_report.victim);
	}

	std::uint32_t Core::ReserveReport(std::string_view a_crime, FormID a_jurisdiction)
	{
		const auto law = _lawForReports.load();
		return _stopped || !Registered(a_crime) || !law || !law->ForFaction(a_jurisdiction) ? 0 : NextId();
	}

	bool Core::Registered(std::string_view a_crime) const
	{
		const auto registered = _registered.load();
		return registered && registered->contains(Lower(a_crime));
	}

	void Core::InForce(std::shared_ptr<const CompiledLaw> a_law)
	{
		_law = std::move(a_law);
		_lawForReports.store(_law);
		auto registered = std::make_shared<std::set<Id>>();
		for (const auto& id : _definitions.Crimes() | std::views::keys) {
			if (!_law || !_law->crimes.contains(id) || !_law->crimes.at(id).off) {
				registered->insert(id);
			}
		}
		_registered.store(std::move(registered));
	}

	void Core::QueueReport(std::uint32_t a_id, Report a_report)
	{
		if (_stopped || a_id == 0) {
			return;
		}
		// It counts at once where it is made to. Counted before it is queued, so that the main thread records nothing the count hasn't seen.
		a_report.jurisdiction = MadeTo(a_report);
		const bool counted = CountReport(a_report.jurisdiction);
		const std::lock_guard lock(_queueLock);
		_queue.push_back({ .id = a_id, .report = std::move(a_report), .counted = counted });
	}

	bool Core::CountReport(FormID a_jurisdiction)
	{
		const auto law = _lawForReports.load();
		if (!law || !law->ForFaction(a_jurisdiction)) {
			return false;
		}
		const std::lock_guard lock(_goldLock);
		++_reported[a_jurisdiction];
		return true;
	}

	void Core::PardonIncident(std::uint32_t a_incident)
	{
		if (_stopped || a_incident == 0) {
			return;
		}
		const std::lock_guard lock(_queueLock);
		_queue.push_back({ .id = a_incident });
	}

	void Core::FormDeleted(FormID a_form)
	{
		if (_stopped || a_form == 0) {
			return;
		}
		const std::lock_guard lock(_queueLock);
		_queue.push_back({ .deleted = a_form });
	}

	std::uint32_t Core::ReportNow(const Report& a_report)
	{
		if (_stopped || !Registered(a_report.crime)) {
			return 0;
		}
		const auto id = NextId();
		if (!Record(a_report, id)) {
			return 0;
		}
		Refresh();
		return id;
	}

	void Core::ProcessQueue()
	{
		std::vector<Queued> queue;
		{
			const std::lock_guard lock(_queueLock);
			queue.swap(_queue);
		}
		for (auto& item : queue) {
			if (item.report) {
				// Taken only while its crime is registered and the law has its jurisdiction, also after it waited: across a load, or a change
				// of the law.
				if (Registered(item.report->crime)) {
					Record(*item.report, item.id);
				}
				if (item.counted) {
					_recorded.push_back(item.report->jurisdiction);
				}
			} else if (item.deleted) {
				ClearForm(item.deleted);
			} else {
				PardonNow(item.id);
			}
		}
	}

	bool Core::IsFormField(const Id& a_crime, std::string_view a_field) const
	{
		const auto* crime = _definitions.Crime(a_crime);
		return crime && std::ranges::any_of(crime->fields, [&](const auto& a_entry) { return a_entry.first == a_field && a_entry.second == ValueType::kForm; });
	}

	bool Core::IsFormParam(const Id& a_punishment, std::string_view a_param) const
	{
		const auto* punishment = _definitions.Punishment(a_punishment);
		const auto* param = punishment ? punishment->Param(a_param) : nullptr;
		return param && param->type == ValueType::kForm;
	}

	void Core::ClearForm(FormID a_form)
	{
		bool cleared = false;
		const auto clearId = [&](FormID& a_held) {
			if (a_held == a_form) {
				a_held = 0;
				cleared = true;
			}
		};
		const Value named(static_cast<double>(a_form));
		const auto clear = [&](Params& a_params, const auto& a_isForm) {
			std::vector<std::string> names;
			for (const auto& [name, value] : a_params.Entries()) {
				if (value == named && a_isForm(name)) {
					names.push_back(name);
				}
			}
			for (const auto& name : names) {
				a_params.Set(name, 0.0);
				cleared = true;
			}
		};
		const auto clearFields = [&](Params& a_fields, const Id& a_crime) {
			clear(a_fields, [&](const std::string& a_name) { return IsFormField(a_crime, a_name); });
		};
		const auto clearParams = [&](Params& a_params, const Id& a_punishment) {
			clear(a_params, [&](const std::string& a_name) { return IsFormParam(a_punishment, a_name); });
		};
		const auto clearPart = [&](Part& a_part) {
			for (auto* params : { &a_part.original, &a_part.converted }) {
				if (*params) {
					clearParams(**params, a_part.punishment);
				}
			}
		};
		for (auto& [id, incident] : _incidents) {
			clearId(incident.victim);
			clearFields(incident.fields, incident.crime);
		}
		for (auto& [faction, state] : _states) {
			for (auto& due : state.due) {
				clearPart(due.part);
			}
		}
		for (auto& [id, sentence] : _sentences) {
			for (auto& charge : sentence->charges) {
				clearFields(charge.fields, charge.crime);
				for (auto& item : charge.items) {
					clearParams(item.params, item.punishment);
				}
			}
			for (auto& part : sentence->parts) {
				clearPart(part);
			}
		}
		if (_custody) {
			clearId(_custody->enforcer);
		}
		if (cleared) {
			Invalidate();
		}
	}

	void Core::PardonNow(std::uint32_t a_incident)
	{
		if (!_incidents.erase(a_incident)) {
			return;
		}
		for (auto& [faction, state] : _states) {
			state.forgotten.erase(a_incident);
			if (state.known.erase(a_incident) && state.known.empty()) {
				_logsToClear.insert(faction);
			}
		}
		Invalidate();
	}

	bool Core::Record(const Report& a_report, std::uint32_t a_id)
	{
		const FormID jurisdiction = MadeTo(a_report);
		if (!_law || !_law->ForFaction(jurisdiction)) {
			return false;
		}
		Incident incident{ .id = a_id, .crime = Lower(a_report.crime), .origin = jurisdiction, .victim = a_report.victim, .day = Now() };
		incident.fields = DeclaredFields(_definitions.Crime(incident.crime), a_report.fields);
		const auto& stored = _incidents.emplace(a_id, std::move(incident)).first->second;

		auto& state = _states[jurisdiction];
		Learned(jurisdiction, stored);
		state.known[a_id] = { .since = stored.day };
		Invalidate();
		Send(EventType::kIncidentRecorded, jurisdiction, stored.crime, a_id);
		return true;
	}

	void Core::Pardon(FormID a_jurisdiction, std::string_view a_name)
	{
		const auto stateIt = _states.find(a_jurisdiction);
		if (stateIt == _states.end()) {
			return;
		}
		auto& state = stateIt->second;
		const auto name = Lower(a_name);
		std::vector<std::uint32_t> pardoned;
		for (const auto& [id, knowledge] : state.known) {
			const auto it = _incidents.find(id);
			if (it == _incidents.end() || IncidentIs(a_jurisdiction, it->second, name)) {
				pardoned.push_back(id);
			}
		}
		if (pardoned.empty()) {
			return;
		}
		for (const auto id : pardoned) {
			const auto it = _incidents.find(id);
			const bool pardonedWhereItHappened = it != _incidents.end() && it->second.origin == a_jurisdiction;
			if (pardonedWhereItHappened) {
				for (auto& [faction, other] : _states) {
					other.forgotten.erase(id);
					if (other.known.erase(id) && other.known.empty()) {
						_logsToClear.insert(faction);
					}
				}
				_incidents.erase(it);
			} else {
				state.known.erase(id);
				state.forgotten.insert(id);
			}
		}
		if (state.known.empty()) {
			_logsToClear.insert(a_jurisdiction);
		}
		DropUnknown();
		Invalidate();
		Refresh();
	}

	void Core::ClearPunishmentsDue(FormID a_jurisdiction, std::string_view a_punishment)
	{
		const auto stateIt = _states.find(a_jurisdiction);
		if (stateIt == _states.end()) {
			return;
		}
		const auto punishment = Lower(a_punishment);
		const std::uint32_t running = _stage ? _stage->current : 0;
		Id clearedRunning;
		const auto removed = std::erase_if(stateIt->second.due, [&](const Due& a_due) {
			const bool clears = punishment.empty() || a_due.part.punishment == punishment;
			if (clears && running && a_due.id == running) {
				clearedRunning = a_due.part.punishment;
			}
			return clears;
		});
		if (removed == 0) {
			return;
		}
		if (!clearedRunning.empty()) {
			_stage->current = 0;
			PunishmentEnded(clearedRunning, a_jurisdiction, PunishmentOutcome::kCleared);
			++_stage->next;
			StartNextPunishment();
		}
		Invalidate();
		Refresh();
	}

	// ---- What jurisdictions know ----

	namespace
	{
		// During a pass of forgetting or sharing, `count` reads what the jurisdictions knew before the pass.
		struct KnownBefore
		{
			KnownBefore(const std::map<FormID, JurisdictionState>*& a_pointer, const std::map<FormID, JurisdictionState>& a_before) :
				pointer(a_pointer)
			{
				pointer = &a_before;
			}
			~KnownBefore() { pointer = nullptr; }
			KnownBefore(const KnownBefore&) = delete;
			KnownBefore& operator=(const KnownBefore&) = delete;

			const std::map<FormID, JurisdictionState>*& pointer;
		};
	}

	const ForgetEntry* Core::ForgetEntryFor(const Jurisdiction& a_jurisdiction, const Incident& a_incident) const
	{
		const ForgetEntry* longest = nullptr;
		const auto& tags = TagsOf(a_incident.crime);
		for (const auto& entry : a_jurisdiction.forget) {
			if (entry.match.Matches(a_incident.crime, tags) && (!longest || entry.afterDays > longest->afterDays)) {
				longest = &entry;
			}
		}
		return longest;
	}

	void Core::Forget(double a_days)
	{
		if (!_law) {
			return;
		}
		const auto before = _states;
		const KnownBefore pass(_knownBefore, before);
		bool changed = false;
		for (auto& [faction, state] : _states) {
			const auto* law = _law->ForFaction(faction);
			if (!law) {
				continue;
			}
			bool forgot = false;
			for (auto it = state.known.begin(); it != state.known.end();) {
				const auto incident = _incidents.find(it->first);
				const auto* entry = incident != _incidents.end() ? ForgetEntryFor(*law, incident->second) : nullptr;
				if (!entry) {
					++it;
					continue;
				}
				bool counting = true;
				if (entry->whileCounting) {
					const auto view = ViewOf(incident->second, it->second.since);
					auto context = Context(faction);
					context.incident = &view;
					context.victim = incident->second.victim;
					counting = entry->whileCounting->Test(context);
				}
				if (counting) {
					it->second.counted += a_days;
				}
				if (it->second.counted >= entry->afterDays - 1e-9) {
					state.forgotten.insert(it->first);
					it = state.known.erase(it);
					forgot = true;
				} else {
					++it;
				}
			}
			if (forgot) {
				changed = true;
				if (state.known.empty()) {
					_logsToClear.insert(faction);
				}
			}
		}
		if (changed) {
			DropUnknown();
			Invalidate();
		}
	}

	void Core::Share()
	{
		if (!_law) {
			return;
		}
		const auto before = _states;
		const KnownBefore pass(_knownBefore, before);
		const double now = Now();
		for (const auto& [id, incident] : _incidents) {
			const auto origin = _states.find(incident.origin);
			const bool originKnowsIt = origin != _states.end() && origin->second.known.contains(id);
			if (!originKnowsIt) {
				continue;
			}
			const auto* law = _law->ForFaction(incident.origin);
			if (!law) {
				continue;
			}
			const auto& tags = TagsOf(incident.crime);
			for (const auto& entry : law->share) {
				if (!entry.match.Matches(incident.crime, tags) || now - incident.day < entry.afterDays) {
					continue;
				}
				bool decided = false;
				bool shares = false;
				for (const auto& with : entry.with) {
					const auto* other = _law->ById(with);
					if (!other || other->faction == incident.origin) {
						continue;
					}
					auto& state = _states[other->faction];
					if (state.known.contains(id) || state.forgotten.contains(id)) {
						continue;
					}
					if (!decided) {
						const auto view = ViewOf(incident, origin->second.known.at(id).since);
						auto context = Context(incident.origin);
						context.incident = &view;
						context.victim = incident.victim;
						shares = entry.condition.Test(context, _game.Player(), 0);
						decided = true;
					}
					if (shares) {
						Learned(other->faction, incident);
						state.known[id] = { .since = now };
						Invalidate();
					}
				}
			}
		}
	}

	void Core::Learned(FormID a_jurisdiction, const Incident& a_incident)
	{
		const auto* law = _law ? _law->ForFaction(a_jurisdiction) : nullptr;
		const auto* entry = law ? ForgetEntryFor(*law, a_incident) : nullptr;
		if (!entry) {
			return;
		}
		for (auto& [id, knowledge] : _states[a_jurisdiction].known) {
			const auto it = _incidents.find(id);
			if (it != _incidents.end() && ForgetEntryFor(*law, it->second) == entry) {
				knowledge.counted = 0.0;
			}
		}
	}

	void Core::DropWithoutJurisdiction()
	{
		const auto dropped = _states | std::views::keys | std::views::filter([&](FormID a_faction) { return !_law->ForFaction(a_faction); }) |
							 std::ranges::to<std::vector>();
		for (const auto faction : dropped) {
			ClearPunishmentsDue(faction, "");  // ends the punishment carried out for it
			_states.erase(faction);
		}
		if (!dropped.empty()) {
			DropUnknown();
		}
	}

	void Core::DropUnknown()
	{
		for (auto it = _incidents.begin(); it != _incidents.end();) {
			const bool known = std::ranges::any_of(_states, [&](const auto& a_state) { return a_state.second.known.contains(it->first); });
			if (known) {
				++it;
				continue;
			}
			for (auto& [faction, state] : _states) {
				state.forgotten.erase(it->first);
			}
			it = _incidents.erase(it);
		}
	}

	std::vector<FormID> Core::KnownJurisdictions() const
	{
		return _states | std::views::keys | std::ranges::to<std::vector>();
	}

	const JurisdictionState* Core::StateOf(FormID a_jurisdiction) const
	{
		const auto it = _states.find(a_jurisdiction);
		return it == _states.end() ? nullptr : &it->second;
	}

	const Incident* Core::FindIncident(std::uint32_t a_id) const
	{
		const auto it = _incidents.find(a_id);
		return it == _incidents.end() ? nullptr : &it->second;
	}

	// ---- Charges ----

	const std::vector<Id>& Core::TagsOf(const Id& a_crime) const
	{
		static const std::vector<Id> none;
		const auto* definition = _definitions.Crime(a_crime);
		return definition ? definition->tags : none;
	}

	IncidentView Core::ViewOf(const Incident& a_incident, double a_learned) const
	{
		return {
			.id = a_incident.id,
			.crime = &a_incident.crime,
			.tags = &TagsOf(a_incident.crime),
			.fields = &a_incident.fields,
			.day = a_incident.day,
			.learned = a_learned,
		};
	}

	IncidentView Core::ViewOf(const Charge& a_charge) const
	{
		return {
			.id = a_charge.incident,
			.crime = &a_charge.crime,
			.tags = &a_charge.tags,
			.fields = &a_charge.fields,
			.day = a_charge.day,
			.learned = a_charge.learned,
			.statute = &a_charge.statute,
		};
	}

	// ---- Names of crimes, tags and statutes ----

	Core::NameKind Core::KindOf(std::string_view a_lowerName) const
	{
		if (a_lowerName.empty()) {
			return NameKind::kAll;
		}
		if (a_lowerName.find(':') == std::string_view::npos) {
			return NameKind::kTag;
		}
		return _definitions.Crime(a_lowerName) ? NameKind::kCrime : NameKind::kStatute;
	}

	bool Core::ChargeIs(const Charge& a_charge, std::string_view a_name) const
	{
		switch (KindOf(a_name)) {
		case NameKind::kAll:
			return true;
		case NameKind::kTag:
			return std::ranges::find(a_charge.tags, a_name) != a_charge.tags.end();
		case NameKind::kCrime:
			return a_charge.crime == a_name;
		case NameKind::kStatute:
			return a_charge.statute == a_name;
		}
		return false;
	}

	bool Core::IncidentIs(FormID a_jurisdiction, const Incident& a_incident, std::string_view a_name) const
	{
		return NameIs(a_jurisdiction, ViewOf(a_incident, a_incident.day), false, a_name);
	}

	bool Core::NameIs(FormID a_jurisdiction, const IncidentView& a_view, bool a_charge, std::string_view a_name) const
	{
		const auto name = Lower(a_name);
		if (name.empty()) {
			return true;
		}
		if (!a_view.crime) {
			return false;  // a punishment due has no crime
		}
		const auto& tags = a_view.tags ? *a_view.tags : TagsOf(*a_view.crime);
		switch (KindOf(name)) {
		case NameKind::kAll:
			return true;
		case NameKind::kTag:
			return std::ranges::find(tags, name) != tags.end();
		case NameKind::kCrime:
			return *a_view.crime == name;
		case NameKind::kStatute:
			if (a_charge) {
				return a_view.statute && *a_view.statute == name;
			}
			{
				const auto* law = _law ? _law->ForFaction(a_jurisdiction) : nullptr;
				return law && std::ranges::any_of(law->statutes, [&](const Statute& a_statute) {
					return a_statute.id == name && a_statute.match.Matches(*a_view.crime, tags);
				});
			}
		}
		return false;
	}

	ExprContext Core::Context(FormID a_jurisdiction) const
	{
		ExprContext context;
		context.game = &_game;
		context.host = this;
		context.jurisdiction = a_jurisdiction;
		context.offender = _game.Player();
		return context;
	}

	const std::vector<Charge>& Core::Charges(FormID a_jurisdiction) const
	{
		auto it = _charges.find(a_jurisdiction);
		if (it == _charges.end()) {
			it = _charges.emplace(a_jurisdiction, ComputeCharges(a_jurisdiction)).first;
		}
		return it->second;
	}

	std::vector<Charge> Core::ComputeCharges(FormID a_jurisdiction) const
	{
		std::vector<Charge> charges;
		const auto stateIt = _states.find(a_jurisdiction);
		const auto* law = _law ? _law->ForFaction(a_jurisdiction) : nullptr;
		if (stateIt == _states.end() || !law) {
			return charges;
		}
		for (const auto& [id, knowledge] : stateIt->second.known) {
			const auto incidentIt = _incidents.find(id);
			if (incidentIt == _incidents.end()) {
				continue;
			}
			const auto& incident = incidentIt->second;
			const auto& tags = TagsOf(incident.crime);
			const auto view = ViewOf(incident, knowledge.since);
			for (const auto& statute : law->statutes) {
				if (!statute.match.Matches(incident.crime, tags)) {
					continue;
				}
				auto context = Context(a_jurisdiction);
				context.incident = &view;
				context.victim = incident.victim;
				if (!statute.condition.Test(context, _game.Player(), 0)) {
					continue;
				}
				Charge charge{
					.incident = id,
					.statute = statute.id,
					.crime = incident.crime,
					.tags = tags,
					.day = incident.day,
					.learned = knowledge.since,
					.violent = std::ranges::find(tags, Id("violent")) != tags.end(),
					.fields = incident.fields,
				};
				for (const auto& punishment : statute.punishments) {
					if (!punishment.condition.Test(context, _game.Player(), 0)) {
						continue;
					}
					charge.items.push_back({
						.name = punishment.name,
						.punishment = punishment.punishment,
						.params = EvaluateTerms(punishment.punishment, punishment.params, context),
					});
				}
				charges.push_back(std::move(charge));
			}
		}
		return charges;
	}

	double Core::CountCharges(FormID a_jurisdiction, std::string_view a_name) const
	{
		const auto name = Lower(a_name);
		double count = 0.0;
		for (const auto& charge : Charges(a_jurisdiction)) {
			if (ChargeIs(charge, name)) {
				count += 1.0;
			}
		}
		return count;
	}

	std::vector<std::uint32_t> Core::GetIncidents(FormID a_jurisdiction, std::string_view a_name) const
	{
		std::vector<std::uint32_t> result;
		const auto it = _states.find(a_jurisdiction);
		if (_stopped || it == _states.end()) {
			return result;
		}
		const auto name = Lower(a_name);
		for (const auto& [id, knowledge] : it->second.known) {
			const auto found = _incidents.find(id);
			if (found != _incidents.end() && IncidentIs(a_jurisdiction, found->second, name)) {
				result.push_back(id);
			}
		}
		return result;
	}

	std::vector<std::uint32_t> Core::GetCharges(FormID a_jurisdiction, std::string_view a_name) const
	{
		std::vector<std::uint32_t> result;
		if (_stopped) {
			return result;
		}
		Invalidate();  // a mod asks: the charges are worked out again
		const auto name = Lower(a_name);
		for (const auto& charge : Charges(a_jurisdiction)) {
			if (ChargeIs(charge, name) && std::ranges::find(result, charge.incident) == result.end()) {
				result.push_back(charge.incident);
			}
		}
		return result;
	}

	bool Core::HasSomethingToSentence(FormID a_jurisdiction) const
	{
		if (!Charges(a_jurisdiction).empty()) {
			return true;
		}
		const auto it = _states.find(a_jurisdiction);
		return it != _states.end() && !it->second.due.empty();
	}

	// ---- Crime gold ----

	CrimeGoldAnswer Core::ComputeCrimeGold(FormID a_jurisdiction) const
	{
		CrimeGoldAnswer answer;
		const auto* law = _law ? _law->ForFaction(a_jurisdiction) : nullptr;
		if (!law) {
			return answer;
		}
		// Crime gold only says whether the player is wanted there.
		for (const auto& charge : Charges(a_jurisdiction)) {
			(charge.violent ? answer.violent : answer.nonviolent) = 1.0;
		}
		if (const auto it = _states.find(a_jurisdiction); it != _states.end() && !it->second.due.empty()) {
			answer.nonviolent = 1.0;
		}
		return answer;
	}

	void Core::UpdateCrimeGold()
	{
		std::map<FormID, CrimeGoldAnswer> gold;
		for (const auto& [faction, state] : _states) {
			const auto answer = ComputeCrimeGold(faction);
			if (answer.Total() > 0.0) {
				gold[faction] = answer;
			}
		}
		const std::lock_guard lock(_goldLock);
		_gold.swap(gold);
		for (const auto faction : _recorded) {
			if (const auto it = _reported.find(faction); it != _reported.end() && --it->second == 0) {
				_reported.erase(it);
			}
		}
		_recorded.clear();
	}

	CrimeGoldAnswer Core::GetCrimeGold(FormID a_faction) const
	{
		const std::lock_guard lock(_goldLock);
		const auto it = _gold.find(a_faction);
		auto answer = it == _gold.end() ? CrimeGoldAnswer{} : it->second;
		if (answer.Total() == 0.0 && _reported.contains(a_faction)) {
			answer.nonviolent = 1.0;
		}
		return answer;
	}

	// ---- IExprHost ----

	bool Core::JurisdictionIs(FormID a_jurisdiction, std::string_view a_id) const
	{
		const auto* law = _law ? _law->ForFaction(a_jurisdiction) : nullptr;
		return law && IEquals(law->id, a_id);
	}

	double Core::CountOpen(FormID a_jurisdiction, std::string_view a_name, double a_days, bool a_byLearned) const
	{
		const auto& states = _knownBefore ? *_knownBefore : _states;
		const auto it = states.find(a_jurisdiction);
		if (it == states.end()) {
			return 0.0;
		}
		const auto name = Lower(a_name);
		const double now = Now();
		double count = 0.0;
		for (const auto& [id, knowledge] : it->second.known) {
			const auto found = _incidents.find(id);
			if (found == _incidents.end()) {
				continue;
			}
			const auto& incident = found->second;
			if (a_days >= 0.0 && (a_byLearned ? knowledge.since : incident.day) < now - a_days - 1e-9) {
				continue;
			}
			if (IncidentIs(a_jurisdiction, incident, name)) {
				count += 1.0;
			}
		}
		return count;
	}

	double Core::CountRecord(std::string_view a_name, double a_withinDays, bool a_byReport, FormID a_only) const
	{
		const auto name = Lower(a_name);
		const auto kind = KindOf(name);
		const double now = Now();
		double count = 0.0;
		for (const auto& entry : _record) {
			if (a_only && entry.jurisdiction != a_only) {
				continue;
			}
			if (a_withinDays >= 0.0 && (a_byReport ? entry.day : entry.sentenced) < now - a_withinDays - 1e-9) {
				continue;
			}
			const auto& tags = TagsOf(entry.crime);
			const bool matches = kind == NameKind::kAll || (kind == NameKind::kTag && std::ranges::find(tags, name) != tags.end()) ||
								 (kind == NameKind::kCrime && entry.crime == name) || (kind == NameKind::kStatute && entry.statute == name);
			if (matches) {
				count += 1.0;
			}
		}
		return count;
	}

	double Core::DaysSince(FormID a_jurisdiction, std::string_view a_id) const
	{
		const auto it = _states.find(a_jurisdiction);
		if (it == _states.end()) {
			return kNever;
		}
		const auto entry = it->second.log.find(Lower(a_id));
		return entry == it->second.log.end() ? kNever : Now() - entry->second;
	}

	bool Core::Away(FormID a_jurisdiction) const
	{
		const auto* law = _law ? _law->ForFaction(a_jurisdiction) : nullptr;
		return _game.IsAway(a_jurisdiction, law ? std::span<const FormID>(law->territory) : std::span<const FormID>());
	}

	double Core::SentenceValue(const void* a_sentence, std::string_view a_punishment, std::string_view a_param) const
	{
		const auto* sentence = static_cast<const Sentence*>(a_sentence);
		const auto* part = sentence ? sentence->Find(a_punishment) : nullptr;
		if (!part) {
			return 0.0;
		}
		if (a_param.empty()) {
			return 1.0;
		}
		return Merged(*part).Number(a_param);
	}

	// ---- Working out what follows ----

	void Core::Refresh()
	{
		if (_refreshing) {
			return;
		}
		_refreshing = true;
		Invalidate();
		Share();
		CheckRunning();
		for (const auto faction : std::exchange(_logsToClear, {})) {
			if (const auto it = _states.find(faction); it != _states.end()) {
				it->second.log.clear();
			}
		}
		const auto holdsNothing = [](const auto& a_entry) {
			const auto& state = a_entry.second;
			return state.known.empty() && state.forgotten.empty() && state.due.empty();
		};
		std::erase_if(_states, holdsNothing);
		UpdateCrimeGold();

		std::string signature;
		for (const auto& [faction, rule] : ApplyingRules()) {
			signature += std::to_string(faction) + "/" + rule->id + ";";
		}
		const bool waiting = IsWaiting();
		if (signature != _applyingSignature || waiting != _wasWaiting) {
			_applyingSignature = std::move(signature);
			_wasWaiting = waiting;
			Send(EventType::kEnforcementChanged, 0);
		}
		TryBegin();
		_refreshing = false;
	}
}
