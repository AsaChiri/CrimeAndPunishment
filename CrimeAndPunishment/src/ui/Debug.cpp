// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/Debug.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <ranges>

#include <yaml-cpp/yaml.h>

extern const std::string_view kConsoleCommands;

namespace cnp::ui
{
	namespace
	{
		using CnP::API::FormID;

		std::string Lower(std::string_view a_text)
		{
			std::string lower(a_text);
			std::ranges::transform(lower, lower.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
			return lower;
		}

		ArgKind KindOf(std::string_view a_type, std::string_view a_name)
		{
			const auto type = Lower(a_type);
			if (type == "faction") {
				return ArgKind::kJurisdiction;
			}
			if (type == "form" || type == "actor" || type == "objectreference") {
				return ArgKind::kReference;
			}
			if (type == "int" && a_name == "incident") {
				return ArgKind::kIncident;
			}
			if (type == "string") {
				if (a_name == "crime") {
					return ArgKind::kCrime;
				}
				if (a_name == "name") {
					return ArgKind::kName;
				}
				if (a_name == "punishment") {
					return ArgKind::kPunishment;
				}
			}
			return ArgKind::kText;
		}

		// The values of a command's arguments, as the API takes them.
		struct Values
		{
			const Forms& forms;
			const Snapshot& snapshot;
			const Command& command;
			const std::vector<std::string>& texts;

			std::string Text(std::size_t a_index) const { return a_index < texts.size() ? texts[a_index] : std::string(); }

			FormID Form(std::size_t a_index) const
			{
				const auto& arg = command.args[a_index];
				auto text = Text(a_index);
				if (arg.kind == ArgKind::kJurisdiction) {
					const auto jurisdictions = snapshot.law.find("jurisdictions");
					if (jurisdictions != snapshot.law.end() && jurisdictions->contains(text) && (*jurisdictions)[text].contains("faction")) {
						text = (*jurisdictions)[text]["faction"].get<std::string>();
					}
				} else if (text.empty() && arg.selected && forms.selected) {
					text = forms.selected();
				}
				return text.empty() || !forms.decode ? 0 : forms.decode(text);
			}

			std::uint32_t Number(std::size_t a_index) const
			{
				const auto text = Text(a_index);
				std::uint32_t number = 0;
				std::from_chars(text.data(), text.data() + text.size(), number);
				return number;
			}
		};

		// The crime of an open incident, as a jurisdiction that knows of it has it.
		std::string CrimeOf(const Snapshot& a_snapshot, CnP::API::ID a_incident)
		{
			for (const auto& jurisdiction : a_snapshot.status.jurisdictions) {
				const auto found = std::ranges::find(jurisdiction.incidents, a_incident, &KnownIncident::id);
				if (found != jurisdiction.incidents.end()) {
					return found->crime;
				}
			}
			return {};
		}

		std::string ListOf(const Snapshot& a_snapshot, const std::vector<CnP::API::ID>& a_ids)
		{
			if (a_ids.empty()) {
				return "none";
			}
			std::string text;
			for (const auto id : a_ids) {
				const auto crime = CrimeOf(a_snapshot, id);
				text += std::format("{}{}{}", text.empty() ? "" : ", ", id, crime.empty() ? "" : " " + crime);
			}
			return text;
		}

		using Call = std::string (*)(const Client&, const Values&);

		struct Function
		{
			std::string_view name;
			Call call;
		};

		// The functions of the API that the console command's file names, as the console prints what they return.
		constexpr std::array kFunctions{
			Function{ "GetIncidents",
				[](const Client& a_client, const Values& a_values) { return ListOf(a_values.snapshot, a_client.GetIncidents(a_values.Form(0), a_values.Text(1))); } },
			Function{ "GetCharges",
				[](const Client& a_client, const Values& a_values) { return ListOf(a_values.snapshot, a_client.GetCharges(a_values.Form(0), a_values.Text(1))); } },
			Function{ "Report",
				[](const Client& a_client, const Values& a_values) {
					const auto crime = a_values.Text(0);
					const auto id =
						a_client.Api().Report({ .crime = crime.c_str(), .victim = a_values.Form(1), .jurisdiction = a_values.Form(2), .fields = nullptr, .fieldCount = 0 });
					return id ? std::format("incident {}", id) : std::string("0: the crime isn't registered");
				} },
			Function{ "Pardon",
				[](const Client& a_client, const Values& a_values) {
					a_client.Api().Pardon(a_values.Form(0), a_values.Text(1).c_str());
					return std::string("done");
				} },
			Function{ "PardonIncident",
				[](const Client& a_client, const Values& a_values) {
					a_client.Api().PardonIncident(a_values.Number(0));
					return std::string("done");
				} },
			Function{ "ClearPunishmentsDue",
				[](const Client& a_client, const Values& a_values) {
					a_client.Api().ClearPunishmentsDue(a_values.Form(0), a_values.Text(1).c_str());
					return std::string("done");
				} },
			Function{ "SubmitTo",
				[](const Client& a_client, const Values& a_values) { return std::string(a_client.Api().SubmitTo(a_values.Form(0)) ? "true" : "false"); } },
		};

		const Function* FunctionOf(const Command& a_command)
		{
			const auto name = Lower(a_command.function);
			const auto found = std::ranges::find_if(kFunctions, [&](const Function& a_function) { return Lower(a_function.name) == name; });
			return found == kFunctions.end() ? nullptr : &*found;
		}
	}

