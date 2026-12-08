// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"
#include "ui/Debug.h"

namespace cnp::bridge
{
	// CnP's pages in SKSE Menu Framework (02 §10), if it is installed. At kPostLoad, when the framework's DLL is loaded.
	void InstallMenu(CnP::API::IAPI1& a_api);
	// Main thread: forms as the law writes them, their names in the game, and the console's selected reference, for the Status and Debug pages.
	ui::Forms MenuForms();
}
