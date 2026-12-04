// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"
#include "core/Core.h"

namespace cnp
{
	// The C++ API over the core, which the plugin hands to other plugins.
	class Api final : public CnP::API::IAPI1
	{
	public:
		explicit Api(Core& a_core);
		~Api();
		Api(const Api&) = delete;
		Api& operator=(const Api&) = delete;

		void Listen(CnP::API::IListener* a_listener, CnP::API::EventMask a_mask) noexcept override;
		void Pardon(CnP::API::FormID a_jurisdiction, const char* a_name) noexcept override;
		bool SubmitTo(CnP::API::FormID a_npc) noexcept override;
		bool SetLaw(const char* a_path, const char* a_json, CnP::API::IErrorSink* a_errors) noexcept override;
		bool PatchLaw(const char* a_path, const char* a_patch, CnP::API::IErrorSink* a_errors) noexcept override;
		bool ImportLaw(const char* a_file, bool a_merge, CnP::API::IErrorSink* a_errors) noexcept override;

	private:
		void OnEvent(const Event& a_event) const;

		Core& _core;
		std::size_t _observer = 0;
		std::vector<std::pair<CnP::API::IListener*, CnP::API::EventMask>> _listeners;
	};
}
