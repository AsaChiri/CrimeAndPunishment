// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Expression.h"

#include <array>
#include <cmath>
#include <deque>
#include <format>
#include <mutex>
#include <optional>

#include <CLIBUtil/hash.hpp>
#include <CLIBUtil/rng.hpp>

#if defined(_MSC_VER)
#	pragma warning(push, 0)
#endif
#include <exprtk.hpp>
#if defined(_MSC_VER)
#	pragma warning(pop)
#endif

namespace cnp
{
	namespace
	{
		using SymbolTable = exprtk::symbol_table<double>;
		using ExprtkExpression = exprtk::expression<double>;
		using Parser = exprtk::parser<double>;
		using Generic = exprtk::igeneric_function<double>;
		using ParamList = Generic::parameter_list_t;
		using GenericType = Generic::generic_type;

		thread_local const ExprContext* t_context = nullptr;

		const ExprContext& Context()
		{
			static const ExprContext empty{};
			return t_context ? *t_context : empty;
		}

		std::string Str(const ParamList& a_params, std::size_t a_index)
		{
			GenericType::string_view view(a_params[a_index]);
			return std::string(view.begin(), view.size());
		}

		double Num(const ParamList& a_params, std::size_t a_index)
		{
			GenericType::scalar_view view(a_params[a_index]);
			return view();
		}

		enum Reads : std::uint32_t
		{
			kIncident = 1u << 0,
			kOffender = 1u << 1,
			kVictim = 1u << 2,
			kJurisdiction = 1u << 3,
			kRecord = 1u << 4,
			kCharge = 1u << 6,
			kLog = 1u << 7,
			kEnforcer = 1u << 8,
			kSentence = 1u << 9,
			kParams = 1u << 10,
			kFrom = 1u << 11,
			kMerge = 1u << 12,
			kChargeCount = 1u << 13
		};

		std::uint32_t ReadsOf(Place a_place)
		{
			// Statutes, forgetting and sharing make the charges, so they can't read them.
			switch (a_place) {
			case Place::kStatute:
			case Place::kForget:
				return kIncident | kOffender | kVictim | kJurisdiction | kRecord;
			case Place::kEnforcement:
				return kCharge | kJurisdiction | kRecord | kLog | kChargeCount;
			case Place::kResponse:
				return kOffender | kEnforcer | kJurisdiction | kRecord | kLog | kChargeCount;
			case Place::kModifier:
				// Tested once, on the charges: no charge of its own.
				return kOffender | kRecord | kJurisdiction | kChargeCount;
			case Place::kMatched:
				return kOffender | kCharge | kRecord | kJurisdiction | kChargeCount;
			case Place::kRequirement:
				return kOffender | kJurisdiction | kSentence | kRecord | kParams | kChargeCount;
			case Place::kConversion:
				return kOffender | kJurisdiction | kSentence | kRecord | kParams | kFrom | kChargeCount;
			case Place::kMerge:
				return kMerge;
			}
			return 0;
		}

		constexpr Place kPlaces[] = { Place::kStatute, Place::kForget, Place::kEnforcement, Place::kResponse, Place::kModifier,
			Place::kMatched, Place::kRequirement, Place::kConversion, Place::kMerge };

		class Builtin final : public Generic
		{
		public:
			using Body = std::function<double(const ExprContext&, std::size_t, ParamList)>;

			Builtin(const std::string& a_sequence, Body a_body) :
				Generic(a_sequence),
				_body(std::move(a_body))
			{
				if (a_sequence.find('Z') != std::string::npos) {
					exprtk::enable_zero_parameters(*this);
				}
			}

			double operator()(ParamList a_params) override { return _body(Context(), 0, a_params); }
			double operator()(const std::size_t& a_overload, ParamList a_params) override { return _body(Context(), a_overload, a_params); }

		private:
			Body _body;
		};

		class Registered final : public exprtk::ivararg_function<double>
		{
		public:
			explicit Registered(ExprFunction a_function) :
				_function(std::move(a_function))
			{
				exprtk::enable_zero_parameters(*this);
			}

			double operator()(const std::vector<double>& a_args) override
			{
				try {
					return _function(a_args, Context());
				} catch (...) {
					return 0.0;
				}
			}

		private:
			ExprFunction _function;
		};

