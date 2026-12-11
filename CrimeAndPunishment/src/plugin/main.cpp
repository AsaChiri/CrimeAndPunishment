// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Addresses.h"
#include "bridge/Hooks.h"
#include "bridge/Menu.h"
#include "bridge/Papyrus.h"
#include "bridge/Runtime.h"

using cnp::bridge::Runtime;

namespace
{
	// The game versions the tests in the game run on.
	constexpr std::array kTestedOn{ REL::Version{ 1, 5, 97, 0 }, REL::Version{ 1, 6, 640, 0 }, REL::Version{ 1, 6, 1170, 0 }, REL::Version{ 1, 7, 104, 0 } };
	constexpr std::uint32_t kCoSaveId = 'CNP_';

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		if (!a_message) {
			return;
		}
		switch (a_message->type) {
		case SKSE::MessagingInterface::kPostPostLoad:
			Runtime::Get().OnPostPostLoad();
			break;
		case SKSE::MessagingInterface::kDataLoaded:
			Runtime::Get().OnDataLoaded();
			cnp::bridge::InstallMenu(Runtime::Get().GetApi());
			break;
		case SKSE::MessagingInterface::kNewGame:
			Runtime::Get().OnNewGame();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
			Runtime::Get().OnPostLoadGame();
			break;
		default:
			break;
		}
	}

	// The player's update runs while game time passes.
	struct PlayerUpdate
	{
		static constexpr std::size_t kSlot = 0xAD;

		static void Thunk(RE::PlayerCharacter* a_player, float a_delta)
		{
			func(a_player, a_delta);
			Runtime::Get().Tick(a_delta);
		}
		static inline REL::Relocation<decltype(Thunk)> func;
	};

	bool RegisterCoSave()
	{
		const auto* serialization = SKSE::GetSerializationInterface();
		if (!serialization) {
			return false;
		}
		serialization->SetUniqueID(kCoSaveId);
		serialization->SetRevertCallback([](SKSE::SerializationInterface*) { Runtime::Get().Revert(); });
		serialization->SetSaveCallback([](SKSE::SerializationInterface* a_save) { Runtime::Get().Save(*a_save); });
		serialization->SetLoadCallback([](SKSE::SerializationInterface* a_load) { Runtime::Get().Load(*a_load); });
		return true;
	}
}

// The C++ API.
extern "C" __declspec(dllexport) void* CnP_RequestAPI(std::uint32_t a_version)
{
	return a_version >= 1 && a_version <= CnP::API::kVersion ? static_cast<CnP::API::IAPI1*>(&Runtime::Get().GetApi()) : nullptr;
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "CrimeAndPunishment" });

	const auto game = a_skse->RuntimeVersion();
	logger::info("Crime and Punishment {} on Skyrim {}", SKSE::GetPluginVersion().string("."), game.string("."));
	if (!std::ranges::contains(kTestedOn, game)) {
		std::string tested;
		for (const auto& version : kTestedOn) {
			tested += (tested.empty() ? "" : ", ") + version.string(".");
		}
		logger::warn("this version of the game is untested; CnP is tested on {}", tested);
	}

	// The engine's addresses, before anything is hooked or called. Without one, CnP hooks nothing and stops in every game it starts.
	if (const auto missing = engine::Resolve(); !missing.empty()) {
		logger::critical("the Address Library of this version of the game has no address for {}", missing);
		Runtime::Get().GetCore().FailAtStart({ { "", { "$CnP_Error_AddressesMissing", { game.string("."), missing } } } });
	} else {
		if (!cnp::bridge::InstallHooks(Runtime::Get().GetCore())) {
			logger::critical("could not install the hooks");
			return false;
		}
		REL::Relocation<std::uintptr_t> playerVtable{ RE::VTABLE_PlayerCharacter[0] };
		PlayerUpdate::func = playerVtable.write_vfunc(PlayerUpdate::kSlot, PlayerUpdate::Thunk);
	}

	const auto* papyrus = SKSE::GetPapyrusInterface();
	const auto* messaging = SKSE::GetMessagingInterface();
	if (!papyrus || !papyrus->Register(cnp::bridge::RegisterPapyrus) || !RegisterCoSave() || !messaging ||
		!messaging->RegisterListener(OnMessage)) {
		logger::critical("could not register with SKSE");
		return false;
	}
	logger::info("loaded");
	return true;
}
