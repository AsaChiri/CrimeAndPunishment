// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Schema.h"

#include "core/JsonUtil.h"

#include <mutex>

#include <nlohmann/json-schema.hpp>

extern const std::string_view kLawSchema;
extern const std::string_view kDefinitionsSchema;

namespace cnp::schema
{
	namespace
	{
		class Collector final : public nlohmann::json_schema::error_handler
		{
		public:
			explicit Collector(Problems& a_problems) :
				_problems(a_problems)
			{}

			void error(const nlohmann::json::json_pointer& a_pointer, const nlohmann::json&, const std::string& a_message) override
			{
				// What the validator says is in English: it has no translation.
				_problems.push_back({ a_pointer.to_string(), { a_message } });
				failed = true;
			}

			bool failed = false;

		private:
			Problems& _problems;
		};

		const nlohmann::json_schema::json_validator& Validator(Kind a_kind)
		{
			static std::once_flag once;
			static std::unique_ptr<nlohmann::json_schema::json_validator> validators[2];
			std::call_once(once, [] {
				for (const auto kind : { Kind::kDefinitions, Kind::kLaw }) {
					Message error;
					const auto document = json::Parse(Text(kind), error);
					auto& validator = validators[static_cast<int>(kind)];
					validator = std::make_unique<nlohmann::json_schema::json_validator>();
					validator->set_root_schema(nlohmann::json(document.value_or(Json::object())));
				}
			});
			return *validators[static_cast<int>(a_kind)];
		}
	}

	std::string_view Text(Kind a_kind)
	{
		return a_kind == Kind::kLaw ? kLawSchema : kDefinitionsSchema;
	}

	bool Validate(Kind a_kind, const Json& a_document, Problems& a_problems)
	{
		Collector collector(a_problems);
		try {
			Validator(a_kind).validate(nlohmann::json(a_document), collector);
		} catch (const std::exception& e) {
			a_problems.push_back({ "", { e.what() } });
			return false;
		}
		return !collector.failed;
	}
}
