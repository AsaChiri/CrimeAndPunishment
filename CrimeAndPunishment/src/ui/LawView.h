// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"
#include "ui/Text.h"

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace cnp::ui
{
	using Json = nlohmann::ordered_json;

	// The kinds of definitions on the Installed page, a tab each, in the order a crime goes through them.
	inline constexpr std::array<std::string_view, 4> kInstalled{ "crimes", "encounters", "presenters", "punishments" };
	// The parts of the law on the Law page, a tab each, each after what it names. The other part, crimes, is the Installed page's
	// checkboxes.
	inline constexpr std::array<std::string_view, 4> kLaw{ "jurisdictions", "encounters", "modifiers", "punishments" };

	// What a place in the law holds, as the law's schema says.
	enum class Kind
	{
		kObject,      // named properties
		kMap,         // entries by name
		kText,        // player-visible text, or a $KEY
		kExpression,  // text starting with =
		kNumber,
		kTerm,  // a number, true or false, text, or an expression
		kId,
		kName,
		kForm,
		kIds,
		kNames,
		kForms,
		kConditions,
		kMerge,  // sum, max, or an expression
		kJson    // edited as JSON
	};

	struct Choice
	{
		std::string id;
		std::string label;
		std::string description;
	};

	// A property of an object of the law, set or not, or an entry of a map.
	struct Field
	{
		std::string key;
		std::string label;  // an entry of a map: the title of what its name names
		std::string path;   // JSON Pointer into the law
		Kind kind = Kind::kJson;
		bool required = false;
		Json value;  // null when it isn't set
		std::string description;
		std::vector<Choice> choices;
		bool closed = false;  // only one of the choices resolves
		std::string draft;    // an entry of a map that isn't in the law yet: why its checks refuse it
	};

	// An object or a map of the law, as the menu edits it.
	struct Node
	{
		std::string path;
		Kind kind = Kind::kJson;
		Json value;
		std::vector<Field> fields;    // kObject: each property; kMap: each entry
		std::vector<Choice> addable;  // kMap: the names it can add that it doesn't hold yet
		bool closed = false;          // kMap: only the addable names resolve
		Kind names = Kind::kName;     // kMap: what names its entries, kId or kName
		// kMap whose names are the player's: the part a new entry starts from, chosen among its choices.
		std::optional<Field> chosenBy;
	};

	// A checkbox of a definition: the entry of the law it sets, whether it is on, and what turning it on or off sets there (null
	// removes).
	struct Switch
	{
		std::string path;
		bool on = false;
		Json turnOn;
		Json turnOff;
	};

	// A definition a mod installed, as the Installed page shows it.
	struct Definition
	{
		std::string id;
		std::string label;
		std::string description;
		std::optional<Switch> on;           // a crime: registered; a response: can be used
		std::vector<Choice> params;         // by name, with its type
		std::vector<std::string> tags;      // a crime's
		std::vector<Choice> usedBy;         // the entries of the law that name it: their path and title
		std::vector<Definition> responses;  // an encounter's
	};

	using Translate = std::function<std::string(std::string_view)>;

	// Forms as the law writes them, such as 0x13BBF~Skyrim.esm, as the Status and Debug pages read and take them, on the main thread: the
	// bridge's in the game, a stand-in in the tests.
	struct Forms
	{
		std::function<CnP::API::FormID(std::string_view)> decode;  // 0 for none
		std::function<std::string(CnP::API::FormID)> name;         // a form's name in the game; "" if it has none
		std::function<std::string()> selected;                     // the console's selected reference; "" if none
		std::function<std::string(CnP::API::FormID)> encode;       // a form as the law writes it; "" for none
		// The game's crime factions that can hold a crime: they track crime, and don't ignore every crime the engine has.
		std::function<std::vector<CnP::API::FormID>()> crimeFactions;
	};

	// An open incident a jurisdiction knows of: its crime, and the statutes it is charged by, none when it isn't charged.
	struct KnownIncident
	{
		CnP::API::ID id = 0;
		std::string crime;
		std::vector<std::string> statutes;
	};

	// A jurisdiction of the law that knows of open incidents, with its crime faction's name in the game.
	struct JurisdictionStatus
	{
		std::string id;
		std::string name;
		std::vector<KnownIncident> incidents;
	};

	// The running encounter or the custody's presenter, by the ID of its definition, "" if none; the law's jurisdiction it is for, "" when the
	// law has none for its crime faction, and the faction's name in the game; and the name of the NPC in an encounter's enforcer alias.
	struct Running
	{
		std::string id;
		std::string jurisdiction;
		std::string jurisdictionName;
		std::string enforcer;
	};

	// What the Status page shows.
	struct Status
	{
		Running encounter;
		Running custody;
		std::vector<JurisdictionStatus> jurisdictions;
	};

	// What the menu shows. It is read on the main thread when the menu opens, after each change the menu makes, and whenever CnP sends
	// an event.
	struct Snapshot
	{
		Json law = Json::object();
		Json definitions = Json::object();
		std::vector<std::string> files;   // the law files
		std::vector<std::string> errors;  // why CnP stopped at load
		Status status;
		std::string selected;  // the console's selected reference, as the law writes it; "" if none
		// The game's crime factions that no jurisdiction of the law names, by name: each as the law writes it, with its name in the game.
		std::vector<Choice> factionsWithoutJurisdiction;
		// New entries that the law's checks refused, in the law above as drafts the player completes, by path: why.
		std::map<std::string, std::string> drafts;
	};

	// The law and the installed definitions as the menu shows them: the definitions and what the law sets for each and names them in,
	// the entries of the law and the parts of each, with the choices the installed definitions and the law give. Driven by the law's
	// schema, so every part of the law is shown.
	class LawView
	{
	public:
		explicit LawView(std::shared_ptr<const Snapshot> a_snapshot, Translate a_translate = {});

		std::vector<Definition> Installed(std::string_view a_kind) const;
		Node Describe(std::string_view a_path) const;
		// A new entry at a_path: a_start, with what its schema requires.
		Json Template(std::string_view a_path, const Json& a_start = Json::object()) const;
		// The installed definitions at a_pointer, such as "/crimes", and the entries of the law, such as "/modifiers", with their labels and
		// titles; the installed crimes' tags; the statutes of every jurisdiction, each ID once.
		std::vector<Choice> DefinitionChoices(std::string_view a_pointer) const;
		std::vector<Choice> LawChoices(std::string_view a_pointer) const;
		std::vector<Choice> TagChoices() const;
		std::vector<Choice> StatuteChoices() const;
		// The game's crime factions that no jurisdiction names, its drafts' included.
		std::vector<Choice> FactionsWithoutJurisdiction() const;

	private:
		struct Shape;

		Shape ShapeAt(const std::vector<std::string>& a_tokens) const;
		std::vector<Choice> ChoicesFor(std::string_view a_rule, const Json& a_holder, const std::vector<std::string>& a_tokens, bool& a_closed) const;
		Field FieldOf(const Shape& a_shape, std::string a_key, std::string a_path, bool a_required, const Json& a_value, std::string_view a_rule, const Json& a_holder,
			const std::vector<std::string>& a_tokens) const;
		std::optional<Json> Default(const Field& a_field) const;
		std::string TitleOf(std::string_view a_section, std::string_view a_key) const;
		std::vector<Choice> NamedBy(std::string_view a_kind, std::string_view a_id) const;
		bool StatuteMatches(const Json& a_statute, std::string_view a_crime, const Json& a_definition) const;
		std::string Tr(const std::string& a_text) const;

		std::shared_ptr<const Snapshot> _snapshot;
		const Json& _law;
		const Json& _definitions;
		Translate _translate;
	};

	// The text a field shows, and the value an edit of it sends: nullopt and a_error if the text stands for none. Empty text
	// removes an optional field.
	std::string TextOf(const Field& a_field);
	std::optional<Json> ValueOf(const Field& a_field, std::string_view a_text, Words& a_error);

	// A new entry of a map whose names are the player's: the name it gets when it starts from a_choice, the choice's own name made
	// free; and why a_name can't name one, or none.
	std::string NameFor(const Node& a_map, std::string_view a_choice);
	Words NameError(const Node& a_map, std::string_view a_name);

	// JSON Pointers (RFC 6901).
	std::vector<std::string> SplitPath(std::string_view a_path);
	std::string JoinPath(const std::vector<std::string>& a_tokens);
	std::string Append(std::string_view a_path, std::string_view a_key);
	const Json* Find(const Json& a_root, std::string_view a_path);
	// Sets a_path in a_root, making the objects on the way; null removes it.
	void Put(Json& a_root, std::string_view a_path, const Json& a_value);
}
