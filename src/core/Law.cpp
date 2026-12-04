// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Law.h"

#include "core/JsonUtil.h"
#include "core/Schema.h"

namespace cnp
{
	namespace
	{
		bool Contains(const std::vector<Id>& a_list, const Id& a_id)
		{
			return std::ranges::find(a_list, a_id) != a_list.end();
		}

		bool Intersects(const std::vector<Id>& a_list, const std::vector<Id>& a_other)
		{
			return std::ranges::any_of(a_list, [&](const Id& a_id) { return Contains(a_other, a_id); });
		}

		std::vector<Id> Ids(const Json* a_array)
		{
			std::vector<Id> result;
			if (a_array && a_array->is_array()) {
				for (const auto& item : *a_array) {
					if (item.is_string()) {
						result.push_back(Lower(item.get<std::string>()));
					}
				}
			}
			return result;
		}

		std::string String(const Json& a_object, std::string_view a_key)
		{
			const auto* value = json::FindKey(a_object, a_key);
			return value && value->is_string() ? value->get<std::string>() : std::string();
		}

		// A form created in play belongs to one save, not to a plugin.
		bool CreatedInPlay(FormID a_form)
		{
			return (a_form >> 24) == 0xFF;
		}

		double Number(const Json& a_object, std::string_view a_key, double a_default = 0.0)
		{
			const auto* value = json::FindKey(a_object, a_key);
			return value && value->is_number() ? value->get<double>() : a_default;
		}

		class Compiler
		{
		public:
			Compiler(const Json& a_law, const Definitions& a_definitions, const IGame& a_game, Problems& a_errors, CompiledLaw& a_result) :
				_law(a_law),
				_definitions(a_definitions),
				_game(a_game),
				_errors(a_errors),
				_result(a_result)
			{
				// A field or param is text if an installed definition declares it so.
				_isText = [this](std::string_view a_prefix, std::string_view a_name) {
					const auto name = Lower(a_name);
					if (a_prefix == "incident" || a_prefix == "charge") {
						return std::ranges::any_of(_definitions.Crimes(), [&](const auto& a_crime) {
							return std::ranges::any_of(a_crime.second.fields, [&](const auto& a_field) { return a_field.first == name && a_field.second == ValueType::kString; });
						});
					}
					return std::ranges::any_of(_definitions.Punishments(), [&](const auto& a_punishment) {
						const auto* param = FindParam(a_punishment.second.params, name);
						return param && param->type == ValueType::kString;
					});
				};
			}

			void Run()
			{
				CompileCodes();
				CompileJurisdictions();
				CompileEnforcement();
				CompileEncounters();
				CompileModifiers();
				CompilePunishments();
				// What the requirements of the punishments the law uses name.
				for (const auto& id : std::set<Id>(_usedPunishments)) {
					bool failed = false;
					for (const auto& name : _definitions.Punishment(id)->requirementNames) {
						Resolve(name, "/punishments/" + id + "/requires", failed);
					}
				}
			}

		private:
			const Json& Section(std::string_view a_name)
			{
				static const Json empty = Json::object();
				const auto* section = json::FindKey(_law, a_name);
				return section && section->is_object() ? *section : empty;
			}

			void Error(const std::string& a_where, const std::string& a_what) { _errors.push_back({ a_where, a_what }); }
			const EncounterDef* Encounter(const Id& a_id) const { return _definitions.Encounter(a_id); }

			const PunishmentDef* Punishment(const Id& a_id)
			{
				const auto* definition = _definitions.Punishment(a_id);
				if (definition) {
					_usedPunishments.insert(definition->id);
				}
				return definition;
			}

			const PresenterDef* Presenter(const Id& a_id) const { return _definitions.Presenter(a_id); }

			std::shared_ptr<const Expression> CompileExpression(const Json& a_value, Place a_place, const std::string& a_where, bool& a_failed)
			{
				if (!a_value.is_string()) {
					return nullptr;
				}
				const auto text = a_value.get<std::string>();
				if (!text.starts_with('=')) {
					return nullptr;
				}
				std::string error;
				std::vector<ExprReference> references;
				auto expression = Expression::Compile(std::string_view(text).substr(1), a_place, error, references, _isText);
				if (!expression) {
					Error(a_where, error);
					a_failed = true;
					return nullptr;
				}
				for (const auto& reference : references) {
					Resolve(reference, a_where, a_failed);
				}
				return expression;
			}

