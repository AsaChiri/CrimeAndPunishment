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
		FormID faction = 0;
		FormID keyword = 0;
		std::shared_ptr<const ICondition> conditions;  // checked on the NPC, with the player as target
	};

	struct Handler
	{
		std::string handler;  // a quest, "0x800~Plugin.esp", or a built-in handler, "cnp:fine"
		std::string alias;    // the enforcer alias; "" if none
	};

	// Every call is made on the main thread, except where one says otherwise.
	class IGame
	{
	public:
		virtual ~IGame() = default;

		virtual double Now() const = 0;  // in game days
		virtual FormID Player() const { return 0x14; }

		// "0x123~Plugin.esp" or an editor ID; 0 if it isn't there.
		virtual FormID ResolveForm(std::string_view a_text) const = 0;
		// Forms in saves: plugin name and local ID, and back. 0 or "" if unknown.
		virtual std::string EncodeForm(FormID a_form) const = 0;
		virtual FormID DecodeForm(std::string_view a_text) const = 0;

		virtual double GlobalValue(FormID a_global) const = 0;

		// Actor values by name, such as "Health", and "gold" and "level".
		virtual double ActorValue(FormID a_actor, std::string_view a_name) const = 0;
		// a_what: "faction", "perk", "keyword", "item" (count) or "worn".
		virtual double ActorHas(FormID a_actor, std::string_view a_what, FormID a_form) const = 0;
		// Any thread: a report naming only its victim is made to the victim's crime faction when it is reported.
		virtual FormID CrimeFactionOf(FormID a_actor) const = 0;

		// Whether the player is outside the jurisdiction: its territory, or the locations that name its faction.
		virtual bool IsAway(FormID a_faction, std::span<const FormID> a_territory) const = 0;
		// Whether the player is in the engine's jail, whoever started it.
		virtual bool InJail() const = 0;

		// nullptr and a_error if they don't parse.
		virtual std::shared_ptr<const ICondition> CompileConditions(const std::vector<std::string>& a_conditions, Message& a_error) const = 0;
		virtual bool Check(const ICondition& a_condition, FormID a_subject, FormID a_target) const = 0;

		// A built-in handler, or a quest of a loaded plugin with its alias, if one is named.
		virtual bool HasHandler(const Handler& a_handler) const = 0;

		// The nearest loaded NPC that a_who matches, alive, not in combat, not in a scene and not the player's follower; 0 if none.
		virtual FormID FindEnforcer(const Who& a_who) const = 0;
		virtual bool MatchesWho(const Who& a_who, FormID a_npc, bool a_withConditions) const = 0;

		virtual bool IsAliasFree(const Handler& a_handler) const = 0;
		virtual bool FillAlias(const Handler& a_handler, FormID a_npc) = 0;
		virtual void ClearAlias(const Handler& a_handler) = 0;
		virtual FormID AliasRef(const Handler& a_handler) const = 0;  // 0 if empty
		// Clears one alias and fills the other with the same NPC in one step. Either may have no alias.
		virtual bool MoveEnforcer(const Handler& a_from, const Handler& a_to, FormID a_npc) = 0;

		virtual void BeginEncounter(const Handler& a_handler, std::string_view a_encounter, FormID a_enforcer) = 0;
		virtual void BeginSentencing(const Handler& a_handler, FormID a_jurisdiction, FormID a_enforcer) = 0;
		virtual void BeginPunishment(const Handler& a_handler, std::string_view a_punishment) = 0;
		// However it ended; its alias is already cleared.
		virtual void EncounterEnded(const Handler& a_handler, std::string_view a_encounter) = 0;
		virtual void CustodyEnded(const Handler& a_handler, FormID a_jurisdiction) = 0;
		virtual void PunishmentEnded(const Handler& a_handler, std::string_view a_punishment) = 0;

		virtual void Send(const Event& a_event) = 0;

		// CnP's log.
		virtual void Log(std::string_view a_text) = 0;

		// A message's text in the game's language, where it has the text, else in English; and in English.
		virtual std::string Say(const Message& a_message) const = 0;
		virtual std::string SayInEnglish(const Message& a_message) const = 0;
	};
}
