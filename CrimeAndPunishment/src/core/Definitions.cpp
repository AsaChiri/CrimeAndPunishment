// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Definitions.h"

#include "core/JsonUtil.h"
#include "core/Schema.h"

#include <cmath>
#include <fstream>
#include <sstream>

extern const std::string_view kBuiltinDefinitions;

namespace cnp
{
	namespace
	{
		std::string String(const Json& a_object, std::string_view a_key)
		{
			const auto* value = json::FindKey(a_object, a_key);
			return value && value->is_string() ? value->get<std::string>() : std::string();
		}

		// The schema has checked the types.
		ParamDefs ReadParams(const Json& a_object)
		{
			ParamDefs params;
			if (const auto* list = json::FindKey(a_object, "params")) {
				for (const auto& [name, spec] : list->items()) {
					params.push_back({ .name = Lower(name), .type = *ParseValueType(spec.get<std::string>()) });
				}
			}
			return params;
		}
	}

	const ResponseDef* EncounterDef::Response(std::string_view a_id) const
	{
		for (const auto& response : responses) {
			if (IEquals(response.id, a_id)) {
				return &response;
			}
		}
		return nullptr;
	}

	const ParamDef* FindParam(const ParamDefs& a_params, std::string_view a_name)
	{
		for (const auto& param : a_params) {
			if (IEquals(param.name, a_name)) {
				return &param;
			}
		}
		return nullptr;
	}

	Params EmptyValues(const ParamDefs& a_params)
	{
		Params values;
		for (const auto& param : a_params) {
			values.Set(param.name, EmptyValue(param.type));
		}
		return values;
	}

	void NormalizeValues(const ParamDefs& a_params, Params& a_values)
	{
		for (const auto& param : a_params) {
			const auto* value = a_values.Find(param.name);
			if (!value || !std::holds_alternative<double>(*value)) {
				continue;
			}
			const double number = std::get<double>(*value);
			if (param.type == ValueType::kInt) {
				a_values.Set(param.name, std::trunc(number));
			} else if (param.type == ValueType::kBool) {
				a_values.Set(param.name, number != 0.0 ? 1.0 : 0.0);
			}
		}
	}

	Definitions::Definitions()
	{
		LoadBuiltins();
	}

	bool Definitions::IsBuiltinHandler(std::string_view a_handler)
	{
		const auto handler = Lower(a_handler);
		return handler == "cnp:fine" || handler == "cnp:confiscation" || handler == "cnp:jail";
	}

	void Definitions::LoadBuiltins()
	{
		Problems problems;
		LoadText(kBuiltinDefinitions, "CnP", problems);
	}

	bool Definitions::LoadText(std::string_view a_text, const std::string& a_source, Problems& a_problems)
	{
		Message error;
		const auto document = json::Parse(a_text, error);
		if (!document) {
			const auto before = _errors.size();
			a_problems.push_back({ a_source, error });
			_errors.push_back(a_problems.back());
			AddReport(a_source, before);
			return false;
		}
		return Load(*document, a_source, a_problems);
	}

	bool Definitions::Load(const Json& a_document, const std::string& a_source, Problems& a_problems)
	{
		const auto errorsBefore = _errors.size();
		const auto problemsBefore = a_problems.size();
		const bool loaded = LoadDocument(a_document, a_source, a_problems);
		_errors.insert(_errors.end(), a_problems.begin() + static_cast<std::ptrdiff_t>(problemsBefore), a_problems.end());
		AddReport(a_source, errorsBefore);
		return loaded;
	}

	void Definitions::AddReport(const std::string& a_source, std::size_t a_errorsBefore)
	{
		_reports.push_back({ a_source, Problems(_errors.begin() + static_cast<std::ptrdiff_t>(a_errorsBefore), _errors.end()) });
	}

