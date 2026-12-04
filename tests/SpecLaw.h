// SPDX-License-Identifier: GPL-3.0-or-later
// A small law for the tests: each test merges in what it needs.
#pragma once

#include "FakeGame.h"

namespace cnp::test
{
	inline constexpr std::string_view kSpecLaw = R"x({
	  "jurisdictions": {
	    "s:whiterun": { "faction": "Skyrim.esm|0x267EA", "code": "s:code", "enforcement": "s:rules", "presenter": "guards:conversation" },
	    "s:rift":     { "faction": "Skyrim.esm|0x2816B", "code": "s:code", "enforcement": "s:rift_rules", "presenter": "guards:conversation" },
	    "s:others":   { "code": "s:code", "presenter": "guards:conversation" }
	  },
	  "codes": { "s:code": { "statutes": { "s:theft": {}, "s:assault": {} } } },
	  "statutes": {
	    "s:theft": { "match": { "crimes": ["skyrim:theft"] },
	                 "punishments": { "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=incident.unitValue" } },
	                                  "goods": { "punishment": "skyrim:confiscation" } } },
	    "s:assault": { "match": { "crimes": ["skyrim:assault"] },
	                   "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 40 } },
	                                    "jail": { "punishment": "skyrim:jail", "params": { "days": 2, "skillLoss": 10 } } } }
	  },
	  "enforcement": {
    "s:rules":      { "arrest": { "order": 10, "who": { "faction": "Skyrim.esm|0x267EA", "conditions": ["IsGuard == 1"] }, "encounter": "guards:arrest" } },
    "s:rift_rules": { "arrest": { "order": 10, "who": { "faction": "Skyrim.esm|0x2816B", "conditions": ["IsGuard == 1"] }, "encounter": "guards:arrest" } } },
	  "encounters": { "guards:arrest": { "responses": { "guards:resist": {}, "guards:bribe": {} } } },
	  "punishments": {
	    "skyrim:confiscation": { "order": 10 },
	    "skyrim:fine": { "order": 20, "merge": { "gold": "sum" },
	      "conversions": { "serve": { "label": "$Serve", "to": "skyrim:jail",
	                                  "params": { "days": "=clamp(1, trunc(from.gold / 100), 7)", "skillLoss": "=trunc(from.gold / 10)" } } } },
	    "skyrim:jail": { "order": 30, "merge": { "days": "sum", "skillLoss": "sum" },
	      "conversions": { "buy_off": { "label": "$BuyOff", "to": "skyrim:fine", "partial": "days", "params": { "gold": "=from.days * 200" } } } }
	  }
	})x";

	// The spec law, with a merge patch on top.
	struct SpecWorld : World
	{
		explicit SpecWorld(std::string_view a_patch = {}) :
			World(LawFile::kNone)
		{
			Law(kSpecLaw);
			if (!a_patch.empty()) {
				Law(a_patch, true);
			}
		}

		// Merges a patch into the law; returns the error, "" if it was taken.
		std::string Try(std::string_view a_patch)
		{
			std::string error;
			const auto patch = json::Parse(a_patch, error);
			if (!patch) {
				return "not JSON: " + error;
			}
			return core.ImportLaw(*patch, true);
		}

		std::uint32_t Steal(FormID a_jurisdiction, double a_value, double a_count = 1) { return ReportCrime("skyrim:theft", a_jurisdiction, Theft(a_count, a_value)); }

		double Value(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_param) const
		{
			return core.GetSentenceValue(a_sentence, a_punishment, a_param);
		}

		// Leaves a fine of this gold due in the jurisdiction: a theft sentenced, its goods taken, and its fine failed.
		void DueFine(FormID a_jurisdiction, double a_gold)
		{
			Steal(a_jurisdiction, a_gold);
			if (!core.AcceptSentence(Sentence(a_jurisdiction))) {
				throw std::runtime_error("AcceptSentence refused");
			}
			core.PunishmentDone("skyrim:confiscation", true);
			core.PunishmentDone("skyrim:fine", false);  // the fine fails
		}

		// A param of the first charge of this crime in the jurisdiction, merged over that charge's punishments of that ID.
		double ChargeValue(FormID a_jurisdiction, std::string_view a_crime, std::string_view a_punishment, std::string_view a_param)
		{
			for (const auto& charge : core.Charges(a_jurisdiction)) {
				if (charge.crime != Lower(a_crime)) {
					continue;
				}
				double value = 0.0;
				for (const auto& item : charge.items) {
					if (item.punishment == Lower(a_punishment)) {
						value += item.params.Number(a_param);
					}
				}
				return value;
			}
			return -1.0;
		}
	};

	// A statute that charges test:vandalism with test:mixed, its float `x` set by an expression: the expression's value, read in a statute.
	inline std::string MixedStatute(std::string_view a_expression)
	{
		return std::format(R"x({{ "statutes": {{ "s:mixed": {{ "match": {{ "crimes": ["test:vandalism"] }},
		                       "punishments": {{ "m": {{ "punishment": "test:mixed", "params": {{ "x": "{}" }} }} }} }} }},
		                       "codes": {{ "s:code": {{ "statutes": {{ "s:mixed": {{}} }} }} }} }})x",
			a_expression);
	}
}
