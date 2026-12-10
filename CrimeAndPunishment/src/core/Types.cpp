// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Types.h"

#include <boost/algorithm/string/case_conv.hpp>
#include <boost/algorithm/string/predicate.hpp>

namespace cnp
{
	std::string Lower(std::string_view a_text)
	{
		return boost::algorithm::to_lower_copy(std::string(a_text), std::locale::classic());
	}

	bool IEquals(std::string_view a_left, std::string_view a_right)
	{
		return boost::algorithm::iequals(a_left, a_right, std::locale::classic());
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

	std::string Describe(const Problems& a_problems, const MessageText& a_text)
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
			result += a_text(problem.what);
		}
		return result;
	}
}
