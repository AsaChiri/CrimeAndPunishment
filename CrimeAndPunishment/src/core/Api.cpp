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

		void AddAll(const std::vector<std::string>& a_texts, CnP::API::IStringSink& a_sink)
		{
			for (const auto& text : a_texts) {
				a_sink.Add(text.c_str());
			}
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

	std::expected<std::filesystem::path, std::string> Api::FileOf(const char* a_file) const
	{
		const auto file = Text(a_file);
		if (_laws.empty()) {
			return Utf8Path(file);
		}
		if (file.empty() || file.find_first_of("/\\:") != std::string_view::npos) {
			return std::unexpected<std::string>("name the law file without a folder or extension, such as MyLaw");
		}
		return _laws / Utf8Path(std::string(file) + ".json");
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
		Guarded([&] { AddAll(_core.ListLaw(Text(a_path)), a_names); });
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
		return Guarded(false, [&] {
			const auto file = FileOf(a_file);
			return Accepted(file ? _core.ImportLawFile(*file, a_merge) : file.error(), a_errors);
		});
	}

	bool Api::ExportLaw(const char* a_file, CnP::API::IErrorSink* a_errors) const noexcept
	{
		return Guarded(false, [&] {
			const auto file = FileOf(a_file);
			return Accepted(file ? _core.ExportLawFile(*file) : file.error(), a_errors);
		});
	}

	const char* Api::GetDefinition(const char* a_path, CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetDefinition(Text(a_path)), a_scratch); });
	}

	void Api::ListDefinitions(const char* a_path, CnP::API::IStringSink& a_names) const noexcept
	{
		Guarded([&] { AddAll(_core.ListDefinitions(Text(a_path)), a_names); });
	}

	void Api::GetIncidents(CnP::API::FormID a_jurisdiction, const char* a_name, CnP::API::IIdSink& a_ids) const noexcept
	{
		Guarded([&] {
			if (!_core.Stopped()) {
				std::ranges::for_each(_core.GetIncidents(a_jurisdiction, Text(a_name)), [&](CnP::API::ID a_id) { a_ids.Add(a_id); });
			}
		});
	}

	void Api::GetCharges(CnP::API::FormID a_jurisdiction, const char* a_name, CnP::API::IIdSink& a_ids) const noexcept
	{
		Guarded([&] {
			if (!_core.Stopped()) {
				std::ranges::for_each(_core.GetCharges(a_jurisdiction, Text(a_name)), [&](CnP::API::ID a_id) { a_ids.Add(a_id); });
			}
		});
	}

	bool Api::IsEnforcerWanted(CnP::API::FormID a_npc) const noexcept
	{
		return Guarded(false, [&] { return _core.IsEnforcerWanted(a_npc); });
	}

	const char* Api::RequestEncounter(CnP::API::FormID a_npc, CnP::API::IScratch& a_scratch) noexcept
	{
		return Guarded("", [&] { return Copy(_core.RequestEncounter(a_npc), a_scratch); });
	}

	const char* Api::GetRunningEncounter(CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetRunningEncounter(), a_scratch); });
	}

	CnP::API::FormID Api::GetEnforcer(const char* a_encounter) const noexcept
	{
		return Guarded(CnP::API::FormID{ 0 }, [&] { return _core.GetEnforcer(Text(a_encounter)); });
	}

	void Api::GetResponses(const char* a_encounter, CnP::API::IStringSink& a_responses) const noexcept
	{
		Guarded([&] { AddAll(_core.GetResponses(Text(a_encounter)), a_responses); });
	}

	bool Api::ChooseResponse(const char* a_encounter, const char* a_response) noexcept
	{
		return Guarded(false, [&] { return _core.ChooseResponse(Text(a_encounter), Text(a_response)); });
	}

	void Api::CancelEncounter(const char* a_encounter) noexcept
	{
		Guarded([&] { _core.CancelEncounter(Text(a_encounter)); });
	}

	const char* Api::GetCustody(CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetCustody(), a_scratch); });
	}

	void Api::EndCustody(const char* a_presenter) noexcept
	{
		Guarded([&] { _core.EndCustody(Text(a_presenter)); });
	}

	void Api::GetModifiers(CnP::API::IStringSink& a_modifiers) const noexcept
	{
		Guarded([&] { AddAll(_core.GetModifiers(), a_modifiers); });
	}

	CnP::API::ID Api::GetSentence() noexcept
	{
		return Guarded(CnP::API::ID{ 0 }, [&] { return _core.GetSentence(); });
	}

	CnP::API::ID Api::ApplyModifier(CnP::API::ID a_sentence, const char* a_modifier) noexcept
	{
		return Guarded(CnP::API::ID{ 0 }, [&] { return _core.ApplyModifier(a_sentence, Text(a_modifier)); });
	}

	void Api::GetPunishments(CnP::API::ID a_sentence, CnP::API::IStringSink& a_punishments) const noexcept
	{
		Guarded([&] { AddAll(_core.GetPunishments(a_sentence), a_punishments); });
	}

	double Api::GetSentenceValue(CnP::API::ID a_sentence, const char* a_punishment, const char* a_param) const noexcept
	{
		return Guarded(0.0, [&] { return _core.GetSentenceValue(a_sentence, Text(a_punishment), Text(a_param)); });
	}

	bool Api::MeetsRequirement(CnP::API::ID a_sentence, const char* a_punishment) const noexcept
	{
		return Guarded(false, [&] { return _core.MeetsRequirement(a_sentence, Text(a_punishment)); });
	}

	void Api::GetConversions(CnP::API::ID a_sentence, const char* a_punishment, CnP::API::IStringSink& a_conversions) const noexcept
	{
		Guarded([&] { AddAll(_core.GetConversions(a_sentence, Text(a_punishment)), a_conversions); });
	}

	CnP::API::ID Api::Convert(CnP::API::ID a_sentence, const char* a_punishment, const char* a_conversion, double a_amount) noexcept
	{
		return Guarded(CnP::API::ID{ 0 }, [&] { return _core.Convert(a_sentence, Text(a_punishment), Text(a_conversion), a_amount); });
	}

	std::uint32_t Api::GetSentenceCharges(CnP::API::ID a_sentence) const noexcept
	{
		return Guarded(std::uint32_t{ 0 }, [&] { return static_cast<std::uint32_t>(_core.GetSentenceCharges(a_sentence)); });
	}

	const char* Api::GetChargeCrime(CnP::API::ID a_sentence, std::uint32_t a_charge, CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetChargeCrime(a_sentence, a_charge), a_scratch); });
	}

	const char* Api::GetChargeStatute(CnP::API::ID a_sentence, std::uint32_t a_charge, CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetChargeStatute(a_sentence, a_charge), a_scratch); });
	}

	double Api::GetChargeValue(CnP::API::ID a_sentence, std::uint32_t a_charge, const char* a_punishment, const char* a_param) const noexcept
	{
		return Guarded(0.0, [&] { return _core.GetChargeValue(a_sentence, a_charge, Text(a_punishment), Text(a_param)); });
	}

	bool Api::AcceptSentence(CnP::API::ID a_sentence) noexcept
	{
		return Guarded(false, [&] { return _core.AcceptSentence(a_sentence); });
	}

	CnP::API::FormID Api::GetJurisdiction(const char* a_of) const noexcept
	{
		return Guarded(CnP::API::FormID{ 0 }, [&] { return _core.GetJurisdiction(Text(a_of)); });
	}

	double Api::GetParamFloat(const char* a_of, const char* a_param) const noexcept
	{
		return Guarded(0.0, [&] { return _core.GetParamFloat(Text(a_of), Text(a_param)); });
	}

	const char* Api::GetParamString(const char* a_of, const char* a_param, CnP::API::IScratch& a_scratch) const noexcept
	{
		return Guarded("", [&] { return Copy(_core.GetParamString(Text(a_of), Text(a_param)), a_scratch); });
	}

	CnP::API::FormID Api::GetParamForm(const char* a_of, const char* a_param) const noexcept
	{
		return Guarded(CnP::API::FormID{ 0 }, [&] { return _core.GetParamForm(Text(a_of), Text(a_param)); });
	}

	void Api::PunishmentDone(const char* a_punishment, bool a_success) noexcept
	{
		Guarded([&] { _core.PunishmentDone(Text(a_punishment), a_success); });
	}

	void Api::ListLawFiles(CnP::API::IStringSink& a_files) const noexcept
	{
		Guarded([&] {
			std::error_code error;
			if (_laws.empty() || !std::filesystem::is_directory(_laws, error)) {
				return;
			}
			std::vector<std::string> files;
			for (const auto& entry : std::filesystem::directory_iterator(_laws, error)) {
				if (entry.is_regular_file(error) && IEquals(entry.path().extension().string(), ".json")) {
					const auto stem = entry.path().stem().u8string();
					files.emplace_back(stem.begin(), stem.end());
				}
			}
			std::ranges::sort(files, [](const auto& a_left, const auto& a_right) { return Lower(a_left) < Lower(a_right); });
			for (const auto& file : files) {
				a_files.Add(file.c_str());
			}
		});
	}

	void Api::ListErrors(CnP::API::IStringSink& a_errors) const noexcept
	{
		Guarded([&] {
			for (const auto& error : _core.Errors()) {
				a_errors.Add(Describe({ error }).c_str());
			}
		});
	}
}