			// A name an expression passes to a built-in function. Crimes, statutes and punishments have a namespace; tags don't.
			void Resolve(const ExprReference& a_reference, const std::string& a_where, bool& a_failed)
			{
				using Kind = ExprReference::Kind;
				const auto& text = a_reference.text;
				const auto id = Lower(text);
				const bool named = id.find(':') != std::string::npos;
				auto fail = [&](const std::string& a_what) {
					Error(a_where, a_what);
					a_failed = true;
				};

				switch (a_reference.kind) {
				case Kind::kForm:
					if (const FormID form = _game.ResolveForm(text); !form) {
						fail("form '" + text + "' isn't loaded");
					} else if (CreatedInPlay(form)) {
						fail("form '" + text + "' was created in play");
					}
					break;
				case Kind::kJurisdiction:
					if (!json::FindKey(Section("jurisdictions"), id)) {
						fail("jurisdiction '" + text + "' isn't in the law");
					}
					break;
				case Kind::kPunishment:
					if (!Punishment(id)) {
						fail("punishment '" + text + "' isn't installed");
					}
					break;
				case Kind::kParam:
					if (const auto* definition = Punishment(id); !definition) {
						fail("punishment '" + text + "' isn't installed");
					} else if (!a_reference.param.empty() && !definition->Param(Lower(a_reference.param))) {
						fail("punishment '" + text + "' has no parameter '" + a_reference.param + "'");
					}
					break;
				case Kind::kName:
					// Without a colon a tag; with one a crime if one is installed, otherwise a statute.
					if (named && !_definitions.Crime(id) && !json::FindKey(Section("statutes"), id)) {
						fail("'" + text + "' is neither an installed crime nor a statute of the law");
					}
					break;
				case Kind::kLogged:
					if (!Encounter(id) && !std::ranges::any_of(_definitions.Encounters(), [&](const auto& a_entry) {
							return a_entry.second.Response(id) && Encounter(a_entry.first);
						})) {
						fail("'" + text + "' is neither an installed encounter nor a response of one");
					}
					break;
				case Kind::kCountedFrom:
					if (id != "sentence" && id != "report") {
						fail("the record counts from 'sentence' or 'report', not '" + text + "'");
					}
					break;
				case Kind::kOpenFrom:
					if (id != "report" && id != "known") {
						fail("incidents counts from 'report' or 'known', not '" + text + "'");
					}
					break;
				}
			}

			Condition CompileCondition(const Json& a_entry, Place a_place, const std::string& a_where, bool& a_failed)
			{
				Condition condition;
				if (const auto* when = json::FindKey(a_entry, "when")) {
					// A code's changes to a statute are merged before they are compiled; here the merged entry is checked too.
					if (!when->is_string() || !when->get<std::string>().starts_with('=')) {
						Error(a_where + "/when", "takes an expression, starting with '='");
						a_failed = true;
					} else {
						condition.when = CompileExpression(*when, a_place, a_where + "/when", a_failed);
					}
				}
				if (const auto* list = json::FindKey(a_entry, "conditions"); list && list->is_array() && !list->empty()) {
					std::vector<std::string> texts;
					for (const auto& item : *list) {
						texts.push_back(item.get<std::string>());
					}
					std::string error;
					condition.conditions = _game.CompileConditions(texts, error);
					if (!condition.conditions) {
						Error(a_where + "/conditions", error.empty() ? "the conditions don't parse" : error);
						a_failed = true;
					}
				}
				return condition;
			}

			FormID ResolveForm(const Json& a_value, const std::string& a_where, bool& a_failed)
			{
				if (!a_value.is_string()) {
					return 0;
				}
				const auto text = a_value.get<std::string>();
				const FormID form = _game.ResolveForm(text);
				if (!form) {
					Error(a_where, "form '" + text + "' isn't loaded");
					a_failed = true;
				} else if (CreatedInPlay(form)) {
					Error(a_where, "form '" + text + "' was created in play");
					a_failed = true;
					return 0;
				}
				return form;
			}

