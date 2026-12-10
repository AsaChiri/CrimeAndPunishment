// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Game.h"

#include "bridge/BuiltinHandlers.h"
#include "bridge/Text.h"
#include "core/Definitions.h"

#include <CLIBUtil/distribution.hpp>
#include <ConditionParser.h>
#include <MergeMapperPluginAPI.h>
#include <magic_enum/magic_enum.hpp>

namespace cnp::bridge
{
	namespace
	{
		template <class T = RE::TESForm>
		T* Lookup(FormID a_form)
		{
			return a_form ? RE::TESForm::LookupByID<T>(a_form) : nullptr;
		}

		namespace dist = clib_util::distribution;

		// CLibUtil throws on a number it can't read.
		std::optional<dist::record> RecordOf(std::string_view a_text)
		{
			try {
				return dist::get_record(std::string(a_text));
			} catch (const std::exception&) {
				return std::nullopt;
			}
		}

		struct Condition final : ICondition
		{
			std::shared_ptr<RE::TESCondition> condition;
		};

		// How the condition parser reads a parameter, by its type (extern/DynamicStringDistributor/src/ConditionParser.cpp,
		// ParseVoidParam): as a number, as a name, which it gives the value UnknownName returns if it doesn't know it, or else as a form.
		bool IsNumber(RE::SCRIPT_PARAM_TYPE a_type)
		{
			using enum RE::SCRIPT_PARAM_TYPE;
			return a_type == kInt || a_type == kFloat || a_type == kStage || a_type == kRelationshipRank;
		}

		std::optional<std::int32_t> UnknownName(RE::SCRIPT_PARAM_TYPE a_type)
		{
			using enum RE::SCRIPT_PARAM_TYPE;
			switch (a_type) {
			case kActorValue:
			case kAxis:
			case kSex:
			case kCastingSource:
			case kWardState:
				return -1;
			case kFormType:
				return static_cast<std::int32_t>(RE::OBJECT_TYPE::kInvalid);
			default:
				return std::nullopt;
			}
		}

		// a_number is the condition's, from 1.
		std::optional<Message> NotFoundError(const RE::TESConditionItem& a_item, std::size_t a_number, const std::string& a_line)
		{
			const auto& data = a_item.data;
			const auto subject = a_line.substr(0, a_line.find_first_of(" \t"));
			if (data.object.get() != RE::CONDITIONITEMOBJECT::kRef && subject != "Self" && subject != "Target" && subject != "CombatTarget") {
				return Message{ "$CnP_Error_ConditionSubjectNotFound", { std::to_string(a_number), a_line, subject } };
			}
			const auto id = static_cast<std::uint32_t>(data.functionData.function.get());
			if (id >= RE::SCRIPT_FUNCTION::Commands::kScriptCommandsEnd) {
				return std::nullopt;
			}
			const auto& function = RE::SCRIPT_FUNCTION::GetFirstScriptCommand()[id];
			for (std::size_t i = 0; i < std::min<std::size_t>(function.numParams, 2); ++i) {
				const auto& param = function.params[i];
				const auto type = param.paramType.get();
				const auto* value = data.functionData.params[i];
				const auto unknown = UnknownName(type);
				const bool missing = unknown ? static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(value)) == *unknown
											 : !IsNumber(type) && !value && !param.optional;
				if (missing) {
					return Message{ "$CnP_Error_ConditionParamNotFound", { std::to_string(a_number), a_line, param.paramName ? param.paramName : "" } };
				}
			}
			return std::nullopt;
		}

		bool AnyOf(RE::TESForm* a_formOrList, const std::function<bool(RE::TESForm*)>& a_test)
		{
			if (!a_formOrList) {
				return false;
			}
			const auto* list = a_formOrList->As<RE::BGSListForm>();
			if (!list) {
				return a_test(a_formOrList);
			}
			for (auto* form : list->forms) {
				if (AnyOf(form, a_test)) {
					return true;
				}
			}
			if (list->scriptAddedTempForms) {
				for (const auto id : *list->scriptAddedTempForms) {
					if (AnyOf(Lookup(id), a_test)) {
						return true;
					}
				}
			}
			return false;
		}

