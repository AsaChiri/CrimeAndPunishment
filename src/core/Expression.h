// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Game.h"
#include "core/Types.h"

#include <functional>

namespace cnp
{
	// Where an expression is written; each place reads different things (05 §4).
	enum class Place
	{
		kStatute,      // incident, offender, victim, jurisdiction, record
		kForget,       // forget and share: incident, offender, victim, jurisdiction, record
		kEnforcement,  // charge, jurisdiction, record, the log, the charges
		kResponse,     // responses, and params of encounters, responses and presenters: offender, enforcer, jurisdiction, record, the log, the charges
		kModifier,     // offender, record, jurisdiction, the charges: a modifier's when and conditions, and its effects without match
		kMatched,      // the same and charge: the effects of a modifier with match
		kRequirement,  // offender, jurisdiction, sentence, record, params, the charges
		kConversion,   // the same and from
		kMerge         // total, next
	};

	std::string_view PlaceName(Place a_place);

	// An incident or a charge as expressions see it. For a punishment due, a charge has only its day.
	struct IncidentView
	{
		std::uint32_t id = 0;
		const Id* crime = nullptr;
		const std::vector<Id>* tags = nullptr;
		const Params* fields = nullptr;
		double day = 0.0;             // reported
		double learned = 0.0;         // the jurisdiction learned of it
		const Id* statute = nullptr;  // for a charge
		double dueSince = -1.0;       // for a punishment due: when it became due, which charge.days and days_known count from; the rest is empty
	};

	// Questions about a jurisdiction and the state, answered by the core. A name is a crime, a tag or a statute: without a colon a
	// tag; with one a crime if one is installed with that ID, otherwise a statute.
	class IExprHost
	{
	public:
		virtual ~IExprHost() = default;

		virtual bool JurisdictionIs(FormID a_jurisdiction, std::string_view a_id) const = 0;
		// Whether the incident or charge is of the name; an incident is of a statute that the jurisdiction's code matches it with.
		virtual bool NameIs(FormID a_jurisdiction, const IncidentView& a_view, bool a_charge, std::string_view a_name) const = 0;
		// Open incidents the jurisdiction knows now of the name, reported (or with a_byLearned, learned of) within a_days (< 0: any
		// time) back from now.
		virtual double CountOpen(FormID a_jurisdiction, std::string_view a_name, double a_days, bool a_byLearned) const = 0;
		// The jurisdiction's charges of the name.
		virtual double CountCharges(FormID a_jurisdiction, std::string_view a_name) const = 0;
		// Sentenced charges of the name in the criminal record, sentenced (or with a_byReport, reported) within a_withinDays (< 0: any
		// time) back from now, by any jurisdiction or only by a_only.
		virtual double CountRecord(std::string_view a_name, double a_withinDays, bool a_byReport, FormID a_only) const = 0;
		// Game days since the encounter last ended or the response was last chosen, in the jurisdiction's log; kNever if it has no entry.
		virtual double DaysSince(FormID a_jurisdiction, std::string_view a_id) const = 0;
		virtual bool Away(FormID a_jurisdiction) const = 0;
		virtual double SentenceValue(const void* a_sentence, std::string_view a_punishment, std::string_view a_param) const = 0;
	};

	// What an evaluation reads. Unset parts read as 0.
	struct ExprContext
	{
		const IGame* game = nullptr;
		const IExprHost* host = nullptr;
		FormID jurisdiction = 0;
		const IncidentView* incident = nullptr;
		const IncidentView* charge = nullptr;
		FormID offender = 0;
		FormID victim = 0;
		FormID enforcer = 0;
		const Params* params = nullptr;
		const Params* from = nullptr;
		double total = 0.0;
		double next = 0.0;
		const void* sentence = nullptr;
	};

	// A function a C++ mod registers for the law: numbers in, a number out. Quick, and changes nothing.
	using ExprFunction = std::function<double(const std::vector<double>& a_args, const ExprContext& a_context)>;

	// A name an expression passes to a built-in function, which must resolve when the law is compiled.
	struct ExprReference
	{
		enum class Kind
		{
			kForm,          // a form, "Plugin.esp|0x800"
			kJurisdiction,  // a jurisdiction of the law
			kPunishment,    // an installed punishment
			kParam,         // a parameter (param) of an installed punishment (text)
			kName,          // a tag (no colon), an installed crime, or a statute of the law
			kLogged,        // an installed encounter, or a response of one
			kCountedFrom,   // what the record counts from: 'sentence' or 'report'
			kOpenFrom       // what `incidents` counts from: 'report' or 'known'
		};

		Kind kind;
		std::string text;
		std::string param;
	};

	// Whether a name read after a prefix holds text: "incident" and "charge" for fields, "params" and "from" for params. Text is compared
	// with ==; every other name is a number.
	using TextNames = std::function<bool(std::string_view a_prefix, std::string_view a_name)>;

	class Expression
	{
	public:
		~Expression();
		Expression(const Expression&) = delete;
		Expression& operator=(const Expression&) = delete;

		// Compiles the text after "=". On failure: nullptr and an error. The names it passes to built-in functions are added to
		// a_references, for the caller to resolve.
		static std::unique_ptr<Expression> Compile(std::string_view a_text, Place a_place, std::string& a_error, std::vector<ExprReference>& a_references,
			const TextNames& a_isText = {});

		double Evaluate(const ExprContext& a_context) const;
		bool Test(const ExprContext& a_context) const { return Evaluate(a_context) != 0.0; }

		const std::string& Text() const { return _text; }

		struct Impl;

	private:
		explicit Expression(std::unique_ptr<Impl> a_impl, std::string a_text);

		std::unique_ptr<Impl> _impl;
		std::string _text;
	};

	// Registers a function under a name with a namespace, such as "arson.damage". False if the name is taken or invalid.
	bool RegisterExprFunction(std::string_view a_name, ExprFunction a_function);
	bool IsExprFunctionRegistered(std::string_view a_name);

	// A deterministic number from an incident and a key, in [a_min, a_max].
	double Roll(std::uint32_t a_incident, std::string_view a_key, double a_min, double a_max);
}