			Term CompileTerm(const Json& a_value, std::optional<ValueType> a_type, Place a_place, const std::string& a_where, bool& a_failed)
			{
				Term term;
				const bool text = a_value.is_string() && !a_value.get<std::string>().starts_with('=');
				const bool numeric = a_type == ValueType::kInt || a_type == ValueType::kFloat || a_type == ValueType::kBool;
				if ((numeric && text) || (a_type == ValueType::kForm && !a_value.is_string()) ||
					(a_type == ValueType::kString && !a_value.is_string())) {
					const char* wanted = numeric ? "a number or an expression" : "a text or an expression";
					Error(a_where, "takes " + std::string(wanted));
					a_failed = true;
					return term;
				}
				if (a_value.is_boolean()) {
					term.literal = a_value.get<bool>() ? 1.0 : 0.0;
				} else if (a_value.is_number()) {
					term.literal = a_value.get<double>();
				} else if (a_value.is_string()) {
					if (!text) {
						term.expression = CompileExpression(a_value, a_place, a_where, a_failed);
					} else if (a_type == ValueType::kForm) {
						term.literal = static_cast<double>(ResolveForm(a_value, a_where, a_failed));
					} else {
						term.literal = a_value.get<std::string>();
					}
				}
				return term;
			}

			// Values for the params a definition declares; a_owner names it in errors, such as "the punishment 'skyrim:fine'".
			// Without a definition, the types aren't known.
			Terms CompileParams(const Json* a_params, const ParamDefs* a_declared, const std::string& a_owner, Place a_place, const std::string& a_where, bool& a_failed)
			{
				Terms terms;
				if (!a_params || !a_params->is_object()) {
					return terms;
				}
				for (const auto& [name, value] : a_params->items()) {
					const auto where = a_where + "/" + name;
					std::optional<ValueType> type;
					if (a_declared) {
						const auto* param = FindParam(*a_declared, name);
						if (!param) {
							Error(where, a_owner + " has no parameter '" + name + "'");
							a_failed = true;
							continue;
						}
						type = param->type;
					}
					terms.emplace_back(Lower(name), CompileTerm(value, type, a_place, where, a_failed));
				}
				return terms;
			}

			Terms CompileParams(const Json* a_params, const PunishmentDef* a_definition, Place a_place, const std::string& a_where, bool& a_failed)
			{
				return CompileParams(a_params, a_definition ? &a_definition->params : nullptr, a_definition ? "the punishment '" + a_definition->id + "'" : std::string(),
					a_place, a_where, a_failed);
			}

			Match CompileMatch(const Json* a_match, const std::string& a_where)
			{
				Match match;
				if (!a_match || !a_match->is_object()) {
					return match;
				}
				match.crimes = Ids(json::FindKey(*a_match, "crimes"));
				match.tags = Ids(json::FindKey(*a_match, "tags"));
				match.statutes = Ids(json::FindKey(*a_match, "statutes"));
				match.punishments = Ids(json::FindKey(*a_match, "punishments"));
				match.due = Ids(json::FindKey(*a_match, "due"));
				for (const auto& crime : match.crimes) {
					if (!_definitions.Crime(crime)) {
						Error(a_where + "/crimes", "crime '" + crime + "' isn't installed");
					}
				}
				for (const auto& statute : match.statutes) {
					if (!json::FindKey(Section("statutes"), statute)) {
						Error(a_where + "/statutes", "statute '" + statute + "' isn't in the law");
					}
				}
				for (const auto& [list, ids] : { std::pair{ "/punishments", &match.punishments }, std::pair{ "/due", &match.due } }) {
					for (const auto& punishment : *ids) {
						if (!Punishment(punishment)) {
							Error(a_where + list, "punishment '" + punishment + "' isn't installed");
						}
					}
				}
				return match;
			}

			// ---- Statutes and codes ----

