// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Core.h"

namespace cnp
{
	bool Core::IsWaiting() const
	{
		return _encounter.has_value() || _custody.has_value() || _stage.has_value();
	}

	std::vector<std::pair<FormID, const Rule*>> Core::ApplyingRules() const
	{
		std::vector<std::pair<FormID, const Rule*>> result;
		if (!_law) {
			return result;
		}
		for (const auto& [faction, state] : _states) {
			const auto* law = _law->ForFaction(faction);
			if (!law || law->enforcement.empty()) {
				continue;
			}
			const auto rulesIt = _law->enforcement.find(law->enforcement);
			if (rulesIt == _law->enforcement.end()) {
				continue;
			}
			const auto& charges = Charges(faction);
			if (charges.empty() && state.due.empty()) {
				continue;
			}
			for (const auto& rule : rulesIt->second) {
				const bool forCharges = rule.match.Empty() || rule.match.ForCharges();
				const bool forDue = rule.match.Empty() || rule.match.ForDue();
				bool applies = false;
				if (forCharges) {
					for (const auto& charge : charges) {
						std::vector<Id> punishments;
						for (const auto& item : charge.items) {
							punishments.push_back(item.punishment);
						}
						if (!rule.match.Empty() && !rule.match.Matches(charge.crime, charge.tags, &charge.statute, &punishments)) {
							continue;
						}
						const auto view = ViewOf(charge);
						auto context = Context(faction);
						context.charge = &view;
						if (rule.condition.Test(context, _game.Player(), 0)) {
							applies = true;
							break;
						}
					}
				}
				if (!applies && forDue) {
					for (const auto& due : state.due) {
						if (!rule.match.Empty() && !rule.match.MatchesDue(due.part.punishment)) {
							continue;
						}
						// A punishment due: `charge` is empty, and charge.days counts from when it became due.
						const IncidentView view{ .dueSince = due.day };
						auto context = Context(faction);
						context.charge = &view;
						if (rule.condition.Test(context, _game.Player(), 0)) {
							applies = true;
							break;
						}
					}
				}
				if (applies) {
					result.emplace_back(faction, &rule);
				}
			}
		}
		// Lower order first; with equal orders, by the jurisdiction's ID, then the rule's name, alphabetically. A jurisdiction without a faction
		// covers several factions; between those, the faction decides.
		auto jurisdiction = [&](FormID a_faction) -> const Id& {
			static const Id none;
			const auto* found = _law->ForFaction(a_faction);
			return found ? found->id : none;
		};
		std::ranges::stable_sort(result, [&](const auto& a_left, const auto& a_right) {
			if (a_left.second->order != a_right.second->order) {
				return a_left.second->order < a_right.second->order;
			}
			const auto& left = jurisdiction(a_left.first);
			const auto& right = jurisdiction(a_right.first);
			if (left != right) {
				return left < right;
			}
			if (a_left.second->id != a_right.second->id) {
				return a_left.second->id < a_right.second->id;
			}
			return a_left.first < a_right.first;
		});
		return result;
	}

	bool Core::IsEnforcerWanted(FormID a_npc) const
	{
		if (IsWaiting()) {
			return false;
		}
		Invalidate();  // a mod asks: the charges are worked out again
		for (const auto& [faction, rule] : ApplyingRules()) {
			const auto* definition = _definitions.Encounter(rule->encounter);
			if (definition && _game.MatchesWho(rule->who, a_npc, false)) {
				return true;
			}
		}
		return false;
	}

	void Core::TryBegin()
	{
		if (IsWaiting()) {
			return;
		}
		// The first rule whose `who` matches a loaded NPC decides. While its alias isn't free, enforcement waits.
		for (const auto& [faction, rule] : ApplyingRules()) {
			if (const FormID npc = _game.FindEnforcer(rule->who)) {
				Begin(*rule, faction, npc);
				return;
			}
		}
	}

	bool Core::Begin(const Rule& a_rule, FormID a_jurisdiction, FormID a_npc)
	{
		const auto* definition = _definitions.Encounter(a_rule.encounter);
		if (!definition) {
			return false;
		}
		if (!_game.IsAliasFree(definition->handler) || !_game.FillAlias(definition->handler, a_npc)) {
			return false;
		}
		_encounter = Encounter{ .definition = definition->id, .jurisdiction = a_jurisdiction, .began = Now(), .set = a_rule.set, .rule = a_rule.id };
		_game.BeginEncounter(definition->handler, definition->id, a_npc);
		Send(EventType::kEncounterBegan, a_jurisdiction, definition->id);
		if (!_wasWaiting) {
			_wasWaiting = true;
			Send(EventType::kEnforcementChanged, 0);
		}
		return true;
	}

