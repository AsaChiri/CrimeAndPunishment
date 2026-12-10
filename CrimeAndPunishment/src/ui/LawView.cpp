// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/LawView.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <functional>
#include <ranges>
#include <regex>
#include <set>
#include <unordered_map>

extern const std::string_view kUiLawSchema;

namespace cnp::ui
{
	namespace
	{
		std::string Lower(std::string_view a_text)
		{
			std::string lower(a_text);
			std::ranges::transform(lower, lower.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
			return lower;
		}

		bool IEquals(std::string_view a_left, std::string_view a_right) { return Lower(a_left) == Lower(a_right); }

		bool Contains(const std::vector<std::string>& a_names, std::string_view a_name)
		{
			return std::ranges::any_of(a_names, [&](const auto& a_entry) { return IEquals(a_entry, a_name); });
		}

		// An object's key, an exact match first, as the core matches them.
		const Json* FindKey(const Json& a_object, std::string_view a_key)
		{
			if (!a_object.is_object()) {
				return nullptr;
			}
			if (const auto it = a_object.find(a_key); it != a_object.end()) {
				return &*it;
			}
			for (const auto& [key, value] : a_object.items()) {
				if (IEquals(key, a_key)) {
					return &value;
				}
			}
			return nullptr;
		}

		std::string StringOr(const Json* a_value, std::string a_fallback = {})
		{
			return a_value && a_value->is_string() ? a_value->get<std::string>() : std::move(a_fallback);
		}

		const Json& Schema()
		{
			static const Json schema = Json::parse(kUiLawSchema);
			return schema;
		}

		// A part of a JSON pointer, escaped.
		std::string PointerToken(std::string_view a_key)
		{
			std::string token;
			for (const char c : a_key) {
				if (c == '~') {
					token += "~0";
				} else if (c == '/') {
					token += "~1";
				} else {
					token += c;
				}
			}
			return token;
		}

		// The key of a schema's description in CnP's translation files: $CnP_law# and the JSON pointer of the schema that has it; ""
		// for a schema without one.
		std::string DescriptionOf(const Json& a_schema)
		{
			static const auto keys = [] {
				std::unordered_map<const Json*, std::string> found;
				const std::function<void(const Json&, const std::string&)> walk = [&](const Json& a_node, const std::string& a_pointer) {
					if (a_node.is_object()) {
						if (a_node.contains("description")) {
							found.emplace(&a_node, "$CnP_law#" + a_pointer);
						}
						for (const auto& [key, value] : a_node.items()) {
							walk(value, a_pointer + "/" + PointerToken(key));
						}
					} else if (a_node.is_array()) {
						for (std::size_t i = 0; i < a_node.size(); ++i) {
							walk(a_node[i], a_pointer + "/" + std::to_string(i));
						}
					}
				};
				walk(Schema(), "");
				return found;
			}();
			const auto found = keys.find(&a_schema);
			return found == keys.end() ? std::string() : found->second;
		}

		// A list of items of a kind; the law's lists of other text are conditions.
		Kind ListOf(Kind a_item)
		{
			switch (a_item) {
			case Kind::kId:
				return Kind::kIds;
			case Kind::kName:
				return Kind::kNames;
			case Kind::kForm:
				return Kind::kForms;
			default:
				return Kind::kConditions;
			}
		}

		// A string, by the name of the definition it was reached by.
		Kind StringKind(std::string_view a_ref)
		{
			using Named = std::pair<std::string_view, Kind>;
			static constexpr std::array kKinds{ Named{ "id", Kind::kId }, Named{ "name", Kind::kName }, Named{ "key", Kind::kName }, Named{ "form", Kind::kForm },
				Named{ "expression", Kind::kExpression } };
			const auto found = std::ranges::find(kKinds, a_ref, &Named::first);
			return found == kKinds.end() ? Kind::kText : found->second;
		}

		struct Resolved
		{
			Kind kind = Kind::kJson;
			const Json* schema = nullptr;
			std::string owner;
			std::string description;
			std::vector<std::string> options;
		};

		// What a schema stands for. a_ref is the name of the definition it was reached by; a_owner what the rules of its
		// properties begin with: the definition's name, or for an inline object, the owner of the place it is in.
		Resolved Resolve(const Json& a_schema, std::string_view a_ref, const std::string& a_owner)
		{
			Resolved result{ .schema = &a_schema, .owner = a_owner, .description = DescriptionOf(a_schema) };
			if (const auto ref = a_schema.find("$ref"); ref != a_schema.end() && ref->is_string()) {
				const auto name = ref->get<std::string>().substr(std::string_view("#/definitions/").size());
				auto inner = Resolve(Schema().at("definitions").at(name), name, name);
				if (!result.description.empty()) {
					inner.description = result.description;
				}
				return inner;
			}
			if (const auto anyOf = a_schema.find("anyOf"); anyOf != a_schema.end()) {
				std::vector<Resolved> options;
				for (const auto& option : *anyOf) {
					if (option.value("type", "") != "null") {
						options.push_back(Resolve(option, a_ref, a_owner));
					}
				}
				if (options.size() == 1) {
					if (!result.description.empty()) {
						options.front().description = result.description;
					}
					return options.front();
				}
				const auto has = [&](Kind a_kind) { return std::ranges::any_of(options, [&](const auto& a_option) { return a_option.kind == a_kind; }); };
				const bool named = std::ranges::any_of(options, [](const auto& a_option) { return !a_option.options.empty(); });
				if (has(Kind::kExpression) && named) {
					result.kind = Kind::kMerge;
				} else if (has(Kind::kExpression) && has(Kind::kNumber)) {
					result.kind = Kind::kTerm;
				}
				return result;
			}
			if (const auto options = a_schema.find("enum"); options != a_schema.end()) {
				result.kind = Kind::kName;
				for (const auto& option : *options) {
					result.options.push_back(option.get<std::string>());
				}
				return result;
			}
			const auto type = a_schema.find("type");
			if (type == a_schema.end()) {
				return result;
			}
			if (type->is_array()) {
				result.kind = Kind::kTerm;
				return result;
			}
			const auto name = type->get<std::string>();
			if (name == "object") {
				if (a_schema.contains("properties")) {
					result.kind = Kind::kObject;
				} else if (const auto values = a_schema.find("additionalProperties"); values != a_schema.end() && values->is_object()) {
					result.kind = Kind::kMap;
				}
			} else if (name == "array") {
				const auto items = a_schema.find("items");
				result.kind = ListOf(items == a_schema.end() ? Kind::kJson : Resolve(*items, "", a_owner).kind);
			} else if (name == "string") {
				result.kind = StringKind(a_ref);
			} else if (name == "number" || name == "integer") {
				result.kind = Kind::kNumber;
			} else if (name == "boolean") {
				result.kind = Kind::kTerm;
			}
			return result;
		}

		// Where the choices of a place come from. def: and law: are pointers into the installed definitions and the law;
		// {N} is the N-th name of the place's path, {name} the text its object holds under name.
		struct ChoiceRule
		{
			std::string_view rule;
			std::string_view source;
			bool closed = true;
		};

		constexpr std::array kChoiceRules{
			// The names of maps.
			ChoiceRule{ "law.encounters", "def:/encounters" },
			ChoiceRule{ "law.punishments", "def:/punishments" },
			ChoiceRule{ "encounter.responses", "def:/encounters/{1}/responses" },
			ChoiceRule{ "punishment.merge", "def:/punishments/{1}/params" },
			ChoiceRule{ "statutePunishment.params", "def:/punishments/{punishment}/params" },
			ChoiceRule{ "jurisdiction.presenterParams", "def:/presenters/{presenter}/params" },
			ChoiceRule{ "rule.params", "def:/encounters/{encounter}/params" },
			ChoiceRule{ "response.params", "def:/encounters/{1}/responses/{3}/params" },
			ChoiceRule{ "conversion.params", "def:/punishments/{to}/params" },
			ChoiceRule{ "effect.add.params", "def:/punishments/{punishment}/params" },
			// The values of properties.
			ChoiceRule{ "statutePunishment.punishment", "def:/punishments" },
			ChoiceRule{ "incidentMatch.crimes", "def:/crimes" },
			ChoiceRule{ "incidentMatch.tags", "tags", false },
			ChoiceRule{ "chargeMatch.crimes", "def:/crimes" },
			ChoiceRule{ "chargeMatch.tags", "tags", false },
			ChoiceRule{ "chargeMatch.statutes", "statutes" },
			ChoiceRule{ "ruleMatch.crimes", "def:/crimes" },
			ChoiceRule{ "ruleMatch.tags", "tags", false },
			ChoiceRule{ "ruleMatch.statutes", "law:/jurisdictions/{1}/statutes" },
			ChoiceRule{ "ruleMatch.punishments", "def:/punishments" },
			ChoiceRule{ "ruleMatch.due", "def:/punishments" },
			ChoiceRule{ "jurisdiction.presenter", "def:/presenters" },
			ChoiceRule{ "share.with", "law:/jurisdictions" },
			ChoiceRule{ "rule.encounter", "def:/encounters" },
			ChoiceRule{ "conversion.to", "def:/punishments" },
			ChoiceRule{ "conversion.partial", "def:/punishments/{1}/params" },
			ChoiceRule{ "effect.scale.punishment", "def:/punishments" },
			ChoiceRule{ "effect.scale.param", "def:/punishments/{punishment}/params" },
			ChoiceRule{ "effect.add.punishment", "def:/punishments" },
			ChoiceRule{ "effect.remove.punishment", "def:/punishments" },
		};

		std::string FormatNumber(double a_value)
		{
			return std::format("{}", a_value);
		}

		std::string Trim(std::string_view a_text)
		{
			const auto first = a_text.find_first_not_of(" \t\r\n");
			if (first == std::string_view::npos) {
				return {};
			}
			return std::string(a_text.substr(first, a_text.find_last_not_of(" \t\r\n") - first + 1));
		}

		std::optional<double> ParseNumber(std::string_view a_text)
		{
			double value = 0.0;
			const auto* end = a_text.data() + a_text.size();
			const auto [stop, error] = std::from_chars(a_text.data(), end, value);
			return error == std::errc() && stop == end ? std::optional(value) : std::nullopt;
		}

		bool IsList(Kind a_kind)
		{
			return a_kind == Kind::kIds || a_kind == Kind::kNames || a_kind == Kind::kForms || a_kind == Kind::kConditions;
		}
	}

