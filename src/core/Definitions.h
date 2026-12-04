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

	// The params a punishment, an encounter, a response or a presenter declares, with their types.
	using ParamDefs = std::vector<ParamDef>;
	const ParamDef* FindParam(const ParamDefs& a_params, std::string_view a_name);
	// Each declared param with its type's empty value.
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

	// The installed definitions: CnP's own, and those mods ship. Read when the game loads.
	class Definitions
	{
	public:
		Definitions();

		// One file's definitions; `source` names it in errors. Returns false if anything in it is wrong.
		bool Load(const Json& a_document, const std::string& a_source, Problems& a_problems);
		bool LoadText(std::string_view a_text, const std::string& a_source, Problems& a_problems);
		// Definitions/<mod>/*.json, in order of mod and file name.
		void LoadDirectory(const std::filesystem::path& a_directory, Problems& a_problems);

		// Every error found while loading, and what only the game can tell once all files are loaded: handlers that aren't there,
		// forms in requirements that don't resolve. Any of them stops CnP.
		Problems Check(const IGame& a_game) const;
		const Problems& Errors() const { return _errors; }

		// The validation report of each file loaded, in order: its source and what was wrong with it.
		struct FileReport
		{
			std::string source;
			Problems problems;
		};
		const std::vector<FileReport>& Reports() const { return _reports; }

		const CrimeDef* Crime(std::string_view a_id) const;
		const EncounterDef* Encounter(std::string_view a_id) const;
		const PunishmentDef* Punishment(std::string_view a_id) const;
		const PresenterDef* Presenter(std::string_view a_id) const;

		// A part of the definitions as JSON, by pointer, such as "/encounters/guards:arrest/responses", and the names in it.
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
		Json _documents = Json::object();  // what was loaded, as JSON, for Get
	};
}
