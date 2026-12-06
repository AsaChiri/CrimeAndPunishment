// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

namespace cnp::schema
{
	enum class Kind
	{
		kDefinitions,
		kLaw
	};

	bool Validate(Kind a_kind, const Json& a_document, Problems& a_problems);

	std::string_view Text(Kind a_kind);
}
