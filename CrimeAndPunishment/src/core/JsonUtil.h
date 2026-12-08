// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

namespace cnp::json
{
	// JSON with comments. Throws nothing: nullopt and a_error if it doesn't parse.
	std::optional<Json> Parse(std::string_view a_text, std::string& a_error);

	// A JSON Pointer (RFC 6901), unescaped. nullopt if it is malformed.
	std::optional<std::vector<std::string>> SplitPointer(std::string_view a_pointer);
	std::string JoinPointer(const std::vector<std::string>& a_tokens);

	// Object keys are matched without regard to case, an exact match first.
	Json* FindKey(Json& a_object, std::string_view a_key);
	const Json* FindKey(const Json& a_object, std::string_view a_key);

	// The value at a pointer: an object's key as FindKey matches it, an array's element by its index. nullptr if there is none.
	const Json* Get(const Json& a_root, std::string_view a_pointer);

	// Null removes the value. Missing objects on the way are created; false and a_error if the way passes through something else.
	bool Set(Json& a_root, std::string_view a_pointer, const Json& a_value, std::string& a_error);

	// JSON Merge Patch (RFC 7396) into the value at a pointer, matching keys without regard to case.
	bool Patch(Json& a_root, std::string_view a_pointer, const Json& a_patch, std::string& a_error);
	void MergePatch(Json& a_target, const Json& a_patch);

	// Objects that hold the same key twice, differing only in case.
	void FindDuplicateKeys(const Json& a_value, const std::string& a_path, Problems& a_problems);
}
