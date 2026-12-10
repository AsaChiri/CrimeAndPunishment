// SPDX-License-Identifier: GPL-3.0-or-later
#include "pages/Pages.h"

#include "pages/Framework.h"
#include "ui/Menu.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

// The ImGui IDs follow the law: an entry's tree node has its key as ID, and a part's widgets are under its key, so that the menu
// tests name an item by its path, such as **/vanilla:theft/punishments/fine/punishment/##value.
namespace cnp::pages
{
	namespace
	{
		namespace ImGui = ImGuiMCP;
		using ui::Kind;

		constexpr ImGui::ImVec4 kRed{ 1.0f, 0.45f, 0.4f, 1.0f };
		constexpr ImGui::ImVec4 kGreen{ 0.5f, 0.85f, 0.5f, 1.0f };
		constexpr ImGui::ImVec4 kGrey{ 0.65f, 0.65f, 0.65f, 1.0f };
		constexpr float kLabelWidth = 170.0f;

		// The pages' text is by its key in CnP's translation files.
		struct InstalledTab
		{
			std::string_view title;
			std::string_view params;  // what a definition's params are
			std::string_view usedBy;  // what the entries of the law that name it do
		};

		constexpr std::array<InstalledTab, ui::kInstalled.size()> kInstalledTabs{
			InstalledTab{ "$CnP_Crimes", "$CnP_CrimeParams", "$CnP_ChargedBy" },
			InstalledTab{ "$CnP_Encounters", "$CnP_EncounterParams", "$CnP_StartedByRulesOf" },
			InstalledTab{ "$CnP_Presenters", "$CnP_PresenterParams", "$CnP_UsedBy" },
			InstalledTab{ "$CnP_Punishments", "$CnP_Params", "$CnP_GivenBy" },
		};

		struct Tab
		{
			std::string_view title;
			std::string_view create;  // the button that creates a new one; none for a part whose entries are installed definitions
		};

		constexpr std::array<Tab, ui::kLaw.size()> kLawTabs{
			Tab{ "$CnP_Jurisdictions", "$CnP_NewJurisdiction" },
			Tab{ "$CnP_Encounters", {} },
			Tab{ "$CnP_Modifiers", "$CnP_NewModifier" },
			Tab{ "$CnP_Punishments", {} },
		};

		// What each change of the menu is called.
		constexpr std::array kChanges{ std::pair{ ui::Change::kSet, "$CnP_ChangeSet" }, std::pair{ ui::Change::kRemove, "$CnP_ChangeRemove" },
			std::pair{ ui::Change::kRemoveDraft, "$CnP_ChangeRemoveDraft" }, std::pair{ ui::Change::kAdd, "$CnP_ChangeAdd" },
			std::pair{ ui::Change::kImport, "$CnP_ChangeImport" }, std::pair{ ui::Change::kMerge, "$CnP_ChangeMerge" },
			std::pair{ ui::Change::kExport, "$CnP_ChangeExport" } };

		// What the player is typing, by field; the render thread's only.
		struct Draft
		{
			std::string text;
			bool active = false;
		};

		// A new entry the player is naming in its popup: the map it goes in, what it starts from, and its name.
		struct Creating
		{
			std::string map;
			std::string title;
			ui::Json start;
			std::string choice;
			std::string name;
			bool open = false;  // opens the popup on the next frame
		};

		// An entry the player is removing, in its popup.
		struct Removing
		{
			std::string path;
			std::string title;
			bool open = false;
		};

		struct Pages
		{
			ui::Menu* menu = nullptr;
			std::map<std::string, Draft> drafts;
			std::set<std::string> adding;       // optional parts the player is adding, shown before they are set
			std::set<std::string> expressions;  // merges the player is writing an expression for
			std::string focus;                  // a field to type in
			Creating creating;
			Removing removing;
			std::string importFile;
			bool merge = false;
			std::string exportFile = "MyLaw";
			std::map<std::string, std::vector<std::string>> debugValues;  // by command: the values of its arguments
		};

		// For the session: never destroyed, as the framework may call it until the game exits.
		Pages& Get()
		{
			static auto* pages = new Pages;
			return *pages;
		}

		ui::Menu& TheMenu() { return *Get().menu; }

		std::string Tr(std::string_view a_key, const std::vector<std::string>& a_args = {}) { return TheMenu().Tr(a_key, a_args); }

		bool IEquals(std::string_view a_left, std::string_view a_right)
		{
			return std::ranges::equal(a_left, a_right, [](unsigned char a_l, unsigned char a_r) { return std::tolower(a_l) == std::tolower(a_r); });
		}

		void Tooltip(const std::string& a_text)
		{
			if (!a_text.empty()) {
				ImGui::SetItemTooltip("%s", a_text.c_str());
			}
		}

		void Note(std::string_view a_text)
		{
			ImGui::PushStyleColor(ImGui::ImGuiCol_Text, kGrey);
			ImGui::TextWrapped("%.*s", static_cast<int>(a_text.size()), a_text.data());
			ImGui::PopStyleColor();
		}

		std::string LabelOf(const std::string& a_label, const std::string& a_id)
		{
			return a_label.empty() || a_label == a_id ? a_id : a_label + "  (" + a_id + ")";
		}

		std::string LabelOf(const ui::Choice& a_choice) { return LabelOf(a_choice.label, a_choice.id); }

		// A selectable choice, whose ID is the choice's own.
		bool Choose(const ui::Choice& a_choice, bool a_selected = false)
		{
			const bool chosen = ImGui::Selectable((LabelOf(a_choice) + "###" + a_choice.id).c_str(), a_selected);
			Tooltip(a_choice.description);
			return chosen;
		}

