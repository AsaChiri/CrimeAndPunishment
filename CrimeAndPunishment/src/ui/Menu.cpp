// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/Menu.h"

#include "ui/Status.h"

#include <set>
#include <tuple>

namespace cnp::ui
{
	namespace
	{
		Json ParseOr(const std::string& a_text, Json a_fallback)
		{
			auto parsed = Json::parse(a_text, nullptr, false);
			return parsed.is_discarded() ? std::move(a_fallback) : std::move(parsed);
		}

		// Whether a_path is a_entry or a part of it.
		bool Within(std::string_view a_path, std::string_view a_entry)
		{
			return a_path.starts_with(a_entry) && (a_path.size() == a_entry.size() || a_path[a_entry.size()] == '/');
		}

		std::vector<Choice> FactionsWithoutJurisdiction(const Forms& a_forms, const Json& a_law)
		{
			std::vector<Choice> result;
			if (!a_forms.crimeFactions || !a_forms.encode || !a_forms.decode) {
				return result;
			}
			std::set<CnP::API::FormID> named;
			if (const auto* jurisdictions = Find(a_law, "/jurisdictions"); jurisdictions && jurisdictions->is_object()) {
				for (const auto& jurisdiction : *jurisdictions) {
					if (const auto* faction = Find(jurisdiction, "/faction"); faction && faction->is_string()) {
						named.insert(a_forms.decode(faction->get<std::string>()));
					}
				}
			}
			for (const auto faction : a_forms.crimeFactions()) {
				if (!named.contains(faction)) {
					result.push_back({ .id = a_forms.encode(faction), .label = a_forms.name ? a_forms.name(faction) : std::string() });
				}
			}
			std::ranges::sort(result, {}, [](const Choice& a_choice) { return std::tie(a_choice.label, a_choice.id); });
			return result;
		}
	}

	Menu::Menu(CnP::API::IAPI1& a_api, Post a_post, Translate a_translate, Forms a_forms) :
		_client(a_api),
		_post(std::move(a_post)),
		_translate(std::move(a_translate)),
		_forms(std::move(a_forms))
	{}

	void Menu::Listener::OnEvent(const CnP::API::Event&) noexcept
	{
		_menu.Refresh();
	}

	void Menu::Listen()
	{
		_client.Api().Listen(&_listener, CnP::API::kAllEvents);
	}

	void Menu::Refresh()
	{
		if (!_readPosted.exchange(true)) {
			_post([this] {
				_readPosted = false;
				Read();
			});
		}
	}

	void Menu::Read()
	{
		auto snapshot = std::make_shared<Snapshot>();
		snapshot->law = ParseOr(_client.GetLaw(""), Json::object());
		snapshot->definitions = ParseOr(_client.GetDefinition(""), Json::object());
		snapshot->files = _client.ListLawFiles();
		snapshot->errors = _client.ListErrors();
		snapshot->status = ReadStatus(_client, _forms, snapshot->law, snapshot->definitions);
		snapshot->selected = _forms.selected ? _forms.selected() : std::string();
		snapshot->factionsWithoutJurisdiction = FactionsWithoutJurisdiction(_forms, snapshot->law);
		const std::lock_guard lock(_lock);
		_snapshot = std::move(snapshot);
	}

	std::shared_ptr<const Snapshot> Menu::Current() const
	{
		const std::lock_guard lock(_lock);
		return _snapshot;
	}

	LawView Menu::View() const
	{
		auto snapshot = Current();
		const std::lock_guard lock(_lock);
		if (_drafts.empty()) {
			return LawView(std::move(snapshot), _translate);
		}
		auto drafted = std::make_shared<Snapshot>(*snapshot);
		for (const auto& [path, draft] : _drafts) {
			Put(drafted->law, path, draft.value);
			drafted->drafts[path] = draft.error;
		}
		return LawView(std::move(drafted), _translate);
	}

	Page Menu::Shown(Page a_opened) const
	{
		const auto snapshot = Current();
		return a_opened == Page::kLaw && snapshot->errors.empty() && snapshot->law.empty() ? Page::kFiles : a_opened;
	}

	bool Menu::CanChange() const
	{
		return Current()->errors.empty();
	}

	std::optional<Outcome> Menu::LastOutcome() const
	{
		const std::lock_guard lock(_lock);
		return _outcome;
	}

	void Menu::Run(const Command& a_command, std::vector<std::string> a_values)
	{
		++_pending;
		_post([this, command = a_command, values = std::move(a_values)] {
			auto result = Tr(RunCommand(_client, _forms, *Current(), command, values));
			Read();
			{
				const std::lock_guard lock(_lock);
				_run = CommandResult{ .command = command.name, .result = std::move(result) };
			}
			--_pending;
		});
	}

	std::optional<CommandResult> Menu::LastRun() const
	{
		const std::lock_guard lock(_lock);
		return _run;
	}

	std::string Menu::Tr(std::string_view a_key, const std::vector<std::string>& a_args) const
	{
		const auto text = _translate ? _translate(a_key) : std::string(a_key);
		return a_args.empty() ? text : Fill(text, a_args);
	}

