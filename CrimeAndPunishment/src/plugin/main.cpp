// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Hooks.h"
#include "bridge/Menu.h"
#include "bridge/Papyrus.h"
#include "bridge/Runtime.h"

using cnp::bridge::Runtime;

namespace
{
	constexpr REL::Version kDevelopedOn{ 1, 6, 1170, 0 };
	constexpr std::uint32_t kCoSaveId = 'CNP_';

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		if (!a_message) {
			return;
		}
		switch (a_message->type) {
		case SKSE::MessagingInterface::kPostLoad:
			cnp::bridge::InstallMenu(Runtime::Get().GetApi());
			break;
		case SKSE::MessagingInterface::kPostPostLoad:
			Runtime::Get().OnPostPostLoad();
			break;
		case SKSE::MessagingInterface::kDataLoaded:
			Runtime::Get().OnDataLoaded();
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

// The C++ API (05 §5).
extern "C" __declspec(dllexport) void* CnP_RequestAPI(std::uint32_t a_version)
{
	return a_version >= 1 && a_version <= CnP::API::kVersion ? static_cast<CnP::API::IAPI1*>(&Runtime::Get().GetApi()) : nullptr;
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "CrimeAndPunishment" });

	const auto game = a_skse->RuntimeVersion();
	logger::info("Crime and Punishment {} on Skyrim {}", SKSE::GetPluginVersion().string("."), game.string("."));
	if (game != kDevelopedOn) {
		logger::warn("this version of the game is untested; CnP is developed on {}", kDevelopedOn.string("."));
	}

	if (!cnp::bridge::InstallHooks(Runtime::Get().GetCore())) {
		logger::critical("could not install the hooks");
		return false;
	}
	REL::Relocation<std::uintptr_t> playerVtable{ RE::VTABLE_PlayerCharacter[0] };
	PlayerUpdate::func = playerVtable.write_vfunc(PlayerUpdate::kSlot, PlayerUpdate::Thunk);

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
