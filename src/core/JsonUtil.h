// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

namespace cnp::json
{
	// JSON with comments. Throws nothing: returns nullopt and an error.
	std::optional<Json> Parse(std::string_view a_text, std::string& a_error);

	// A JSON Pointer (RFC 6901), split into its unescaped tokens. nullopt if it is malformed.
	std::optional<std::vector<std::string>> SplitPointer(std::string_view a_pointer);
	std::string JoinPointer(const std::vector<std::string>& a_tokens);

	// Object keys are matched without regard to case, an exact match first.
	Json* FindKey(Json& a_object, std::string_view a_key);
	const Json* FindKey(const Json& a_object, std::string_view a_key);

	// The value at a pointer, or nullptr.
	const Json* Get(const Json& a_root, std::string_view a_pointer);

	// Replaces the value at a pointer; null removes it. Missing objects on the way are created.
	// False and an error if the way passes through something that isn't an object.
	bool Set(Json& a_root, std::string_view a_pointer, const Json& a_value, std::string& a_error);

	// JSON Merge Patch (RFC 7396) into the value at a pointer, matching keys without regard to case.
	bool Patch(Json& a_root, std::string_view a_pointer, const Json& a_patch, std::string& a_error);
	void MergePatch(Json& a_target, const Json& a_patch);

	// Objects that hold the same key twice, differing only in case.
	void FindDuplicateKeys(const Json& a_value, const std::string& a_path, Problems& a_problems);
}
