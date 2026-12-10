// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"
#include "core/Core.h"

#include <expected>

namespace cnp
{
	class Api final : public CnP::API::IAPI1
	{
	public:
		// a_laws: the folder of the law files that ImportLaw and ExportLaw name without folder or extension; empty: they name paths.
		explicit Api(Core& a_core, std::filesystem::path a_laws = {});
		~Api();
		Api(const Api&) = delete;
		Api& operator=(const Api&) = delete;

		bool RegisterFunction(const char* a_name, CnP::API::IFunction* a_function) noexcept override;
		void Listen(CnP::API::IListener* a_listener, CnP::API::EventMask a_mask) noexcept override;
		CnP::API::ID Report(const CnP::API::IncidentDesc& a_incident) noexcept override;
		void PardonIncident(CnP::API::ID a_incident) noexcept override;
		void Pardon(CnP::API::FormID a_jurisdiction, const char* a_name) noexcept override;
		void ClearPunishmentsDue(CnP::API::FormID a_jurisdiction, const char* a_punishment) noexcept override;
		const char* GetLaw(const char* a_path, CnP::API::IScratch& a_scratch) const noexcept override;
		void ListLaw(const char* a_path, CnP::API::IStringSink& a_names) const noexcept override;
		bool SetLaw(const char* a_path, const char* a_json, CnP::API::IErrorSink* a_errors) noexcept override;
		bool PatchLaw(const char* a_path, const char* a_patch, CnP::API::IErrorSink* a_errors) noexcept override;
		bool ImportLaw(const char* a_file, bool a_merge, CnP::API::IErrorSink* a_errors) noexcept override;
		bool ExportLaw(const char* a_file, CnP::API::IErrorSink* a_errors) const noexcept override;
		void ListLawFiles(CnP::API::IStringSink& a_files) const noexcept override;
		const char* GetDefinition(const char* a_path, CnP::API::IScratch& a_scratch) const noexcept override;
		void ListDefinitions(const char* a_path, CnP::API::IStringSink& a_names) const noexcept override;
		void GetIncidents(CnP::API::FormID a_jurisdiction, const char* a_name, CnP::API::IIdSink& a_ids) const noexcept override;
		void GetCharges(CnP::API::FormID a_jurisdiction, const char* a_name, CnP::API::IIdSink& a_ids) const noexcept override;
		bool IsEnforcerWanted(CnP::API::FormID a_npc) const noexcept override;
		const char* RequestEncounter(CnP::API::FormID a_npc, CnP::API::IScratch& a_scratch) noexcept override;
		const char* GetRunningEncounter(CnP::API::IScratch& a_scratch) const noexcept override;
		CnP::API::FormID GetEnforcer(const char* a_encounter) const noexcept override;
		void GetResponses(const char* a_encounter, CnP::API::IStringSink& a_responses) const noexcept override;
		bool ChooseResponse(const char* a_encounter, const char* a_response) noexcept override;
		void CancelEncounter(const char* a_encounter) noexcept override;
		bool SubmitTo(CnP::API::FormID a_npc) noexcept override;
		const char* GetCustody(CnP::API::IScratch& a_scratch) const noexcept override;
		void EndCustody(const char* a_presenter) noexcept override;
		void GetModifiers(CnP::API::IStringSink& a_modifiers) const noexcept override;
		CnP::API::ID GetSentence() noexcept override;
		CnP::API::ID ApplyModifier(CnP::API::ID a_sentence, const char* a_modifier) noexcept override;
		void GetPunishments(CnP::API::ID a_sentence, CnP::API::IStringSink& a_punishments) const noexcept override;
		double GetSentenceValue(CnP::API::ID a_sentence, const char* a_punishment, const char* a_param) const noexcept override;
		bool MeetsRequirement(CnP::API::ID a_sentence, const char* a_punishment) const noexcept override;
		void GetConversions(CnP::API::ID a_sentence, const char* a_punishment, CnP::API::IStringSink& a_conversions) const noexcept override;
		CnP::API::ID Convert(CnP::API::ID a_sentence, const char* a_punishment, const char* a_conversion, double a_amount) noexcept override;
		std::uint32_t GetSentenceCharges(CnP::API::ID a_sentence) const noexcept override;
		const char* GetChargeCrime(CnP::API::ID a_sentence, std::uint32_t a_charge, CnP::API::IScratch& a_scratch) const noexcept override;
		const char* GetChargeStatute(CnP::API::ID a_sentence, std::uint32_t a_charge, CnP::API::IScratch& a_scratch) const noexcept override;
		double GetChargeValue(CnP::API::ID a_sentence, std::uint32_t a_charge, const char* a_punishment, const char* a_param) const noexcept override;
		bool AcceptSentence(CnP::API::ID a_sentence) noexcept override;
		CnP::API::FormID GetJurisdiction(const char* a_of) const noexcept override;
		double GetParamFloat(const char* a_of, const char* a_param) const noexcept override;
		const char* GetParamString(const char* a_of, const char* a_param, CnP::API::IScratch& a_scratch) const noexcept override;
		CnP::API::FormID GetParamForm(const char* a_of, const char* a_param) const noexcept override;
		void PunishmentDone(const char* a_punishment, bool a_success) noexcept override;
		void ListErrors(CnP::API::IStringSink& a_errors) const noexcept override;

	private:
		void OnEvent(const Event& a_event) const;
		// Laws/<a_file>.json; refused for a name with a folder, which would name a file elsewhere.
		std::expected<std::filesystem::path, std::string> FileOf(const char* a_file) const;

		Core& _core;
		std::filesystem::path _laws;
		std::size_t _observer = 0;
		std::vector<std::pair<CnP::API::IListener*, CnP::API::EventMask>> _listeners;
	};
}