			std::shared_ptr<const Statute> CompileStatute(const Id& a_id, const Json& a_entry, const std::string& a_where)
			{
				auto statute = std::make_shared<Statute>();
				statute->id = a_id;
				statute->title = String(a_entry, "title");
				statute->match = CompileMatch(json::FindKey(a_entry, "match"), a_where + "/match");
				bool failed = false;
				statute->condition = CompileCondition(a_entry, Place::kStatute, a_where, failed);
				if (failed) {
					return nullptr;
				}

				if (const auto* punishments = json::FindKey(a_entry, "punishments")) {
					for (const auto& [name, entry] : punishments->items()) {
						const auto where = a_where + "/punishments/" + name;
						const auto id = Lower(String(entry, "punishment"));
						const auto* definition = Punishment(id);
						if (!definition) {
							Error(where + "/punishment", "punishment '" + id + "' isn't installed");
							continue;
						}
						bool entryInactive = false;
						StatutePunishment compiled{ .name = Lower(name), .punishment = id };
						compiled.params = CompileParams(json::FindKey(entry, "params"), definition, Place::kStatute, where + "/params", entryInactive);
						compiled.condition = CompileCondition(entry, Place::kStatute, where, entryInactive);
						if (!entryInactive) {
							statute->punishments.push_back(std::move(compiled));
						}
					}
				}
				return statute;
			}

			void CompileCodes()
			{
				const auto& statutes = Section("statutes");
				const auto& codes = Section("codes");
				std::map<std::string, std::shared_ptr<const Statute>> cache;

				// A name with a colon is a crime if one is installed with that ID, so a statute can't take a crime's ID.
				for (const auto& [key, statute] : statutes.items()) {
					if (_definitions.Crime(key)) {
						Error("/statutes/" + key, "a statute can't have the ID of the installed crime '" + Lower(key) + "'");
					}
				}

				for (const auto& [key, code] : codes.items()) {
					const auto where = "/codes/" + key;
					// The statutes the code applies, each as the code changes it with a merge patch.
					std::vector<std::pair<Id, Json>> effective;
					if (const auto* list = json::FindKey(code, "statutes")) {
						for (const auto& [statuteKey, change] : list->items()) {
							const auto* base = json::FindKey(statutes, statuteKey);
							if (!base) {
								Error(where + "/statutes/" + statuteKey, "no statute '" + statuteKey + "'");
								continue;
							}
							Json statute = *base;
							if (change.is_object() && !change.empty()) {
								json::MergePatch(statute, change);
							}
							effective.emplace_back(Lower(statuteKey), std::move(statute));
						}
					}

					auto compiled = std::make_shared<Code>();
					compiled->id = Lower(key);
					for (const auto& [id, statute] : effective) {
						const auto cacheKey = id + "\n" + statute.dump();
						auto it = cache.find(cacheKey);
						if (it == cache.end()) {
							const auto changed = statute != *json::FindKey(statutes, id);
							const auto statuteWhere = changed ? where + "/statutes/" + id : "/statutes/" + id;
							it = cache.emplace(cacheKey, CompileStatute(id, statute, statuteWhere)).first;
						}
						if (it->second) {
							compiled->statutes.push_back(it->second);
						}
					}
					_result.codes.emplace(compiled->id, std::move(compiled));
				}

				// Statutes that no code uses are still checked.
				for (const auto& [key, statute] : statutes.items()) {
					const auto cacheKey = Lower(key) + "\n" + statute.dump();
					if (!cache.contains(cacheKey)) {
						CompileStatute(Lower(key), statute, "/statutes/" + key);
					}
				}
			}

			// ---- Jurisdictions ----