	struct LawView::Shape
	{
		Kind kind = Kind::kJson;
		const Json* schema = nullptr;
		std::string owner;
		std::string rule;  // where it was reached: the owner of the place it is in, and its property, or .* for an entry
		std::string description;
		std::vector<std::string> options;

		static Shape Of(Resolved a_resolved, std::string a_rule)
		{
			return { .kind = a_resolved.kind,
				.schema = a_resolved.schema,
				.owner = std::move(a_resolved.owner),
				.rule = std::move(a_rule),
				.description = std::move(a_resolved.description),
				.options = std::move(a_resolved.options) };
		}
	};

	// ---- Paths ----

	std::vector<std::string> SplitPath(std::string_view a_path)
	{
		std::vector<std::string> tokens;
		if (a_path.empty()) {
			return tokens;
		}
		for (const auto part : std::views::split(a_path.substr(a_path.front() == '/' ? 1 : 0), '/')) {
			std::string token;
			const std::string_view raw(part.begin(), part.end());
			for (std::size_t i = 0; i < raw.size(); ++i) {
				if (raw[i] == '~' && i + 1 < raw.size() && (raw[i + 1] == '0' || raw[i + 1] == '1')) {
					token += raw[++i] == '0' ? '~' : '/';
				} else {
					token += raw[i];
				}
			}
			tokens.push_back(std::move(token));
		}
		return tokens;
	}

