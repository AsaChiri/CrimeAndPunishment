// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/BuiltinHandlers.h"

#include "bridge/Hooks.h"
#include "core/Core.h"

// What the engine's routines do: docs/research/vanilla-crime-system.md §5.
namespace cnp::bridge
{
	namespace
	{
		RE::PlayerCharacter* Player() { return RE::PlayerCharacter::GetSingleton(); }

		RE::TESFaction* PrisonFaction() { return Player()->GetPlayerRuntimeData().currentPrisonFaction; }

		// The engine defers its jail while the player is in a paired animation, such as a kill move.
		bool InPairedAnimation(RE::PlayerCharacter* a_player)
		{
			using func_t = bool(void*, const std::uint32_t*);
			static REL::Relocation<func_t*> isSynchronized{ REL::ID(32808) };
			static REL::Relocation<void**> manager{ REL::ID(401100) };
			const std::uint32_t handle = a_player->GetHandle().native_handle();
			auto* synchronized = *manager.get();
			return synchronized && isSynchronized(synchronized, &handle);
		}

		// The engine's jail needs the faction's jail marker, with its teleport to the cell.
		bool HasJail(const RE::TESFaction& a_faction)
		{
			const auto* marker = a_faction.crimeData.factionJailMarker;
			const auto* teleport = marker ? marker->extraList.GetByType<RE::ExtraTeleport>() : nullptr;
			return teleport && teleport->teleportData && teleport->teleportData->linkedDoor.get();
		}

		// Ends the engine's jail where the player is: the sentence and the prison faction are cleared, and belongings stay in the chest.
		void ClearPrison(RE::PlayerCharacter* a_player)
		{
			using func_t = void(RE::PlayerCharacter*);
			static REL::Relocation<func_t*> clearPrison{ REL::ID(40709) };
			clearPrison(a_player);
		}

		// Every owned stack that isn't a quest item, whoever owns it, without a HUD line, as the original fine does.
		void Confiscate(RE::PlayerCharacter* a_player, RE::TESObjectREFR* a_to)
		{
			using func_t = void(RE::InventoryChanges*, RE::TESObjectREFR*, RE::TESObjectREFR*, RE::TESForm*, bool, bool);
			static REL::Relocation<func_t*> confiscate{ REL::ID(16120) };
			confiscate(a_player->GetInventoryChanges(), a_player, a_to, nullptr, true, false);
		}

		std::string FactionName(const RE::TESFaction& a_faction)
		{
			const char* name = a_faction.GetName();
			return std::format("{} ({:08X})", name ? name : "", a_faction.GetFormID());
		}

		// ---- The engine's payment (PayFine, 40659) takes the gold it reads as crime gold: cnp:fine does what it does, with the fine's gold ----

		// Takes gold from the player, with the HUD line the payment shows.
		void TakeGold(RE::PlayerCharacter* a_player, std::int32_t a_gold)
		{
			using func_t = void(RE::Actor*, RE::TESObjectREFR*, std::int32_t);
			static REL::Relocation<func_t*> takeGold{ REL::ID(37511) };
			takeGold(a_player, nullptr, a_gold);
		}

		// The Story Manager event of paying a fine: the player, the NPC they talk to, the faction and the gold (its constructor is 32308).
		struct PayFineEvent
		{
			std::uint32_t player = 0;
			std::uint32_t speaker = 0;
			RE::TESFaction* faction = nullptr;
			std::int32_t gold = 0;

			static std::uint32_t GetIndex() { return *REL::Relocation<std::uint32_t*>{ REL::ID(380089) }; }
		};
		static_assert(sizeof(PayFineEvent) == 0x18);

		// The event that the game's statistic Fines Paid counts.
		struct FinePaid
		{
			std::int32_t gold = 0;
		};

		void SendPaymentEvents(RE::PlayerCharacter* a_player, RE::TESFaction& a_faction, std::int32_t a_gold)
		{
			const auto* topics = RE::MenuTopicManager::GetSingleton();
			const PayFineEvent paid{ .player = a_player->CreateRefHandle().native_handle(),
				.speaker = topics ? topics->speaker.native_handle() : 0,
				.faction = &a_faction,
				.gold = a_gold };
			RE::BGSStoryEventManager::GetSingleton()->AddEvent(paid);
			static REL::Relocation<RE::BSTEventSource<FinePaid>* (*)()> finesPaid{ REL::ID(41063) };
			const FinePaid counted{ .gold = a_gold };
			finesPaid()->SendEvent(&counted);
		}
	}

	void BuiltinHandlers::Begin(std::string_view a_handler, std::string_view a_punishment)
	{
		SKSE::GetTaskInterface()->AddTask([this, handler = std::string(a_handler), punishment = std::string(a_punishment)] { CarryOut(handler, punishment); });
	}

	void BuiltinHandlers::CarryOut(const std::string& a_handler, const std::string& a_punishment)
	{
		if (!IEquals(_core.CurrentPunishment(), a_punishment)) {
			return;  // cleared before its turn came
		}
		auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(_core.GetJurisdiction(a_punishment));
		auto outcome = Outcome::kFailed;
		if (!faction) {
			logger::warn("{} has no crime faction to carry out {}", a_handler, a_punishment);
		} else if (IEquals(a_handler, "cnp:fine")) {
			outcome = Fine(a_punishment, *faction);
		} else if (IEquals(a_handler, "cnp:confiscation")) {
			outcome = Confiscation(*faction);
		} else if (IEquals(a_handler, "cnp:jail")) {
			outcome = Jail(a_punishment, *faction);
		}
		switch (outcome) {
		case Outcome::kDone:
		case Outcome::kFailed:
			_core.PunishmentDone(a_punishment, outcome == Outcome::kDone);
			break;
		case Outcome::kGoesOn:
			break;
		case Outcome::kLater:
			Begin(a_handler, a_punishment);
			break;
		}
	}

