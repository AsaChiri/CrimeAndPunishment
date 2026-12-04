// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Types.h"

#include <cctype>

namespace cnp
{
	std::string Lower(std::string_view a_text)
	{
		std::string result(a_text);
		for (auto& c : result) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		return result;
	}

	bool IEquals(std::string_view a_left, std::string_view a_right)
	{
		return a_left.size() == a_right.size() &&
		       std::equal(a_left.begin(), a_left.end(), a_right.begin(), [](char a, char b) {
				   return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
			   });
	}

	std::optional<ValueType> ParseValueType(std::string_view a_name)
	{
		if (a_name == "int") {
			return ValueType::kInt;
		}
		if (a_name == "float") {
			return ValueType::kFloat;
		}
		if (a_name == "bool") {
			return ValueType::kBool;
		}
		if (a_name == "string") {
			return ValueType::kString;
		}
		if (a_name == "form") {
			return ValueType::kForm;
		}
		return std::nullopt;
	}

	const Value* Params::Find(std::string_view a_name) const
	{
		for (const auto& [name, value] : _entries) {
			if (IEquals(name, a_name)) {
				return &value;
			}
		}
		return nullptr;
	}

	double Params::Number(std::string_view a_name) const
	{
		const auto* value = Find(a_name);
		return value ? AsNumber(*value) : 0.0;
	}

	void Params::Set(std::string_view a_name, Value a_value)
	{
		for (auto& [name, value] : _entries) {
			if (IEquals(name, a_name)) {
				value = std::move(a_value);
				return;
			}
		}
		_entries.emplace_back(Lower(a_name), std::move(a_value));
	}

	std::string Describe(const Problems& a_problems)
	{
		std::string result;
		for (const auto& problem : a_problems) {
			if (!result.empty()) {
				result += '\n';
			}
			if (!problem.where.empty()) {
				result += problem.where;
				result += ": ";
			}
			result += problem.what;
		}
		return result;
	}
}
