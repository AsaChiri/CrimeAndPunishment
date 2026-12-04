// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Events.h"
#include "core/Types.h"

#include <span>

namespace cnp
{
	// Creation Kit conditions, compiled by the game side.
	class ICondition
	{
	public:
		virtual ~ICondition() = default;
	};

	// Which NPCs an enforcement rule means: all that is given must hold.
	struct Who
	{
		FormID faction = 0;        // members of this faction
		FormID keyword = 0;        // NPCs with this keyword
		std::shared_ptr<const ICondition> conditions;  // checked on the NPC, with the player as target
	};

	// A quest that handles an encounter, a presenter or a punishment, or a built-in handler.
	struct Handler
	{
		std::string handler;  // "Plugin.esp|0x800" or "cnp:fine"
		std::string alias;    // the enforcer alias, if any
	};

	// What the core needs from the game. The bridge implements it; tests fake it.
	// Every call is made on the main thread.
	class IGame
	{
	public:
		virtual ~IGame() = default;

		// ---- Questions ----
		virtual double Now() const = 0;  // game days passed
		virtual FormID Player() const { return 0x14; }

		// A form from "Plugin.esp|0x123" or an editor ID; 0 if it isn't there.
		virtual FormID ResolveForm(std::string_view a_text) const = 0;
		// Forms in saves: plugin name and local ID, and back. 0 or "" if unknown.
		virtual std::string EncodeForm(FormID a_form) const = 0;
		virtual FormID DecodeForm(std::string_view a_text) const = 0;

		// The value of a GlobalVariable.
		virtual double GlobalValue(FormID a_global) const = 0;

		// An actor's value: actor values by name, such as "Health", and "gold" and "level".
		virtual double ActorValue(FormID a_actor, std::string_view a_name) const = 0;
		// "faction", "perk", "keyword", "item" (count), "worn".
		virtual double ActorHas(FormID a_actor, std::string_view a_what, FormID a_form) const = 0;
		virtual FormID CrimeFactionOf(FormID a_actor) const = 0;

		// Whether the player's location is outside a jurisdiction: its territory, or the locations that name its faction.
		virtual bool IsAway(FormID a_faction, std::span<const FormID> a_territory) const = 0;

		// Creation Kit conditions. nullptr and an error if they don't parse.
		virtual std::shared_ptr<const ICondition> CompileConditions(const std::vector<std::string>& a_conditions, std::string& a_error) const = 0;
		virtual bool Check(const ICondition& a_condition, FormID a_subject, FormID a_target) const = 0;

		// Whether a handler is there: a built-in one, or a quest of a loaded plugin with its alias, if one is named.
		virtual bool HasHandler(const Handler& a_handler) const = 0;

		// ---- Enforcement ----
		// The nearest loaded NPC that `who` matches, alive, not in combat, not in a scene and not the player's follower; 0 if none.
		virtual FormID FindEnforcer(const Who& a_who) const = 0;
		// Whether `who` matches this NPC. Without conditions when a_withConditions is false.
		virtual bool MatchesWho(const Who& a_who, FormID a_npc, bool a_withConditions) const = 0;

		// ---- Handlers ----
		virtual bool IsAliasFree(const Handler& a_handler) const = 0;
		// Fills the alias with the NPC; false if it can't.
		virtual bool FillAlias(const Handler& a_handler, FormID a_npc) = 0;
		virtual void ClearAlias(const Handler& a_handler) = 0;
		// The NPC in the handler's alias; 0 if it is empty.
		virtual FormID AliasRef(const Handler& a_handler) const = 0;
		// Clears one alias and fills the other with the same NPC in one step. Either may have no alias.
		virtual bool MoveEnforcer(const Handler& a_from, const Handler& a_to, FormID a_npc) = 0;

		// Handler events, each with the ID of the definition that runs: one of each runs at a time.
		virtual void BeginEncounter(const Handler& a_handler, std::string_view a_encounter, FormID a_enforcer) = 0;
		virtual void BeginSentencing(const Handler& a_handler, FormID a_jurisdiction, FormID a_enforcer) = 0;
		virtual void BeginPunishment(const Handler& a_handler, std::string_view a_punishment) = 0;
		// The encounter, the custody or the punishment ended, however it ended; an alias is already cleared.
		virtual void EncounterEnded(const Handler& a_handler, std::string_view a_encounter) = 0;
		virtual void CustodyEnded(const Handler& a_handler, FormID a_jurisdiction) = 0;
		virtual void PunishmentEnded(const Handler& a_handler, std::string_view a_punishment) = 0;

		// ---- Events, to scripts and listeners ----
		virtual void Send(const Event& a_event) = 0;

		// ---- CnP's log (02 §11): validation reports, failed changes of the law, script calls to the engine's crime functions ----
		virtual void Log(std::string_view a_text) = 0;
	};
}
