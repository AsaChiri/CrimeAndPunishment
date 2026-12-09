// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Core.h"

#include <cmath>
#include <format>
#include <utility>

namespace cnp
{
	const Part* Sentence::Find(std::string_view a_punishment) const
	{
		for (const auto& part : parts) {
			if (IEquals(part.punishment, a_punishment)) {
				return &part;
			}
		}
		return nullptr;
	}

	Part* Sentence::Find(std::string_view a_punishment)
	{
		return const_cast<Part*>(std::as_const(*this).Find(a_punishment));
	}

	// ---- Values ----

	Params Core::EmptyParams(const Id& a_punishment) const
	{
		const auto* definition = _definitions.Punishment(a_punishment);
		return definition ? EmptyValues(definition->params) : Params{};
	}

	void Core::Normalize(const Id& a_punishment, Params& a_params) const
	{
		if (const auto* definition = _definitions.Punishment(a_punishment)) {
			NormalizeValues(definition->params, a_params);
		}
	}

	Params Core::EvaluateTerms(const Id& a_punishment, const Terms& a_terms, const ExprContext& a_context) const
	{
		Params params = EmptyParams(a_punishment);
		for (const auto& [name, term] : a_terms) {
			params.Set(name, term.Evaluate(a_context));
		}
		Normalize(a_punishment, params);
		return params;
	}

	Params Core::EvaluateTerms(const ParamDefs& a_declared, const Terms* a_terms, const ExprContext& a_context) const
	{
		Params params = EmptyValues(a_declared);
		if (a_terms) {
			for (const auto& [name, term] : *a_terms) {
				params.Set(name, term.Evaluate(a_context));
			}
		}
		NormalizeValues(a_declared, params);
		return params;
	}

	Params Core::Merge(const Id& a_punishment, const Params& a_left, const Params& a_right) const
	{
		Params result = a_left;
		const auto* rules = _law ? _law->Punishment(a_punishment) : nullptr;
		const auto* definition = _definitions.Punishment(a_punishment);
		for (const auto& [name, right] : a_right.Entries()) {
			const auto* left = a_left.Find(name);
			if (!left) {
				result.Set(name, right);
				continue;
			}
			if (std::holds_alternative<std::string>(*left) || std::holds_alternative<std::string>(right)) {
				if (std::holds_alternative<std::string>(*left) && std::get<std::string>(*left).empty()) {
					result.Set(name, right);
				}
				continue;
			}
			const double a = std::get<double>(*left);
			const double b = std::get<double>(right);
			const bool hasRule = rules && std::ranges::any_of(rules->merge, [&](const auto& a_entry) { return a_entry.first == name; });
			const auto* param = definition ? definition->Param(name) : nullptr;
			const bool formKeepsFirst = param && param->type == ValueType::kForm && !hasRule;
			if (formKeepsFirst) {
				if (a == 0.0) {
					result.Set(name, b);
				}
				continue;
			}
			const auto rule = rules ? rules->MergeFor(name) : MergeRule{};
			switch (rule.kind) {
			case MergeRule::Kind::kSum:
				result.Set(name, a + b);
				break;
			case MergeRule::Kind::kMax:
				result.Set(name, std::max(a, b));
				break;
			case MergeRule::Kind::kExpression:
				{
					ExprContext context;
					context.game = &_game;
					context.host = this;
					context.total = a;
					context.next = b;
					result.Set(name, rule.expression->Evaluate(context));
				}
				break;
			}
		}
		Normalize(a_punishment, result);
		return result;
	}

	Params Core::Merged(const Part& a_part) const
	{
		if (a_part.original && a_part.converted) {
			return Merge(a_part.punishment, *a_part.original, *a_part.converted);
		}
		if (a_part.original) {
			return *a_part.original;
		}
		return a_part.converted ? *a_part.converted : Params{};
	}

	// ---- Building a sentence ----

	bool Core::ModifierAvailable(const Modifier& a_modifier, FormID a_jurisdiction) const
	{
		auto context = Context(a_jurisdiction);
		context.enforcer = EnforcerOfCustody();
		return a_modifier.condition.Test(context, _game.Player(), context.enforcer);
	}