	std::string Append(std::string_view a_path, std::string_view a_key)
	{
		std::string path(a_path);
		path += '/';
		for (const char c : a_key) {
			if (c == '~') {
				path += "~0";
			} else if (c == '/') {
				path += "~1";
			} else {
				path += c;
			}
		}
		return path;
	}

	std::string JoinPath(const std::vector<std::string>& a_tokens)
	{
		std::string path;
		for (const auto& token : a_tokens) {
			path = Append(path, token);
		}
		return path;
	}

	void Put(Json& a_root, std::string_view a_path, const Json& a_value)
	{
		const auto tokens = SplitPath(a_path);
		if (tokens.empty()) {
			a_root = a_value.is_null() ? Json::object() : a_value;
			return;
		}
		Json* parent = &a_root;
		for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
			if (!parent->is_object()) {
				*parent = Json::object();
			}
			parent = &(*parent)[tokens[i]];
		}
		if (!parent->is_object()) {
			*parent = Json::object();
		}
		if (a_value.is_null()) {
			parent->erase(tokens.back());
		} else {
			(*parent)[tokens.back()] = a_value;
		}
	}

	const Json* Find(const Json& a_root, std::string_view a_path)
	{
		const Json* value = &a_root;
		for (const auto& token : SplitPath(a_path)) {
			value = FindKey(*value, token);
			if (!value) {
				return nullptr;
			}
		}
		return value;
	}

	// ---- The view ----

	LawView::LawView(std::shared_ptr<const Snapshot> a_snapshot, Translate a_translate) :
		_snapshot(std::move(a_snapshot)),
		_law(_snapshot->law),
		_definitions(_snapshot->definitions),
		_translate(std::move(a_translate))
	{}

	std::string LawView::Tr(const std::string& a_text) const
	{
		return _translate && a_text.starts_with('$') ? _translate(a_text) : a_text;
	}

