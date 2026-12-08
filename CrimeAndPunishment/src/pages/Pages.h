// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace cnp::ui
{
	class Menu;
}

namespace cnp::pages
{
	// Adds CnP's pages to SKSE Menu Framework (02 §10), drawn over a_menu for the session. False if the framework's DLL isn't loaded.
	bool Install(ui::Menu& a_menu);
}