	std::shared_ptr<Sentence> Core::BuildSentence(FormID a_jurisdiction, const std::vector<Id>& a_modifiers) const
	{
		auto sentence = std::make_shared<Sentence>();
		sentence->jurisdiction = a_jurisdiction;
		sentence->lawVersion = _lawVersion;
		sentence->charges = Charges(a_jurisdiction);

		std::vector<const Modifier*> modifiers;
		for (const auto& id : a_modifiers) {
			if (const auto* modifier = _law->FindModifier(id); modifier && std::ranges::find(modifiers, modifier) == modifiers.end()) {
				modifiers.push_back(modifier);
				sentence->modifiers.push_back(modifier->id);
			}
		}

		auto partFor = [&](const Id& a_punishment) -> Part& {
			if (auto* part = sentence->Find(a_punishment)) {
				return *part;
			}
			return sentence->parts.emplace_back(Part{ .punishment = a_punishment });
		};
		auto addOriginal = [&](Part& a_part, const Params& a_params) {
			a_part.original = a_part.original ? Merge(a_part.punishment, *a_part.original, a_params) : a_params;
		};

		auto applyChargeModifiers = [&] {
			for (const auto* modifier : modifiers) {
				if (!modifier->matchesCharges) {
					continue;
				}
				for (auto& charge : sentence->charges) {
					if (!modifier->match.Matches(charge.crime, charge.tags, &charge.statute)) {
						continue;
					}
					const auto view = ViewOf(charge);
					auto context = Context(a_jurisdiction);
					context.charge = &view;
					for (const auto& effect : modifier->effects) {
						switch (effect.kind) {
						case Effect::Kind::kScale:
							for (auto& item : charge.items) {
								if (item.punishment == effect.punishment) {
									item.params.Set(effect.param, item.params.Number(effect.param) * effect.by.Number(context));
									Normalize(item.punishment, item.params);
								}
							}
							break;
						case Effect::Kind::kAdd:
							charge.items.push_back({
								.name = modifier->id,
								.punishment = effect.punishment,
								.params = EvaluateTerms(effect.punishment, effect.params, context),
							});
							break;
						case Effect::Kind::kRemove:
							std::erase_if(charge.items, [&](const ChargeItem& a_item) { return a_item.punishment == effect.punishment; });
							break;
						}
					}
				}
			}
		};
		auto mergeByPunishment = [&] {
			for (const auto& charge : sentence->charges) {
				for (const auto& item : charge.items) {
					auto& part = partFor(item.punishment);
					addOriginal(part, item.params);
					part.sources.push_back({ .kind = Source::Kind::kCharge, .incident = charge.incident, .id = charge.statute });
					part.violent = part.violent || charge.violent;
				}
			}
		};
		auto applySentenceModifiers = [&] {
			for (const auto* modifier : modifiers) {
				if (modifier->matchesCharges) {
					for (auto& part : sentence->parts) {
						const bool touched = std::ranges::any_of(modifier->effects, [&](const Effect& a_effect) { return a_effect.punishment == part.punishment; });
						if (touched) {
							part.sources.push_back({ .kind = Source::Kind::kModifier, .id = modifier->id });
						}
					}
					continue;
				}
				const auto context = Context(a_jurisdiction);
				for (const auto& effect : modifier->effects) {
					switch (effect.kind) {
					case Effect::Kind::kScale:
						if (auto* part = sentence->Find(effect.punishment); part && part->original) {
							part->original->Set(effect.param, part->original->Number(effect.param) * effect.by.Number(context));
							Normalize(part->punishment, *part->original);
							part->sources.push_back({ .kind = Source::Kind::kModifier, .id = modifier->id });
						}
						break;
					case Effect::Kind::kAdd:
						{
							auto& part = partFor(effect.punishment);
							addOriginal(part, EvaluateTerms(effect.punishment, effect.params, context));
							part.sources.push_back({ .kind = Source::Kind::kModifier, .id = modifier->id });
						}
						break;
					case Effect::Kind::kRemove:
						std::erase_if(sentence->parts, [&](const Part& a_part) { return a_part.punishment == effect.punishment; });
						break;
					}
				}
			}
		};
		auto joinPunishmentsDue = [&] {
			if (const auto it = _states.find(a_jurisdiction); it != _states.end()) {
				for (const auto& due : it->second.due) {
					auto& part = partFor(due.part.punishment);
					if (due.part.original) {
						addOriginal(part, *due.part.original);
					}
					if (due.part.converted) {
						part.converted = part.converted ? Merge(part.punishment, *part.converted, *due.part.converted) : *due.part.converted;
					}
					part.sources.push_back({ .kind = Source::Kind::kDue, .incident = due.id, .id = due.part.punishment });
					part.violent = part.violent || due.part.violent;
					sentence->due.push_back(due.id);
				}
			}
		};

		applyChargeModifiers();
		mergeByPunishment();
		applySentenceModifiers();
		joinPunishmentsDue();

		std::erase_if(sentence->parts, [](const Part& a_part) { return a_part.Empty(); });
		std::ranges::stable_sort(sentence->parts, [&](const Part& a_left, const Part& a_right) {
			const double left = _law->OrderOf(a_left.punishment);
			const double right = _law->OrderOf(a_right.punishment);
			return left != right ? left < right : a_left.punishment < a_right.punishment;
		});
		return sentence;
	}

