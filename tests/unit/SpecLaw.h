// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "FakeGame.h"

#include <catch2/catch_test_macros.hpp>

namespace cnp::test
{
	// Six jurisdictions with the same two statutes; Whiterun and the Rift have their guards arrest.
	inline constexpr std::string_view kSpecLaw = R"x({
	  "jurisdictions": {
	    "s:whiterun": { "faction": "0x267EA~Skyrim.esm", "presenter": "guards:conversation",
	      "statutes": {
	        "s:theft":   { "match": { "crimes": ["skyrim:theft"] },
	                       "punishments": { "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=incident.unitValue" } },
	                                        "goods": { "punishment": "skyrim:confiscation" } } },
	        "s:assault": { "match": { "crimes": ["skyrim:assault"] },
	                       "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 40 } },
	                                        "jail": { "punishment": "skyrim:jail", "params": { "days": 2, "skillLoss": 10 } } } } },
	      "enforcement": { "arrest": { "order": 10, "who": { "faction": "0x267EA~Skyrim.esm", "conditions": ["Self IsGuard NONE == 1"] }, "encounter": "guards:arrest" } } },
	    "s:rift": { "faction": "0x2816B~Skyrim.esm", "presenter": "guards:conversation",
	      "statutes": {
	        "s:theft":   { "match": { "crimes": ["skyrim:theft"] },
	                       "punishments": { "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=incident.unitValue" } },
	                                        "goods": { "punishment": "skyrim:confiscation" } } },
	        "s:assault": { "match": { "crimes": ["skyrim:assault"] },
	                       "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 40 } },
	                                        "jail": { "punishment": "skyrim:jail", "params": { "days": 2, "skillLoss": 10 } } } } },
	      "enforcement": { "arrest": { "order": 10, "who": { "faction": "0x2816B~Skyrim.esm", "conditions": ["Self IsGuard NONE == 1"] }, "encounter": "guards:arrest" } } },
	    "s:haafingar": { "faction": "0x29DB0~Skyrim.esm", "presenter": "guards:conversation",
	      "statutes": {
	        "s:theft":   { "match": { "crimes": ["skyrim:theft"] },
	                       "punishments": { "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=incident.unitValue" } },
	                                        "goods": { "punishment": "skyrim:confiscation" } } },
	        "s:assault": { "match": { "crimes": ["skyrim:assault"] },
	                       "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 40 } },
	                                        "jail": { "punishment": "skyrim:jail", "params": { "days": 2, "skillLoss": 10 } } } } } },
	    "s:eastmarch": { "faction": "0x267E3~Skyrim.esm", "presenter": "guards:conversation",
	      "statutes": {
	        "s:theft":   { "match": { "crimes": ["skyrim:theft"] },
	                       "punishments": { "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=incident.unitValue" } },
	                                        "goods": { "punishment": "skyrim:confiscation" } } },
	        "s:assault": { "match": { "crimes": ["skyrim:assault"] },
	                       "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 40 } },
	                                        "jail": { "punishment": "skyrim:jail", "params": { "days": 2, "skillLoss": 10 } } } } } },
	    "s:reach": { "faction": "0x2816C~Skyrim.esm", "presenter": "guards:conversation",
	      "statutes": {
	        "s:theft":   { "match": { "crimes": ["skyrim:theft"] },
	                       "punishments": { "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=incident.unitValue" } },
	                                        "goods": { "punishment": "skyrim:confiscation" } } },
	        "s:assault": { "match": { "crimes": ["skyrim:assault"] },
	                       "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 40 } },
	                                        "jail": { "punishment": "skyrim:jail", "params": { "days": 2, "skillLoss": 10 } } } } } },
	    "s:falkreath": { "faction": "0x28170~Skyrim.esm", "presenter": "guards:conversation",
	      "statutes": {
	        "s:theft":   { "match": { "crimes": ["skyrim:theft"] },
	                       "punishments": { "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=incident.unitValue" } },
	                                        "goods": { "punishment": "skyrim:confiscation" } } },
	        "s:assault": { "match": { "crimes": ["skyrim:assault"] },
	                       "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 40 } },
	                                        "jail": { "punishment": "skyrim:jail", "params": { "days": 2, "skillLoss": 10 } } } } } }
	  },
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

	// The IDs of its jurisdictions, for a change to all of them.
	inline constexpr std::array<std::string_view, 6> kSpecJurisdictions{ "s:whiterun", "s:rift", "s:haafingar", "s:eastmarch", "s:reach", "s:falkreath" };

	// a_statutes, a JSON object of statutes, added to every jurisdiction of the spec law.
	inline std::string InEveryJurisdiction(std::string_view a_statutes)
	{
		std::string jurisdictions;
		for (const auto id : kSpecJurisdictions) {
			jurisdictions += std::format(R"({}"{}": {{ "statutes": {} }})", jurisdictions.empty() ? "" : ", ", id, a_statutes);
		}
		return std::format(R"({{ "jurisdictions": {{ {} }} }})", jurisdictions);
	}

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

		std::string Try(std::string_view a_patch)
		{
			Message error;
			const auto patch = json::Parse(a_patch, error);
			if (!patch) {
				return "not JSON: " + error.detail;
			}
			return core.ImportLaw(*patch, true);
		}

		std::uint32_t Steal(FormID a_jurisdiction, double a_value, double a_count = 1) { return ReportCrime("skyrim:theft", a_jurisdiction, Theft(a_count, a_value)); }

		double Value(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_param) const
		{
			return core.GetSentenceValue(a_sentence, a_punishment, a_param);
		}

		void DueFine(FormID a_jurisdiction, double a_gold)
		{
			Steal(a_jurisdiction, a_gold);
			if (!core.AcceptSentence(Sentence(a_jurisdiction))) {
				throw std::runtime_error("AcceptSentence refused");
			}
			core.PunishmentDone("skyrim:confiscation", true);
			core.PunishmentDone("skyrim:fine", false);
		}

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

	inline std::string MixedStatute(std::string_view a_expression)
	{
		return InEveryJurisdiction(std::format(R"x({{ "s:mixed": {{ "match": {{ "crimes": ["test:vandalism"] }},
		                       "punishments": {{ "m": {{ "punishment": "test:mixed", "params": {{ "x": "{}" }} }} }} }} }})x",
			a_expression));
	}

	inline double Mixed(const World& a_world, FormID a_jurisdiction)
	{
		return FirstChargeParam(a_world, a_jurisdiction, "test:vandalism", "test:mixed", "x");
	}

	inline constexpr std::string_view kForgetBeforeEncounterTimeout = R"({ "jurisdictions": { "s:whiterun": { "forget": { "all": { "afterDays": 0.02 } } } } })";

	inline Npc& NpcOf(World& a_world, FormID a_id)
	{
		return *std::ranges::find(a_world.game.npcs, a_id, &Npc::id);
	}

	// The guard is made busy, so that no other encounter begins with it.
	inline void Arrest(SpecWorld& a_world, FormID a_jurisdiction = kWhiterun, FormID a_guard = kGuard)
	{
		a_world.game.AddGuard(a_guard, a_jurisdiction);
		a_world.Steal(a_jurisdiction, 10);
		REQUIRE(a_world.core.GetRunningEncounter() == "guards:arrest");
		NpcOf(a_world, a_guard).available = false;
	}

	inline void RealismArrest(World& a_world)
	{
		a_world.game.AddGuard(kGuard, kWhiterun);
		a_world.Necklace();
		REQUIRE(a_world.core.GetRunningEncounter() == "guards:arrest");
		NpcOf(a_world, kGuard).available = false;
	}

	inline const Handler& EncounterHandler(const World& a_world, std::string_view a_encounter)
	{
		return a_world.core.GetDefinitions().Encounter(a_encounter)->handler;
	}

	inline std::optional<double> Logged(const World& a_world, FormID a_jurisdiction, std::string_view a_id)
	{
		const auto* state = a_world.core.StateOf(a_jurisdiction);
		if (!state) {
			return std::nullopt;
		}
		const auto it = state->log.find(Id(a_id));
		return it == state->log.end() ? std::nullopt : std::optional(it->second);
	}

	inline Json Parsed(std::string_view a_text)
	{
		Message error;
		const auto value = json::Parse(a_text, error);
		INFO(error.detail);
		REQUIRE(value);
		return *value;
	}

	inline void CheckSameRecord(const RecordEntry& a_saved, const RecordEntry& a_loaded)
	{
		CHECK(a_loaded.crime == a_saved.crime);
		CHECK(a_loaded.statute == a_saved.statute);
		CHECK(a_loaded.day == a_saved.day);
		CHECK(a_loaded.sentenced == a_saved.sentenced);
		CHECK(a_loaded.jurisdiction == a_saved.jurisdiction);
	}
}