	LawView::Shape LawView::ShapeAt(const std::vector<std::string>& a_tokens) const
	{
		Shape shape{ .kind = Kind::kObject, .schema = &Schema(), .owner = "law", .rule = "law" };
		for (const auto& token : a_tokens) {
			if (shape.kind == Kind::kObject) {
				const auto* property = FindKey(shape.schema->at("properties"), token);
				if (!property) {
					return {};
				}
				const auto rule = shape.owner + "." + token;
				shape = Shape::Of(Resolve(*property, "", rule), rule);
			} else if (shape.kind == Kind::kMap) {
				const auto rule = shape.rule + ".*";
				shape = Shape::Of(Resolve(shape.schema->at("additionalProperties"), "", rule), rule);
			} else {
				return {};
			}
		}
		return shape;
	}

	std::vector<Choice> LawView::DefinitionChoices(std::string_view a_pointer) const
	{
		std::vector<Choice> choices;
		const auto* definitions = Find(_definitions, a_pointer);
		if (!definitions || !definitions->is_object()) {
			return choices;
		}
		for (const auto& [id, definition] : definitions->items()) {
			if (definition.is_string()) {  // a parameter, by its type
				choices.push_back({ .id = id, .label = id, .description = definition.get<std::string>() });
				continue;
			}
			const auto* label = FindKey(definition, "label");
			choices.push_back({ .id = id,
				.label = Tr(StringOr(label ? label : FindKey(definition, "title"), id)),
				.description = Tr(StringOr(FindKey(definition, "description"))) });
		}
		return choices;
	}

	std::vector<Choice> LawView::LawChoices(std::string_view a_pointer) const
	{
		std::vector<Choice> choices;
		if (const auto* entries = Find(_law, a_pointer); entries && entries->is_object()) {
			const auto section = SplitPath(a_pointer);
			for (const auto& [id, entry] : entries->items()) {
				const auto title = section.size() == 1 ? TitleOf(section.front(), id) : Tr(StringOr(FindKey(entry, "title")));
				choices.push_back({ .id = id, .label = title.empty() ? id : title });
			}
		}
		return choices;
	}

	std::vector<Choice> LawView::StatuteChoices() const
	{
		std::vector<Choice> choices;
		if (const auto* jurisdictions = FindKey(_law, "jurisdictions"); jurisdictions && jurisdictions->is_object()) {
			for (const auto& [key, jurisdiction] : jurisdictions->items()) {
				for (auto& choice : LawChoices(Append(Append("/jurisdictions", key), "statutes"))) {
					if (std::ranges::none_of(choices, [&](const Choice& a_known) { return IEquals(a_known.id, choice.id); })) {
						choices.push_back(std::move(choice));
					}
				}
			}
		}
		std::ranges::sort(choices, {}, &Choice::id);
		return choices;
	}

	std::vector<Choice> LawView::TagChoices() const
	{
		std::set<std::string> tags;
		if (const auto* crimes = FindKey(_definitions, "crimes"); crimes && crimes->is_object()) {
			for (const auto& [id, crime] : crimes->items()) {
				if (const auto* list = FindKey(crime, "tags"); list && list->is_array()) {
					for (const auto& tag : *list) {
						tags.insert(Lower(tag.get<std::string>()));
					}
				}
			}
		}
		std::vector<Choice> choices;
		choices.reserve(tags.size());
		for (const auto& tag : tags) {
			choices.push_back({ .id = tag, .label = tag });
		}
		return choices;
	}

	std::vector<Choice> LawView::FactionsWithoutJurisdiction() const
	{
		auto factions = _snapshot->factionsWithoutJurisdiction;
		if (const auto* jurisdictions = FindKey(_law, "jurisdictions"); jurisdictions && jurisdictions->is_object()) {
			for (const auto& jurisdiction : *jurisdictions) {
				if (const auto* faction = FindKey(jurisdiction, "faction"); faction && faction->is_string()) {
					std::erase_if(factions, [&](const Choice& a_faction) { return IEquals(a_faction.id, faction->get<std::string>()); });
				}
			}
		}
		return factions;
	}

	std::vector<Choice> LawView::ChoicesFor(std::string_view a_rule, const Json& a_holder, const std::vector<std::string>& a_tokens, bool& a_closed) const
	{
		const auto rule = std::ranges::find(kChoiceRules, a_rule, &ChoiceRule::rule);
		if (rule == kChoiceRules.end()) {
			return {};
		}
		a_closed = rule->closed;
		if (rule->source == "tags") {
			return TagChoices();
		}
		if (rule->source == "statutes") {
			return StatuteChoices();
		}
		// Fill in {N} and {name}.
		std::string source;
		for (std::size_t i = 0; i < rule->source.size(); ++i) {
			if (rule->source[i] != '{') {
				source += rule->source[i];
				continue;
			}
			const auto end = rule->source.find('}', i);
			const auto name = rule->source.substr(i + 1, end - i - 1);
			std::size_t index = 0;
			std::string value;
			if (std::from_chars(name.data(), name.data() + name.size(), index).ec == std::errc()) {
				value = index < a_tokens.size() ? a_tokens[index] : std::string();
			} else {
				value = StringOr(FindKey(a_holder, name));
			}
			if (value.empty()) {
				return {};
			}
			source += Append("", value).substr(1);
			i = end;
		}
		return source.starts_with("def:") ? DefinitionChoices(std::string_view(source).substr(4)) : LawChoices(std::string_view(source).substr(4));
	}

