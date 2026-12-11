// SPDX-License-Identifier: GPL-3.0-or-later
#include <SkyrimTestFramework/SkyrimTestFramework.h>
#include <engine/Address.h>

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "CnPGameTests" });
	if (const auto missing = engine::Resolve(); !missing.empty()) {
		SKSE::log::critical("the Address Library of this version of the game has no address for {}", missing);
		return false;
	}
	const auto* messaging = SKSE::GetMessagingInterface();
	return messaging && messaging->RegisterListener(SkyrimTestFramework::OnMessage);
}
