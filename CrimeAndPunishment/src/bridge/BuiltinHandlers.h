// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bridge/Hooks.h"

namespace cnp
{
	class Core;
}

namespace cnp::bridge
{
	// The built-in handlers cnp:fine, cnp:confiscation and cnp:jail (03 §3.5): the engine's own fine, confiscation and jail carry out the
	// punishment, as CnP's own calls (bridge/Hooks.h). On the main thread.
	class BuiltinHandlers
	{
	public:
		explicit BuiltinHandlers(Core& a_core) :
			_core(a_core)
		{}

		// The core began a punishment that a built-in handler carries out: it is carried out on the next frame.
		void Begin(std::string_view a_handler, std::string_view a_punishment);
		// However it ended. A jail punishment that is cleared while the player serves it ends the engine's jail where the player is.
		void Ended(std::string_view a_handler, std::string_view a_punishment);
		// After a load: the punishment being carried out goes on, and a jail the player serves stays served.
		void Resume();

	private:
		enum class Outcome
		{
			kDone,
			kFailed,
			kGoesOn,  // until the handler says it is done
			kLater    // the next frame
		};

		void CarryOut(const std::string& a_handler, const std::string& a_punishment);
		Outcome Fine(const std::string& a_punishment, RE::TESFaction& a_faction);
		Outcome Confiscation(RE::TESFaction& a_faction);
		Outcome Jail(const std::string& a_punishment, RE::TESFaction& a_faction);
		void Serve(const std::string& a_punishment, const RE::TESFaction& a_faction);
		void StopServing();

		Core& _core;
		std::optional<ServedJail> _served;
	};
}
