// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ui/Client.h"
#include "ui/Debug.h"
#include "ui/LawView.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

namespace cnp::ui
{
	// A change the menu made, and its error if it was refused: then the law stayed as it was.
	struct Outcome
	{
		std::string change;
		std::string error;
	};

	// CnP's pages in SKSE Menu Framework (02 §10).
	enum class Page
	{
		kInstalled,
		kLaw,
		kFiles,  // import and export
		kStatus,
		kDebug
	};

	// A command the Debug page ran, and what the call returned.
	struct CommandResult
	{
		std::string command;
		std::string result;
	};

	// CnP's menu without its drawing: what its pages show and what its edits send. It reads the law, the definitions and what the Status
	// page shows, and changes the law, through the public API on the main thread (02 §7), where Post runs its tasks in order; its own
	// functions can be called from any thread.
	class Menu
	{
	public:
		using Post = std::function<void(std::function<void()>)>;

		Menu(CnP::API::IAPI1& a_api, Post a_post, Translate a_translate = {}, Forms a_forms = {});
		Menu(const Menu&) = delete;
		Menu& operator=(const Menu&) = delete;

		// Reads the snapshot again whenever CnP sends an event, such as when the law changes, also by a mod. For the session: the API keeps
		// its listeners.
		void Listen();
		void Refresh();
		std::shared_ptr<const Snapshot> Current() const;
		// The snapshot, with the drafts in its law.
		LawView View() const;

		// The page shown for the one the player opened: import and export while the law is empty.
		Page Shown(Page a_opened) const;
		// False while CnP is stopped: the menu shows why, and the law can't be changed.
		bool CanChange() const;
		bool Busy() const { return _pending > 0; }
		std::optional<Outcome> LastOutcome() const;

		// The edits. Each is checked as any change of the law (04 §5.1); one that fails changes nothing, and LastOutcome has its error.
		// A new entry that fails is kept as a draft, which each edit of it tries again, until it passes, it or the entry holding it is removed, or
		// an import replaces the law.
		void Set(std::string_view a_path, const Json& a_value);  // null removes it
		void Edit(const Field& a_field, std::string_view a_text);
		void SetJson(std::string_view a_path, std::string_view a_json);
		// A new entry of a_map named a_name: a_start, with a_choice as its chosenBy, and what its schema requires (02 §10).
		void Add(const Node& a_map, std::string_view a_name, std::string_view a_choice = {}, Json a_start = Json::object());
		void Import(std::string_view a_file, bool a_merge);
		void Export(std::string_view a_file);

		// The Debug page: runs a command of the console command with the values of its arguments, "" for one left out.
		void Run(const Command& a_command, std::vector<std::string> a_values);
		std::optional<CommandResult> LastRun() const;

	private:
		class Listener final : public CnP::API::IListener
		{
		public:
			explicit Listener(Menu& a_menu) :
				_menu(a_menu)
			{}
			void OnEvent(const CnP::API::Event& a_event) noexcept override;

		private:
			Menu& _menu;
		};

		struct Draft
		{
			Json value;
			std::string error;
		};

		void Change(std::string a_what, std::function<std::string(const Client&)> a_change);
		void Commit(std::string a_path, Json a_entry, std::string a_what);
		void Read();
		void Refused(std::string a_what, std::string a_error);

		Client _client;
		Post _post;
		Translate _translate;
		Forms _forms;
		Listener _listener{ *this };
		std::atomic<int> _pending = 0;
		std::atomic<bool> _readPosted = false;

		mutable std::mutex _lock;
		std::shared_ptr<const Snapshot> _snapshot = std::make_shared<Snapshot>();
		std::optional<Outcome> _outcome;
		std::optional<CommandResult> _run;
		std::map<std::string, Draft> _drafts;  // by path
	};
}
