// SPDX-License-Identifier: GPL-3.0-or-later
// The engine's crime functions. The engine's jail is CnP's: only cnp:jail uses it. The functions that change crime gold or the jail do
// nothing when scripts call them; while a jail punishment of cnp:jail runs, the engine's jail acts for it (03 §3.4, §3.5).
#include "core/Core.h"

namespace cnp
{
	bool Core::HasHandler(const Id& a_punishment, std::string_view a_handler) const
	{
		const auto* definition = _definitions.Punishment(a_punishment);
		return definition && IEquals(definition->handler.handler, a_handler);
	}

	const Due* Core::RunningJail() const
	{
		const auto* due = _stage && _stage->current ? FindDue(_stage->current) : nullptr;
		return due && HasHandler(due->part.punishment, "cnp:jail") ? due : nullptr;
	}

	void Core::Escaped()
	{
		const auto* jail = _stopped ? nullptr : RunningJail();
		if (!jail) {
			return;
		}
		const FormID jurisdiction = _stage->jurisdiction;
		FinishPunishment(jail->id, false);
		ReportNow({ .crime = "skyrim:jail_escape", .jurisdiction = jurisdiction });
	}

	bool Core::MayArrestOnSight(FormID)
	{
		return false;
	}
}
