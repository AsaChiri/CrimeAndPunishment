// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace CnP::API
{
	class IAPI1;
}

namespace vr
{
	// The hooks on the engine's report (37679) and withdrawal (42509). Before the game's data is loaded.
	bool InstallHooks();

	// Once SKSE has loaded every plugin.
	void SetApi(CnP::API::IAPI1* a_api);

	void Revert();
	void Save(const SKSE::SerializationInterface& a_save);
	void Load(const SKSE::SerializationInterface& a_load);
}
