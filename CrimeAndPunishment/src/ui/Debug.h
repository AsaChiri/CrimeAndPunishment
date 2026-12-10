// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/Client.h"
#include "ui/LawView.h"

namespace cnp::ui
{

	// What an argument of a command takes, by its type and name in the console command's file.
	enum class ArgKind
	{
		kJurisdiction,  // Faction: one of the law's jurisdictions with a faction
		kCrime,         // String "crime": an installed crime
		kName,          // String "name": a crime, tag or statute
		kPunishment,    // String "punishment": an installed punishment
		kIncident,      // Int "incident": an open incident
		kReference,     // Form or Actor: a form, or with `selected`, empty for the console's selected reference
		kText           // any other
	};

	struct Arg
	{
		std::string name;
		std::string help;
		ArgKind kind = ArgKind::kText;
		bool required = false;
		bool selected = false;
	};

	// A command of the console command, which calls the function of the API of the same name.
	struct Command
	{
		std::string name;
		std::string help;
		std::string function;
		std::vector<Arg> args;
	};

	// The console command's commands, from its file, in its order.
	const std::vector<Command>& ConsoleCommands();
	// Whether the Debug page can call the function a command names.
	bool CanRun(const Command& a_command);
	// The choices for an argument: the law's jurisdictions, the installed crimes and punishments, the crimes, tags and statutes, the open
	// incidents the jurisdictions know of. None for a reference or text.
	std::vector<Choice> ChoicesFor(const LawView& a_view, const Snapshot& a_snapshot, const Arg& a_arg);
	// Main thread: runs a command with the values of its arguments, "" for one left out, and says what the call returned, as the
	// console prints it, or why it can't run.
	Words RunCommand(const Client& a_client, const Forms& a_forms, const Snapshot& a_snapshot, const Command& a_command, const std::vector<std::string>& a_values);
}
