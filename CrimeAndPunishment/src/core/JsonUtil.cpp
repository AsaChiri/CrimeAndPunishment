// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/JsonUtil.h"

#include <charconv>

namespace cnp::json
{
	std::optional<Json> Parse(std::string_view a_text, Message& a_error)
	{
		try {
			return Json::parse(a_text.begin(), a_text.end(), nullptr, true, true);
		} catch (const Json::parse_error& e) {
			// The line and column of the byte where it stops, as the player counts them.
			const auto before = a_text.substr(0, std::min<std::size_t>(e.byte > 0 ? e.byte - 1 : 0, a_text.size()));
			const auto line = std::ranges::count(before, '\n') + 1;
			const auto lineStart = before.rfind('\n');
			const auto column = before.size() - (lineStart == std::string_view::npos ? 0 : lineStart + 1) + 1;
			a_error = { "$CnP_Error_NotJson", { std::to_string(line), std::to_string(column) }, e.what() };
			return std::nullopt;
		} catch (const Json::exception& e) {
			a_error = { "$CnP_Error_NotJson", { "1", "1" }, e.what() };
			return std::nullopt;
		}
	}

	std::optional<std::vector<std::string>> SplitPointer(std::string_view a_pointer)
	{
		try {
			Json::json_pointer pointer{ std::string(a_pointer) };
			std::vector<std::string> tokens;
			for (; !pointer.empty(); pointer.pop_back()) {
				tokens.insert(tokens.begin(), pointer.back());
			}
			return tokens;
		} catch (const Json::exception&) {
			return std::nullopt;
		}
	}

	std::string JoinPointer(const std::vector<std::string>& a_tokens)
	{
		Json::json_pointer pointer;
		for (const auto& token : a_tokens) {
			pointer /= token;
		}
		return pointer.to_string();
	}

	Json* FindKey(Json& a_object, std::string_view a_key)
	{
		if (!a_object.is_object()) {
			return nullptr;
		}
		if (const auto it = a_object.find(std::string(a_key)); it != a_object.end()) {
			return &*it;
		}
		for (const auto& [key, value] : a_object.items()) {
			if (IEquals(key, a_key)) {
				return &value;
			}
		}
		return nullptr;
	}

	const Json* FindKey(const Json& a_object, std::string_view a_key)
	{
		return FindKey(const_cast<Json&>(a_object), a_key);
	}

	namespace
	{
		std::string StoredKey(const Json& a_object, const std::string& a_key)
		{
			if (a_object.is_object()) {
				if (a_object.contains(a_key)) {
					return a_key;
				}
				for (const auto& [key, value] : a_object.items()) {
					if (IEquals(key, a_key)) {
						return key;
					}
				}
			}
			return a_key;
		}
	}

	const Json* Get(const Json& a_root, std::string_view a_pointer)
	{
		const auto tokens = SplitPointer(a_pointer);
		if (!tokens) {
			return nullptr;
		}
		const Json* current = &a_root;
		for (const auto& token : *tokens) {
			if (current->is_array()) {
				std::size_t index = 0;
				const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), index);
				if (error != std::errc() || end != token.data() + token.size() || index >= current->size()) {
					return nullptr;
				}
				current = &(*current)[index];
			} else {
				current = FindKey(*current, token);
			}
			if (!current) {
				return nullptr;
			}
		}
		return current;
	}

	namespace
	{
		Json* Parent(Json& a_root, const std::vector<std::string>& a_tokens, bool a_create, Message& a_error)
		{
			Json* current = &a_root;
			for (std::size_t i = 0; i + 1 < a_tokens.size(); ++i) {
				if (current->is_null() && a_create) {
					*current = Json::object();
				}
				if (!current->is_object()) {
					a_error = { "$CnP_Error_NotAnObject", { JoinPointer({ a_tokens.begin(), a_tokens.begin() + static_cast<std::ptrdiff_t>(i) }) } };
					return nullptr;
				}
				Json* next = FindKey(*current, a_tokens[i]);
				if (!next) {
					if (!a_create) {
						return nullptr;
					}
					next = &(*current)[a_tokens[i]];
					*next = Json::object();
				}
				current = next;
			}
			if (current->is_null() && a_create) {
				*current = Json::object();
			}
			if (!current->is_object()) {
				a_error = { "$CnP_Error_ParentNotAnObject", { JoinPointer(a_tokens) } };
				return nullptr;
			}
			return current;
		}
	}

	bool Set(Json& a_root, std::string_view a_pointer, const Json& a_value, Message& a_error)
	{
		const auto tokens = SplitPointer(a_pointer);
		if (!tokens) {
			a_error = { "$CnP_Error_NotAPointer", { std::string(a_pointer) } };
			return false;
		}
		if (tokens->empty()) {
			a_root = a_value.is_null() ? Json::object() : a_value;
			return true;
		}
		if (a_value.is_null()) {
			Message error;
			Json* parent = Parent(a_root, *tokens, false, error);
			if (parent) {
				parent->erase(StoredKey(*parent, tokens->back()));
			}
			return true;
		}
		Json* parent = Parent(a_root, *tokens, true, a_error);
		if (!parent) {
			return false;
		}
		(*parent)[StoredKey(*parent, tokens->back())] = a_value;
		return true;
	}

	void MergePatch(Json& a_target, const Json& a_patch)
	{
		if (!a_patch.is_object()) {
			a_target = a_patch;
			return;
		}
		if (!a_target.is_object()) {
			a_target = Json::object();
		}
		for (const auto& [key, value] : a_patch.items()) {
			const auto stored = StoredKey(a_target, key);
			if (value.is_null()) {
				a_target.erase(stored);
			} else {
				MergePatch(a_target[stored], value);
			}
		}
	}

	bool Patch(Json& a_root, std::string_view a_pointer, const Json& a_patch, Message& a_error)
	{
		const auto tokens = SplitPointer(a_pointer);
		if (!tokens) {
			a_error = { "$CnP_Error_NotAPointer", { std::string(a_pointer) } };
			return false;
		}
		if (tokens->empty()) {
			MergePatch(a_root, a_patch);
			if (!a_root.is_object()) {
				a_root = Json::object();
			}
			return true;
		}
		Json* parent = Parent(a_root, *tokens, true, a_error);
		if (!parent) {
			return false;
		}
		const auto stored = StoredKey(*parent, tokens->back());
		if (a_patch.is_null()) {
			parent->erase(stored);
			return true;
		}
		MergePatch((*parent)[stored], a_patch);
		return true;
	}

	void FindDuplicateKeys(const Json& a_value, const std::string& a_path, Problems& a_problems)
	{
		if (a_value.is_object()) {
			std::set<std::string> seen;
			for (const auto& [key, value] : a_value.items()) {
				if (!seen.insert(Lower(key)).second) {
					a_problems.push_back({ a_path, { "$CnP_Error_KeyTwice", { key } } });
				}
				FindDuplicateKeys(value, a_path + "/" + key, a_problems);
			}
		} else if (a_value.is_array()) {
			for (std::size_t i = 0; i < a_value.size(); ++i) {
				FindDuplicateKeys(a_value[i], a_path + "/" + std::to_string(i), a_problems);
			}
		}
	}
}