		int Resize(ImGui::ImGuiInputTextCallbackData* a_data)
		{
			if (a_data->EventFlag == ImGui::ImGuiInputTextFlags_CallbackResize) {
				auto* text = static_cast<std::string*>(a_data->UserData);
				text->resize(static_cast<std::size_t>(a_data->BufTextLen));
				a_data->Buf = text->data();
			}
			return 0;
		}

		// A text box the player types in, a_width wide, showing a_hint while it is empty.
		bool TextBox(const char* a_id, std::string& a_text, float a_width = -1.0f, const std::string& a_hint = {})
		{
			ImGui::SetNextItemWidth(a_width);
			return ImGui::InputTextWithHint(a_id, a_hint.c_str(), a_text.data(), a_text.capacity() + 1, ImGui::ImGuiInputTextFlags_CallbackResize, Resize, &a_text);
		}

		// A text input showing a_current, under a_key; true when the player finished an edit, which is then in a_edited. A multiline
		// one is as tall as its text.
		bool Input(const std::string& a_key, const std::string& a_current, bool a_multiline, float a_width, std::string& a_edited)
		{
			auto& pages = Get();
			auto& draft = pages.drafts[a_key];
			if (!draft.active) {
				draft.text = a_current;
			}
			if (pages.focus == a_key) {
				ImGui::SetKeyboardFocusHere();
				pages.focus.clear();
			}
			constexpr auto kFlags = ImGui::ImGuiInputTextFlags_CallbackResize;
			if (a_multiline) {
				const auto lines = static_cast<float>(std::ranges::count(draft.text, '\n') + 1);
				const float height = lines * ImGui::GetTextLineHeight() + ImGui::GetStyle()->FramePadding.y * 2.0f;
				ImGui::InputTextMultiline("##value", draft.text.data(), draft.text.capacity() + 1, ImGui::ImVec2(a_width, height), kFlags, Resize, &draft.text);
			} else {
				ImGui::SetNextItemWidth(a_width);
				ImGui::InputText("##value", draft.text.data(), draft.text.capacity() + 1, kFlags, Resize, &draft.text);
			}
			draft.active = ImGui::IsItemActive();
			const bool edited = ImGui::IsItemDeactivatedAfterEdit();
			if (edited) {
				a_edited = draft.text;
				draft.active = false;
			}
			return edited;
		}

		// The outcome of the last change, and the errors when CnP stopped. False when the law can't be changed.
		bool DrawStatus()
		{
			auto& menu = TheMenu();
			if (!menu.CanChange()) {
				ImGui::TextColored(kRed, "%s", Tr("$CnP_StoppedAtLoad").c_str());
				for (const auto& error : menu.Current()->errors) {
					ImGui::BulletText("%s", error.c_str());
				}
				return false;
			}
			if (menu.Busy()) {
				ImGui::TextColored(kGrey, "%s", Tr("$CnP_Changing").c_str());
			} else if (const auto outcome = menu.LastOutcome()) {
				const auto change = Tr(std::ranges::find_if(kChanges, [&](const auto& a_named) { return a_named.first == outcome->change; })->second, { outcome->subject });
				if (outcome->error.empty()) {
					ImGui::TextColored(kGreen, "%s", Tr("$CnP_Done", { change }).c_str());
				} else {
					ImGui::TextColored(kRed, "%s", Tr("$CnP_Refused", { change }).c_str());
					ImGui::PushTextWrapPos(0.0f);
					ImGui::TextColored(kRed, "%s", outcome->error.c_str());
					ImGui::PopTextWrapPos();
				}
			}
			return true;
		}

		// ---- Parts of the law ----

		void DrawNode(const ui::LawView& a_view, const std::string& a_path);

		// The width a widget leaves for the button that removes its part.
		float WidthBeside(bool a_removable)
		{
			if (!a_removable) {
				return -1.0f;
			}
			const auto& style = *ImGui::GetStyle();
			return -(ImGui::CalcTextSize("x").x + style.FramePadding.x * 2.0f + style.ItemSpacing.x);
		}

		void Remove(const ui::Field& a_field)
		{
			Get().adding.erase(a_field.path);
			if (!a_field.value.is_null()) {
				TheMenu().Set(a_field.path, nullptr);
			}
		}

		// Asks before removing a part that holds others.
		void AskToRemove(const std::string& a_path, const std::string& a_title)
		{
			Get().removing = { .path = a_path, .title = a_title, .open = true };
		}

		void Create(std::string a_map, std::string a_title, ui::Json a_start = ui::Json::object())
		{
			Get().creating = { .map = std::move(a_map), .title = std::move(a_title), .start = std::move(a_start), .open = true };
		}