	Field LawView::FieldOf(const Shape& a_shape, std::string a_key, std::string a_path, bool a_required, const Json& a_value, std::string_view a_rule,
		const Json& a_holder, const std::vector<std::string>& a_tokens) const
	{
		Field field{ .key = std::move(a_key),
			.path = std::move(a_path),
			.kind = a_shape.kind,
			.required = a_required,
			.value = a_value,
			.description = Tr(a_shape.description) };
		if (!a_shape.options.empty()) {
			for (const auto& option : a_shape.options) {
				field.choices.push_back({ .id = option, .label = option });
			}
			field.closed = true;
		} else if (a_shape.kind == Kind::kId || a_shape.kind == Kind::kIds || a_shape.kind == Kind::kName || a_shape.kind == Kind::kNames) {
			field.choices = ChoicesFor(a_rule, a_holder, a_tokens, field.closed);
		}
		return field;
	}

	Node LawView::Describe(std::string_view a_path) const
	{
		const auto tokens = SplitPath(a_path);
		const auto shape = ShapeAt(tokens);
		const auto* value = Find(_law, a_path);
		Node node{ .path = std::string(a_path), .kind = shape.kind, .value = value ? *value : Json() };
		const auto childTokens = [&](const std::string& a_key) {
			auto child = tokens;
			child.push_back(a_key);
			return child;
		};
		if (shape.kind == Kind::kObject) {
			const auto& required = shape.schema->contains("required") ? shape.schema->at("required") : Json::array();
			for (const auto& [key, property] : shape.schema->at("properties").items()) {
				if (key == "$schema") {
					continue;
				}
				const auto rule = shape.owner + "." + key;
				const auto* current = FindKey(node.value, key);
				const bool isRequired = std::ranges::find(required, Json(key)) != required.end();
				node.fields.push_back(FieldOf(Shape::Of(Resolve(property, "", rule), rule), key, Append(a_path, key), isRequired, current ? *current : Json(),
					rule, node.value, childTokens(key)));
			}
		} else if (shape.kind == Kind::kMap) {
			const auto entryRule = shape.rule + ".*";
			const auto entry = Shape::Of(Resolve(shape.schema->at("additionalProperties"), "", entryRule), entryRule);
			if (const auto names = shape.schema->find("propertyNames"); names != shape.schema->end()) {
				node.names = Resolve(*names, "", entryRule).kind == Kind::kId ? Kind::kId : Kind::kName;
			}
			auto parent = tokens;
			if (!parent.empty()) {
				parent.pop_back();
			}
			const auto* holder = Find(_law, JoinPath(parent));
			const auto names = ChoicesFor(shape.rule, holder ? *holder : Json(), tokens, node.closed);
			for (const auto& name : names) {
				if (!FindKey(node.value, name.id)) {
					node.addable.push_back(name);
				}
			}
			// A map of entries the player names inside an entry: a new one starts from the first part it requires that names a
			// definition or an entry of the law.
			if (names.empty() && node.names == Kind::kName && entry.kind == Kind::kObject && entry.schema->contains("required")) {
				for (const auto& key : entry.schema->at("required")) {
					const auto name = key.get<std::string>();
					const auto rule = entry.owner + "." + name;
					auto child = childTokens("");
					child.push_back(name);
					const auto field =
						FieldOf(Shape::Of(Resolve(entry.schema->at("properties").at(name), "", rule), rule), name, "", true, Json(), rule, Json::object(), child);
					if (field.closed && !field.choices.empty() && (field.kind == Kind::kId || field.kind == Kind::kIds)) {
						node.chosenBy = field;
						break;
					}
				}
			}
			// Each entry, titled by what its name names, by what it was chosen as, or by its own title.
			if (node.value.is_object()) {
				for (const auto& [key, item] : node.value.items()) {
					auto field = FieldOf(entry, key, Append(a_path, key), false, item, entryRule, node.value, childTokens(key));
					if (const auto named = std::ranges::find_if(names, [&](const auto& a_name) { return IEquals(a_name.id, key); }); named != names.end()) {
						field.label = named->label;
						field.description = named->description;
					} else if (const auto* chosen = node.chosenBy ? FindKey(item, node.chosenBy->key) : nullptr) {
						field.label = chosen->is_string() ? chosen->get<std::string>() : chosen->dump();
					} else if (tokens.size() == 1) {
						field.label = TitleOf(tokens.front(), key);
					} else if (const auto* title = FindKey(item, "title"); title && title->is_string()) {
						field.label = Tr(title->get<std::string>());
					}
					if (const auto draft = _snapshot->drafts.find(field.path); draft != _snapshot->drafts.end()) {
						field.draft = draft->second;
					}
					node.fields.push_back(std::move(field));
				}
			}
		}
		return node;
	}