		// Created and bound when no script is attached, so that native methods can be called on it.
		RE::BSTSmartPointer<RE::BSScript::Object> ScriptObjectOf(RE::VMTypeID a_type, const void* a_object, const char* a_class)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm || !a_object) {
				return {};
			}
			auto* policy = vm->GetObjectHandlePolicy();
			const auto handle = policy->GetHandleForObject(a_type, a_object);
			if (handle == policy->EmptyHandle()) {
				return {};
			}
			RE::BSTSmartPointer<RE::BSScript::Object> object;
			if (!vm->FindBoundObject(handle, a_class, object) && vm->CreateObject(a_class, object) && object) {
				vm->GetObjectBindPolicy()->BindObject(object, handle);
			}
			return object;
		}

		template <class... Args>
		void CallMethod(RE::VMTypeID a_type, const void* a_object, const char* a_class, const char* a_function, Args... a_args)
		{
			auto object = ScriptObjectOf(a_type, a_object, a_class);
			if (!object) {
				return;
			}
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
			RE::BSScript::Internal::VirtualMachine::GetSingleton()->DispatchMethodCall(object, a_function, RE::MakeFunctionArguments(std::move(a_args)...), result);
		}

		template <class... Args>
		void SendToQuest(RE::TESQuest* a_quest, const char* a_event, Args... a_args)
		{
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm || !a_quest) {
				return;
			}
			auto* policy = vm->GetObjectHandlePolicy();
			const auto handle = policy->GetHandleForObject(RE::TESQuest::FORMTYPE, a_quest);
			if (handle == policy->EmptyHandle()) {
				return;
			}
			auto* arguments = RE::MakeFunctionArguments(std::move(a_args)...);
			vm->SendEvent(handle, RE::BSFixedString(a_event), arguments);
		}

		void SendModEvent(const Event& a_event)
		{
			const RE::BSFixedString name(EventName(a_event.type));
			SKSE::ModCallbackEvent modEvent{ name, RE::BSFixedString(a_event.text), static_cast<float>(a_event.number), Lookup(a_event.jurisdiction) };
			if (auto* source = SKSE::GetModCallbackEventSource()) {
				source->SendEvent(&modEvent);
			}
		}

		void SendStoryEvent(RE::BGSKeyword* a_keyword, double a_number)
		{
			CallMethod(static_cast<RE::VMTypeID>(RE::BGSKeyword::FORMTYPE), a_keyword, "Keyword", "SendStoryEvent", static_cast<RE::BGSLocation*>(nullptr),
				static_cast<RE::TESObjectREFR*>(nullptr), static_cast<RE::TESObjectREFR*>(nullptr), static_cast<std::int32_t>(a_number), std::int32_t{ 0 });
		}
	}

	void Game::FindStoryEventKeywords()
	{
		_storyEventKeywords.clear();
		auto* handler = RE::TESDataHandler::GetSingleton();
		const auto* file = handler ? handler->LookupLoadedModByName("CrimeAndPunishment.esm") : nullptr;
		if (!file) {
			file = handler ? handler->LookupLoadedLightModByName("CrimeAndPunishment.esm") : nullptr;
		}
		if (!file) {
			logger::warn("CrimeAndPunishment.esm isn't loaded: CnP's events don't reach the Story Manager");
			return;
		}
		for (auto* keyword : handler->GetFormArray<RE::BGSKeyword>()) {
			if (!keyword || keyword->GetFile(0) != file) {
				continue;
			}
			for (const auto type : magic_enum::enum_values<EventType>()) {
				if (IEquals(keyword->GetFormEditorID(), EventName(type))) {
					_storyEventKeywords[type] = keyword;
				}
			}
		}
	}

	// ---- Questions ----

	double Game::Now() const
	{
		const auto* calendar = RE::Calendar::GetSingleton();
		return calendar ? calendar->GetCurrentGameTime() : 0.0;
	}

	FormID Game::Player() const
	{
		return 0x14;
	}

	// As the condition parser finds a form. An editor ID needs powerofthree's Tweaks; an ID with its load-order index names no form.
	FormID Game::ResolveForm(std::string_view a_text) const
	{
		const auto record = RecordOf(a_text);
		if (const auto* editorID = record ? std::get_if<std::string>(&*record) : nullptr) {
			const auto* form = RE::TESForm::LookupByEditorID(*editorID);
			return form ? form->GetFormID() : 0;
		}
		const auto* pair = record ? std::get_if<dist::formid_pair>(&*record) : nullptr;
		if (!pair || !pair->first || !pair->second) {
			return 0;
		}
		auto local = *pair->first;
		auto plugin = *pair->second;
		if (g_mergeMapperInterface) {
			const auto [merged, mergedLocal] = g_mergeMapperInterface->GetNewFormID(plugin.c_str(), local);
			if (merged && *merged) {
				plugin = merged;
				local = mergedLocal;
			}
		}
		auto* handler = RE::TESDataHandler::GetSingleton();
		const auto* form = handler ? handler->LookupForm(local, plugin) : nullptr;
		return form ? form->GetFormID() : 0;
	}

	std::string Game::EncodeForm(FormID a_form) const
	{
		const auto* form = Lookup(a_form);
		// None, as DecodeForm reads it: a deleted form created in play isn't in the save, and the game gives its ID to a form it creates later.
		if (!form || form->IsDeleted()) {
			return {};
		}
		const bool createdInPlay = (a_form >> 24) == 0xFF;
		if (createdInPlay) {
			return std::format("0x{:X}", a_form);
		}
		const auto* file = form->GetFile(0);
		if (!file) {
			return {};
		}
		return std::format("0x{:X}~{}", file->IsLight() ? a_form & 0xFFF : a_form & 0xFFFFFF, file->GetFilename());
	}

	FormID Game::DecodeForm(std::string_view a_text) const
	{
		const auto record = RecordOf(a_text);
		const auto* pair = record ? std::get_if<dist::formid_pair>(&*record) : nullptr;
		const FormID form = pair && pair->first && !pair->second ? *pair->first : ResolveForm(a_text);
		// The engine keeps a deleted reference until its cell unloads.
		const auto* found = Lookup(form);
		return found && !found->IsDeleted() ? form : 0;
	}

	double Game::GlobalValue(FormID a_global) const
	{
		const auto* global = Lookup<RE::TESGlobal>(a_global);
		return global ? global->value : 0.0;
	}

	double Game::ActorValue(FormID a_actor, std::string_view a_name) const
	{
		auto* actor = Lookup<RE::Actor>(a_actor);
		if (!actor) {
			return 0.0;
		}
		if (IEquals(a_name, "gold")) {
			return actor->GetGoldAmount();
		}
		if (IEquals(a_name, "level")) {
			return actor->GetLevel();
		}
		const auto value = RE::ActorValueList::LookupActorValueByName(std::string(a_name).c_str());
		return value == RE::ActorValue::kNone ? 0.0 : actor->AsActorValueOwner()->GetActorValue(value);
	}

	double Game::ActorHas(FormID a_actor, std::string_view a_what, FormID a_form) const
	{
		auto* actor = Lookup<RE::Actor>(a_actor);
		auto* form = Lookup(a_form);
		if (!actor || !form) {
			return 0.0;
		}
		if (a_what == "item") {
			double count = 0.0;
			for (const auto& [object, entry] : actor->GetInventory()) {
				if (AnyOf(form, [&](RE::TESForm* a_item) { return a_item == object; })) {
					count += entry.first;
				}
			}
			return count;
		}
		if (a_what == "worn") {
			for (const auto& [object, entry] : actor->GetInventory()) {
				if (entry.second && entry.second->IsWorn() && AnyOf(form, [&](RE::TESForm* a_item) { return a_item == object; })) {
					return 1.0;
				}
			}
			return 0.0;
		}
		return AnyOf(form, [&](RE::TESForm* a_item) {
			if (a_what == "faction") {
				const auto* faction = a_item->As<RE::TESFaction>();
				return faction && actor->IsInFaction(faction);
			}
			if (a_what == "perk") {
				auto* perk = a_item->As<RE::BGSPerk>();
				return perk && actor->HasPerk(perk);
			}
			if (a_what == "keyword") {
				const auto* keyword = a_item->As<RE::BGSKeyword>();
				return keyword && actor->HasKeyword(keyword);
			}
			return false;
		})
				   ? 1.0
				   : 0.0;
	}

	FormID Game::CrimeFactionOf(FormID a_actor) const
	{
		const auto* actor = Lookup<RE::Actor>(a_actor);
		const auto* faction = actor ? actor->GetCrimeFaction() : nullptr;
		return faction ? faction->GetFormID() : 0;
	}

	bool Game::IsAway(FormID a_faction, std::span<const FormID> a_territory) const
	{
		const auto belongsToJurisdiction = [&](const RE::BGSLocation* a_place) {
			return a_territory.empty() ? a_place->unreportedCrimeFaction && a_place->unreportedCrimeFaction->GetFormID() == a_faction
									   : std::ranges::find(a_territory, a_place->GetFormID()) != a_territory.end();
		};
		const auto* player = RE::PlayerCharacter::GetSingleton();
		const auto* location = player ? player->GetCurrentLocation() : nullptr;
		for (const auto* place = location; place; place = place->parentLoc) {
			if (belongsToJurisdiction(place)) {
				return false;
			}
		}
		return true;
	}

	// The engine sets the prison faction when it jails the player, and clears it on release, escape and ClearPrison.
	bool Game::InJail() const
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		return player && player->GetPlayerRuntimeData().currentPrisonFaction;
	}

	// The parser skips a line it can't read, leaves what it doesn't find unset, and throws on a number it can't read (CLibUtil's
	// to_num), so each line is built on its own and checked.
	std::shared_ptr<const ICondition> Game::CompileConditions(const std::vector<std::string>& a_conditions, Message& a_error) const
	{
		auto compiled = std::make_shared<Condition>();
		const RE::TESConditionItem* last = nullptr;
		for (std::size_t i = 0; i < a_conditions.size(); ++i) {
			const auto& line = a_conditions[i];
			bool read = true;
			try {
				ConditionParser::BuildCondition(compiled->condition, std::vector{ line });
			} catch (const std::exception&) {
				read = false;
			}
			const auto* item = !read || !compiled->condition ? nullptr : last ? last->next
																			  : compiled->condition->head;
			if (!item) {
				a_error = { "$CnP_Error_ConditionDoesntParse", { std::to_string(i + 1), line } };
				return nullptr;
			}
			if (auto notFound = NotFoundError(*item, i + 1, line)) {
				a_error = std::move(*notFound);
				return nullptr;
			}
			last = item;
		}
		return compiled;
	}

	bool Game::Check(const ICondition& a_condition, FormID a_subject, FormID a_target) const
	{
		const auto& condition = static_cast<const Condition&>(a_condition).condition;
		auto* subject = Lookup<RE::TESObjectREFR>(a_subject);
		return !condition || (subject && condition->IsTrue(subject, Lookup<RE::TESObjectREFR>(a_target)));
	}

	// ---- Handlers ----

	RE::TESQuest* Game::QuestOf(const Handler& a_handler) const
	{
		return Definitions::IsBuiltinHandler(a_handler.handler) ? nullptr : Lookup<RE::TESQuest>(ResolveForm(a_handler.handler));
	}

	RE::BGSRefAlias* Game::AliasOf(const Handler& a_handler) const
	{
		auto* quest = a_handler.alias.empty() ? nullptr : QuestOf(a_handler);
		if (!quest) {
			return nullptr;
		}
		for (auto* alias : quest->aliases) {
			if (alias && IEquals(alias->aliasName.c_str(), a_handler.alias)) {
				return skyrim_cast<RE::BGSRefAlias*>(alias);
			}
		}
		return nullptr;
	}

	bool Game::HasHandler(const Handler& a_handler) const
	{
		if (Definitions::IsBuiltinHandler(a_handler.handler)) {
			return true;
		}
		return QuestOf(a_handler) && (a_handler.alias.empty() || AliasOf(a_handler));
	}

	bool Game::MatchesWho(const Who& a_who, FormID a_npc, bool a_withConditions) const
	{
		auto* npc = Lookup<RE::Actor>(a_npc);
		if (!npc) {
			return false;
		}
		if (a_who.faction && !npc->IsInFaction(Lookup<RE::TESFaction>(a_who.faction))) {
			return false;
		}
		if (a_who.keyword && !npc->HasKeyword(Lookup<RE::BGSKeyword>(a_who.keyword))) {
			return false;
		}
		return !a_withConditions || !a_who.conditions || Check(*a_who.conditions, a_npc, Player());
	}

	FormID Game::FindEnforcer(const Who& a_who) const
	{
		const auto* lists = RE::ProcessLists::GetSingleton();
		const auto* player = RE::PlayerCharacter::GetSingleton();
		if (!lists || !player) {
			return 0;
		}
		FormID nearest = 0;
		float distance = std::numeric_limits<float>::max();
		for (const auto& handle : lists->highActorHandles) {
			const auto actor = handle.get();
			if (!actor || actor->IsDead() || actor->IsInCombat() || actor->GetCurrentScene() || actor->IsPlayerTeammate() ||
				!MatchesWho(a_who, actor->GetFormID(), true)) {
				continue;
			}
			if (const float here = actor->GetPosition().GetDistance(player->GetPosition()); here < distance) {
				distance = here;
				nearest = actor->GetFormID();
			}
		}
		return nearest;
	}

	bool Game::IsAliasFree(const Handler& a_handler) const
	{
		const auto* alias = AliasOf(a_handler);
		return alias && !alias->GetReference();
	}

	bool Game::FillAlias(const Handler& a_handler, FormID a_npc)
	{
		auto* alias = AliasOf(a_handler);
		auto* npc = Lookup<RE::Actor>(a_npc);
		if (!alias || !npc) {
			return false;
		}
		alias->ForceRefTo(npc);
		return alias->GetReference() == npc;
	}

	void Game::ClearAlias(const Handler& a_handler)
	{
		auto* alias = AliasOf(a_handler);
		if (alias && alias->GetReference()) {
			CallMethod(RE::BGSRefAlias::VMTYPEID, alias, "ReferenceAlias", "Clear");
		}
	}

	FormID Game::AliasRef(const Handler& a_handler) const
	{
		const auto* alias = AliasOf(a_handler);
		const auto* reference = alias ? alias->GetReference() : nullptr;
		return reference ? reference->GetFormID() : 0;
	}

	bool Game::MoveEnforcer(const Handler& a_from, const Handler& a_to, FormID a_npc)
	{
		if (!a_from.alias.empty()) {
			ClearAlias(a_from);
		}
		return a_to.alias.empty() || FillAlias(a_to, a_npc);
	}

	void Game::BeginEncounter(const Handler& a_handler, std::string_view a_encounter, FormID)
	{
		SendToQuest(QuestOf(a_handler), "OnCnPEncounter", RE::BSFixedString(a_encounter));
	}

	void Game::BeginSentencing(const Handler& a_handler, FormID a_jurisdiction, FormID a_enforcer)
	{
		SendToQuest(QuestOf(a_handler), "OnCnPCustody", Lookup<RE::TESFaction>(a_jurisdiction), Lookup<RE::Actor>(a_enforcer));
	}

	void Game::BeginPunishment(const Handler& a_handler, std::string_view a_punishment)
	{
		if (Definitions::IsBuiltinHandler(a_handler.handler)) {
			_builtin->Begin(a_handler.handler, a_punishment);
			return;
		}
		SendToQuest(QuestOf(a_handler), "OnCnPPunishment", RE::BSFixedString(a_punishment));
	}

	void Game::EncounterEnded(const Handler& a_handler, std::string_view a_encounter)
	{
		SendToQuest(QuestOf(a_handler), "OnCnPEncounterEnded", RE::BSFixedString(a_encounter));
	}

	void Game::CustodyEnded(const Handler& a_handler, FormID a_jurisdiction)
	{
		SendToQuest(QuestOf(a_handler), "OnCnPCustodyEnded", Lookup<RE::TESFaction>(a_jurisdiction));
	}

	void Game::PunishmentEnded(const Handler& a_handler, std::string_view a_punishment)
	{
		if (Definitions::IsBuiltinHandler(a_handler.handler)) {
			_builtin->Ended(a_handler.handler, a_punishment);
			return;
		}
		SendToQuest(QuestOf(a_handler), "OnCnPPunishmentEnded", RE::BSFixedString(a_punishment));
	}

	// ---- Events ----

	void Game::Send(const Event& a_event)
	{
		logger::info("{} {:X} \"{}\" {}", EventName(a_event.type), a_event.jurisdiction, a_event.text, a_event.number);
		SendModEvent(a_event);
		if (const auto keyword = _storyEventKeywords.find(a_event.type); keyword != _storyEventKeywords.end()) {
			SendStoryEvent(keyword->second, a_event.number);
		}
	}

	void Game::Log(std::string_view a_text)
	{
		logger::info("{}", a_text);
	}

	std::string Game::Say(const Message& a_message) const
	{
		return Tr(a_message.key, a_message.args);
	}

	std::string Game::SayInEnglish(const Message& a_message) const
	{
		return TrInEnglish(a_message.key, a_message.args);
	}
}