	Id Core::RequestEncounter(FormID a_npc)
	{
		if (IsWaiting()) {
			return {};
		}
		Invalidate();  // a mod asks: the charges are worked out again
		for (const auto& [faction, rule] : ApplyingRules()) {
			if (_game.MatchesWho(rule->who, a_npc, true) && Begin(*rule, faction, a_npc)) {
				return _encounter->definition;
			}
		}
		return {};
	}

	Id Core::GetRunningEncounter() const
	{
		return _encounter ? _encounter->definition : Id();
	}

	const Encounter* Core::FindEncounter(std::string_view a_id) const
	{
		return _encounter && !a_id.empty() && IEquals(_encounter->definition, a_id) ? &*_encounter : nullptr;
	}

	FormID Core::GetEnforcer(std::string_view a_encounter) const
	{
		const auto* encounter = FindEncounter(a_encounter);
		const auto* definition = encounter ? _definitions.Encounter(encounter->definition) : nullptr;
		return definition ? _game.AliasRef(definition->handler) : 0;
	}

	FormID Core::StandsFor(FormID a_npc) const
	{
		if (!a_npc || !_law) {
			return 0;
		}
		if (_encounter) {
			return _encounter->jurisdiction;
		}
		const FormID faction = _game.CrimeFactionOf(a_npc);
		return faction && _law->ForFaction(faction) ? faction : 0;
	}

	void Core::EndEncounter(bool a_submitted)
	{
		if (!_encounter) {
			return;
		}
		const auto encounter = *_encounter;
		_encounter.reset();
		_states[encounter.jurisdiction].log[encounter.definition] = Now();
		if (const auto* definition = _definitions.Encounter(encounter.definition)) {
			if (!a_submitted) {
				_game.ClearAlias(definition->handler);  // on submitting, the NPC has moved to the presenter's alias already
			}
			_game.EncounterEnded(definition->handler, encounter.definition);
		}
		Send(EventType::kEncounterEnded, encounter.jurisdiction, encounter.definition, a_submitted ? 1.0 : 0.0);
	}

	void Core::CheckRunning()
	{
		const double now = Now();
		if (_encounter) {
			const auto* definition = _definitions.Encounter(_encounter->definition);
			const bool timedOut = !definition || now - _encounter->began >= definition->timeoutHours / 24.0 - 1e-9;
			if (timedOut || !HasSomethingToSentence(_encounter->jurisdiction)) {
				EndEncounter(false);
			}
		}
		if (_custody) {
			const auto* presenter = _definitions.Presenter(_custody->presenter);
			const bool timedOut = !presenter || now - _custody->began >= presenter->timeoutHours / 24.0 - 1e-9;
			if (timedOut || !HasSomethingToSentence(_custody->jurisdiction)) {
				EndCustodyNow();
			}
		}
	}

	std::vector<Id> Core::GetResponses(std::string_view a_encounter) const
	{
		std::vector<Id> result;
		const auto* encounter = FindEncounter(a_encounter);
		if (!encounter || !_law) {
			return result;
		}
		const auto* definition = _definitions.Encounter(encounter->definition);
		const auto rules = _law->encounters.find(encounter->definition);
		if (!definition || rules == _law->encounters.end()) {
			return result;
		}
		auto context = Context(encounter->jurisdiction);
		context.enforcer = GetEnforcer(encounter->definition);
		for (const auto& rule : rules->second) {
			if (definition->Response(rule.id) && rule.condition.Test(context, _game.Player(), context.enforcer)) {
				result.push_back(rule.id);
			}
		}
		return result;
	}

	bool Core::ChooseResponse(std::string_view a_encounter, std::string_view a_response)
	{
		const auto responses = GetResponses(a_encounter);
		const auto response = Lower(a_response);
		if (std::ranges::find(responses, response) == responses.end()) {
			return false;
		}
		_states[_encounter->jurisdiction].log[response] = Now();
		Send(EventType::kResponseChosen, _encounter->jurisdiction, response);
		Refresh();
		return true;
	}

	// ---- Params ----

