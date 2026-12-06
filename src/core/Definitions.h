// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Expression.h"
#include "core/Game.h"
#include "core/Types.h"

#include <filesystem>

namespace cnp
{
	struct ParamDef
	{
		std::string name;  // lower case
		ValueType type = ValueType::kInt;
	};

	using ParamDefs = std::vector<ParamDef>;
	const ParamDef* FindParam(const ParamDefs& a_params, std::string_view a_name);
	Params EmptyValues(const ParamDefs& a_params);
	// Ints truncated, bools 0 or 1.
	void NormalizeValues(const ParamDefs& a_params, Params& a_values);

	struct CrimeDef
	{
		Id id;
		std::string title;
		std::vector<Id> tags;
		std::vector<std::pair<std::string, ValueType>> fields;
		std::string source;
	};

	struct ResponseDef
	{
		Id id;
		std::string label;
		std::string description;
		ParamDefs params;

		const ParamDef* Param(std::string_view a_name) const { return FindParam(params, a_name); }
	};

	struct EncounterDef
	{
		Id id;
		std::string title;
		Handler handler;
		double timeoutHours = 1.0;
		ParamDefs params;
		std::vector<ResponseDef> responses;
		std::string source;

		const ResponseDef* Response(std::string_view a_id) const;
		const ParamDef* Param(std::string_view a_name) const { return FindParam(params, a_name); }
	};

	struct PunishmentDef
	{
		Id id;
		std::string title;
		Handler handler;
		ParamDefs params;
		std::shared_ptr<const Expression> requirement;
		std::vector<ExprReference> requirementNames;  // resolved when a law uses the punishment
		std::string source;

		const ParamDef* Param(std::string_view a_name) const { return FindParam(params, a_name); }
	};

	struct PresenterDef
	{
		Id id;
		std::string title;
		Handler handler;
		double timeoutHours = 1.0;
		ParamDefs params;
		std::string source;

		const ParamDef* Param(std::string_view a_name) const { return FindParam(params, a_name); }
	};

	class Definitions
	{
	public:
		Definitions();

		// a_source names the file in errors.
		bool Load(const Json& a_document, const std::string& a_source, Problems& a_problems);
		bool LoadText(std::string_view a_text, const std::string& a_source, Problems& a_problems);
		// Definitions/<mod>/*.json, in order of mod and file name.
		void LoadDirectory(const std::filesystem::path& a_directory, Problems& a_problems);

		// The errors found while loading, and what only the game can tell once all files are loaded: handlers that aren't there,
		// forms in requirements that don't resolve.
		Problems Check(const IGame& a_game) const;
		const Problems& Errors() const { return _errors; }

		struct FileReport
		{
			std::string source;
			Problems problems;
		};
		const std::vector<FileReport>& Reports() const { return _reports; }  // one per file, in the order loaded

		const CrimeDef* Crime(std::string_view a_id) const;
		const EncounterDef* Encounter(std::string_view a_id) const;
		const PunishmentDef* Punishment(std::string_view a_id) const;
		const PresenterDef* Presenter(std::string_view a_id) const;

		// By JSON Pointer, such as "/encounters/guards:arrest/responses".
		Json Get(std::string_view a_pointer) const;
		std::vector<std::string> List(std::string_view a_pointer) const;

		const std::map<Id, CrimeDef>& Crimes() const { return _crimes; }
		const std::map<Id, EncounterDef>& Encounters() const { return _encounters; }
		const std::map<Id, PunishmentDef>& Punishments() const { return _punishments; }
		const std::map<Id, PresenterDef>& Presenters() const { return _presenters; }

		static bool IsBuiltinHandler(std::string_view a_handler);

	private:
		void LoadBuiltins();
		bool LoadDocument(const Json& a_document, const std::string& a_source, Problems& a_problems);
		void AddReport(const std::string& a_source, std::size_t a_errorsBefore);

		std::map<Id, CrimeDef> _crimes;
		std::map<Id, EncounterDef> _encounters;
		std::map<Id, PunishmentDef> _punishments;
		std::map<Id, PresenterDef> _presenters;
		Problems _errors;
		std::vector<FileReport> _reports;
		Json _documents = Json::object();  // as loaded, for Get
	};
}