		double ActorValue(FormID a_actor, std::string_view a_name)
		{
			const auto& context = Context();
			return context.game && a_actor ? context.game->ActorValue(a_actor, a_name) : 0.0;
		}

		double ActorHas(FormID a_actor, std::string_view a_what, const std::string& a_form)
		{
			const auto& context = Context();
			if (!context.game || !a_actor) {
				return 0.0;
			}
			const FormID form = context.game->ResolveForm(a_form);
			return form ? context.game->ActorHas(a_actor, a_what, form) : 0.0;
		}

		double IsNamed(const ExprContext& a_context, const IncidentView* a_view, bool a_charge, const std::string& a_name)
		{
			return a_view && a_context.host && a_context.host->NameIs(a_context.jurisdiction, *a_view, a_charge, a_name) ? 1.0 : 0.0;
		}

		class Library
		{
		public:
			static Library& Get()
			{
				static Library library;
				return library;
			}

			SymbolTable& Table(Place a_place) { return _tables[static_cast<std::size_t>(a_place)]; }

			bool Register(std::string_view a_name, ExprFunction a_function)
			{
				const auto name = Lower(a_name);
				const auto dot = name.find('.');
				if (dot == std::string::npos || dot == 0 || dot + 1 == name.size() || IsReservedNamespace(name.substr(0, dot))) {
					return false;
				}
				if (_registered.contains(name)) {
					return false;
				}
				auto& function = _registered.emplace(name, std::make_unique<Registered>(std::move(a_function))).first->second;
				for (auto& table : _tables) {
					table.add_function(name, *function);
				}
				return true;
			}

			bool IsRegistered(std::string_view a_name) const { return _registered.contains(Lower(a_name)); }

			static bool IsReservedNamespace(std::string_view a_namespace)
			{
				constexpr std::string_view kReserved[] = { "incident", "charge", "offender", "victim", "enforcer", "jurisdiction",
					"record", "params", "from", "sentence", "cnp", "skyrim" };
				return std::ranges::find(kReserved, a_namespace) != std::end(kReserved);
			}

		private:
			Library()
			{
				for (const auto place : kPlaces) {
					const auto reads = ReadsOf(place);
					auto& table = Table(place);
					Add(table, reads, 0, "global", "S", [](const ExprContext& c, std::size_t, ParamList p) {
						const FormID form = c.game ? c.game->ResolveForm(Str(p, 0)) : 0;
						return form ? c.game->GlobalValue(form) : 0.0;
					});
					Add(table, reads, 0, "today", "Z", [](const ExprContext& c, std::size_t, ParamList) {
						return c.game ? c.game->Now() : 0.0;
					});

					Add(table, reads, kIncident, "incident.is", "S", [](const ExprContext& c, std::size_t, ParamList p) {
						return IsNamed(c, c.incident, false, Lower(Str(p, 0)));
					});
					Add(table, reads, kIncident, "roll", "STT", [](const ExprContext& c, std::size_t, ParamList p) {
						return Roll(c.incident ? c.incident->id : 0, Str(p, 0), Num(p, 1), Num(p, 2));
					});

					Add(table, reads, kJurisdiction, "jurisdiction.is", "S", [](const ExprContext& c, std::size_t, ParamList p) {
						return c.host && c.host->JurisdictionIs(c.jurisdiction, Str(p, 0)) ? 1.0 : 0.0;
					});
					Add(table, reads, kJurisdiction, "incidents", "S|ST|STS", [](const ExprContext& c, std::size_t o, ParamList p) {
						const bool byKnown = o == 2 && Lower(Str(p, 2)) == "known";
						return c.host ? c.host->CountOpen(c.jurisdiction, Lower(Str(p, 0)), o >= 1 ? Num(p, 1) : -1.0, byKnown) : 0.0;
					});
					Add(table, reads, kChargeCount, "charges", "S", [](const ExprContext& c, std::size_t, ParamList p) {
						return c.host ? c.host->CountCharges(c.jurisdiction, Lower(Str(p, 0))) : 0.0;
					});
					Add(table, reads, kJurisdiction, "away", "Z", [](const ExprContext& c, std::size_t, ParamList) {
						return c.host && c.host->Away(c.jurisdiction) ? 1.0 : 0.0;
					});

					auto countRecord = [](bool a_here) {
						return [a_here](const ExprContext& c, std::size_t o, ParamList p) {
							const bool byReport = o == 2 && Lower(Str(p, 2)) == "report";
							return c.host ? c.host->CountRecord(Lower(Str(p, 0)), o >= 1 ? Num(p, 1) : -1.0, byReport, a_here ? c.jurisdiction : 0) : 0.0;
						};
					};
					Add(table, reads, kRecord, "record.charges", "S|ST|STS", countRecord(false));
					if (reads & kJurisdiction) {
						Add(table, reads, kRecord, "record.charges_here", "S|ST|STS", countRecord(true));
					}

					Add(table, reads, kLog, "days_since", "S", [](const ExprContext& c, std::size_t, ParamList p) {
						return c.host ? c.host->DaysSince(c.jurisdiction, Lower(Str(p, 0))) : kNever;
					});

					Add(table, reads, kSentence, "sentence.value", "SS", [](const ExprContext& c, std::size_t, ParamList p) {
						return c.host && c.sentence ? c.host->SentenceValue(c.sentence, Lower(Str(p, 0)), Lower(Str(p, 1))) : 0.0;
					});
					Add(table, reads, kSentence, "sentence.has", "S", [](const ExprContext& c, std::size_t, ParamList p) {
						return c.host && c.sentence ? c.host->SentenceValue(c.sentence, Lower(Str(p, 0)), "") : 0.0;
					});

					AddActor(table, reads, kOffender, "offender", [](const ExprContext& c) { return c.offender; });
					AddActor(table, reads, kVictim, "victim", [](const ExprContext& c) { return c.victim; });
					AddActor(table, reads, kEnforcer, "enforcer", [](const ExprContext& c) { return c.enforcer; });
				}
			}