			void CompileJurisdictions()
			{
				const auto& codes = Section("codes");
				const auto& enforcement = Section("enforcement");
				const auto& jurisdictions = Section("jurisdictions");
				std::map<FormID, std::string> factions;
				bool everyOther = false;

				for (const auto& [key, entry] : jurisdictions.items()) {
					const auto where = "/jurisdictions/" + key;
					Jurisdiction jurisdiction{ .id = Lower(key) };
					bool failed = false;

					if (const auto* faction = json::FindKey(entry, "faction"); !faction) {
						if (everyOther) {
							Error(where, "only one jurisdiction can be without a faction");
							continue;
						}
						everyOther = true;
						jurisdiction.everyOther = true;
					} else {
						jurisdiction.faction = ResolveForm(*faction, where + "/faction", failed);
						if (jurisdiction.faction) {
							if (const auto [it, added] = factions.emplace(jurisdiction.faction, key); !added) {
								Error(where + "/faction", "the faction is also that of '" + it->second + "'");
								continue;
							}
						}
					}

					const auto code = Lower(String(entry, "code"));
					if (!json::FindKey(codes, code)) {
						Error(where + "/code", "no code '" + code + "'");
					} else if (const auto it = _result.codes.find(code); it != _result.codes.end()) {
						jurisdiction.code = it->second;
					}

					jurisdiction.enforcement = Lower(String(entry, "enforcement"));
					if (!jurisdiction.enforcement.empty() && !json::FindKey(enforcement, jurisdiction.enforcement)) {
						Error(where + "/enforcement", "no set of enforcement rules '" + jurisdiction.enforcement + "'");
					}

					jurisdiction.presenter = Lower(String(entry, "presenter"));
					const auto* presenter = Presenter(jurisdiction.presenter);
					if (!presenter) {
						Error(where + "/presenter", "presenter '" + jurisdiction.presenter + "' isn't installed");
						// Its params can't be known either.
						if (const auto* params = json::FindKey(entry, "presenterParams"); params && params->is_object()) {
							for (const auto& [name, value] : params->items()) {
								Error(where + "/presenterParams/" + name, "the presenter '" + jurisdiction.presenter + "' isn't installed");
							}
						}
					}
					jurisdiction.presenterParams = CompileParams(json::FindKey(entry, "presenterParams"), presenter ? &presenter->params : nullptr,
						"the presenter '" + jurisdiction.presenter + "'", Place::kResponse, where + "/presenterParams", failed);

					if (const auto* forget = json::FindKey(entry, "forget")) {
						for (const auto& [name, item] : forget->items()) {
							const auto itemWhere = where + "/forget/" + name;
							bool itemInactive = false;
							ForgetEntry compiled{ .name = Lower(name),
								.match = CompileMatch(json::FindKey(item, "match"), itemWhere + "/match"),
								.afterDays = Number(item, "afterDays") };
							if (const auto* counting = json::FindKey(item, "while")) {
								compiled.whileCounting = CompileExpression(*counting, Place::kForget, itemWhere + "/while", itemInactive);
							}
							if (!itemInactive) {
								jurisdiction.forget.push_back(std::move(compiled));
							}
						}
					}

					if (const auto* share = json::FindKey(entry, "share")) {
						for (const auto& [name, item] : share->items()) {
							const auto itemWhere = where + "/share/" + name;
							bool itemInactive = false;
							ShareEntry compiled{ .name = Lower(name),
								.match = CompileMatch(json::FindKey(item, "match"), itemWhere + "/match"),
								.with = Ids(json::FindKey(item, "with")),
								.afterDays = Number(item, "afterDays") };
							for (const auto& other : compiled.with) {
								if (!json::FindKey(jurisdictions, other)) {
									Error(itemWhere + "/with", "no jurisdiction '" + other + "'");
								}
							}
							compiled.condition = CompileCondition(item, Place::kForget, itemWhere, itemInactive);
							if (!itemInactive) {
								jurisdiction.share.push_back(std::move(compiled));
							}
						}
					}

					if (const auto* territory = json::FindKey(entry, "territory")) {
						for (std::size_t i = 0; i < territory->size(); ++i) {
							if (const FormID location = ResolveForm((*territory)[i], where + "/territory/" + std::to_string(i), failed)) {
								jurisdiction.territory.push_back(location);
							}
						}
					}

					_result.jurisdictions.push_back(std::move(jurisdiction));
				}
			}

			// ---- Enforcement ----

			void CompileEnforcement()
			{
				for (const auto& [setKey, set] : Section("enforcement").items()) {
					auto& rules = _result.enforcement[Lower(setKey)];
					for (const auto& [key, entry] : set.items()) {
						const auto where = "/enforcement/" + setKey + "/" + key;
						bool failed = false;
						Rule rule{ .set = Lower(setKey), .id = Lower(key), .order = Number(entry, "order"),
							.match = CompileMatch(json::FindKey(entry, "match"), where + "/match"),
							.encounter = Lower(String(entry, "encounter")) };
						rule.condition = CompileCondition(entry, Place::kEnforcement, where, failed);
						const auto* encounter = Encounter(rule.encounter);
						if (!encounter) {
							Error(where + "/encounter", "encounter '" + rule.encounter + "' isn't installed");
							failed = true;
						}
						rule.params = CompileParams(json::FindKey(entry, "params"), encounter ? &encounter->params : nullptr,
							"the encounter '" + rule.encounter + "'", Place::kResponse, where + "/params", failed);
						if (const auto* who = json::FindKey(entry, "who")) {
							if (const auto* faction = json::FindKey(*who, "faction")) {
								rule.who.faction = ResolveForm(*faction, where + "/who/faction", failed);
							}
							if (const auto* keyword = json::FindKey(*who, "keyword")) {
								rule.who.keyword = ResolveForm(*keyword, where + "/who/keyword", failed);
							}
							rule.who.conditions = CompileCondition(*who, Place::kEnforcement, where + "/who", failed).conditions;
							if (!rule.who.faction && !rule.who.keyword && !rule.who.conditions && !failed) {
								Error(where + "/who", "names nobody: give a faction, a keyword or conditions");
								failed = true;
							}
						}
						if (!failed) {
							rules.push_back(std::move(rule));
						}
					}
					std::ranges::sort(rules, [](const Rule& a_left, const Rule& a_right) {
						return a_left.order != a_right.order ? a_left.order < a_right.order : a_left.id < a_right.id;
					});
				}
			}

