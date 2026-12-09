// SPDX-License-Identifier: GPL-3.0-or-later
// The engine's crime functions that scripts call (03 §3.4, §3.5).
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

	void Core::Escaped(FormID a_prisonFaction)
	{
		if (_stopped) {
			return;
		}
		if (const auto* jail = RunningJail()) {
			FinishRunningPunishment(jail->id, false);
		}
		ReportNow({ .crime = "skyrim:jail_escape", .jurisdiction = a_prisonFaction });
	}

	void Core::ClearedByScript(FormID a_faction)
	{
		Pardon(a_faction, {});
		ClearPunishmentsDue(a_faction);
	}
}
