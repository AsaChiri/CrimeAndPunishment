// SPDX-License-Identifier: GPL-3.0-or-later
#include <GameTest/GameTest.h>

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "CnPGameTests" });
	const auto* messaging = SKSE::GetMessagingInterface();
	return messaging && messaging->RegisterListener(GameTest::OnMessage);
}