			void Add(SymbolTable& a_table, std::uint32_t a_reads, std::uint32_t a_needs, const std::string& a_name, const std::string& a_sequence, Builtin::Body a_body)
			{
				if (a_needs != 0 && (a_reads & a_needs) == 0) {
					return;
				}
				auto& function = _functions.emplace_back(std::make_unique<Builtin>(a_sequence, std::move(a_body)));
				a_table.add_function(a_name, *function);
			}

			void AddActor(SymbolTable& a_table, std::uint32_t a_reads, std::uint32_t a_needs, const std::string& a_prefix, FormID (*a_actor)(const ExprContext&))
			{
				Add(a_table, a_reads, a_needs, a_prefix + ".av", "S", [a_actor](const ExprContext& c, std::size_t, ParamList p) {
					return ActorValue(a_actor(c), Str(p, 0));
				});
				constexpr std::pair<const char*, const char*> kQuestions[] = { { "in_faction", "faction" }, { "has_perk", "perk" },
					{ "has_keyword", "keyword" }, { "item_count", "item" }, { "worn", "worn" } };
				for (const auto& [name, what] : kQuestions) {
					Add(a_table, a_reads, a_needs, a_prefix + "." + name, "S", [a_actor, what](const ExprContext& c, std::size_t, ParamList p) {
						return ActorHas(a_actor(c), what, Str(p, 0));
					});
				}
			}

			std::array<SymbolTable, std::size(kPlaces)> _tables;
			std::vector<std::unique_ptr<Builtin>> _functions;
			std::map<std::string, std::unique_ptr<Registered>> _registered;
		};

		std::mutex g_compileLock;
	}

	struct Expression::Impl
	{
		using Getter = double (*)(const ExprContext&, const std::string&);
		using TextGetter = std::string (*)(const ExprContext&, const std::string&);

		struct Slot
		{
			std::string member;
			Getter getter;
		};

		struct TextSlot
		{
			std::string member;
			TextGetter getter;
		};

		SymbolTable locals;
		ExprtkExpression expression;
		std::deque<double> values;
		std::vector<Slot> slots;
		std::deque<std::string> texts;
		std::vector<TextSlot> textSlots;
	};

	namespace
	{
		double FieldOf(const ExprContext& a_context, const IncidentView* a_incident, const std::string& a_name)
		{
			if (!a_incident) {
				return 0.0;
			}
			const double now = a_context.game ? a_context.game->Now() : 0.0;
			if (a_name == "days") {
				return now - (a_incident->dueSince >= 0.0 ? a_incident->dueSince : a_incident->day);
			}
			if (a_name == "days_known") {
				return now - (a_incident->dueSince >= 0.0 ? a_incident->dueSince : a_incident->learned);
			}
			if (a_name == "id") {
				return a_incident->id;
			}
			return a_incident->fields ? a_incident->fields->Number(a_name) : 0.0;
		}