	Params Core::ParamsOf(std::string_view a_of) const
	{
		const auto of = Lower(a_of);
		if (const auto* encounter = _encounter ? _definitions.Encounter(_encounter->definition) : nullptr) {
			auto context = Context(_encounter->jurisdiction);
			context.enforcer = GetEnforcer(_encounter->definition);
			if (of == encounter->id) {
				const auto* rule = _law ? _law->FindRule(_encounter->set, _encounter->rule) : nullptr;
				if (rule && rule->encounter != encounter->id) {
					rule = nullptr;  // the rule now begins another encounter
				}
				return EvaluateTerms(encounter->params, rule ? &rule->params : nullptr, context);
			}
			if (const auto* response = encounter->Response(of)) {
				const auto* rule = _law ? _law->FindResponse(encounter->id, response->id) : nullptr;
				return EvaluateTerms(response->params, rule ? &rule->params : nullptr, context);
			}
		}
		if (_custody && of == _custody->presenter) {
			const auto* presenter = _definitions.Presenter(_custody->presenter);
			if (!presenter) {
				return {};
			}
			const auto* law = _law ? _law->ForFaction(_custody->jurisdiction) : nullptr;
			const bool set = law && law->presenter == presenter->id;  // the jurisdiction's presenter now
			auto context = Context(_custody->jurisdiction);
			context.enforcer = _custody->enforcer;
			return EvaluateTerms(presenter->params, set ? &law->presenterParams : nullptr, context);
		}
		if (_stage && _stage->current) {
			if (const auto* due = FindDue(_stage->current); due && due->part.punishment == of) {
				return Merged(due->part);
			}
		}
		return {};
	}

	double Core::GetParamFloat(std::string_view a_of, std::string_view a_param) const
	{
		if (_stopped) {
			return 0.0;
		}
		const auto* value = ParamsOf(a_of).Find(Lower(a_param));
		return value ? AsNumber(*value) : 0.0;
	}

	std::string Core::GetParamString(std::string_view a_of, std::string_view a_param) const
	{
		if (_stopped) {
			return {};
		}
		const auto params = ParamsOf(a_of);
		const auto* value = params.Find(Lower(a_param));
		const auto* text = value ? std::get_if<std::string>(value) : nullptr;
		return text ? *text : std::string();
	}

	FormID Core::GetParamForm(std::string_view a_of, std::string_view a_param) const
	{
		return static_cast<FormID>(GetParamFloat(a_of, a_param));
	}

	void Core::CancelEncounter(std::string_view a_encounter)
	{
		if (!FindEncounter(a_encounter)) {
			return;
		}
		EndEncounter(false);
		Refresh();
	}

	// ---- Custody ----

	bool Core::SubmitTo(FormID a_npc)
	{
		if (!a_npc || _custody || _stage || !_law) {
			return false;
		}
		Invalidate();  // a mod asks: the charges are worked out again
		const FormID jurisdiction = StandsFor(a_npc);
		const auto* law = jurisdiction ? _law->ForFaction(jurisdiction) : nullptr;
		if (!law || !HasSomethingToSentence(jurisdiction)) {
			return false;
		}
		// The compiled law names an installed presenter for every jurisdiction.
		const auto* presenter = _definitions.Presenter(law->presenter);
		if (!presenter) {
			return false;
		}

		Handler from;
		// While an encounter runs, the player submits to its jurisdiction, whoever the NPC is; the NPC in its alias moves on, or the alias is cleared.
		if (_encounter) {
			if (const auto* definition = _definitions.Encounter(_encounter->definition)) {
				if (_game.AliasRef(definition->handler) == a_npc) {
					from = definition->handler;
				} else {
					_game.ClearAlias(definition->handler);
				}
			}
		}
		_game.MoveEnforcer(from, presenter->handler, a_npc);
		EndEncounter(true);

		_states[jurisdiction].log.clear();
		_custody = Custody{ .jurisdiction = jurisdiction, .enforcer = a_npc, .presenter = presenter->id, .began = Now() };
		_game.BeginSentencing(presenter->handler, jurisdiction, a_npc);
		Refresh();
		return true;
	}

	Id Core::GetCustody() const
	{
		return _custody ? _custody->presenter : Id();
	}

	bool Core::InCustodyOf(FormID a_jurisdiction) const
	{
		return _custody && _custody->jurisdiction == a_jurisdiction;
	}

	void Core::EndCustody(std::string_view a_presenter)
	{
		if (!_custody || !IEquals(_custody->presenter, a_presenter)) {
			return;
		}
		EndCustodyNow();
	}

	void Core::EndCustodyNow()
	{
		if (!_custody) {
			return;
		}
		CloseCustody();
		Refresh();
	}

	// Clears the presenter's alias and tells its quest, however custody ended.
	void Core::CloseCustody()
	{
		const auto custody = *_custody;
		_custody.reset();
		_sentences.clear();  // a sentence belongs to its custody
		if (const auto* presenter = _definitions.Presenter(custody.presenter)) {
			_game.ClearAlias(presenter->handler);
			_game.CustodyEnded(presenter->handler, custody.jurisdiction);
		}
	}

	FormID Core::EnforcerOfCustody() const
	{
		return _custody ? _custody->enforcer : 0;
	}
}