	bool Definitions::LoadDocument(const Json& a_document, const std::string& a_source, Problems& a_problems)
	{
		const auto before = a_problems.size();
		Problems schemaProblems;
		json::FindDuplicateKeys(a_document, "", schemaProblems);
		if (!schema::Validate(schema::Kind::kDefinitions, a_document, schemaProblems) || !schemaProblems.empty()) {
			for (auto& problem : schemaProblems) {
				a_problems.push_back({ a_source + problem.where, problem.what });
			}
			return false;
		}

		auto whereDefined = [&](const Id& a_id) -> std::optional<Message> {
			if (const auto it = _crimes.find(a_id); it != _crimes.end()) {
				return Message{ "$CnP_Error_DefinedAsCrime", { it->second.source } };
			}
			if (const auto it = _encounters.find(a_id); it != _encounters.end()) {
				return Message{ "$CnP_Error_DefinedAsEncounter", { it->second.source } };
			}
			if (const auto it = _punishments.find(a_id); it != _punishments.end()) {
				return Message{ "$CnP_Error_DefinedAsPunishment", { it->second.source } };
			}
			if (const auto it = _presenters.find(a_id); it != _presenters.end()) {
				return Message{ "$CnP_Error_DefinedAsPresenter", { it->second.source } };
			}
			for (const auto& [encounterId, encounter] : _encounters) {
				if (encounter.Response(a_id)) {
					return Message{ "$CnP_Error_DefinedAsResponse", { encounter.source, encounterId } };
				}
			}
			return std::nullopt;
		};
		auto taken = [&](const Id& a_id, const std::string& a_where) {
			auto by = whereDefined(a_id);
			if (by) {
				a_problems.push_back({ a_where, std::move(*by) });
			}
			return by.has_value();
		};

		if (const auto* crimes = json::FindKey(a_document, "crimes")) {
			for (const auto& [key, entry] : crimes->items()) {
				const auto id = Lower(key);
				if (taken(id, a_source + "/crimes/" + key)) {
					continue;
				}
				CrimeDef crime{ .id = id, .title = String(entry, "title"), .source = a_source };
				if (const auto* tags = json::FindKey(entry, "tags")) {
					for (const auto& tag : *tags) {
						crime.tags.push_back(Lower(tag.get<std::string>()));
					}
				}
				if (const auto* fields = json::FindKey(entry, "fields")) {
					for (const auto& [name, type] : fields->items()) {
						crime.fields.emplace_back(Lower(name), *ParseValueType(type.get<std::string>()));
					}
				}
				_crimes.emplace(id, std::move(crime));
				_documents["crimes"][id] = entry;
			}
		}

		if (const auto* encounters = json::FindKey(a_document, "encounters")) {
			for (const auto& [key, entry] : encounters->items()) {
				const auto id = Lower(key);
				const auto where = a_source + "/encounters/" + key;
				if (taken(id, where)) {
					continue;
				}
				EncounterDef encounter{ .id = id, .title = String(entry, "title"), .source = a_source };
				encounter.handler.handler = String(entry, "handler");
				encounter.handler.alias = String(entry, "alias");
				encounter.params = ReadParams(entry);
				if (encounter.handler.handler.empty()) {
					a_problems.push_back({ where, { "$CnP_Error_NeedsHandler" } });
					continue;
				}
				if (Lower(encounter.handler.handler).starts_with("cnp:")) {
					a_problems.push_back({ where + "/handler", { "$CnP_Error_EncounterHandlerQuest" } });
					continue;
				}
				if (encounter.handler.alias.empty()) {
					a_problems.push_back({ where, { "$CnP_Error_NeedsAlias" } });
					continue;
				}
				if (const auto* timeout = json::FindKey(entry, "timeoutHours")) {
					encounter.timeoutHours = timeout->get<double>();
				} else {
					a_problems.push_back({ where, { "$CnP_Error_NeedsTimeout" } });
					continue;
				}
				Json document = entry;
				if (const auto* responses = json::FindKey(entry, "responses")) {
					for (const auto& [responseKey, response] : responses->items()) {
						const auto responseId = Lower(responseKey);
						const auto responseWhere = where + "/responses/" + responseKey;
						if (responseId == id) {
							a_problems.push_back({ responseWhere, { "$CnP_Error_DefinedAsEncounter", { a_source } } });
						}
						if (responseId == id || taken(responseId, responseWhere)) {
							document["responses"].erase(responseKey);
							continue;
						}
						encounter.responses.push_back({
							.id = responseId,
							.label = String(response, "label"),
							.description = String(response, "description"),
							.params = ReadParams(response),
						});
					}
				}
				_encounters.emplace(id, std::move(encounter));
				_documents["encounters"][id] = std::move(document);
			}
		}

		if (const auto* punishments = json::FindKey(a_document, "punishments")) {
			for (const auto& [key, entry] : punishments->items()) {
				const auto id = Lower(key);
				const auto where = a_source + "/punishments/" + key;
				if (taken(id, where)) {
					continue;
				}
				PunishmentDef punishment{ .id = id, .title = String(entry, "title"), .source = a_source };
				punishment.handler.handler = String(entry, "handler");
				punishment.params = ReadParams(entry);
				const auto requirement = String(entry, "requires");
				if (!requirement.empty()) {
					Message error;
					const auto isText = [&](std::string_view, std::string_view a_name) {
						const auto* param = FindParam(punishment.params, a_name);
						return param && param->type == ValueType::kString;
					};
					auto expression = Expression::Compile(std::string_view(requirement).substr(1), Place::kRequirement, error, punishment.requirementNames, isText);
					if (!expression) {
						a_problems.push_back({ where + "/requires", error });
						continue;
					}
					punishment.requirement = std::move(expression);
				}
				_punishments.emplace(id, std::move(punishment));
				_documents["punishments"][id] = entry;
			}
		}

		if (const auto* presenters = json::FindKey(a_document, "presenters")) {
			for (const auto& [key, entry] : presenters->items()) {
				const auto id = Lower(key);
				if (taken(id, a_source + "/presenters/" + key)) {
					continue;
				}
				PresenterDef presenter{ .id = id, .title = String(entry, "title"), .source = a_source };
				presenter.handler.handler = String(entry, "handler");
				presenter.handler.alias = String(entry, "alias");
				if (Lower(presenter.handler.handler).starts_with("cnp:")) {
					a_problems.push_back({ a_source + "/presenters/" + key + "/handler", { "$CnP_Error_PresenterHandlerQuest" } });
					continue;
				}
				presenter.timeoutHours = entry["timeoutHours"].get<double>();
				presenter.params = ReadParams(entry);
				_presenters.emplace(id, std::move(presenter));
				_documents["presenters"][id] = entry;
			}
		}

		return a_problems.size() == before;
	}

