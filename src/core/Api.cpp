// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Api.h"

namespace cnp
{
	namespace
	{
		std::string_view Text(const char* a_text) { return a_text ? std::string_view(a_text) : std::string_view(); }

		// "" when the change is accepted, otherwise the error, which goes to the sink.
		bool Accepted(const std::string& a_error, CnP::API::IErrorSink* a_errors) noexcept
		{
			if (a_error.empty()) {
				return true;
			}
			if (a_errors) {
				a_errors->Error(a_error.c_str());
			}
			return false;
		}
	}

	Api::Api(Core& a_core) :
		_core(a_core)
	{
		_observer = _core.Observe([this](const Event& a_event) { OnEvent(a_event); });
	}

	Api::~Api()
	{
		_core.Unobserve(_observer);
	}

	void Api::OnEvent(const Event& a_event) const
	{
		const auto type = static_cast<CnP::API::EventType>(static_cast<std::uint32_t>(a_event.type));
		const CnP::API::Event event{ .type = type, .sender = a_event.jurisdiction, .text = a_event.text.c_str(), .number = a_event.number };
		for (const auto& [listener, mask] : _listeners) {
			if (mask & CnP::API::MaskOf(type)) {
				listener->OnEvent(event);
			}
		}
	}

	void Api::Listen(CnP::API::IListener* a_listener, CnP::API::EventMask a_mask) noexcept
	{
		if (!a_listener) {
			return;
		}
		try {
			_listeners.emplace_back(a_listener, a_mask);
		} catch (...) {
		}
	}

	void Api::Pardon(CnP::API::FormID a_jurisdiction, const char* a_name) noexcept
	{
		try {
			_core.Pardon(a_jurisdiction, Text(a_name));
		} catch (...) {
		}
	}

	bool Api::SubmitTo(CnP::API::FormID a_npc) noexcept
	{
		try {
			return _core.SubmitTo(a_npc);
		} catch (...) {
			return false;
		}
	}

	bool Api::SetLaw(const char* a_path, const char* a_json, CnP::API::IErrorSink* a_errors) noexcept
	{
		try {
			return Accepted(_core.SetLaw(Text(a_path), Text(a_json)), a_errors);
		} catch (...) {
			return false;
		}
	}

	bool Api::PatchLaw(const char* a_path, const char* a_patch, CnP::API::IErrorSink* a_errors) noexcept
	{
		try {
			return Accepted(_core.PatchLaw(Text(a_path), Text(a_patch)), a_errors);
		} catch (...) {
			return false;
		}
	}

	bool Api::ImportLaw(const char* a_file, bool a_merge, CnP::API::IErrorSink* a_errors) noexcept
	{
		try {
			return Accepted(_core.ImportLawFile(std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(Text(a_file).data()), Text(a_file).size())), a_merge), a_errors);
		} catch (...) {
			return false;
		}
	}
}
