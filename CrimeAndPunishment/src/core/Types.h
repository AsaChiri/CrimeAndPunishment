// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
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

	// IDs and names are case-insensitive for the letters A to Z (the classic locale); the core keeps them in lower case.
	using Id = std::string;

	std::string Lower(std::string_view a_text);
	bool IEquals(std::string_view a_left, std::string_view a_right);

	// Larger than any time the law can mean: days_since() of something that never happened.
	inline constexpr double kNever = 1.0e9;

	// Int, float, bool and form values are numbers.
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

	inline Value EmptyValue(ValueType a_type)
	{
		return a_type == ValueType::kString ? Value(std::string()) : Value(0.0);
	}

	// By lower-case name, in the order they were given.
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

	// A text the player reads: the $KEY of a text in CnP's translation files and the values of its {}, or text that is its own text, as the
	// schema validator's English is. What a library said where CnP has its own text is the detail, which only the log has.
	struct Message
	{
		std::string key;
		std::vector<std::string> args;
		std::string detail;

		bool Empty() const { return key.empty(); }
	};

	struct Problem
	{
		std::string where;
		Message what;
	};
	using Problems = std::vector<Problem>;

	// Problems as text, a line each, with where each is. a_text gives a message's text: in the game's language for the player, in English for
	// the log.
	using MessageText = std::function<std::string(const Message&)>;
	std::string Describe(const Problems& a_problems, const MessageText& a_text);
}
