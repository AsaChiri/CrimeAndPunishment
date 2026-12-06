// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

namespace cnp
{
	enum class EventType
	{
		kIncidentRecorded,    // text: crime; number: incident
		kEnforcementChanged,  // also when enforcement begins or stops waiting
		kEncounterBegan,      // text: the encounter
		kEncounterEnded,      // text: the encounter; number: 1 if the player submitted, 0 if it was cancelled
		kResponseChosen,      // text: the response
		kSentenceAccepted,
		kPunishmentEnded,  // text: the punishment; number: 1 if it was done, 0 if it failed, -1 if it was cleared
		kSentenceDone,     // text: "done", cleared punishments included, or "failed"; success
		kLawChanged        // text: the path that changed, "" for the whole law
	};

	struct Event
	{
		EventType type;
		FormID jurisdiction = 0;  // the sender
		std::string text;
		double number = 0.0;
		bool success = true;
	};

	// The name of its mod event and of its keyword in CrimeAndPunishment.esm: CnP_ and the type without its k.
	std::string EventName(EventType a_type);
}