	const std::vector<Command>& ConsoleCommands()
	{
		static const auto commands = [] {
			std::vector<Command> result;
			const auto root = YAML::Load(std::string(kConsoleCommands));
			for (const auto& sub : root["subs"]) {
				Command command{ .name = sub["name"].as<std::string>(), .help = sub["help"].as<std::string>(""), .function = sub["func"].as<std::string>() };
				for (const auto& arg : sub["args"]) {
					const auto name = arg["name"].as<std::string>();
					command.args.push_back({ .name = name,
						.help = arg["help"].as<std::string>(""),
						.kind = KindOf(arg["type"].as<std::string>(), name),
						.required = arg["required"].as<bool>(false),
						.selected = arg["selected"].as<bool>(false) });
				}
				result.push_back(std::move(command));
			}
			return result;
		}();
		return commands;
	}

	bool CanRun(const Command& a_command)
	{
		return FunctionOf(a_command) != nullptr;
	}

	std::vector<Choice> ChoicesFor(const LawView& a_view, const Snapshot& a_snapshot, const Arg& a_arg)
	{
		switch (a_arg.kind) {
		case ArgKind::kJurisdiction:
			{
				auto choices = a_view.LawChoices("/jurisdictions");
				const auto* jurisdictions = Find(a_snapshot.law, "/jurisdictions");
				std::erase_if(choices, [&](const Choice& a_choice) { return !jurisdictions || !(*jurisdictions)[a_choice.id].contains("faction"); });
				return choices;
			}
		case ArgKind::kCrime:
			return a_view.DefinitionChoices("/crimes");
		case ArgKind::kPunishment:
			return a_view.DefinitionChoices("/punishments");
		case ArgKind::kName:
			{
				auto choices = a_view.DefinitionChoices("/crimes");
				std::ranges::move(a_view.TagChoices(), std::back_inserter(choices));
				std::ranges::move(a_view.LawChoices("/statutes"), std::back_inserter(choices));
				return choices;
			}
		case ArgKind::kIncident:
			{
				std::vector<Choice> choices;
				for (const auto& jurisdiction : a_snapshot.status.jurisdictions) {
					for (const auto& incident : jurisdiction.incidents) {
						const auto id = std::to_string(incident.id);
						if (std::ranges::none_of(choices, [&](const Choice& a_choice) { return a_choice.id == id; })) {
							choices.push_back({ .id = id, .label = std::format("{} {}", id, incident.crime) });
						}
					}
				}
				return choices;
			}
		default:
			return {};
		}
	}

	std::string RunCommand(const Client& a_client, const Forms& a_forms, const Snapshot& a_snapshot, const Command& a_command, const std::vector<std::string>& a_values)
	{
		const auto* function = FunctionOf(a_command);
		if (!function) {
			return std::format("the menu can't call {}", a_command.function);
		}
		for (std::size_t i = 0; i < a_command.args.size(); ++i) {
			const auto& arg = a_command.args[i];
			const bool given = i < a_values.size() && !a_values[i].empty();
			const bool fromSelection = arg.selected && a_forms.selected && !a_forms.selected().empty();
			if (arg.required && !given && !fromSelection) {
				return std::format("{} is required", arg.name);
			}
		}
		const Values values{ .forms = a_forms, .snapshot = a_snapshot, .command = a_command, .texts = a_values };
		return function->call(a_client, values);
	}
}