			// ---- Encounters ----

			void CompileEncounters()
			{
				for (const auto& [key, entry] : Section("encounters").items()) {
					const auto id = Lower(key);
					const auto where = "/encounters/" + key;
					const auto* definition = Encounter(id);
					if (!definition) {
						Error(where, "encounter '" + id + "' isn't installed");
					}
					auto& responses = _result.encounters[id];
					if (const auto* list = json::FindKey(entry, "responses")) {
						for (const auto& [responseKey, response] : list->items()) {
							const auto responseWhere = where + "/responses/" + responseKey;
							bool failed = false;
							ResponseRule rule{ .id = Lower(responseKey) };
							rule.condition = CompileCondition(response, Place::kResponse, responseWhere, failed);
							const auto* installed = definition ? definition->Response(rule.id) : nullptr;
							if (!definition) {
								Error(responseWhere, "the encounter '" + id + "' isn't installed");
								failed = true;
							} else if (!installed) {
								Error(responseWhere, "response '" + rule.id + "' isn't installed for this encounter");
								failed = true;
							}
							rule.params = CompileParams(json::FindKey(response, "params"), installed ? &installed->params : nullptr,
								"the response '" + rule.id + "'", Place::kResponse, responseWhere + "/params", failed);
							if (!failed) {
								responses.push_back(std::move(rule));
							}
						}
					}
				}
			}

			// ---- Modifiers ----

			void CompileModifiers()
			{
				for (const auto& [key, entry] : Section("modifiers").items()) {
					const auto where = "/modifiers/" + key;
					bool failed = false;
					Modifier modifier{ .id = Lower(key), .label = String(entry, "label") };
					// Its when and conditions are tested once, on the charges, so they can't read `charge`; the effects of one with
					// match can, for each charge it changes.
					modifier.condition = CompileCondition(entry, Place::kModifier, where, failed);
					if (const auto* match = json::FindKey(entry, "match")) {
						modifier.matchesCharges = true;
						modifier.match = CompileMatch(match, where + "/match");
					}
					const Place effectPlace = modifier.matchesCharges ? Place::kMatched : Place::kModifier;
					if (const auto* effects = json::FindKey(entry, "effects")) {
						for (const auto& [name, item] : effects->items()) {
							const auto effectWhere = where + "/effects/" + name;
							bool effectInactive = false;
							Effect effect{ .name = Lower(name) };
							const Json* body = nullptr;
							if ((body = json::FindKey(item, "scale"))) {
								effect.kind = Effect::Kind::kScale;
							} else if ((body = json::FindKey(item, "add"))) {
								effect.kind = Effect::Kind::kAdd;
							} else if ((body = json::FindKey(item, "remove"))) {
								effect.kind = Effect::Kind::kRemove;
							}
							if (!body) {
								Error(effectWhere, "an effect is scale, add or remove");
								continue;
							}
							effect.punishment = Lower(String(*body, "punishment"));
							const auto* definition = Punishment(effect.punishment);
							if (!definition) {
								const char* kinds[] = { "/scale", "/add", "/remove" };
								Error(effectWhere + kinds[static_cast<int>(effect.kind)] + "/punishment", "punishment '" + effect.punishment + "' isn't installed");
								continue;
							}
							if (effect.kind == Effect::Kind::kScale) {
								effect.param = Lower(String(*body, "param"));
								if (!definition->Param(effect.param)) {
									Error(effectWhere + "/scale/param", "the punishment '" + effect.punishment + "' has no parameter '" + effect.param + "'");
									continue;
								}
								if (const auto* by = json::FindKey(*body, "by")) {
									effect.by = CompileTerm(*by, ValueType::kFloat, effectPlace, effectWhere + "/scale/by", effectInactive);
								}
							} else if (effect.kind == Effect::Kind::kAdd) {
								effect.params = CompileParams(json::FindKey(*body, "params"), definition, effectPlace, effectWhere + "/add/params", effectInactive);
							}
							if (!effectInactive) {
								modifier.effects.push_back(std::move(effect));
							}
						}
						// Scales first, then adds, then removes, however they are written.
						std::ranges::stable_sort(modifier.effects, {}, &Effect::kind);
					}
					if (!failed) {
						_result.modifiers.push_back(std::move(modifier));
					}
				}
			}

