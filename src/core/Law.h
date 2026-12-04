// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Definitions.h"
#include "core/Expression.h"
#include "core/Game.h"
#include "core/Types.h"

namespace cnp
{
	// Which incidents, charges or punishments due an entry is about.
	struct Match
	{
		std::vector<Id> crimes;
		std::vector<Id> tags;
		std::vector<Id> statutes;
		std::vector<Id> punishments;  // charges that impose one of these
		std::vector<Id> due;          // punishments still due

		bool Empty() const { return crimes.empty() && tags.empty() && statutes.empty() && punishments.empty() && due.empty(); }
		bool ForCharges() const { return !crimes.empty() || !tags.empty() || !statutes.empty() || !punishments.empty(); }
		bool ForDue() const { return !due.empty(); }

		// By crimes and tags, and statute and punishments where given.
		bool Matches(const Id& a_crime, const std::vector<Id>& a_tags, const Id* a_statute = nullptr, const std::vector<Id>* a_punishments = nullptr) const;
		bool MatchesDue(const Id& a_punishment) const;
	};

	// `when` and `conditions`, both of which must hold. Nothing given: always.
	struct Condition
	{
		std::shared_ptr<const Expression> when;
		std::shared_ptr<const ICondition> conditions;

		bool Test(const ExprContext& a_context, FormID a_subject, FormID a_target) const;
	};

	// A literal or an expression.
	struct Term
	{
		Value literal = 0.0;
		std::shared_ptr<const Expression> expression;

		Value Evaluate(const ExprContext& a_context) const;
		double Number(const ExprContext& a_context) const { return AsNumber(Evaluate(a_context)); }
	};

	using Terms = std::vector<std::pair<std::string, Term>>;

	struct StatutePunishment
	{
		std::string name;
		Id punishment;
		Terms params;
		Condition condition;
	};

	struct Statute
	{
		Id id;
		std::string title;
		Match match;
		Condition condition;
		std::vector<StatutePunishment> punishments;
	};

	struct Code
	{
		Id id;
		std::vector<std::shared_ptr<const Statute>> statutes;
	};

	struct ForgetEntry
	{
		std::string name;
		Match match;
		double afterDays = 0.0;
		std::shared_ptr<const Expression> whileCounting;  // nullptr: always
	};

	struct ShareEntry
	{
		std::string name;
		Match match;
		std::vector<Id> with;
		double afterDays = 0.0;
		Condition condition;
	};

	struct Jurisdiction
	{
		Id id;
		FormID faction = 0;      // 0 for the one without a faction
		bool everyOther = false;  // without a faction: covers every crime faction that has no jurisdiction of its own
		std::shared_ptr<const Code> code;
		Id enforcement;
		Id presenter;
		Terms presenterParams;
		std::vector<ForgetEntry> forget;
		std::vector<ShareEntry> share;
		std::vector<FormID> territory;
	};

	struct Rule
	{
		Id set;
		Id id;
		double order = 0.0;
		Match match;
		Condition condition;  // timing too: charge.days
		Who who;
		Id encounter;
		Terms params;  // of its encounter
	};

	struct ResponseRule
	{
		Id id;
		Condition condition;
		Terms params;
	};

	struct Effect
	{
		enum class Kind
		{
			kScale,
			kAdd,
			kRemove
		};

		std::string name;
		Kind kind = Kind::kScale;
		Id punishment;
		std::string param;  // scale
		Term by;            // scale
		Terms params;       // add
	};

	struct Modifier
	{
		Id id;
		std::string label;
		Condition condition;  // reads the charges
		bool matchesCharges = false;  // it has a `match`: its effects change the charges it matches
		Match match;
		std::vector<Effect> effects;
	};

	struct MergeRule
	{
		enum class Kind
		{
			kMax,
			kSum,
			kExpression
		};

		Kind kind = Kind::kMax;
		std::shared_ptr<const Expression> expression;
	};

	struct Conversion
	{
		Id id;
		std::string label;
		Id to;
		std::string partial;
		Condition condition;
		Terms params;
	};

	struct PunishmentRules
	{
		Id id;
		std::optional<double> order;
		std::vector<std::pair<std::string, MergeRule>> merge;
		std::vector<Conversion> conversions;

		MergeRule MergeFor(std::string_view a_param) const;
		const Conversion* FindConversion(std::string_view a_id) const;
	};

	// The law in force, compiled. Immutable once published.
	struct CompiledLaw
	{
		std::uint64_t version = 0;
		std::vector<Jurisdiction> jurisdictions;
		std::map<Id, std::shared_ptr<const Code>> codes;
		std::map<Id, std::vector<Rule>> enforcement;  // by set, in order
		std::map<Id, std::vector<ResponseRule>> encounters;
		std::vector<Modifier> modifiers;
		std::map<Id, PunishmentRules> punishments;

		const Jurisdiction* ForFaction(FormID a_faction) const;
		const Jurisdiction* ById(std::string_view a_id) const;
		const PunishmentRules* Punishment(std::string_view a_id) const;
		double OrderOf(std::string_view a_punishment) const;
		const Modifier* FindModifier(std::string_view a_id) const;
		const Rule* FindRule(std::string_view a_set, std::string_view a_id) const;
		const ResponseRule* FindResponse(std::string_view a_encounter, std::string_view a_response) const;
	};

	// Checks the law against the schema, checks that everything it names resolves (within the law, to installed definitions
	// with their handlers, to registered functions and to loaded forms), and compiles it. nullptr and errors if any of it fails.
	std::shared_ptr<const CompiledLaw> CompileLaw(const Json& a_law, const Definitions& a_definitions, const IGame& a_game, Problems& a_errors);
}
