// SPDX-License-Identifier: GPL-3.0-or-later
// The precompiled header of the files built unchanged from extern/ (docs/design/06 §2): it gives Dynamic String Distributor's
// ConditionParser.cpp and RE.cpp what its own precompiled header (include/PCH.h) gives them, and MergeMapper's API what it needs.
#pragma once

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include <MergeMapperPluginAPI.h>

#include <CLIBUtil/distribution.hpp>
#include <CLIBUtil/string.hpp>

#include <boost/regex.hpp>

#include "RE.h"

namespace string = clib_util::string;
namespace dist = clib_util::distribution;

using namespace std::literals;
using namespace clib_util::string::literals;
