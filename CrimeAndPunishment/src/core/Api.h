// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CnP/API.h"
#include "core/Core.h"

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
		bool SubmitTo(CnP::API::FormID a_npc) noexcept override;
		const char* GetLaw(const char* a_path, CnP::API::IScratch& a_scratch) const noexcept override;
		void ListLaw(const char* a_path, CnP::API::IStringSink& a_names) const noexcept override;
		bool SetLaw(const char* a_path, const char* a_json, CnP::API::IErrorSink* a_errors) noexcept override;
		bool PatchLaw(const char* a_path, const char* a_patch, CnP::API::IErrorSink* a_errors) noexcept override;
		bool ImportLaw(const char* a_file, bool a_merge, CnP::API::IErrorSink* a_errors) noexcept override;
		bool ExportLaw(const char* a_file, CnP::API::IErrorSink* a_errors) const noexcept override;
		const char* GetDefinition(const char* a_path, CnP::API::IScratch& a_scratch) const noexcept override;
		void ListDefinitions(const char* a_path, CnP::API::IStringSink& a_names) const noexcept override;

	private:
		void OnEvent(const Event& a_event) const;
		std::filesystem::path FileOf(const char* a_file) const;

		Core& _core;
		std::filesystem::path _laws;
		std::size_t _observer = 0;
		std::vector<std::pair<CnP::API::IListener*, CnP::API::EventMask>> _listeners;
	};
}
