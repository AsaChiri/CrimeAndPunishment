// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

namespace cnp
{
	using FormID = std::uint32_t;
	using Json = nlohmann::ordered_json;

	// IDs and names are case-insensitive; the core keeps them in lower case.
	using Id = std::string;

	std::string Lower(std::string_view a_text);
	bool IEquals(std::string_view a_left, std::string_view a_right);

	// Larger than any time the law can mean: days_since() of something that never happened.
	inline constexpr double kNever = 1.0e9;

	// A parameter or field value: a number (int, float, bool and form are numbers) or a string.
	using Value = std::variant<double, std::string>;

	inline double AsNumber(const Value& a_value)
	{
		const auto* number = std::get_if<double>(&a_value);
		return number ? *number : 0.0;
	}

	enum class ValueType
	{
		kInt,
		kFloat,
		kBool,
		kString,
		kForm
	};

	std::optional<ValueType> ParseValueType(std::string_view a_name);

	// What a parameter or field holds when nothing sets it: 0, false, "" or no form.
	inline Value EmptyValue(ValueType a_type)
	{
		return a_type == ValueType::kString ? Value(std::string()) : Value(0.0);
	}

	// Named values, by lower-case name, in the order they were given.
	class Params
	{
	public:
		const Value* Find(std::string_view a_name) const;
		double Number(std::string_view a_name) const;
		void Set(std::string_view a_name, Value a_value);
		bool Has(std::string_view a_name) const { return Find(a_name) != nullptr; }
		const std::vector<std::pair<std::string, Value>>& Entries() const { return _entries; }
		bool Empty() const { return _entries.empty(); }

		bool operator==(const Params&) const = default;

	private:
		std::vector<std::pair<std::string, Value>> _entries;
	};

	// Errors are collected as text, each with the place it concerns.
	struct Problem
	{
		std::string where;
		std::string what;
	};
	using Problems = std::vector<Problem>;

	std::string Describe(const Problems& a_problems);
}