		// The IDs or names of a list: each with a button that takes it out, and a choice of the others to add.
		void DrawPicks(const ui::Field& a_field, float a_width)
		{
			std::vector<std::string> items;
			if (a_field.value.is_array()) {
				for (const auto& item : a_field.value) {
					items.push_back(item.is_string() ? item.get<std::string>() : item.dump());
				}
			}
			const auto send = [&](std::vector<std::string> a_items) {
				TheMenu().Set(a_field.path, a_items.empty() && !a_field.required ? ui::Json() : ui::Json(a_items));
			};
			ImGui::BeginGroup();
			for (const auto& item : items) {
				ImGui::PushID(item.c_str());
				const auto choice = std::ranges::find_if(a_field.choices, [&](const auto& a_choice) { return IEquals(a_choice.id, item); });
				ImGui::AlignTextToFramePadding();
				if (choice != a_field.choices.end()) {
					ImGui::TextUnformatted(LabelOf(*choice).c_str());
					Tooltip(choice->description);
				} else {
					ImGui::TextColored(kRed, "%s", Tr("$CnP_NotInstalled", { item }).c_str());
				}
				ImGui::SameLine();
				if (ImGui::SmallButton("x")) {
					auto rest = items;
					std::erase_if(rest, [&](const auto& a_item) { return IEquals(a_item, item); });
					send(std::move(rest));
				}
				ImGui::PopID();
			}
			std::vector<ui::Choice> others;
			std::ranges::copy_if(a_field.choices, std::back_inserter(others),
				[&](const auto& a_choice) { return std::ranges::none_of(items, [&](const auto& a_item) { return IEquals(a_item, a_choice.id); }); });
			if (!others.empty()) {
				ImGui::SetNextItemWidth(a_width);
				if (ImGui::BeginCombo("##add", Tr(items.empty() ? "$CnP_Choose" : "$CnP_Add").c_str(), ImGui::ImGuiComboFlags_HeightLarge)) {
					for (const auto& choice : others) {
						if (Choose(choice)) {
							auto more = items;
							more.push_back(choice.id);
							send(std::move(more));
						}
					}
					ImGui::EndCombo();
				}
			}
			ImGui::EndGroup();
		}

		// One of the choices.
		void DrawCombo(const ui::Field& a_field, float a_width)
		{
			const auto current = ui::TextOf(a_field);
			const auto chosen = std::ranges::find_if(a_field.choices, [&](const auto& a_choice) { return IEquals(a_choice.id, current); });
			const auto preview = current.empty()                   ? Tr("$CnP_Choose")
								 : chosen == a_field.choices.end() ? Tr("$CnP_NotInstalled", { current })
																   : LabelOf(*chosen);
			ImGui::SetNextItemWidth(a_width);
			if (ImGui::BeginCombo("##value", preview.c_str(), ImGui::ImGuiComboFlags_HeightLarge)) {
				for (const auto& choice : a_field.choices) {
					if (Choose(choice, IEquals(choice.id, current))) {
						TheMenu().Set(a_field.path, choice.id);
					}
				}
				ImGui::EndCombo();
			}
		}

		// sum, max, or an expression.
		void DrawMerge(const ui::Field& a_field, float a_width)
		{
			auto& expressions = Get().expressions;
			const auto current = ui::TextOf(a_field);
			const bool expression = current.starts_with('=') || expressions.contains(a_field.path);
			const auto anExpression = Tr("$CnP_AnExpression");
			ImGui::SetNextItemWidth(a_width);
			if (ImGui::BeginCombo("##merge", expression ? anExpression.c_str() : current.c_str())) {
				for (const auto* option : { "sum", "max" }) {
					if (ImGui::Selectable(option, current == option)) {
						expressions.erase(a_field.path);
						TheMenu().Set(a_field.path, option);
					}
				}
				if (ImGui::Selectable(anExpression.c_str(), expression)) {
					expressions.insert(a_field.path);
					Get().focus = a_field.path;
				}
				ImGui::EndCombo();
			}
			std::string text;
			if (expression && Input(a_field.path, current.starts_with('=') ? current : "=", false, a_width, text)) {
				TheMenu().Edit(a_field, text);
			}
		}

		void DrawValue(const ui::Field& a_field, float a_width)
		{
			std::string text;
			switch (a_field.kind) {
			case Kind::kJson:
				if (Input(a_field.path, a_field.value.is_null() ? std::string() : a_field.value.dump(2), true, a_width, text)) {
					TheMenu().Edit(a_field, text);
				}
				return;
			case Kind::kIds:
			case Kind::kNames:
				if (!a_field.choices.empty()) {
					DrawPicks(a_field, a_width);
					return;
				}
				[[fallthrough]];
			case Kind::kForms:
			case Kind::kConditions:
				// One a line.
				if (Input(a_field.path, ui::TextOf(a_field), true, a_width, text)) {
					TheMenu().Edit(a_field, text);
				}
				return;
			case Kind::kId:
			case Kind::kName:
				if (!a_field.choices.empty()) {
					DrawCombo(a_field, a_width);
					return;
				}
				break;
			case Kind::kMerge:
				DrawMerge(a_field, a_width);
				return;
			default:
				break;
			}
			if (Input(a_field.path, ui::TextOf(a_field), false, a_width, text)) {
				TheMenu().Edit(a_field, text);
			}
		}

		// A tree node named by its key, with its title beside it.
		bool TreeNode(const std::string& a_key, const std::string& a_title, int a_flags = 0)
		{
			const bool open = ImGui::TreeNodeEx(a_key.c_str(), a_flags);
			if (!a_title.empty() && a_title != a_key) {
				ImGui::SameLine();
				ImGui::TextColored(kGrey, "%s", a_title.c_str());
			}
			return open;
		}