		std::string TextOf(const Params* a_params, const std::string& a_name)
		{
			const auto* value = a_params ? a_params->Find(a_name) : nullptr;
			const auto* text = value ? std::get_if<std::string>(value) : nullptr;
			return text ? *text : std::string();
		}

		class Resolver final : public Parser::unknown_symbol_resolver
		{
		public:
			Resolver(Expression::Impl& a_impl, std::uint32_t a_reads, const TextNames& a_isText) :
				unknown_symbol_resolver(e_usrmode_extended),
				_impl(a_impl),
				_reads(a_reads),
				_isText(a_isText)
			{}

			// Why the last name failed, which ExprTk reports only in English.
			Message failure;

			bool process(const std::string& a_symbol, SymbolTable& a_table, std::string& a_error) override
			{
				const auto symbol = Lower(a_symbol);
				const auto dot = symbol.find('.');
				const auto prefix = symbol.substr(0, dot);
				const auto rest = dot == std::string::npos ? std::string() : symbol.substr(dot + 1);

				Expression::Impl::Getter getter = nullptr;
				std::uint32_t needs = 0;
				if (dot == std::string::npos) {
					if (symbol == "total") {
						needs = kMerge;
						getter = [](const ExprContext& c, const std::string&) { return c.total; };
					} else if (symbol == "next") {
						needs = kMerge;
						getter = [](const ExprContext& c, const std::string&) { return c.next; };
					} else if (symbol == "roll") {
						a_error = Fail({ "$CnP_Error_RollOnlyIn" });
						return false;
					}
				} else if (prefix == "incident") {
					needs = kIncident;
					getter = [](const ExprContext& c, const std::string& n) { return FieldOf(c, c.incident, n); };
				} else if (prefix == "charge") {
					needs = kCharge;
					getter = [](const ExprContext& c, const std::string& n) { return FieldOf(c, c.charge, n); };
				} else if (prefix == "params") {
					needs = kParams;
					getter = [](const ExprContext& c, const std::string& n) { return c.params ? c.params->Number(n) : 0.0; };
				} else if (prefix == "from") {
					needs = kFrom;
					getter = [](const ExprContext& c, const std::string& n) { return c.from ? c.from->Number(n) : 0.0; };
				} else if (prefix == "offender" || prefix == "victim" || prefix == "enforcer") {
					if (rest != "gold" && rest != "level") {
						a_error = Fail({ "$CnP_Error_ReadActorValue", { a_symbol, prefix } });
						return false;
					}
					if (prefix == "offender") {
						needs = kOffender;
						getter = [](const ExprContext& c, const std::string& n) { return ActorValue(c.offender, n); };
					} else if (prefix == "victim") {
						needs = kVictim;
						getter = [](const ExprContext& c, const std::string& n) { return ActorValue(c.victim, n); };
					} else {
						needs = kEnforcer;
						getter = [](const ExprContext& c, const std::string& n) { return ActorValue(c.enforcer, n); };
					}
				} else if (!Library::IsReservedNamespace(prefix)) {
					a_error = Fail({ "$CnP_Error_FunctionNotRegistered", { a_symbol } });
					return false;
				}

				if (!getter) {
					a_error = Fail({ "$CnP_Error_UnknownName", { a_symbol } });
					return false;
				}
				if ((_reads & needs) == 0) {
					a_error = Fail({ "$CnP_Error_CantReadHere", { a_symbol } });
					return false;
				}
				if (rest.empty() && dot != std::string::npos) {
					a_error = Fail({ "$CnP_Error_NeedsNameAfterDot", { a_symbol } });
					return false;
				}
				if (const auto text = TextGetterFor(prefix, rest)) {
					_impl.textSlots.push_back({ rest, text });
					auto& value = _impl.texts.emplace_back();
					return a_table.add_stringvar(a_symbol, value);
				}
				_impl.slots.push_back({ rest, getter });
				auto& value = _impl.values.emplace_back(0.0);
				return a_table.add_variable(a_symbol, value);
			}

		private:
			std::string Fail(Message a_failure)
			{
				failure = std::move(a_failure);
				return failure.key;
			}

