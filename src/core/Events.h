// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

namespace cnp
{
	enum class EventType
	{
		kIncidentRecorded,    // text: crime; number: incident
		kEnforcementChanged,  // the enforcement rules that apply changed, or enforcement began or stopped waiting
		kEncounterBegan,      // text: the encounter
		kEncounterEnded,      // text: the encounter; number: 1 if the player submitted, 0 if it was cancelled
		kResponseChosen,      // text: the response
		kSentenceAccepted,    // a sentence was accepted
		kPunishmentEnded,     // text: the punishment; number: 1 if it was done, 0 if it failed, -1 if it was cleared
		kSentenceDone,        // text: "done" (cleared ones count as done), or "failed" when a punishment failed; success
		kLawChanged           // text: the path that changed, "" for the whole law
	};

	struct Event
	{
		EventType type;
		FormID jurisdiction = 0;  // the sender: the jurisdiction's faction
		std::string text;
		double number = 0.0;
		bool success = true;
	};

	std::string_view EventName(EventType a_type);
}