		// The tree node of an entry, or of a part that holds others, with its title and description, and at the end of its line,
		// when it can be removed, the button that asks to; a draft is open, and says why the law refused it.
		bool OpenEntry(const std::string& a_key, const std::string& a_title, const std::string& a_description, const std::string& a_draft,
			const std::string& a_removes)
		{
			const bool open = TreeNode(a_key, a_title, a_draft.empty() ? 0 : ImGui::ImGuiTreeNodeFlags_DefaultOpen);
			if (!a_description.empty()) {
				ImGui::SameLine();
				ImGui::TextDisabled("(?)");
				Tooltip(a_description);
			}
			if (!a_draft.empty()) {
				ImGui::SameLine();
				ImGui::TextColored(kRed, "%s", Tr("$CnP_Draft").c_str());
			}
			if (!a_removes.empty()) {
				// Under the entry's own ID, as what is in it: an open tree node has pushed it.
				ImGui::SameLine(ImGui::GetWindowContentRegionMax().x + WidthBeside(true) + ImGui::GetStyle()->ItemSpacing.x);
				if (!open) {
					ImGui::PushID(a_key.c_str());
				}
				if (ImGui::SmallButton("x")) {
					AskToRemove(a_removes, a_key);
				}
				Tooltip(Tr("$CnP_RemoveIt"));
				if (!open) {
					ImGui::PopID();
				}
			}
			if (open && !a_draft.empty()) {
				ImGui::PushTextWrapPos(0.0f);
				ImGui::TextColored(kRed, "%s", a_draft.c_str());
				ImGui::PopTextWrapPos();
			}
			return open;
		}

		// A part that holds others: a tree node.
		void DrawBranch(const ui::LawView& a_view, const ui::Field& a_field)
		{
			if (OpenEntry(a_field.key, a_field.label, a_field.description, a_field.draft, a_field.required ? std::string() : a_field.path)) {
				DrawNode(a_view, a_field.path);
				ImGui::TreePop();
			}
		}

		// A part with a value: its name, and what it holds beside it.
		void DrawLeaf(const ui::Field& a_field)
		{
			ImGui::PushID(a_field.key.c_str());
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(LabelOf(a_field.label, a_field.key).c_str());
			Tooltip(a_field.description);
			ImGui::SameLine(kLabelWidth);
			DrawValue(a_field, WidthBeside(!a_field.required));
			if (!a_field.required) {
				ImGui::SameLine();
				if (ImGui::SmallButton("x")) {
					Remove(a_field);
				}
				Tooltip(Tr("$CnP_TakeItOut"));
			}
			ImGui::PopID();
		}

		void DrawField(const ui::LawView& a_view, const ui::Field& a_field)
		{
			if (a_field.kind == Kind::kObject || a_field.kind == Kind::kMap) {
				DrawBranch(a_view, a_field);
			} else {
				DrawLeaf(a_field);
			}
		}

		// The parts of an object that are set, and a list to add any other.
		void DrawObject(const ui::LawView& a_view, const ui::Node& a_node)
		{
			auto& adding = Get().adding;
			std::vector<const ui::Field*> unset;
			for (const auto& field : a_node.fields) {
				if (!field.value.is_null()) {
					adding.erase(field.path);
				} else if (!field.required && !adding.contains(field.path)) {
					unset.push_back(&field);
					continue;
				}
				DrawField(a_view, field);
			}
			if (unset.empty()) {
				return;
			}
			if (ImGui::SmallButton(Tr("$CnP_Add").c_str())) {
				ImGui::OpenPopup("parts");
			}
			if (ImGui::BeginPopup("parts")) {
				for (const auto* field : unset) {
					if (ImGui::Selectable(field->key.c_str())) {
						if (field->kind == Kind::kObject || field->kind == Kind::kMap || field->kind == Kind::kJson) {
							TheMenu().Set(field->path, a_view.Template(field->path));
						} else {
							// Shown to be typed or chosen; sent once it is.
							adding.insert(field->path);
							Get().focus = field->path;
						}
					}
					Tooltip(field->description);
				}
				ImGui::EndPopup();
			}
		}

		// A map's entries, and how to add one: choosing its name, or naming it in a popup, starting from a choice when it names one.
		// a_create is the key of the button that creates a new entry of a part of the law.
		void DrawMap(const ui::LawView& a_view, const ui::Node& a_node, std::string_view a_create = {})
		{
			for (const auto& field : a_node.fields) {
				DrawField(a_view, field);
			}
			if (!a_node.addable.empty()) {
				ImGui::SetNextItemWidth(-1.0f);
				if (ImGui::BeginCombo("##add", Tr("$CnP_Add").c_str(), ImGui::ImGuiComboFlags_HeightLarge)) {
					for (const auto& name : a_node.addable) {
						if (Choose(name)) {
							const auto path = ui::Append(a_node.path, name.id);
							TheMenu().Set(path, a_view.Template(path));
						}
					}
					ImGui::EndCombo();
				}
			} else if (a_node.closed) {
				return;
			} else if (!a_create.empty()) {
				const auto title = Tr(a_create);
				if (ImGui::Button(title.c_str())) {
					Create(a_node.path, title);
				}
			} else if (ImGui::SmallButton(Tr("$CnP_New").c_str())) {
				Create(a_node.path, Tr("$CnP_AddTo", { ui::SplitPath(a_node.path).back() }));
			}
		}

		void DrawNode(const ui::LawView& a_view, const std::string& a_path)
		{
			const auto node = a_view.Describe(a_path);
			// An object whose one part holds entries, such as an encounter's responses, shows them in its place.
			if (node.kind == Kind::kObject && node.fields.size() == 1 && node.fields.front().kind == Kind::kMap) {
				DrawNode(a_view, node.fields.front().path);
			} else if (node.kind == Kind::kObject) {
				DrawObject(a_view, node);
			} else if (node.kind == Kind::kMap) {
				DrawMap(a_view, node);
			}
		}

		// ---- Popups ----

