// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

namespace cnp
{
	// One reported occurrence of a crime. Open until sentenced, pardoned or forgotten everywhere.
	struct Incident
	{
		std::uint32_t id = 0;
		Id crime;
		FormID origin = 0;  // the jurisdiction's faction where it happened: the one it was reported to
		FormID victim = 0;
		double day = 0.0;   // when it was reported, in game days
		Params fields;
	};

	// A jurisdiction's knowledge of an incident.
	struct Knowledge
	{
		double since = 0.0;    // when it learned of it: the report day where it was reported, the day it was shared elsewhere
		double counted = 0.0;  // days counted toward forgetting it
	};

	// What a source of a sentence's value was.
	struct Source
	{
		enum class Kind
		{
			kCharge,
			kModifier,
			kConversion,
			kDue
		};

		Kind kind = Kind::kCharge;
		std::uint32_t incident = 0;  // charge
		Id id;                       // charge: statute; modifier; conversion: punishment/conversion; due: punishment

		bool operator==(const Source&) const = default;
	};

	// One punishment of a sentence, or one still due.
	struct Part
	{
		Id punishment;
		std::optional<Params> original;   // can be converted
		std::optional<Params> converted;  // came from a conversion: can't be converted again
		std::vector<Source> sources;
		bool violent = false;             // counts toward violent crime gold

		bool Empty() const { return !original && !converted; }
	};

	struct Due
	{
		std::uint32_t id = 0;
		double day = 0.0;  // when it became due
		Part part;
	};

	struct JurisdictionState
	{
		std::map<std::uint32_t, Knowledge> known;
		std::set<std::uint32_t> forgotten;  // forgotten or pardoned here; not learned again
		std::map<Id, double> log;           // response or encounter → when last chosen or ended
		std::vector<Due> due;
	};

	// A sentenced incident keeps only crime, statute, the days of the report and of the sentence, and the jurisdiction that sentenced it.
	struct RecordEntry
	{
		Id crime;
		Id statute;
		double day = 0.0;        // reported
		double sentenced = 0.0;
		FormID jurisdiction = 0;
	};

	// The running encounter, named by its definition: one runs at a time.
	struct Encounter
	{
		Id definition;
		FormID jurisdiction = 0;
		double began = 0.0;
		Id set;   // the set of enforcement rules, and
		Id rule;  // the rule in it that began it
	};

	// Custody, named by its presenter.
	struct Custody
	{
		FormID jurisdiction = 0;
		FormID enforcer = 0;
		Id presenter;
		double began = 0.0;
	};

	// The punishments of an accepted sentence, carried out one after the other.
	struct PunishmentStage
	{
		FormID jurisdiction = 0;
		std::vector<std::uint32_t> queue;  // due IDs, in order
		std::size_t next = 0;
		std::uint32_t current = 0;
	};

	// One statute applied to one open incident a jurisdiction knows of.
	struct ChargeItem
	{
		Id name;
		Id punishment;
		Params params;
	};

	struct Charge
	{
		std::uint32_t incident = 0;
		Id statute;
		Id crime;
		std::vector<Id> tags;
		double day = 0.0;      // the incident was reported
		double learned = 0.0;  // the jurisdiction learned of it
		bool violent = false;
		std::vector<ChargeItem> items;
		Params fields;
	};

	struct AppliedConversion
	{
		Id punishment;
		Id conversion;
		double amount = 0.0;
	};

	struct Sentence
	{
		std::uint32_t id = 0;
		FormID jurisdiction = 0;
		std::uint64_t lawVersion = 0;
		std::vector<Id> modifiers;
		std::vector<AppliedConversion> conversions;  // in the order they were made
		std::vector<Charge> charges;  // with the effects of modifiers that match charges
		std::vector<Part> parts;      // in the law's order
		std::vector<std::uint32_t> due;  // punishments due that joined it

		const Part* Find(std::string_view a_punishment) const;
		Part* Find(std::string_view a_punishment);
	};
}