	std::optional<Json> LawView::Default(const Field& a_field) const
	{
		const auto first = a_field.choices.empty() ? std::optional<std::string>() : a_field.choices.front().id;
		switch (a_field.kind) {
		case Kind::kNumber:
		case Kind::kTerm:
			return Json(0);
		case Kind::kObject:
		case Kind::kMap:
		case Kind::kJson:
			return Template(a_field.path);
		case Kind::kIds:
		case Kind::kNames:
			return first ? Json::array({ *first }) : Json::array();
		case Kind::kForms:
		case Kind::kConditions:
			return Json::array();
		case Kind::kExpression:
			return Json("=1");
		case Kind::kMerge:
			return Json("sum");
		case Kind::kText:
			// The name of the entry it is in.
			return Json(SplitPath(a_field.path).size() > 1 ? SplitPath(a_field.path).rbegin()[1] : std::string());
		case Kind::kId:
		case Kind::kName:
			return first ? std::optional(Json(*first)) : std::nullopt;
		default:
			return std::nullopt;  // a form has none
		}
	}

	Json LawView::Template(std::string_view a_path, const Json& a_start) const
	{
		const auto tokens = SplitPath(a_path);
		const auto shape = ShapeAt(tokens);
		switch (shape.kind) {
		case Kind::kObject:
			{
				Json value = a_start.is_object() ? a_start : Json::object();
				const auto& properties = shape.schema->at("properties");
				const auto fieldOf = [&](const std::string& a_name) {
					const auto rule = shape.owner + "." + a_name;
					auto child = tokens;
					child.push_back(a_name);
					return FieldOf(Shape::Of(Resolve(properties.at(a_name), "", rule), rule), a_name, Append(a_path, a_name), true, Json(), rule, value, child);
				};
				if (shape.schema->contains("required")) {
					for (const auto& key : shape.schema->at("required")) {
						const auto name = key.get<std::string>();
						if (!value.contains(name)) {
							if (auto initial = Default(fieldOf(name))) {
								value[name] = std::move(*initial);
							}
						}
					}
				}
				// One that needs some part, but none in particular: the first that has a default.
				const auto least = shape.schema->value("minProperties", std::size_t(0));
				for (const auto& [name, property] : properties.items()) {
					if (value.size() >= least) {
						break;
					}
					if (!value.contains(name)) {
						if (auto initial = Default(fieldOf(name))) {
							value[name] = std::move(*initial);
						}
					}
				}
				return value;
			}
		case Kind::kNumber:
		case Kind::kTerm:
			return 0;
		case Kind::kMerge:
			return "sum";
		case Kind::kMap:
		case Kind::kJson:
			return Json::object();
		default:
			return IsList(shape.kind) ? Json::array() : Json("");
		}
	}

	std::string LawView::TitleOf(std::string_view a_section, std::string_view a_key) const
	{
		const auto* entry = Find(_law, Append(Append("", a_section), a_key));
		if (a_section == "modifiers") {
			return Tr(StringOr(FindKey(entry ? *entry : Json(), "label")));
		}
		if (a_section == "crimes" || a_section == "encounters" || a_section == "punishments" || a_section == "presenters") {
			const auto* definition = Find(_definitions, Append(Append("", a_section), a_key));
			return Tr(StringOr(definition ? FindKey(*definition, "title") : nullptr));
		}
		return {};
	}