		// They open at the page's level, where their IDs are the same whichever part opened them.
		void DrawPopups(const ui::LawView& a_view)
		{
			auto& pages = Get();
			auto& creating = pages.creating;
			if (creating.open) {
				ImGui::OpenPopup("###new");
				creating.open = false;
			}
			if (ImGui::BeginPopupModal((creating.title + "###new").c_str(), nullptr, ImGui::ImGuiWindowFlags_AlwaysAutoResize)) {
				const auto map = a_view.Describe(creating.map);
				if (map.chosenBy) {
					ImGui::TextUnformatted(map.chosenBy->key.c_str());
					const auto chosen = std::ranges::find(map.chosenBy->choices, creating.choice, &ui::Choice::id);
					ImGui::SetNextItemWidth(420.0f);
					if (ImGui::BeginCombo("##choice", (chosen == map.chosenBy->choices.end() ? Tr("$CnP_Choose") : LabelOf(*chosen)).c_str(), ImGui::ImGuiComboFlags_HeightLarge)) {
						for (const auto& choice : map.chosenBy->choices) {
							if (Choose(choice, choice.id == creating.choice)) {
								creating.choice = choice.id;
								creating.name = ui::NameFor(map, choice.id);
							}
						}
						ImGui::EndCombo();
					}
				}
				ImGui::TextUnformatted(Tr(map.names == Kind::kId ? "$CnP_NameId" : "$CnP_Name").c_str());
				if (ImGui::IsWindowAppearing() && !map.chosenBy) {
					ImGui::SetKeyboardFocusHere();
				}
				TextBox("##name", creating.name, 420.0f);
				const auto error = creating.name.empty() ? std::string() : TheMenu().Tr(ui::NameError(map, creating.name));
				if (!error.empty()) {
					ImGui::TextColored(kRed, "%s", error.c_str());
				}
				const bool ready = !creating.name.empty() && error.empty() && (!map.chosenBy || !creating.choice.empty());
				ImGui::BeginDisabled(!ready);
				if (ImGui::Button(Tr("$CnP_Create").c_str())) {
					TheMenu().Add(map, creating.name, creating.choice, creating.start);
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndDisabled();
				ImGui::SameLine();
				if (ImGui::Button(Tr("$CnP_Cancel").c_str())) {
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}

			auto& removing = pages.removing;
			if (removing.open) {
				ImGui::OpenPopup("###remove");
				removing.open = false;
			}
			if (ImGui::BeginPopupModal((Tr("$CnP_RemoveQuestion", { removing.title }) + "###remove").c_str(), nullptr, ImGui::ImGuiWindowFlags_AlwaysAutoResize)) {
				ImGui::TextUnformatted(Tr("$CnP_RemoveNote").c_str());
				if (ImGui::Button(Tr("$CnP_Remove").c_str())) {
					TheMenu().Set(removing.path, nullptr);
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
				if (ImGui::Button(Tr("$CnP_Cancel").c_str())) {
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}
		}

		// ---- Installed ----

		// a_count things, by the key of one and the key of many, whose {} is the count.
		std::string Count(std::size_t a_count, std::string_view a_one, std::string_view a_many)
		{
			return a_count == 1 ? Tr(a_one) : Tr(a_many, { std::to_string(a_count) });
		}

		// How much of the law names a definition, beside its title.
		std::string Summary(std::string_view a_kind, const std::vector<ui::Choice>& a_usedBy)
		{
			const auto count = a_usedBy.size();
			if (a_kind == "crimes") {
				return count == 0 ? Tr("$CnP_ChargedByNone") : Tr("$CnP_ChargedByCount", { Count(count, "$CnP_OneJurisdiction", "$CnP_ManyJurisdictions") });
			}
			if (a_kind == "encounters") {
				return count == 0 ? Tr("$CnP_StartedByNone") : Tr("$CnP_StartedByCount", { Count(count, "$CnP_OneJurisdiction", "$CnP_ManyJurisdictions") });
			}
			if (a_kind == "presenters") {
				return count == 0 ? Tr("$CnP_UsedByNone") : Tr("$CnP_UsedByCount", { Count(count, "$CnP_OneJurisdiction", "$CnP_ManyJurisdictions") });
			}
			if (count == 0) {
				return Tr("$CnP_GivenByNone");
			}
			// A punishment: by the statutes, conversions and modifiers that give it.
			using Named = std::tuple<std::string_view, std::string_view, std::string_view>;
			std::string given;
			for (const auto& [section, one, many] : { Named{ "/jurisdictions/", "$CnP_OneJurisdiction", "$CnP_ManyJurisdictions" },
					 Named{ "/punishments/", "$CnP_OneConversion", "$CnP_ManyConversions" }, Named{ "/modifiers/", "$CnP_OneModifier", "$CnP_ManyModifiers" } }) {
				if (const auto n = std::ranges::count_if(a_usedBy, [&](const auto& a_user) { return a_user.id.starts_with(section); }); n > 0) {
					const auto counted = Count(static_cast<std::size_t>(n), one, many);
					given = given.empty() ? counted : Tr("$CnP_And", { given, counted });
				}
			}
			return Tr("$CnP_GivenByCount", { given });
		}

		void DrawParams(const std::string& a_title, const std::vector<ui::Choice>& a_params)
		{
			if (a_params.empty()) {
				return;
			}
			std::string text;
			for (const auto& param : a_params) {
				text += (text.empty() ? "" : ", ") + param.id + " (" + param.description + ")";
			}
			ImGui::TextWrapped("%s", Tr("$CnP_Labeled", { a_title, text }).c_str());
		}

		// A switch's checkbox, labeled a_label.
		void DrawSwitch(const std::string& a_label, const ui::Switch& a_switch, const std::string& a_tooltip)
		{
			bool on = a_switch.on;
			if (ImGui::Checkbox(a_label.c_str(), &on)) {
				TheMenu().Set(a_switch.path, on ? a_switch.turnOn : a_switch.turnOff);
			}
			Tooltip(a_tooltip);
		}

		void DrawResponse(const ui::Definition& a_response)
		{
			ImGui::PushID(a_response.id.c_str());
			DrawSwitch(LabelOf(a_response.label, a_response.id) + "###on", *a_response.on,
				a_response.description.empty() ? Tr("$CnP_Offered") : a_response.description);
			ImGui::Indent();
			DrawParams(Tr("$CnP_Params"), a_response.params);
			ImGui::Unindent();
			ImGui::PopID();
		}

		void DrawDefinition(std::size_t a_tab, const ui::Definition& a_definition)
		{
			const auto kind = ui::kInstalled[a_tab];
			const auto& tab = kInstalledTabs[a_tab];
			const bool off = a_definition.on && !a_definition.on->on;
			if (a_definition.on) {
				DrawSwitch("###" + a_definition.id, *a_definition.on, Tr("$CnP_Registered"));
				ImGui::SameLine();
			}
			if (off) {
				ImGui::PushStyleColor(ImGui::ImGuiCol_Text, kGrey);
			}
			const bool open = TreeNode(a_definition.id, a_definition.label);
			if (off) {
				ImGui::PopStyleColor();
			}
			ImGui::SameLine();
			ImGui::TextColored(kGrey, "%s", (off ? Tr("$CnP_Off") : Summary(kind, a_definition.usedBy)).c_str());
			if (!open) {
				return;
			}
			if (!a_definition.description.empty()) {
				ImGui::TextWrapped("%s", a_definition.description.c_str());
			}
			if (!a_definition.tags.empty()) {
				std::string tags;
				for (const auto& tag : a_definition.tags) {
					tags += (tags.empty() ? "" : ", ") + tag;
				}
				ImGui::TextWrapped("%s", Tr("$CnP_Labeled", { Tr("$CnP_Tags"), tags }).c_str());
			}
			DrawParams(Tr(tab.params), a_definition.params);
			if (!a_definition.usedBy.empty()) {
				ImGui::TextUnformatted(Tr("$CnP_Heading", { Tr(tab.usedBy) }).c_str());
				for (const auto& user : a_definition.usedBy) {
					ImGui::BulletText("%s", user.label.c_str());
				}
			}
			if (kind == "encounters") {
				ImGui::SeparatorText(Tr("$CnP_Responses").c_str());
				if (a_definition.responses.empty()) {
					Note(Tr("$CnP_NoResponses"));
				}
				for (const auto& response : a_definition.responses) {
					DrawResponse(response);
				}
			}
			ImGui::TreePop();
		}

		void __stdcall DrawInstalledPage()
		{
			if (!DrawStatus()) {
				return;
			}
			const auto view = TheMenu().View();
			if (ImGui::BeginTabBar("installed")) {
				for (std::size_t i = 0; i < ui::kInstalled.size(); ++i) {
					if (ImGui::BeginTabItem(Tr(kInstalledTabs[i].title).c_str())) {
						const auto definitions = view.Installed(ui::kInstalled[i]);
						if (definitions.empty()) {
							Note(Tr("$CnP_NoneInstalled"));
						}
						for (const auto& definition : definitions) {
							DrawDefinition(i, definition);
						}
						ImGui::EndTabItem();
					}
				}
				ImGui::EndTabBar();
			}
			DrawPopups(view);
		}

		// ---- The law ----

		void DrawFiles()
		{
			auto& pages = Get();
			const auto snapshot = TheMenu().Current();
			ImGui::SeparatorText(Tr("$CnP_Import").c_str());
			ImGui::SetNextItemWidth(-1.0f);
			if (ImGui::BeginCombo("##file", pages.importFile.empty() ? Tr("$CnP_ChooseLawFile").c_str() : pages.importFile.c_str())) {
				for (const auto& file : snapshot->files) {
					if (ImGui::Selectable(file.c_str(), file == pages.importFile)) {
						pages.importFile = file;
					}
				}
				ImGui::EndCombo();
			}
			ImGui::Checkbox(Tr("$CnP_MergeIntoLaw").c_str(), &pages.merge);
			ImGui::BeginDisabled(pages.importFile.empty());
			if (ImGui::Button(Tr("$CnP_Import").c_str())) {
				TheMenu().Import(pages.importFile, pages.merge);
			}
			ImGui::EndDisabled();
			ImGui::SeparatorText(Tr("$CnP_Export").c_str());
			TextBox("##export", pages.exportFile, 300.0f);
			ImGui::SameLine();
			ImGui::BeginDisabled(pages.exportFile.empty());
			if (ImGui::Button(Tr("$CnP_Export").c_str())) {
				// Writing over a law file asks first.
				if (std::ranges::any_of(snapshot->files, [&](const auto& a_file) { return IEquals(a_file, pages.exportFile); })) {
					ImGui::OpenPopup("###replace");
				} else {
					TheMenu().Export(pages.exportFile);
				}
			}
			ImGui::EndDisabled();
			if (ImGui::BeginPopupModal((Tr("$CnP_ReplaceQuestion", { pages.exportFile }) + "###replace").c_str(), nullptr, ImGui::ImGuiWindowFlags_AlwaysAutoResize)) {
				ImGui::TextUnformatted(Tr("$CnP_ReplaceNote").c_str());
				if (ImGui::Button(Tr("$CnP_Replace").c_str())) {
					TheMenu().Export(pages.exportFile);
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
				if (ImGui::Button(Tr("$CnP_Cancel").c_str())) {
					ImGui::CloseCurrentPopup();
				}
				ImGui::EndPopup();
			}
		}

		// The game's crime factions that no jurisdiction names, whose reports are dropped: each with a new jurisdiction for it.
		void DrawFactionsWithoutJurisdiction(const ui::LawView& a_view)
		{
			const auto factions = a_view.FactionsWithoutJurisdiction();
			if (factions.empty()) {
				return;
			}
			ImGui::SeparatorText(Tr("$CnP_FactionsWithoutJurisdiction").c_str());
			Note(Tr("$CnP_FactionsDropped"));
			for (const auto& faction : factions) {
				ImGui::PushID(faction.id.c_str());
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted(faction.label.empty() ? faction.id.c_str() : LabelOf(faction.label, faction.id).c_str());
				ImGui::SameLine();
				if (ImGui::SmallButton(Tr("$CnP_NewJurisdictionForIt").c_str())) {
					Create("/jurisdictions", Tr("$CnP_NewJurisdictionFor", { faction.label.empty() ? faction.id : faction.label }), ui::Json{ { "faction", faction.id } });
				}
				ImGui::PopID();
			}
		}

		void __stdcall DrawLawPage()
		{
			if (!DrawStatus()) {
				return;
			}
			if (TheMenu().Shown(ui::Page::kLaw) == ui::Page::kFiles) {
				ImGui::TextUnformatted(Tr("$CnP_LawEmpty").c_str());
				DrawFiles();
				return;
			}
			const auto view = TheMenu().View();
			if (ImGui::BeginTabBar("law")) {
				for (std::size_t i = 0; i < ui::kLaw.size(); ++i) {
					if (ImGui::BeginTabItem(Tr(kLawTabs[i].title).c_str())) {
						DrawMap(view, view.Describe(ui::Append("", ui::kLaw[i])), kLawTabs[i].create);
						if (ui::kLaw[i] == "jurisdictions") {
							DrawFactionsWithoutJurisdiction(view);
						}
						ImGui::EndTabItem();
					}
				}
				ImGui::EndTabBar();
			}
			DrawPopups(view);
		}

		void __stdcall DrawFilesPage()
		{
			if (DrawStatus()) {
				DrawFiles();
			}
		}

		// ---- Status ----

		// A crime or statute by its label, with its description as a tooltip.
		void DrawLabeled(const std::vector<ui::Choice>& a_choices, const std::string& a_id)
		{
			const auto choice = std::ranges::find_if(a_choices, [&](const auto& a_choice) { return IEquals(a_choice.id, a_id); });
			ImGui::TextUnformatted(choice == a_choices.end() ? a_id.c_str() : LabelOf(*choice).c_str());
			if (choice != a_choices.end()) {
				Tooltip(choice->description);
			}
		}

		// A row of what runs now: by its label, its jurisdiction and its enforcer; or none.
		void DrawRunning(const std::string& a_title, const std::vector<ui::Choice>& a_choices, const ui::Running& a_running)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(a_title.c_str());
			ImGui::TableNextColumn();
			if (a_running.id.empty()) {
				ImGui::TextColored(kGrey, "%s", Tr("$CnP_None").c_str());
				return;
			}
			DrawLabeled(a_choices, a_running.id);
			ImGui::TableNextColumn();
			const auto& [id, jurisdiction, name, enforcer] = a_running;
			ImGui::TextUnformatted((jurisdiction.empty() ? name : LabelOf(name, jurisdiction)).c_str());
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(enforcer.c_str());
		}

		void __stdcall DrawStatusPage()
		{
			if (!TheMenu().CanChange()) {
				DrawStatus();
				return;
			}
			const auto snapshot = TheMenu().Current();
			const auto& status = snapshot->status;
			const auto view = TheMenu().View();
			if (ImGui::BeginTable("running", 4, ImGui::ImGuiTableFlags_Borders | ImGui::ImGuiTableFlags_RowBg)) {
				ImGui::TableSetupColumn("", ImGui::ImGuiTableColumnFlags_WidthFixed);
				ImGui::TableSetupColumn(Tr("$CnP_Running").c_str());
				ImGui::TableSetupColumn(Tr("$CnP_Jurisdiction").c_str());
				ImGui::TableSetupColumn(Tr("$CnP_Enforcer").c_str());
				ImGui::TableHeadersRow();
				DrawRunning(Tr("$CnP_Encounter"), view.DefinitionChoices("/encounters"), status.encounter);
				DrawRunning(Tr("$CnP_Custody"), view.DefinitionChoices("/presenters"), status.custody);
				ImGui::EndTable();
			}
			ImGui::Spacing();
			if (status.jurisdictions.empty()) {
				Note(Tr("$CnP_NoIncidents"));
				return;
			}
			const auto crimes = view.DefinitionChoices("/crimes");
			const auto statutes = view.StatuteChoices();
			for (const auto& jurisdiction : status.jurisdictions) {
				const auto title = LabelOf(jurisdiction.name, jurisdiction.id) + "###" + jurisdiction.id;
				if (!ImGui::CollapsingHeader(title.c_str(), ImGui::ImGuiTreeNodeFlags_DefaultOpen)) {
					continue;
				}
				ImGui::PushID(jurisdiction.id.c_str());
				if (ImGui::BeginTable("incidents", 3, ImGui::ImGuiTableFlags_Borders | ImGui::ImGuiTableFlags_RowBg)) {
					ImGui::TableSetupColumn(Tr("$CnP_Incident").c_str(), ImGui::ImGuiTableColumnFlags_WidthFixed);
					ImGui::TableSetupColumn(Tr("$CnP_Crime").c_str());
					ImGui::TableSetupColumn(Tr("$CnP_ChargedBy").c_str());
					ImGui::TableHeadersRow();
					for (const auto& incident : jurisdiction.incidents) {
						ImGui::TableNextRow();
						ImGui::TableNextColumn();
						ImGui::Text("%u", incident.id);
						ImGui::TableNextColumn();
						DrawLabeled(crimes, incident.crime);
						ImGui::TableNextColumn();
						if (incident.statutes.empty()) {
							ImGui::TextColored(kGrey, "%s", Tr("$CnP_NotCharged").c_str());
						}
						for (const auto& statute : incident.statutes) {
							DrawLabeled(statutes, statute);
						}
					}
					ImGui::EndTable();
				}
				ImGui::PopID();
			}
		}

		// ---- Debug ----

		// The key of a command's help, or of its argument's, in CnP's translation files: the console command's file has them in English.
		std::string HelpKey(const ui::Command& a_command, const ui::Arg* a_arg = nullptr)
		{
			return "$CnP_Command_" + a_command.name + (a_arg ? "_" + a_arg->name : "");
		}

		// An argument of a command: chosen among its choices, or typed.
		void DrawArg(const ui::Command& a_command, const ui::Arg& a_arg, const std::vector<ui::Choice>& a_choices, const ui::Snapshot& a_snapshot,
			std::string& a_value)
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted((a_arg.name + (a_arg.required ? " *" : "")).c_str());
			if (!a_arg.help.empty()) {
				Tooltip(Tr(HelpKey(a_command, &a_arg)));
			}
			ImGui::SameLine(kLabelWidth);
			ImGui::SetNextItemWidth(-1.0f);
			const auto id = "##" + a_arg.name;
			if (!a_choices.empty()) {
				const auto chosen = std::ranges::find(a_choices, a_value, &ui::Choice::id);
				const auto preview = a_value.empty()             ? Tr(a_arg.required ? "$CnP_Choose" : "$CnP_None")
									 : chosen == a_choices.end() ? a_value
																 : LabelOf(*chosen);
				if (ImGui::BeginCombo(id.c_str(), preview.c_str(), ImGui::ImGuiComboFlags_HeightLarge)) {
					if (!a_arg.required && ImGui::Selectable((Tr("$CnP_None") + "###").c_str(), a_value.empty())) {
						a_value.clear();
					}
					for (const auto& choice : a_choices) {
						if (Choose(choice, choice.id == a_value)) {
							a_value = choice.id;
						}
					}
					ImGui::EndCombo();
				}
				return;
			}
			const bool selected = a_arg.kind == ui::ArgKind::kReference && a_arg.selected && !a_snapshot.selected.empty();
			TextBox(id.c_str(), a_value, -1.0f, selected ? Tr("$CnP_Selected", { a_snapshot.selected }) : a_arg.kind == ui::ArgKind::kReference ? "0x13BBF~Skyrim.esm"
																																				: "");
		}

		void __stdcall DrawDebugPage()
		{
			if (!TheMenu().CanChange()) {
				DrawStatus();
				return;
			}
			const auto snapshot = TheMenu().Current();
			const auto view = TheMenu().View();
			const auto run = TheMenu().LastRun();
			for (const auto& command : ui::ConsoleCommands()) {
				const bool open = ImGui::CollapsingHeader(command.name.c_str());
				Tooltip(Tr(HelpKey(command)));
				if (!open) {
					continue;
				}
				ImGui::PushID(command.name.c_str());
				auto& values = Get().debugValues[command.name];
				values.resize(command.args.size());
				for (std::size_t i = 0; i < command.args.size(); ++i) {
					DrawArg(command, command.args[i], ui::ChoicesFor(view, *snapshot, command.args[i]), *snapshot, values[i]);
				}
				ImGui::BeginDisabled(!ui::CanRun(command) || TheMenu().Busy());
				if (ImGui::Button(Tr("$CnP_Run").c_str())) {
					TheMenu().Run(command, values);
				}
				ImGui::EndDisabled();
				if (run && run->command == command.name) {
					ImGui::TextUnformatted(run->result.c_str());
				}
				ImGui::PopID();
			}
		}

		void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType a_event)
		{
			if (a_event == SKSEMenuFramework::Model::kOpenMenu) {
				TheMenu().Refresh();
			}
		}
	}

	bool Install(ui::Menu& a_menu)
	{
		if (!GetMenuFrameworkModule()) {
			return false;
		}
		Get() = Pages{ .menu = &a_menu };
		SKSEMenuFramework::SetSection(Tr("$CnP_Section"));
		SKSEMenuFramework::AddSectionItem(Tr("$CnP_InstalledPage"), DrawInstalledPage);
		SKSEMenuFramework::AddSectionItem(Tr("$CnP_LawPage"), DrawLawPage);
		SKSEMenuFramework::AddSectionItem(Tr("$CnP_FilesPage"), DrawFilesPage);
		SKSEMenuFramework::AddSectionItem(Tr("$CnP_StatusPage"), DrawStatusPage);
		SKSEMenuFramework::AddSectionItem(Tr("$CnP_DebugPage"), DrawDebugPage);
		SKSEMenuFramework::AddEvent(OnMenuEvent, 0.0f);
		return true;
	}
}