	BuiltinHandlers::Outcome BuiltinHandlers::Fine(const std::string& a_punishment, RE::TESFaction& a_faction)
	{
		auto* player = Player();
		const double gold = std::floor(_core.GetParamFloat(a_punishment, "gold"));
		if (gold < 1.0) {
			return Outcome::kDone;
		}
		if (player->GetGoldAmount() < gold) {
			logger::info("the player can't pay {} gold: {} fails", gold, a_punishment);
			return Outcome::kFailed;
		}
		const auto amount = static_cast<std::int32_t>(std::min(gold, 2e9));
		TakeGold(player, amount);
		SendPaymentEvents(player, a_faction, amount);
		RE::ProcessLists::GetSingleton()->StopCombatAndAlarmOnActor(player, false);
		logger::info("the player paid {} gold to {}: {} is done", gold, FactionName(a_faction), a_punishment);
		return Outcome::kDone;
	}

	BuiltinHandlers::Outcome BuiltinHandlers::Confiscation(RE::TESFaction& a_faction)
	{
		if (auto* evidence = a_faction.crimeData.factionStolenContainer) {
			Confiscate(Player(), evidence);
			logger::info("moved the player's stolen goods to the evidence chest of {}", FactionName(a_faction));
		}
		return Outcome::kDone;
	}

	BuiltinHandlers::Outcome BuiltinHandlers::Jail(const std::string& a_punishment, RE::TESFaction& a_faction)
	{
		const double days = std::floor(_core.GetParamFloat(a_punishment, "days"));
		if (days < 1.0) {
			return Outcome::kDone;
		}
		if (!HasJail(a_faction)) {
			logger::info("{} has no jail: {} fails", FactionName(a_faction), a_punishment);
			return Outcome::kFailed;
		}
		auto* player = Player();
		if (InPairedAnimation(player)) {
			return Outcome::kLater;
		}
		// With the belongings, the engine would move stolen goods to the evidence chest: they are cnp:confiscation's, so it doesn't see the chest.
		const bool keepBelongings = _core.GetParamFloat(a_punishment, "keepBelongings") != 0.0;
		const auto evidence = std::exchange(a_faction.crimeData.factionStolenContainer, nullptr);
		{
			const OwnCalls own;
			player->GoToPrison(&a_faction, !keepBelongings, true);
		}
		a_faction.crimeData.factionStolenContainer = evidence;
		if (PrisonFaction() != &a_faction) {
			logger::warn("the engine didn't jail the player in {}: {} fails", FactionName(a_faction), a_punishment);
			return Outcome::kFailed;
		}
		// The engine works out its sentence from crime gold; the punishment's is its days.
		player->GetPlayerRuntimeData().jailSentence = static_cast<std::int32_t>(std::min(days, 1e9));
		Serve(a_punishment, a_faction);
		logger::info("sent the player to the jail of {} for {} days{}: {} is done when the engine releases them", FactionName(a_faction), days,
			keepBelongings ? ", keeping their belongings" : "", a_punishment);
		return Outcome::kGoesOn;
	}

	void BuiltinHandlers::Serve(const std::string& a_punishment, const RE::TESFaction& a_faction)
	{
		const double skillLoss = std::floor(_core.GetParamFloat(a_punishment, "skillLoss"));
		_served = ServedJail{ .faction = a_faction.GetFormID(), .punishment = a_punishment, .skillLoss = static_cast<std::uint32_t>(std::clamp(skillLoss, 0.0, 1e6)) };
		SetServedJail(_served);
	}

	void BuiltinHandlers::StopServing()
	{
		_served.reset();
		SetServedJail(std::nullopt);
	}

	void BuiltinHandlers::Ended(std::string_view a_handler, std::string_view a_punishment)
	{
		if (!IEquals(a_handler, "cnp:jail") || !_served || !IEquals(_served->punishment, a_punishment)) {
			return;
		}
		// Released or escaped, the player is out of the prison faction already.
		auto* prison = PrisonFaction();
		if (prison && prison->GetFormID() == _served->faction) {
			const OwnCalls own;
			ClearPrison(Player());
			logger::info("{} ended while the player served it: the engine's jail of {} ends where they are", a_punishment, FactionName(*prison));
		}
		StopServing();
	}

	void BuiltinHandlers::Resume()
	{
		StopServing();
		const auto punishment = _core.CurrentPunishment();
		const auto* definition = punishment.empty() ? nullptr : _core.GetDefinitions().Punishment(punishment);
		if (!definition || !Definitions::IsBuiltinHandler(definition->handler.handler)) {
			return;
		}
		auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(_core.GetJurisdiction(punishment));
		if (IEquals(definition->handler.handler, "cnp:jail") && faction && PrisonFaction() == faction) {
			Serve(punishment, *faction);
			return;
		}
		Begin(definition->handler.handler, punishment);
	}
}