	std::vector<Id> Core::AvailableModifiers(FormID a_jurisdiction) const
	{
		std::vector<Id> result;
		Invalidate();  // a mod asks: the charges are worked out again
		if (!_law || !HasSomethingToSentence(a_jurisdiction)) {
			return result;
		}
		for (const auto& modifier : _law->modifiers) {
			if (ModifierAvailable(modifier, a_jurisdiction)) {
				result.push_back(modifier.id);
			}
		}
		return result;
	}

	std::vector<Id> Core::GetModifiers() const
	{
		return _custody && !_stopped ? AvailableModifiers(_custody->jurisdiction) : std::vector<Id>{};
	}

	const Sentence* Core::SentenceInCustody(std::uint32_t a_sentence) const
	{
		const auto* found = SentenceById(a_sentence);
		return found && InCustodyOf(found->jurisdiction) ? found : nullptr;
	}

	std::uint32_t Core::Keep(std::shared_ptr<Sentence> a_sentence)
	{
		a_sentence->id = NextId();
		const auto id = a_sentence->id;
		_sentences.emplace(id, std::move(a_sentence));
		return id;
	}

	std::uint32_t Core::GetSentence()
	{
		if (_stopped || !_law || !_custody) {
			return 0;
		}
		const FormID jurisdiction = _custody->jurisdiction;
		Invalidate();  // a mod asks: the charges are worked out again
		return HasSomethingToSentence(jurisdiction) ? Keep(BuildSentence(jurisdiction, {})) : 0;
	}

