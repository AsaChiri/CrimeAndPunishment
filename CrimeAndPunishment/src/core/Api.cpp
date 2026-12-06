// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Api.h"

#include <cstring>

namespace cnp
{
	namespace
	{
		// No exception crosses the API.
		template <class T, class F>
		T Guarded(T a_failed, F&& a_call) noexcept
		{
			try {
				return std::forward<F>(a_call)();
			} catch (...) {
				return a_failed;
			}
		}

		template <class F>
		void Guarded(F&& a_call) noexcept
		{
			Guarded(false, [&] {
				std::forward<F>(a_call)();
				return true;
			});
		}

		std::string_view Text(const char* a_text) { return a_text ? std::string_view(a_text) : std::string_view(); }

		std::filesystem::path Utf8Path(std::string_view a_text)
		{
			return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(a_text.data()), a_text.size()));
		}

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

		const char* Copy(const std::string& a_text, CnP::API::IScratch& a_scratch) noexcept
		{
			char* buffer = a_scratch.Allocate(a_text.size() + 1);
			if (!buffer) {
				return "";
			}
			std::memcpy(buffer, a_text.c_str(), a_text.size() + 1);
			return buffer;
		}

		struct Args final : CnP::API::IArgs
		{
			explicit Args(const std::vector<double>& a_values) :
				values(a_values)
			{}
			std::uint32_t Count() const noexcept override { return static_cast<std::uint32_t>(values.size()); }
			double Get(std::uint32_t a_index) const noexcept override { return a_index < values.size() ? values[a_index] : 0.0; }

			const std::vector<double>& values;
		};

		struct Context final : CnP::API::IExprContext
		{
			explicit Context(const ExprContext& a_context) :
				context(a_context)
			{}
			CnP::API::FormID Jurisdiction() const noexcept override { return context.jurisdiction; }
			CnP::API::FormID Offender() const noexcept override { return context.offender; }
			CnP::API::FormID Victim() const noexcept override { return context.victim; }
			CnP::API::FormID Enforcer() const noexcept override { return context.enforcer; }
			CnP::API::ID Incident() const noexcept override
			{
				const auto* view = context.incident ? context.incident : context.charge;
				return view ? view->id : 0;
			}

			const ExprContext& context;
		};
	}

	Api::Api(Core& a_core, std::filesystem::path a_laws) :
		_core(a_core),
		_laws(std::move(a_laws))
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

	std::filesystem::path Api::FileOf(const char* a_file) const
	{
		const auto file = Text(a_file);
		return _laws.empty() ? Utf8Path(file) : _laws / Utf8Path(std::string(file) + ".json");
	}

	bool Api::RegisterFunction(const char* a_name, CnP::API::IFunction* a_function) noexcept
	{
		if (!a_name || !a_function) {
			return false;
		}
		return Guarded(false, [&] {
			return RegisterExprFunction(a_name, [a_function](const std::vector<double>& a_args, const ExprContext& a_context) {
				return a_function->Call(Args(a_args), Context(a_context));
			});
		});
	}

	void Api::Listen(CnP::API::IListener* a_listener, CnP::API::EventMask a_mask) noexcept
	{
		if (!a_listener) {
			return;
		}
		Guarded([&] { _listeners.emplace_back(a_listener, a_mask); });
	}

	CnP::API::ID Api::Report(const CnP::API::IncidentDesc& a_incident) noexcept
	{
		return Guarded(CnP::API::ID{ 0 }, [&] {
			cnp::Report report{ .crime = std::string(Text(a_incident.crime)), .victim = a_incident.victim, .jurisdiction = a_incident.jurisdiction };
			for (std::uint32_t i = 0; a_incident.fields && i < a_incident.fieldCount; ++i) {
				const auto& field = a_incident.fields[i];
				if (field.name) {
					report.fields.Set(field.name, field.text ? Value(std::string(field.text)) : Value(field.number));
				}
			}
			return _core.QueueReport(std::move(report));
		});
	}

	void Api::PardonIncident(CnP::API::ID a_incident) noexcept
	{
		Guarded([&] { _core.PardonIncident(a_incident); });
	}

	void Api::Pardon(CnP::API::FormID a_jurisdiction, const char* a_name) noexcept
	{
		Guarded([&] { _core.Pardon(a_jurisdiction, Text(a_name)); });
	}

	void Api::ClearPunishmentsDue(CnP::API::FormID a_jurisdiction, const char* a_punishment) noexcept
	{
		Guarded([&] { _core.ClearPunishmentsDue(a_jurisdiction, Text(a_punishment)); });
	}

	bool Api::SubmitTo(CnP::API::FormID a_npc) noexcept
	{
		return Guarded(false, [&] { return _core.SubmitTo(a_npc); });
	}

	const char* Api::GetLaw(const char* a_path, CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetLaw(Text(a_path)), a_scratch); });
	}

	void Api::ListLaw(const char* a_path, CnP::API::IStringSink& a_names) const noexcept
	{
		Guarded([&] {
			for (const auto& name : _core.ListLaw(Text(a_path))) {
				a_names.Add(name.c_str());
			}
		});
	}

	bool Api::SetLaw(const char* a_path, const char* a_json, CnP::API::IErrorSink* a_errors) noexcept
	{
		return Guarded(false, [&] { return Accepted(_core.SetLaw(Text(a_path), Text(a_json)), a_errors); });
	}

	bool Api::PatchLaw(const char* a_path, const char* a_patch, CnP::API::IErrorSink* a_errors) noexcept
	{
		return Guarded(false, [&] { return Accepted(_core.PatchLaw(Text(a_path), Text(a_patch)), a_errors); });
	}

	bool Api::ImportLaw(const char* a_file, bool a_merge, CnP::API::IErrorSink* a_errors) noexcept
	{
		return Guarded(false, [&] { return Accepted(_core.ImportLawFile(FileOf(a_file), a_merge), a_errors); });
	}

	bool Api::ExportLaw(const char* a_file, CnP::API::IErrorSink* a_errors) const noexcept
	{
		return Guarded(false, [&] { return Accepted(_core.ExportLawFile(FileOf(a_file)), a_errors); });
	}

	const char* Api::GetDefinition(const char* a_path, CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetDefinition(Text(a_path)), a_scratch); });
	}

	void Api::ListDefinitions(const char* a_path, CnP::API::IStringSink& a_names) const noexcept
	{
		Guarded([&] {
			for (const auto& name : _core.ListDefinitions(Text(a_path))) {
				a_names.Add(name.c_str());
			}
		});
	}
}
