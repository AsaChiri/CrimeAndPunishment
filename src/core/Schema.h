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

	// Checks a document against the published JSON Schema. Adds a problem per error.
	bool Validate(Kind a_kind, const Json& a_document, Problems& a_problems);

	// The schema text, as published in schemas/.
	std::string_view Text(Kind a_kind);
}
