// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"

// CnP's API and what it sends, which the tests count from the run's start on.
namespace cnp_game_tests
{
	CnP::API::IAPI1& Api();

	class ErrorText : public CnP::API::IErrorSink
	{
	public:
		void Error(const char* a_text) noexcept override { text += std::string(a_text ? a_text : "") + "\n"; }

		std::string text;
	};

	struct Recorded
	{
		CnP::API::EventType type;
		RE::FormID sender;
		std::string text;
		double number;
	};

	std::size_t EventMark();
	std::vector<Recorded> EventsSince(std::size_t a_mark, CnP::API::EventType a_type, std::string_view a_text = {});
	std::size_t ModEventCount(std::string_view a_name);

	// On the test thread: imports a law file and checks that it is in force.
	void ImportLaw(const std::string& a_file);
}