	std::vector<Definition> LawView::Installed(std::string_view a_kind) const
	{
		const auto paramsOf = [](const Json& a_definition, std::string_view a_key) {
			std::vector<Choice> params;
			if (const auto* list = FindKey(a_definition, a_key); list && list->is_object()) {
				for (const auto& [name, type] : list->items()) {
					params.push_back({ .id = name, .label = name, .description = type.is_string() ? type.get<std::string>() : std::string() });
				}
			}
			return params;
		};
		std::vector<Definition> definitions;
		const auto* installed = FindKey(_definitions, a_kind);
		if (!installed || !installed->is_object()) {
			return definitions;
		}
		for (const auto& [id, json] : installed->items()) {
			const auto path = Append(Append("", a_kind), id);
			Definition definition{ .id = id,
				.label = Tr(StringOr(FindKey(json, "title"), id)),
				.params = paramsOf(json, a_kind == "crimes" ? "fields" : "params"),
				.usedBy = NamedBy(a_kind, id) };
			if (a_kind == "crimes") {
				const auto* off = Find(_law, Append(path, "off"));
				definition.on =
					Switch{ .path = path, .on = !(off && off->is_boolean() && off->get<bool>()), .turnOn = Json(), .turnOff = Json{ { "off", true } } };
				if (const auto* tags = FindKey(json, "tags"); tags && tags->is_array()) {
					for (const auto& tag : *tags) {
						definition.tags.push_back(tag.get<std::string>());
					}
				}
			}
			if (const auto* responses = FindKey(json, "responses"); a_kind == "encounters" && responses && responses->is_object()) {
				for (const auto& [responseId, response] : responses->items()) {
					const auto offered = Append(Append(path, "responses"), responseId);
					definition.responses.push_back({ .id = responseId,
						.label = Tr(StringOr(FindKey(response, "label"), responseId)),
						.description = Tr(StringOr(FindKey(response, "description"))),
						.on = Switch{ .path = offered, .on = Find(_law, offered) != nullptr, .turnOn = Json::object(), .turnOff = Json() },
						.params = paramsOf(response, "params") });
				}
			}
			definitions.push_back(std::move(definition));
		}
		return definitions;
	}

	std::vector<Choice> LawView::NamedBy(std::string_view a_kind, std::string_view a_id) const
	{
		std::vector<Choice> named;
		const auto entriesOf = [](const Json& a_holder, std::string_view a_part) -> const Json& {
			static const Json kNone = Json::object();
			const auto* found = FindKey(a_holder, a_part);
			return found && found->is_object() ? *found : kNone;
		};
		const auto names = [&](const Json& a_entry, std::string_view a_key) { return IEquals(StringOr(FindKey(a_entry, a_key)), a_id); };
		// One item per jurisdiction: the entries of its part a_part that a_picks, by their titles or keys.
		const auto byJurisdiction = [&](std::string_view a_part, const auto& a_picks) {
			for (const auto& [key, jurisdiction] : entriesOf(_law, "jurisdictions").items()) {
				std::string picked;
				for (const auto& [entryKey, entry] : entriesOf(jurisdiction, a_part).items()) {
					if (a_picks(entry)) {
						const auto title = Tr(StringOr(FindKey(entry, "title")));
						picked += (picked.empty() ? "" : ", ") + (title.empty() ? entryKey : title);
					}
				}
				if (!picked.empty()) {
					named.push_back({ .id = Append(Append("/jurisdictions", key), a_part), .label = Fill(Tr("$CnP_Labeled"), { key, picked }) });
				}
			}
		};
		if (a_kind == "crimes") {
			const auto* definition = Find(_definitions, Append("/crimes", a_id));
			byJurisdiction("statutes", [&](const Json& a_statute) { return StatuteMatches(a_statute, a_id, definition ? *definition : Json()); });
		} else if (a_kind == "punishments") {
			// The statutes that give it, the conversions into it, and the modifiers that add it.
			byJurisdiction("statutes", [&](const Json& a_statute) {
				const auto* punishments = FindKey(a_statute, "punishments");
				return punishments && punishments->is_object() && std::ranges::any_of(*punishments, [&](const Json& a_item) { return names(a_item, "punishment"); });
			});
			for (const auto& [key, punishment] : entriesOf(_law, "punishments").items()) {
				for (const auto& [conversion, item] : entriesOf(punishment, "conversions").items()) {
					if (names(item, "to")) {
						named.push_back({ .id = Append(Append(Append("/punishments", key), "conversions"), conversion), .label = Fill(Tr("$CnP_ConvertedBy"), { key, conversion }) });
					}
				}
			}
			for (const auto& [key, modifier] : entriesOf(_law, "modifiers").items()) {
				for (const auto& [effect, item] : entriesOf(modifier, "effects").items()) {
					if (const auto* added = FindKey(item, "add"); added && names(*added, "punishment")) {
						named.push_back({ .id = Append(Append(Append("/modifiers", key), "effects"), effect), .label = Fill(Tr("$CnP_AddedBy"), { key, effect }) });
					}
				}
			}
		} else if (a_kind == "encounters") {
			// The rules that start it.
			byJurisdiction("enforcement", [&](const Json& a_rule) { return names(a_rule, "encounter"); });
		} else if (a_kind == "presenters") {
			for (const auto& [key, jurisdiction] : entriesOf(_law, "jurisdictions").items()) {
				if (names(jurisdiction, "presenter")) {
					named.push_back({ .id = Append("/jurisdictions", key), .label = key });
				}
			}
		}
		return named;
	}