			Expression::Impl::TextGetter TextGetterFor(const std::string& a_prefix, const std::string& a_name) const
			{
				const bool field = a_prefix == "incident" || a_prefix == "charge";
				if ((!field && a_prefix != "params" && a_prefix != "from") || !_isText || !_isText(a_prefix, a_name)) {
					return nullptr;
				}
				if (a_prefix == "incident") {
					return [](const ExprContext& c, const std::string& n) { return TextOf(c.incident ? c.incident->fields : nullptr, n); };
				}
				if (a_prefix == "charge") {
					return [](const ExprContext& c, const std::string& n) { return TextOf(c.charge ? c.charge->fields : nullptr, n); };
				}
				if (a_prefix == "params") {
					return [](const ExprContext& c, const std::string& n) { return TextOf(c.params, n); };
				}
				return [](const ExprContext& c, const std::string& n) { return TextOf(c.from, n); };
			}

			Expression::Impl& _impl;
			std::uint32_t _reads;
			const TextNames& _isText;
		};

		struct Call
		{
			std::string name;
			std::vector<std::optional<std::string>> literalArgs;
		};

		std::vector<Call> FindCalls(const std::string& a_text)
		{
			using Token = exprtk::lexer::token;
			exprtk::lexer::generator lexer;
			lexer.process(a_text);
			std::vector<Call> calls;
			for (std::size_t i = 0; i + 1 < lexer.size(); ++i) {
				if (lexer[i].type != Token::e_symbol || lexer[i + 1].type != Token::e_lbracket) {
					continue;
				}
				Call call{ .name = Lower(lexer[i].value) };
				int depth = 0;
				std::size_t start = i + 2;
				for (std::size_t j = start; j < lexer.size(); ++j) {
					const auto type = lexer[j].type;
					if (type == Token::e_lbracket) {
						++depth;
					} else if (type == Token::e_rbracket && depth > 0) {
						--depth;
					} else if ((type == Token::e_comma && depth == 0) || type == Token::e_rbracket) {
						if (type == Token::e_comma || j > start) {
							const bool literal = j == start + 1 && lexer[start].type == Token::e_string;
							call.literalArgs.push_back(literal ? std::optional(lexer[start].value) : std::nullopt);
						}
						start = j + 1;
						if (type == Token::e_rbracket) {
							break;
						}
					}
				}
				calls.push_back(std::move(call));
			}
			return calls;
		}

		void AddReferences(const Call& a_call, std::vector<ExprReference>& a_references)
		{
			using Kind = ExprReference::Kind;
			auto arg = [&](std::size_t a_index) { return a_index < a_call.literalArgs.size() ? a_call.literalArgs[a_index] : std::nullopt; };
			auto add = [&](Kind a_kind, std::size_t a_index) {
				if (const auto text = arg(a_index)) {
					a_references.push_back({ a_kind, *text, {} });
				}
			};
			const auto& name = a_call.name;
			const auto dot = name.find('.');
			const auto member = dot == std::string::npos ? std::string() : name.substr(dot + 1);
			const auto prefix = name.substr(0, dot);

			const bool asksActorAboutForm = (prefix == "offender" || prefix == "victim" || prefix == "enforcer") &&
											(member == "in_faction" || member == "has_perk" || member == "has_keyword" || member == "item_count" || member == "worn");
			if (asksActorAboutForm || name == "global") {
				add(Kind::kForm, 0);
			} else if (name == "jurisdiction.is") {
				add(Kind::kJurisdiction, 0);
			} else if (name == "incident.is" || name == "charges") {
				add(Kind::kName, 0);
			} else if (name == "sentence.value") {
				if (const auto punishment = arg(0)) {
					a_references.push_back({ Kind::kParam, *punishment, arg(1).value_or(std::string()) });
				}
			} else if (name == "sentence.has") {
				add(Kind::kPunishment, 0);
			} else if (name == "incidents" || name == "record.charges" || name == "record.charges_here") {
				add(Kind::kName, 0);
				add(name == "incidents" ? Kind::kOpenFrom : Kind::kCountedFrom, 2);
			} else if (name == "days_since") {
				add(Kind::kLogged, 0);
			}
		}