			// ---- Punishments ----

			void CompilePunishments()
			{
				for (const auto& [key, entry] : Section("punishments").items()) {
					const auto id = Lower(key);
					const auto where = "/punishments/" + key;
					const auto* definition = Punishment(id);
					if (!definition) {
						Error(where, "punishment '" + id + "' isn't installed");
						continue;
					}
					PunishmentRules rules{ .id = id };
					if (const auto* order = json::FindKey(entry, "order"); order && order->is_number()) {
						rules.order = order->get<double>();
					}
					if (const auto* merge = json::FindKey(entry, "merge")) {
						for (const auto& [param, how] : merge->items()) {
							const auto mergeWhere = where + "/merge/" + param;
							if (!definition->Param(param)) {
								Error(mergeWhere, "the punishment '" + id + "' has no parameter '" + param + "'");
								continue;
							}
							MergeRule rule;
							const auto text = how.get<std::string>();
							if (IEquals(text, "sum")) {
								rule.kind = MergeRule::Kind::kSum;
							} else if (IEquals(text, "max")) {
								rule.kind = MergeRule::Kind::kMax;
							} else {
								bool ignored = false;
								rule.kind = MergeRule::Kind::kExpression;
								rule.expression = CompileExpression(how, Place::kMerge, mergeWhere, ignored);
								if (!rule.expression) {
									continue;
								}
							}
							rules.merge.emplace_back(Lower(param), std::move(rule));
						}
					}
					if (const auto* conversions = json::FindKey(entry, "conversions")) {
						for (const auto& [name, item] : conversions->items()) {
							const auto conversionWhere = where + "/conversions/" + name;
							bool failed = false;
							Conversion conversion{ .id = Lower(name), .label = String(item, "label"), .to = Lower(String(item, "to")),
								.partial = Lower(String(item, "partial")) };
							const auto* target = Punishment(conversion.to);
							if (!target) {
								Error(conversionWhere + "/to", "punishment '" + conversion.to + "' isn't installed");
								continue;
							}
							if (!conversion.partial.empty() && !definition->Param(conversion.partial)) {
								Error(conversionWhere + "/partial", "the punishment '" + id + "' has no parameter '" + conversion.partial + "'");
								continue;
							}
							conversion.condition = CompileCondition(item, Place::kConversion, conversionWhere, failed);
							conversion.params = CompileParams(json::FindKey(item, "params"), target, Place::kConversion, conversionWhere + "/params", failed);
							if (!failed) {
								rules.conversions.push_back(std::move(conversion));
							}
						}
					}
					_result.punishments.emplace(id, std::move(rules));
				}
			}

			const Json& _law;
			const Definitions& _definitions;
			const IGame& _game;
			Problems& _errors;
			CompiledLaw& _result;
			std::set<Id> _usedPunishments;
			TextNames _isText;
		};
	}

	bool Match::Matches(const Id& a_crime, const std::vector<Id>& a_tags, const Id* a_statute, const std::vector<Id>* a_punishments) const
	{
		if (!crimes.empty() && !Contains(crimes, a_crime)) {
			return false;
		}
		if (!tags.empty() && !Intersects(tags, a_tags)) {
			return false;
		}
		if (!statutes.empty() && (!a_statute || !Contains(statutes, *a_statute))) {
			return false;
		}
		if (!punishments.empty() && (!a_punishments || !Intersects(punishments, *a_punishments))) {
			return false;
		}
		return true;
	}

