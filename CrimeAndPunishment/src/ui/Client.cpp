// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/Client.h"

namespace cnp::ui
{
	std::string Client::GetLaw(std::string_view a_path) const
	{
		return TextOf([&](auto& a_scratch) { return _api.GetLaw(std::string(a_path).c_str(), a_scratch); });
	}

	std::vector<std::string> Client::ListLaw(std::string_view a_path) const
	{
		return NamesOf([&](auto& a_names) { _api.ListLaw(std::string(a_path).c_str(), a_names); });
	}

	std::string Client::SetLaw(std::string_view a_path, std::string_view a_json) const
	{
		return OutcomeOf([&](auto* a_errors) { return _api.SetLaw(std::string(a_path).c_str(), std::string(a_json).c_str(), a_errors); });
	}

	std::string Client::PatchLaw(std::string_view a_path, std::string_view a_patch) const
	{
		return OutcomeOf([&](auto* a_errors) { return _api.PatchLaw(std::string(a_path).c_str(), std::string(a_patch).c_str(), a_errors); });
	}

	std::string Client::ImportLaw(std::string_view a_file, bool a_merge) const
	{
		return OutcomeOf([&](auto* a_errors) { return _api.ImportLaw(std::string(a_file).c_str(), a_merge, a_errors); });
	}

	std::string Client::ExportLaw(std::string_view a_file) const
	{
		return OutcomeOf([&](auto* a_errors) { return _api.ExportLaw(std::string(a_file).c_str(), a_errors); });
	}

	std::string Client::GetDefinition(std::string_view a_path) const
	{
		return TextOf([&](auto& a_scratch) { return _api.GetDefinition(std::string(a_path).c_str(), a_scratch); });
	}

	std::vector<std::string> Client::ListDefinitions(std::string_view a_path) const
	{
		return NamesOf([&](auto& a_names) { _api.ListDefinitions(std::string(a_path).c_str(), a_names); });
	}

	std::vector<std::string> Client::ListLawFiles() const
	{
		return NamesOf([&](auto& a_files) { _api.ListLawFiles(a_files); });
	}

	std::vector<std::string> Client::ListErrors() const
	{
		return NamesOf([&](auto& a_errors) { _api.ListErrors(a_errors); });
	}

	std::vector<CnP::API::ID> Client::GetIncidents(CnP::API::FormID a_jurisdiction, std::string_view a_name) const
	{
		return IdsOf([&](auto& a_ids) { _api.GetIncidents(a_jurisdiction, std::string(a_name).c_str(), a_ids); });
	}

	std::vector<CnP::API::ID> Client::GetCharges(CnP::API::FormID a_jurisdiction, std::string_view a_name) const
	{
		return IdsOf([&](auto& a_ids) { _api.GetCharges(a_jurisdiction, std::string(a_name).c_str(), a_ids); });
	}

	std::string Client::GetRunningEncounter() const
	{
		return TextOf([&](auto& a_scratch) { return _api.GetRunningEncounter(a_scratch); });
	}

	std::string Client::GetCustody() const
	{
		return TextOf([&](auto& a_scratch) { return _api.GetCustody(a_scratch); });
	}
}
