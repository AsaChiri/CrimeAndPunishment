// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Game.h"

namespace RE
{
	class BGSKeyword;
	class BGSRefAlias;
	class TESQuest;
}

namespace cnp::bridge
{
	class BuiltinHandlers;

	class Game final : public IGame
	{
	public:
		// Carry out the punishments of cnp:fine, cnp:confiscation and cnp:jail.
		void SetBuiltinHandlers(BuiltinHandlers& a_handlers) { _builtin = &a_handlers; }
		// After the game's data is loaded.
		void FindStoryEventKeywords();

		double Now() const override;
		FormID Player() const override;
		FormID ResolveForm(std::string_view a_text) const override;
		std::string EncodeForm(FormID a_form) const override;
		FormID DecodeForm(std::string_view a_text) const override;
		double GlobalValue(FormID a_global) const override;
		double ActorValue(FormID a_actor, std::string_view a_name) const override;
		double ActorHas(FormID a_actor, std::string_view a_what, FormID a_form) const override;
		FormID CrimeFactionOf(FormID a_actor) const override;
		bool IsAway(FormID a_faction, std::span<const FormID> a_territory) const override;
		bool InJail() const override;
		std::shared_ptr<const ICondition> CompileConditions(const std::vector<std::string>& a_conditions, Message& a_error) const override;
		bool Check(const ICondition& a_condition, FormID a_subject, FormID a_target) const override;
		bool HasHandler(const Handler& a_handler) const override;
		FormID FindEnforcer(const Who& a_who) const override;
		bool MatchesWho(const Who& a_who, FormID a_npc, bool a_withConditions) const override;
		bool IsAliasFree(const Handler& a_handler) const override;
		bool FillAlias(const Handler& a_handler, FormID a_npc) override;
		void ClearAlias(const Handler& a_handler) override;
		FormID AliasRef(const Handler& a_handler) const override;
		bool MoveEnforcer(const Handler& a_from, const Handler& a_to, FormID a_npc) override;
		void BeginEncounter(const Handler& a_handler, std::string_view a_encounter, FormID a_enforcer) override;
		void BeginSentencing(const Handler& a_handler, FormID a_jurisdiction, FormID a_enforcer) override;
		void BeginPunishment(const Handler& a_handler, std::string_view a_punishment) override;
		void EncounterEnded(const Handler& a_handler, std::string_view a_encounter) override;
		void CustodyEnded(const Handler& a_handler, FormID a_jurisdiction) override;
		void PunishmentEnded(const Handler& a_handler, std::string_view a_punishment) override;
		void Send(const Event& a_event) override;
		void Log(std::string_view a_text) override;
		std::string Say(const Message& a_message) const override;
		std::string SayInEnglish(const Message& a_message) const override;

	private:
		RE::TESQuest* QuestOf(const Handler& a_handler) const;
		RE::BGSRefAlias* AliasOf(const Handler& a_handler) const;

		std::map<EventType, RE::BGSKeyword*> _storyEventKeywords;
		BuiltinHandlers* _builtin = nullptr;
	};
}
