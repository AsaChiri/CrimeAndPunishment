// SPDX-License-Identifier: GPL-3.0-or-later
#include "Reports.h"

#include "Addresses.h"
#include "CnP/API.h"

namespace
{
	constexpr std::uint32_t kCoSaveId = 'CNVR';

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		if (a_message && a_message->type == SKSE::MessagingInterface::kPostLoad) {
			auto* api = CnP::API::Request();
			if (!api) {
				logger::error("Crime and Punishment isn't installed: no crime is reported");
			}
			vr::SetApi(api);
		}
	}

	bool RegisterCoSave()
	{
		const auto* serialization = SKSE::GetSerializationInterface();
		if (!serialization) {
			return false;
		}
		serialization->SetUniqueID(kCoSaveId);
		serialization->SetRevertCallback([](SKSE::SerializationInterface*) { vr::Revert(); });
		serialization->SetSaveCallback([](SKSE::SerializationInterface* a_save) { vr::Save(*a_save); });
		serialization->SetLoadCallback([](SKSE::SerializationInterface* a_load) { vr::Load(*a_load); });
		return true;
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "VanillaReports" });
	logger::info("CnP Starter Pack - Vanilla Reports {} on Skyrim {}", SKSE::GetPluginVersion().string("."), a_skse->RuntimeVersion().string("."));

	// The engine's addresses, before anything is hooked or called.
	if (const auto missing = engine::Resolve(); !missing.empty()) {
		logger::critical("the Address Library of this version of the game has no address for {}: no crime is reported", missing);
		return false;
	}
	const auto* messaging = SKSE::GetMessagingInterface();
	if (!vr::InstallHooks() || !RegisterCoSave() || !messaging || !messaging->RegisterListener(OnMessage)) {
		logger::critical("could not install the hooks or register with SKSE");
		return false;
	}
	return true;
}