	std::string Menu::Tr(const Words& a_words) const
	{
		return a_words.key.starts_with('$') ? Tr(a_words.key, a_words.args) : a_words.key;
	}

	void Menu::Refused(Change a_change, std::string a_subject, std::string a_error)
	{
		const std::lock_guard lock(_lock);
		_outcome = Outcome{ .change = a_change, .subject = std::move(a_subject), .error = std::move(a_error) };
	}

	void Menu::Send(Change a_change, std::string a_subject, std::function<std::string(const Client&)> a_send)
	{
		++_pending;
		_post([this, a_change, subject = std::move(a_subject), send = std::move(a_send)]() mutable {
			auto error = send(_client);
			Read();
			{
				const std::lock_guard lock(_lock);
				_outcome = Outcome{ .change = a_change, .subject = std::move(subject), .error = std::move(error) };
			}
			--_pending;
		});
	}

	void Menu::Commit(Change a_change, std::string a_path, Json a_entry, std::string a_subject)
	{
		++_pending;
		_post([this, a_change, path = std::move(a_path), entry = std::move(a_entry), subject = std::move(a_subject)]() mutable {
			auto error = _client.SetLaw(path, entry.dump());
			Read();
			{
				const std::lock_guard lock(_lock);
				if (error.empty()) {
					_drafts.erase(path);
				} else {
					_drafts[path] = Draft{ .value = std::move(entry), .error = error };
				}
				_outcome = Outcome{ .change = a_change, .subject = std::move(subject), .error = std::move(error) };
			}
			--_pending;
		});
	}

	void Menu::Set(std::string_view a_path, const Json& a_value)
	{
		std::optional<std::pair<std::string, Json>> drafted;  // the draft a_path is in, as the edit leaves it
		{
			const std::lock_guard lock(_lock);
			for (const auto& [path, draft] : _drafts) {
				if (a_path == path && a_value.is_null()) {
					_outcome = Outcome{ .change = Change::kRemoveDraft, .subject = path };
					_drafts.erase(path);
					return;
				}
				if (Within(a_path, path)) {
					drafted.emplace(path, draft.value);
					Put(drafted->second, a_path.substr(path.size()), a_value);
					break;
				}
			}
		}
		if (drafted) {
			Commit(Change::kSet, std::move(drafted->first), std::move(drafted->second), std::string(a_path));
			return;
		}
		if (!a_value.is_null()) {
			Send(Change::kSet, std::string(a_path), [path = std::string(a_path), json = a_value.dump()](const Client& a_client) { return a_client.SetLaw(path, json); });
			return;
		}
		Send(Change::kRemove, std::string(a_path), [this, path = std::string(a_path)](const Client& a_client) {
			auto error = a_client.SetLaw(path, "null");
			if (error.empty()) {
				const std::lock_guard lock(_lock);
				std::erase_if(_drafts, [&](const auto& a_draft) { return Within(a_draft.first, path); });
			}
			return error;
		});
	}

	void Menu::Edit(const Field& a_field, std::string_view a_text)
	{
		Words error;
		if (auto value = ValueOf(a_field, a_text, error)) {
			Set(a_field.path, *value);
		} else {
			Refused(Change::kSet, a_field.path, Tr(error));
		}
	}

	void Menu::SetJson(std::string_view a_path, std::string_view a_json)
	{
		Send(Change::kSet, std::string(a_path), [path = std::string(a_path), json = std::string(a_json)](const Client& a_client) { return a_client.SetLaw(path, json); });
	}

	void Menu::Add(const Node& a_map, std::string_view a_name, std::string_view a_choice, Json a_start)
	{
		const auto path = Append(a_map.path, a_name);
		if (const auto error = NameError(a_map, a_name); !error.Empty()) {
			Refused(Change::kAdd, path, Tr(error));
			return;
		}
		if (a_map.chosenBy && !a_choice.empty()) {
			const bool list = a_map.chosenBy->kind == Kind::kIds;
			a_start[a_map.chosenBy->key] = list ? Json::array({ std::string(a_choice) }) : Json(std::string(a_choice));
		}
		Commit(Change::kAdd, path, View().Template(path, a_start), path);
	}

	void Menu::Import(std::string_view a_file, bool a_merge)
	{
		if (a_file.empty()) {
			Refused(a_merge ? Change::kMerge : Change::kImport, "", Tr("$CnP_ChooseLawFile"));
			return;
		}
		Send(a_merge ? Change::kMerge : Change::kImport, std::string(a_file), [this, file = std::string(a_file), a_merge](const Client& a_client) {
			auto error = a_client.ImportLaw(file, a_merge);
			if (error.empty() && !a_merge) {
				const std::lock_guard lock(_lock);
				_drafts.clear();  // new entries of the law the file replaced
			}
			return error;
		});
	}

	void Menu::Export(std::string_view a_file)
	{
		Send(Change::kExport, std::string(a_file), [file = std::string(a_file)](const Client& a_client) { return a_client.ExportLaw(file); });
	}
}
