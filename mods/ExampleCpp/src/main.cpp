// SPDX-License-Identifier: MIT
// CnP Example - Cpp (docs/design/05 §6): CnP's C++ API, CnP/API.h, in an SKSE plugin.
// - It reports the crime necromancy:raising when the player raises a dead NPC of a hold, to the NPC's crime faction.
// - It gives the law the expression function necromancy.skill(form): the skill level a magic effect needs, or the highest of a spell's effects.
// - It listens for the sentences the player accepts: accepting a hold's sentence lays to rest the dead the player raised of that hold.
#include "CnP/API.h"

namespace
{
	CnP::API::IAPI1* api = nullptr;

	bool IsRaising(const RE::EffectSetting* a_effect) { return a_effect && a_effect->GetArchetype() == RE::EffectSetting::Archetype::kReanimate; }

	// The hold of an NPC, dead or raised: the crime faction of its base, which raising doesn't change.
	const RE::TESFaction* HoldOf(RE::Actor* a_actor)
	{
		const auto* base = a_actor ? a_actor->GetActorBase() : nullptr;
		return base ? base->crimeFaction : nullptr;
	}

	// Called by the law's expressions: it reads forms and changes nothing.
	class Skill final : public CnP::API::IFunction
	{
	public:
		double Call(const CnP::API::IArgs& a_args, const CnP::API::IExprContext&) const noexcept override
		{
			const auto* form = RE::TESForm::LookupByID(static_cast<RE::FormID>(a_args.Get(0)));
			if (const auto* effect = form ? form->As<RE::EffectSetting>() : nullptr) {
				return effect->GetMinimumSkillLevel();
			}
			std::int32_t level = 0;
			if (const auto* spell = form ? form->As<RE::MagicItem>() : nullptr) {
				for (const auto* effect : spell->effects) {
					if (effect && effect->baseEffect) {
						level = (std::max)(level, effect->baseEffect->GetMinimumSkillLevel());
					}
				}
			}
			return level;
		}
	} skill;

	// The engine applies a raising spell's effect to the dead NPC, who rises after.
	class Raising final : public RE::BSTEventSink<RE::TESMagicEffectApplyEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
		{
			const auto* effect = a_event && a_event->caster && a_event->caster->IsPlayerRef() ? RE::TESForm::LookupByID<RE::EffectSetting>(a_event->magicEffect) : nullptr;
			auto* dead = IsRaising(effect) && a_event->target ? a_event->target->As<RE::Actor>() : nullptr;
			const auto* hold = dead && dead->IsDead() ? HoldOf(dead) : nullptr;
			if (hold) {
				const CnP::API::Field fields[]{ { .name = "effect", .number = static_cast<double>(effect->GetFormID()), .text = nullptr } };
				const auto incident = api->Report({ .crime = "necromancy:raising", .victim = dead->GetFormID(), .jurisdiction = hold->GetFormID(), .fields = fields, .fieldCount = 1 });
				logger::info("raising {:08X}: incident {}", dead->GetFormID(), incident);
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	} raising;

	// Ends the raising of the dead the player commands whose crime faction is a_hold.
	void LayToRest(RE::FormID a_hold)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* process = player ? player->GetActorRuntimeData().currentProcess : nullptr;
		if (!process || !process->middleHigh) {
			return;
		}
		std::vector<RE::ActiveEffect*> raised;
		for (const auto& commanded : process->middleHigh->commandedActors) {
			const auto actor = commanded.commandedActor.get();
			const auto* hold = HoldOf(actor.get());
			if (commanded.activeEffect && IsRaising(commanded.activeEffect->GetBaseObject()) && hold && hold->GetFormID() == a_hold) {
				raised.push_back(commanded.activeEffect);
			}
		}
		for (auto* effect : raised) {
			effect->Dispel(true);
		}
		logger::info("laid {} to rest for {:08X}", raised.size(), a_hold);
	}

	class SentenceAccepted final : public CnP::API::IListener
	{
	public:
		void OnEvent(const CnP::API::Event& a_event) noexcept override
		{
			const auto hold = a_event.sender;
			// Once the call that accepted the sentence has returned.
			SKSE::GetTaskInterface()->AddTask([hold] { LayToRest(hold); });
		}
	} sentenceAccepted;

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		if (a_message && a_message->type == SKSE::MessagingInterface::kPostLoad) {
			api = CnP::API::Request();
			if (!api) {
				logger::error("Crime and Punishment isn't installed");
				return;
			}
			if (!api->RegisterFunction("necromancy.skill", &skill)) {
				logger::error("the expression function necromancy.skill is taken");
			}
			api->Listen(&sentenceAccepted, CnP::API::MaskOf(CnP::API::EventType::kSentenceAccepted));
		} else if (a_message && a_message->type == SKSE::MessagingInterface::kDataLoaded && api) {
			RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESMagicEffectApplyEvent>(&raising);
		}
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "CnPExampleCpp" });
	const auto* messaging = SKSE::GetMessagingInterface();
	return messaging && messaging->RegisterListener(OnMessage);
}