	bool Match::MatchesDue(const Id& a_punishment) const
	{
		return Contains(due, a_punishment);
	}

	bool Condition::Test(const ExprContext& a_context, FormID a_subject, FormID a_target) const
	{
		if (when && !when->Test(a_context)) {
			return false;
		}
		if (conditions && a_context.game && !a_context.game->Check(*conditions, a_subject, a_target)) {
			return false;
		}
		return true;
	}

	Value Term::Evaluate(const ExprContext& a_context) const
	{
		return expression ? Value(expression->Evaluate(a_context)) : literal;
	}

	MergeRule PunishmentRules::MergeFor(std::string_view a_param) const
	{
		for (const auto& [name, rule] : merge) {
			if (IEquals(name, a_param)) {
				return rule;
			}
		}
		return {};
	}

	const Conversion* PunishmentRules::FindConversion(std::string_view a_id) const
	{
		for (const auto& conversion : conversions) {
			if (IEquals(conversion.id, a_id)) {
				return &conversion;
			}
		}
		return nullptr;
	}

	const Jurisdiction* CompiledLaw::ForFaction(FormID a_faction) const
	{
		if (!a_faction) {
			return nullptr;
		}
		const Jurisdiction* fallback = nullptr;
		for (const auto& jurisdiction : jurisdictions) {
			if (jurisdiction.faction == a_faction) {
				return &jurisdiction;
			}
			if (jurisdiction.everyOther) {
				fallback = &jurisdiction;
			}
		}
		return fallback;
	}

	const Jurisdiction* CompiledLaw::ById(std::string_view a_id) const
	{
		for (const auto& jurisdiction : jurisdictions) {
			if (IEquals(jurisdiction.id, a_id)) {
				return &jurisdiction;
			}
		}
		return nullptr;
	}

	const PunishmentRules* CompiledLaw::Punishment(std::string_view a_id) const
	{
		const auto it = punishments.find(Lower(a_id));
		return it == punishments.end() ? nullptr : &it->second;
	}

	double CompiledLaw::OrderOf(std::string_view a_punishment) const
	{
		const auto* rules = Punishment(a_punishment);
		return rules && rules->order ? *rules->order : std::numeric_limits<double>::infinity();
	}

	const Modifier* CompiledLaw::FindModifier(std::string_view a_id) const
	{
		for (const auto& modifier : modifiers) {
			if (IEquals(modifier.id, a_id)) {
				return &modifier;
			}
		}
		return nullptr;
	}

	const Rule* CompiledLaw::FindRule(std::string_view a_set, std::string_view a_id) const
	{
		const auto it = enforcement.find(Lower(a_set));
		if (it == enforcement.end()) {
			return nullptr;
		}
		const auto rule = std::ranges::find_if(it->second, [&](const Rule& a_rule) { return IEquals(a_rule.id, a_id); });
		return rule != it->second.end() ? &*rule : nullptr;
	}

	const ResponseRule* CompiledLaw::FindResponse(std::string_view a_encounter, std::string_view a_response) const
	{
		const auto it = encounters.find(Lower(a_encounter));
		if (it == encounters.end()) {
			return nullptr;
		}
		const auto rule = std::ranges::find_if(it->second, [&](const ResponseRule& a_rule) { return IEquals(a_rule.id, a_response); });
		return rule != it->second.end() ? &*rule : nullptr;
	}

	std::shared_ptr<const CompiledLaw> CompileLaw(const Json& a_law, const Definitions& a_definitions, const IGame& a_game, Problems& a_errors)
	{
		const auto before = a_errors.size();
		if (!a_law.is_object()) {
			a_errors.push_back({ "", "the law is a JSON object" });
			return nullptr;
		}
		json::FindDuplicateKeys(a_law, "", a_errors);
		schema::Validate(schema::Kind::kLaw, a_law, a_errors);
		if (a_errors.size() != before) {
			return nullptr;
		}
		auto result = std::make_shared<CompiledLaw>();
		Compiler(a_law, a_definitions, a_game, a_errors, *result).Run();
		if (a_errors.size() != before) {
			return nullptr;
		}
		return result;
	}
}
