// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/JsonUtil.h"

namespace cnp::json
{
	std::optional<Json> Parse(std::string_view a_text, std::string& a_error)
	{
		try {
			return Json::parse(a_text.begin(), a_text.end(), nullptr, true, true);
		} catch (const Json::exception& e) {
			a_error = e.what();
			return std::nullopt;
		}
	}

	std::optional<std::vector<std::string>> SplitPointer(std::string_view a_pointer)
	{
		std::vector<std::string> tokens;
		if (a_pointer.empty()) {
			return tokens;
		}
		if (a_pointer.front() != '/') {
			return std::nullopt;
		}
		std::string token;
		for (std::size_t i = 1; i <= a_pointer.size(); ++i) {
			if (i == a_pointer.size() || a_pointer[i] == '/') {
				tokens.push_back(std::move(token));
				token.clear();
				continue;
			}
			if (a_pointer[i] == '~') {
				if (i + 1 >= a_pointer.size()) {
					return std::nullopt;
				}
				const char next = a_pointer[++i];
				if (next == '0') {
					token += '~';
				} else if (next == '1') {
					token += '/';
				} else {
					return std::nullopt;
				}
				continue;
			}
			token += a_pointer[i];
		}
		return tokens;
	}

	std::string JoinPointer(const std::vector<std::string>& a_tokens)
	{
		std::string result;
		for (const auto& token : a_tokens) {
			result += '/';
			for (const char c : token) {
				if (c == '~') {
					result += "~0";
				} else if (c == '/') {
					result += "~1";
				} else {
					result += c;
				}
			}
		}
		return result;
	}

	Json* FindKey(Json& a_object, std::string_view a_key)
	{
		if (!a_object.is_object()) {
			return nullptr;
		}
		if (const auto it = a_object.find(std::string(a_key)); it != a_object.end()) {
			return &*it;
		}
		for (auto& [key, value] : a_object.items()) {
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
		// The key as stored in the object, or the given one if there is none.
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
			current = FindKey(*current, token);
			if (!current) {
				return nullptr;
			}
		}
		return current;
	}

	namespace
	{
		// The object the last token lives in, created on the way.
		Json* Parent(Json& a_root, const std::vector<std::string>& a_tokens, bool a_create, std::string& a_error)
		{
			Json* current = &a_root;
			for (std::size_t i = 0; i + 1 < a_tokens.size(); ++i) {
				if (current->is_null() && a_create) {
					*current = Json::object();
				}
				if (!current->is_object()) {
					a_error = "'" + JoinPointer({ a_tokens.begin(), a_tokens.begin() + static_cast<std::ptrdiff_t>(i) }) + "' is not an object";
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
				a_error = "the parent of '" + JoinPointer(a_tokens) + "' is not an object";
				return nullptr;
			}
			return current;
		}
	}

	bool Set(Json& a_root, std::string_view a_pointer, const Json& a_value, std::string& a_error)
	{
		const auto tokens = SplitPointer(a_pointer);
		if (!tokens) {
			a_error = "'" + std::string(a_pointer) + "' is not a JSON Pointer";
			return false;
		}
		if (tokens->empty()) {
			a_root = a_value.is_null() ? Json::object() : a_value;
			return true;
		}
		if (a_value.is_null()) {
			std::string error;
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

	bool Patch(Json& a_root, std::string_view a_pointer, const Json& a_patch, std::string& a_error)
	{
		const auto tokens = SplitPointer(a_pointer);
		if (!tokens) {
			a_error = "'" + std::string(a_pointer) + "' is not a JSON Pointer";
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
					a_problems.push_back({ a_path, "'" + key + "' is given twice, in different case" });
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
