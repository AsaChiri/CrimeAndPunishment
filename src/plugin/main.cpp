// SPDX-License-Identifier: GPL-3.0-or-later

namespace
{
	constexpr REL::Version kDevelopedOn{ 1, 6, 1170, 0 };

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		if (a_message && a_message->type == SKSE::MessagingInterface::kDataLoaded) {
			logger::info("game data loaded");
		}
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .logName = "CrimeAndPunishment" });

	const auto game = a_skse->RuntimeVersion();
	logger::info("Crime and Punishment {} on Skyrim {}", SKSE::GetPluginVersion().string("."), game.string("."));
	if (game != kDevelopedOn) {
		logger::warn("this version of the game is untested; CnP is developed on {}", kDevelopedOn.string("."));
	}

	const auto messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(OnMessage)) {
		logger::critical("could not register for SKSE messages");
		return false;
	}
	return true;
}
