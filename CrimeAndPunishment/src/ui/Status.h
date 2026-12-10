// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/Client.h"
#include "ui/LawView.h"

namespace cnp::ui
{
	// Main thread: the running encounter and the custody, with GetJurisdiction and GetEnforcer; and the law's jurisdictions that know of open
	// incidents, each incident with its crime and the statutes it is charged by, by GetIncidents and GetCharges with each installed crime and
	// each of the jurisdiction's statutes.
	Status ReadStatus(const Client& a_client, const Forms& a_forms, const Json& a_law, const Json& a_definitions);
}