	std::uint32_t Core::ApplyModifier(std::uint32_t a_sentence, std::string_view a_modifier)
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		const auto modifier = Lower(a_modifier);
		if (!sentence || !std::ranges::contains(AvailableModifiers(sentence->jurisdiction), modifier)) {
			return 0;
		}
		auto modifiers = sentence->modifiers;
		if (!std::ranges::contains(modifiers, modifier)) {
			modifiers.push_back(modifier);
		}
		// Modifiers apply before conversions: the sentence's conversions are made again, in their order.
		auto result = BuildSentence(sentence->jurisdiction, modifiers);
		for (const auto& made : sentence->conversions) {
			result = ApplyConversion(*result, made.punishment, made.conversion, made.amount);
			if (!result) {
				return 0;
			}
		}
		return Keep(std::move(result));
	}

	Sentence* Core::SentenceById(std::uint32_t a_id)
	{
		const auto it = _sentences.find(a_id);
		return it == _sentences.end() ? nullptr : it->second.get();
	}

	const Sentence* Core::SentenceById(std::uint32_t a_id) const
	{
		const auto it = _sentences.find(a_id);
		return it == _sentences.end() ? nullptr : it->second.get();
	}

	const Sentence* Core::FindSentence(std::uint32_t a_id) const
	{
		return SentenceById(a_id);
	}

	std::vector<Id> Core::GetPunishments(std::uint32_t a_sentence) const
	{
		std::vector<Id> result;
		if (const auto* sentence = SentenceInCustody(a_sentence)) {
			for (const auto& part : sentence->parts) {
				result.push_back(part.punishment);
			}
		}
		return result;
	}

	double Core::GetSentenceValue(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_param) const
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		const auto* part = sentence ? sentence->Find(a_punishment) : nullptr;
		return part ? Merged(*part).Number(a_param) : 0.0;
	}

	bool Core::MeetsRequirement(std::uint32_t a_sentence, std::string_view a_punishment) const
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		const auto* part = sentence ? sentence->Find(a_punishment) : nullptr;
		const auto* definition = _definitions.Punishment(a_punishment);
		if (!part || !definition) {
			return false;
		}
		if (!definition->requirement) {
			return true;
		}
		const auto params = Merged(*part);
		auto context = Context(sentence->jurisdiction);
		context.sentence = sentence;
		context.params = &params;
		return definition->requirement->Test(context);
	}

	std::vector<Id> Core::ConversionsOf(const Sentence& a_sentence, std::string_view a_punishment) const
	{
		std::vector<Id> result;
		const auto* part = a_sentence.Find(a_punishment);
		const auto* rules = _law ? _law->Punishment(a_punishment) : nullptr;
		if (!part || !part->original || !rules) {
			return result;
		}
		const auto params = Merged(*part);
		auto context = Context(a_sentence.jurisdiction);
		context.sentence = &a_sentence;
		context.params = &params;
		context.enforcer = EnforcerOfCustody();
		for (const auto& conversion : rules->conversions) {
			if (!conversion.partial.empty() && part->original->Number(conversion.partial) <= 0.0) {
				continue;
			}
			if (conversion.condition.Test(context, _game.Player(), context.enforcer)) {
				result.push_back(conversion.id);
			}
		}
		return result;
	}

	std::vector<Id> Core::GetConversions(std::uint32_t a_sentence, std::string_view a_punishment) const
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		return sentence ? ConversionsOf(*sentence, a_punishment) : std::vector<Id>{};
	}

	std::shared_ptr<Sentence> Core::ApplyConversion(const Sentence& a_sentence, std::string_view a_punishment, std::string_view a_conversion, double a_amount) const
	{
		const auto available = ConversionsOf(a_sentence, a_punishment);
		if (std::ranges::find(available, Lower(a_conversion)) == available.end()) {
			return nullptr;
		}
		const auto* rules = _law->Punishment(a_punishment);
		const auto* conversion = rules->FindConversion(a_conversion);

		auto result = std::make_shared<Sentence>(a_sentence);
		result->conversions.push_back({ .punishment = Lower(a_punishment), .conversion = conversion->id, .amount = a_amount });
		auto* part = result->Find(a_punishment);
		const Params original = *part->original;

		Params from = original;
		std::optional<Params> remaining;
		if (!conversion->partial.empty()) {
			const double total = original.Number(conversion->partial);
			const double amount = a_amount <= 0.0 ? total : std::min(a_amount, total);
			if (amount <= 0.0) {
				return nullptr;
			}
			const double share = amount / total;
			Params rest = original;
			for (const auto& [name, value] : original.Entries()) {
				if (!std::holds_alternative<double>(value)) {
					continue;
				}
				const double number = std::get<double>(value);
				if (name == conversion->partial) {
					from.Set(name, amount);
					rest.Set(name, number - amount);
				} else if (rules->MergeFor(name).kind == MergeRule::Kind::kSum) {
					from.Set(name, number * share);
					Normalize(part->punishment, from);
					rest.Set(name, number - from.Number(name));
				}
			}
			Normalize(part->punishment, from);
			Normalize(part->punishment, rest);
			if (rest.Number(conversion->partial) > 0.0) {
				remaining = std::move(rest);
			}
		}

		const auto mergedParams = Merged(*part);
		auto context = Context(result->jurisdiction);
		context.sentence = &a_sentence;
		context.params = &mergedParams;
		context.from = &from;
		context.enforcer = EnforcerOfCustody();
		const auto converted = EvaluateTerms(conversion->to, conversion->params, context);

		part->original = remaining;
		const Source source{ .kind = Source::Kind::kConversion, .id = part->punishment + "/" + conversion->id };
		const auto convertedSources = part->sources;
		const bool violent = part->violent;
		std::erase_if(result->parts, [](const Part& a_part) { return a_part.Empty(); });

		Part* target = result->Find(conversion->to);
		if (!target) {
			target = &result->parts.emplace_back(Part{ .punishment = conversion->to });
		}
		target->converted = target->converted ? Merge(target->punishment, *target->converted, converted) : converted;
		for (const auto& kept : convertedSources) {
			if (std::ranges::find(target->sources, kept) == target->sources.end()) {
				target->sources.push_back(kept);
			}
		}
		target->sources.push_back(source);
		target->violent = target->violent || violent;

		std::ranges::stable_sort(result->parts, [&](const Part& a_left, const Part& a_right) {
			const double left = _law->OrderOf(a_left.punishment);
			const double right = _law->OrderOf(a_right.punishment);
			return left != right ? left < right : a_left.punishment < a_right.punishment;
		});
		return result;
	}

	std::uint32_t Core::Convert(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_conversion, double a_amount)
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		auto result = sentence ? ApplyConversion(*sentence, a_punishment, a_conversion, a_amount) : nullptr;
		return result ? Keep(std::move(result)) : 0;
	}

	double Core::GetChargeValue(std::uint32_t a_sentence, std::size_t a_charge, std::string_view a_punishment, std::string_view a_param) const
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		if (!sentence || a_charge >= sentence->charges.size()) {
			return 0.0;
		}
		const auto punishment = Lower(a_punishment);
		std::optional<Params> merged;
		for (const auto& item : sentence->charges[a_charge].items) {
			if (item.punishment == punishment) {
				merged = merged ? Merge(punishment, *merged, item.params) : item.params;
			}
		}
		return merged ? merged->Number(a_param) : 0.0;
	}

	std::size_t Core::GetSentenceCharges(std::uint32_t a_sentence) const
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		return sentence ? sentence->charges.size() : 0;
	}

	Id Core::GetChargeCrime(std::uint32_t a_sentence, std::size_t a_charge) const
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		return sentence && a_charge < sentence->charges.size() ? sentence->charges[a_charge].crime : Id();
	}

	Id Core::GetChargeStatute(std::uint32_t a_sentence, std::size_t a_charge) const
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		return sentence && a_charge < sentence->charges.size() ? sentence->charges[a_charge].statute : Id();
	}

	bool Core::IsCurrent(const Sentence& a_sentence) const
	{
		if (!_law || a_sentence.lawVersion != _lawVersion) {
			return false;
		}
		const auto available = AvailableModifiers(a_sentence.jurisdiction);
		for (const auto& modifier : a_sentence.modifiers) {
			if (std::ranges::find(available, modifier) == available.end()) {
				return false;
			}
		}
		Invalidate();  // charges read globals and the game, which may have changed since they were worked out
		auto again = BuildSentence(a_sentence.jurisdiction, a_sentence.modifiers);
		for (const auto& conversion : a_sentence.conversions) {
			again = ApplyConversion(*again, conversion.punishment, conversion.conversion, conversion.amount);
			if (!again) {
				return false;
			}
		}
		auto sameCharges = [](const Charge& a_left, const Charge& a_right) {
			return a_left.incident == a_right.incident && a_left.statute == a_right.statute && a_left.items.size() == a_right.items.size() &&
				   std::ranges::equal(a_left.items, a_right.items, [](const ChargeItem& a, const ChargeItem& b) {
					   return a.punishment == b.punishment && a.params == b.params;
				   });
		};
		auto sameParts = [](const Part& a_left, const Part& a_right) {
			return a_left.punishment == a_right.punishment && a_left.original == a_right.original && a_left.converted == a_right.converted &&
				   a_left.violent == a_right.violent;
		};
		return again->due == a_sentence.due && std::ranges::equal(again->charges, a_sentence.charges, sameCharges) &&
			   std::ranges::equal(again->parts, a_sentence.parts, sameParts);
	}

	bool Core::AcceptSentence(std::uint32_t a_sentence)
	{
		const auto* sentence = SentenceInCustody(a_sentence);
		if (!sentence || !InCustodyOf(sentence->jurisdiction) || !IsCurrent(*sentence)) {
			return false;
		}
		const auto accepted = _sentences.at(a_sentence);  // kept while the sentences are cleared
		Accept(*accepted);
		return true;
	}

	void Core::Accept(const Sentence& a_sentence)
	{
		const FormID jurisdiction = a_sentence.jurisdiction;
		const double now = Now();

		for (const auto& charge : a_sentence.charges) {
			_record.push_back({ .crime = charge.crime, .statute = charge.statute, .day = charge.day, .sentenced = now, .jurisdiction = jurisdiction });
		}
		for (const auto& charge : a_sentence.charges) {
			for (auto& [faction, state] : _states) {
				state.known.erase(charge.incident);
				state.forgotten.erase(charge.incident);
			}
			_incidents.erase(charge.incident);
		}

		auto& state = _states[jurisdiction];
		std::erase_if(state.due, [&](const Due& a_due) { return std::ranges::find(a_sentence.due, a_due.id) != a_sentence.due.end(); });
		PunishmentStage stage{ .jurisdiction = jurisdiction };
		for (const auto& part : a_sentence.parts) {
			auto& due = state.due.emplace_back(Due{ .id = NextId(), .day = now, .part = part });
			stage.queue.push_back(due.id);
		}

		if (_custody) {
			CloseCustody();
		}
		_sentences.clear();
		Invalidate();

		_stage = std::move(stage);
		Send(EventType::kSentenceAccepted, jurisdiction);
		StartNextPunishment();
		Refresh();
	}

	// ---- Punishments ----

	Due* Core::DueById(std::uint32_t a_id)
	{
		for (auto& [faction, state] : _states) {
			for (auto& due : state.due) {
				if (due.id == a_id) {
					return &due;
				}
			}
		}
		return nullptr;
	}

	const Due* Core::FindDue(std::uint32_t a_punishment) const
	{
		return const_cast<Core*>(this)->DueById(a_punishment);
	}

	void Core::StartNextPunishment()
	{
		while (_stage) {
			if (_stage->next >= _stage->queue.size()) {
				EndStage();
				return;
			}
			const auto id = _stage->queue[_stage->next];
			auto* due = DueById(id);
			if (!due) {
				++_stage->next;
				continue;
			}
			const auto* definition = _definitions.Punishment(due->part.punishment);
			if (!definition) {
				EndStage(false);
				return;
			}
			_stage->current = id;
			_game.BeginPunishment(definition->handler, definition->id);
			return;
		}
	}

	void Core::EndStage(bool a_done)
	{
		if (!_stage) {
			return;
		}
		const auto jurisdiction = _stage->jurisdiction;
		_stage.reset();
		Send(EventType::kSentenceDone, jurisdiction, a_done ? "done" : "failed", 0.0, a_done);
		Invalidate();
	}

	Id Core::CurrentPunishment() const
	{
		const auto* due = _stage && _stage->current ? FindDue(_stage->current) : nullptr;
		return due ? due->part.punishment : Id();
	}

	void Core::PunishmentDone(std::string_view a_punishment, bool a_success)
	{
		const auto current = CurrentPunishment();
		if (current.empty() || !IEquals(current, a_punishment)) {
			return;
		}
		FinishRunningPunishment(_stage->current, a_success);
	}

	void Core::FinishRunningPunishment(std::uint32_t a_due, bool a_success)
	{
		if (!_stage || _stage->current != a_due) {
			return;
		}
		auto* due = DueById(a_due);
		const auto punishment = due ? due->part.punishment : Id();
		const auto jurisdiction = _stage->jurisdiction;
		_stage->current = 0;
		if (a_success) {
			std::erase_if(_states[jurisdiction].due, [&](const Due& a_item) { return a_item.id == a_due; });
			PunishmentEnded(punishment, jurisdiction, PunishmentOutcome::kDone);
			++_stage->next;
			StartNextPunishment();
		} else {
			PunishmentEnded(punishment, jurisdiction, PunishmentOutcome::kFailed);
			EndStage(false);
		}
		Invalidate();
		Refresh();
	}

	void Core::PunishmentEnded(const Id& a_punishment, FormID a_jurisdiction, PunishmentOutcome a_outcome)
	{
		if (const auto* definition = _definitions.Punishment(a_punishment)) {
			_game.PunishmentEnded(definition->handler, definition->id);
		}
		Send(EventType::kPunishmentEnded, a_jurisdiction, a_punishment, static_cast<double>(std::to_underlying(a_outcome)),
			a_outcome != PunishmentOutcome::kFailed);
	}

	FormID Core::GetJurisdiction(std::string_view a_of) const
	{
		if (a_of.empty()) {
			return 0;
		}
		if (_encounter) {
			const auto* definition = _definitions.Encounter(_encounter->definition);
			if (IEquals(_encounter->definition, a_of) || (definition && definition->Response(a_of))) {
				return _encounter->jurisdiction;
			}
		}
		if (_custody && IEquals(_custody->presenter, a_of)) {
			return _custody->jurisdiction;
		}
		if (const auto current = CurrentPunishment(); !current.empty() && IEquals(current, a_of)) {
			return _stage->jurisdiction;
		}
		return 0;
	}
}