	void Definitions::LoadDirectory(const std::filesystem::path& a_directory, Problems& a_problems)
	{
		std::error_code error;
		if (!std::filesystem::is_directory(a_directory, error)) {
			return;
		}
		std::vector<std::filesystem::path> mods;
		for (const auto& entry : std::filesystem::directory_iterator(a_directory, error)) {
			if (entry.is_directory()) {
				mods.push_back(entry.path());
			}
		}
		std::ranges::sort(mods);
		for (const auto& mod : mods) {
			std::vector<std::filesystem::path> files;
			for (const auto& entry : std::filesystem::recursive_directory_iterator(mod, error)) {
				if (entry.is_regular_file() && IEquals(entry.path().extension().string(), ".json")) {
					files.push_back(entry.path());
				}
			}
			std::ranges::sort(files);
			for (const auto& file : files) {
				std::ifstream stream(file, std::ios::binary);
				std::stringstream text;
				text << stream.rdbuf();
				// By the path's text: a mod manager's virtual folders resolve each mod's files to its own folder.
				const auto source = file.lexically_relative(a_directory).generic_string();
				LoadText(text.str(), source, a_problems);
			}
		}
	}

	Problems Definitions::Check(const IGame& a_game) const
	{
		Problems problems = _errors;
		auto handler = [&](const Handler& a_handler, const std::string& a_source, std::string_view a_kind, const Id& a_id) {
			if (!a_game.HasHandler(a_handler)) {
				Message missing{ "$CnP_Error_HandlerMissing", { a_handler.handler } };
				if (!a_handler.alias.empty()) {
					missing = { "$CnP_Error_HandlerAliasMissing", { a_handler.handler, a_handler.alias } };
				}
				problems.push_back({ a_source + "/" + std::string(a_kind) + "/" + a_id, std::move(missing) });
			}
		};
		for (const auto& [id, definition] : _encounters) {
			handler(definition.handler, definition.source, "encounters", id);
		}
		for (const auto& [id, definition] : _presenters) {
			handler(definition.handler, definition.source, "presenters", id);
		}
		for (const auto& [id, definition] : _punishments) {
			handler(definition.handler, definition.source, "punishments", id);
			for (const auto& name : definition.requirementNames) {
				if (name.kind == ExprReference::Kind::kForm && !a_game.ResolveForm(name.text)) {
					problems.push_back({ definition.source + "/punishments/" + id + "/requires", { "$CnP_Error_FormNotLoaded", { name.text } } });
				}
			}
		}
		return problems;
	}

	const CrimeDef* Definitions::Crime(std::string_view a_id) const
	{
		const auto it = _crimes.find(Lower(a_id));
		return it == _crimes.end() ? nullptr : &it->second;
	}

	const EncounterDef* Definitions::Encounter(std::string_view a_id) const
	{
		const auto it = _encounters.find(Lower(a_id));
		return it == _encounters.end() ? nullptr : &it->second;
	}

	const PunishmentDef* Definitions::Punishment(std::string_view a_id) const
	{
		const auto it = _punishments.find(Lower(a_id));
		return it == _punishments.end() ? nullptr : &it->second;
	}

	const PresenterDef* Definitions::Presenter(std::string_view a_id) const
	{
		const auto it = _presenters.find(Lower(a_id));
		return it == _presenters.end() ? nullptr : &it->second;
	}

	std::vector<std::string> Definitions::List(std::string_view a_pointer) const
	{
		std::vector<std::string> result;
		if (const auto* value = json::Get(_documents, a_pointer); value && value->is_object()) {
			for (const auto& [key, item] : value->items()) {
				result.push_back(key);
			}
		}
		return result;
	}

	Json Definitions::Get(std::string_view a_pointer) const
	{
		const auto* value = json::Get(_documents, a_pointer);
		return value ? *value : Json();
	}
}