	bool LawView::StatuteMatches(const Json& a_statute, std::string_view a_crime, const Json& a_definition) const
	{
		const auto* match = FindKey(a_statute, "match");
		if (!match) {
			return true;
		}
		std::vector<std::string> tags;
		if (const auto* list = FindKey(a_definition, "tags"); list && list->is_array()) {
			for (const auto& tag : *list) {
				tags.push_back(tag.get<std::string>());
			}
		}
		const auto lists = [&](std::string_view a_key, const auto& a_test) {
			const auto* list = FindKey(*match, a_key);
			return list && list->is_array() && std::ranges::any_of(*list, [&](const Json& a_name) { return a_name.is_string() && a_test(a_name.get<std::string>()); });
		};
		return lists("crimes", [&](const std::string& a_name) { return IEquals(a_name, a_crime); }) ||
			   lists("tags", [&](const std::string& a_name) { return Contains(tags, a_name); });
	}

	// ---- New entries ----

	std::string NameFor(const Node& a_map, std::string_view a_choice)
	{
		const auto colon = a_choice.find(':');
		std::string name(colon == std::string_view::npos ? a_choice : a_choice.substr(colon + 1));
		for (auto& c : name) {
			if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') {
				c = '_';
			}
		}
		if (name.empty() || std::isdigit(static_cast<unsigned char>(name.front()))) {
			name.insert(name.begin(), '_');
		}
		auto free = name;
		for (int n = 2; FindKey(a_map.value, free); ++n) {
			free = name + "_" + std::to_string(n);
		}
		return free;
	}

	Words NameError(const Node& a_map, std::string_view a_name)
	{
		static const std::regex kId("^[A-Za-z0-9_.-]+:[A-Za-z0-9_.-]+$");
		static const std::regex kPlain("^[A-Za-z_][A-Za-z0-9_]*$");
		const std::string name(a_name);
		if (name.empty()) {
			return { "$CnP_Error_NeedsName" };
		}
		if (a_map.names == Kind::kId && !std::regex_match(name, kId)) {
			return { "$CnP_Error_NameId", { "my:" + std::regex_replace(name, std::regex("[^A-Za-z0-9_.-]"), "_") } };
		}
		if (a_map.names != Kind::kId && !std::regex_match(name, kPlain) && !std::regex_match(name, kId)) {
			return { "$CnP_Error_NamePlain" };
		}
		if (FindKey(a_map.value, name)) {
			return { "$CnP_Error_NameTaken", { name } };
		}
		return {};
	}

	// ---- Fields ----

	std::string TextOf(const Field& a_field)
	{
		const auto& value = a_field.value;
		if (value.is_null()) {
			return {};
		}
		if (value.is_string()) {
			return value.get<std::string>();
		}
		if (value.is_number()) {
			return FormatNumber(value.get<double>());
		}
		if (value.is_boolean()) {
			return value.get<bool>() ? "true" : "false";
		}
		if (IsList(a_field.kind) && value.is_array()) {
			std::string text;
			for (const auto& item : value) {
				text += (text.empty() ? "" : "\n") + (item.is_string() ? item.get<std::string>() : item.dump());
			}
			return text;
		}
		return value.dump(2);
	}

	std::optional<Json> ValueOf(const Field& a_field, std::string_view a_text, Words& a_error)
	{
		const auto text = Trim(a_text);
		if (text.empty() && !a_field.required) {
			return Json();
		}
		switch (a_field.kind) {
		case Kind::kNumber:
			if (const auto number = ParseNumber(text)) {
				return Json(*number);
			}
			a_error = { "$CnP_Error_NotANumber", { text } };
			return std::nullopt;
		case Kind::kTerm:
			if (text == "true" || text == "false") {
				return Json(text == "true");
			}
			if (const auto number = ParseNumber(text)) {
				return Json(*number);
			}
			return Json(text);
		case Kind::kIds:
		case Kind::kNames:
		case Kind::kForms:
		case Kind::kConditions:
			{
				Json list = Json::array();
				for (const auto line : std::views::split(std::string_view(a_text), '\n')) {
					if (auto item = Trim(std::string_view(line.begin(), line.end())); !item.empty()) {
						list.push_back(std::move(item));
					}
				}
				return list;
			}
		case Kind::kObject:
		case Kind::kMap:
		case Kind::kJson:
			{
				auto parsed = Json::parse(text, nullptr, false, true);
				if (parsed.is_discarded()) {
					a_error = { "$CnP_Error_TextNotJson" };
					return std::nullopt;
				}
				return parsed;
			}
		default:
			return Json(text);
		}
	}
}