		Parser::settings_t Settings()
		{
			Parser::settings_t settings;
			settings.disable_all_assignment_ops();
			settings.disable_local_vardef();
			settings.disable_control_structure(Parser::settings_t::e_ctrl_for_loop);
			settings.disable_control_structure(Parser::settings_t::e_ctrl_while_loop);
			settings.disable_control_structure(Parser::settings_t::e_ctrl_repeat_loop);
			settings.disable_control_structure(Parser::settings_t::e_ctrl_switch);
			settings.disable_control_structure(Parser::settings_t::e_ctrl_return);
			settings.disable_base_function(Parser::settings_t::e_bf_swap);
			return settings;
		}
	}

	std::string_view PlaceName(Place a_place)
	{
		switch (a_place) {
		case Place::kStatute:
			return "statute";
		case Place::kForget:
			return "forget or share";
		case Place::kEnforcement:
			return "enforcement rule";
		case Place::kResponse:
			return "response";
		case Place::kModifier:
			return "modifier";
		case Place::kMatched:
			return "effect of a modifier with match";
		case Place::kRequirement:
			return "requirement";
		case Place::kConversion:
			return "conversion";
		case Place::kMerge:
			return "merge";
		}
		return "";
	}

	Expression::Expression(std::unique_ptr<Impl> a_impl, std::string a_text) :
		_impl(std::move(a_impl)),
		_text(std::move(a_text))
	{}

	Expression::~Expression() = default;

	std::unique_ptr<Expression> Expression::Compile(std::string_view a_text, Place a_place, Message& a_error, std::vector<ExprReference>& a_references,
		const TextNames& a_isText)
	{
		const std::lock_guard lock(g_compileLock);

		auto impl = std::make_unique<Impl>();
		impl->expression.register_symbol_table(impl->locals);
		impl->expression.register_symbol_table(Library::Get().Table(a_place));

		static Parser parser(Settings());
		Resolver resolver(*impl, ReadsOf(a_place), a_isText);
		parser.enable_unknown_symbol_resolver(&resolver);

		const std::string text(a_text);
		const bool compiled = parser.compile(text, impl->expression);
		parser.disable_unknown_symbol_resolver();
		if (!compiled) {
			if (!resolver.failure.Empty()) {
				a_error = std::move(resolver.failure);
				a_error.detail = parser.error();
			} else {
				// Where it stops, as the text there; none at the end.
				const auto at = parser.error_count() > 0 ? parser.get_error(0).token.value : std::string();
				const auto detail = parser.error_count() > 0 ? parser.get_error(0).diagnostic : parser.error();
				a_error = at.empty() ? Message{ "$CnP_Error_Expression", {}, detail } : Message{ "$CnP_Error_ExpressionAt", { at }, detail };
			}
			return nullptr;
		}
		for (const auto& call : FindCalls(text)) {
			AddReferences(call, a_references);
		}
		return std::unique_ptr<Expression>(new Expression(std::move(impl), text));
	}

	double Expression::Evaluate(const ExprContext& a_context) const
	{
		const auto* previous = t_context;
		t_context = &a_context;
		auto value = _impl->values.begin();
		for (const auto& slot : _impl->slots) {
			*value++ = slot.getter(a_context, slot.member);
		}
		auto text = _impl->texts.begin();
		for (const auto& slot : _impl->textSlots) {
			*text++ = slot.getter(a_context, slot.member);
		}
		double result = _impl->expression.value();
		t_context = previous;
		return std::isfinite(result) ? result : 0.0;
	}

	bool RegisterExprFunction(std::string_view a_name, ExprFunction a_function)
	{
		const std::lock_guard lock(g_compileLock);
		return Library::Get().Register(a_name, std::move(a_function));
	}

	bool IsExprFunctionRegistered(std::string_view a_name)
	{
		const std::lock_guard lock(g_compileLock);
		return Library::Get().IsRegistered(a_name);
	}

	double Roll(std::uint32_t a_incident, std::string_view a_key, double a_min, double a_max)
	{
		if (a_max < a_min) {
			std::swap(a_min, a_max);
		}
		const double lowestWhole = std::ceil(a_min);
		const double highestWhole = std::floor(a_max);
		if (highestWhole < lowestWhole) {
			return a_min;
		}
		// The same incident and key give the same roll.
		clib_util::RNG<> rng(clib_util::hash::fnv1a_64(std::format("{}:{}", a_incident, Lower(a_key))));
		return static_cast<double>(rng.generate(static_cast<std::int64_t>(lowestWhole), static_cast<std::int64_t>(highestWhole)));
	}
}
