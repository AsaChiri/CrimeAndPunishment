// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/Status.h"

#include <algorithm>

namespace cnp::ui
{
	namespace
	{
		std::vector<std::string> KeysAt(const Json& a_root, std::string_view a_path)
		{
			std::vector<std::string> keys;
			if (const auto* map = Find(a_root, a_path); map && map->is_object()) {
				for (const auto& [key, value] : map->items()) {
					keys.push_back(key);
				}
			}
			return keys;
		}

		// The law's jurisdictions that have a crime faction, with its form ID.
		std::vector<std::pair<std::string, CnP::API::FormID>> FactionsOf(const Json& a_law, const Forms& a_forms)
		{
			std::vector<std::pair<std::string, CnP::API::FormID>> factions;
			const auto* jurisdictions = Find(a_law, "/jurisdictions");
			if (!jurisdictions || !jurisdictions->is_object() || !a_forms.decode) {
				return factions;
			}
			for (const auto& [id, jurisdiction] : jurisdictions->items()) {
				const auto faction = jurisdiction.is_object() ? jurisdiction.value("faction", "") : std::string();
				if (const auto form = faction.empty() ? 0 : a_forms.decode(faction)) {
					factions.emplace_back(id, form);
				}
			}
			return factions;
		}
	}

	Status ReadStatus(const Client& a_client, const Forms& a_forms, const Json& a_law, const Json& a_definitions)
	{
		const auto factions = FactionsOf(a_law, a_forms);
		const auto nameOf = [&](CnP::API::FormID a_form) { return a_form && a_forms.name ? a_forms.name(a_form) : std::string(); };
		const auto running = [&](std::string a_id, bool a_encounter) {
			Running result{ .id = std::move(a_id) };
			if (result.id.empty()) {
				return result;
			}
			const auto faction = a_client.Api().GetJurisdiction(result.id.c_str());
			const auto found = std::ranges::find(factions, faction, &std::pair<std::string, CnP::API::FormID>::second);
			result.jurisdiction = found == factions.end() ? std::string() : found->first;
			result.jurisdictionName = nameOf(faction);
			if (a_encounter) {
				result.enforcer = nameOf(a_client.Api().GetEnforcer(result.id.c_str()));
			}
			return result;
		};
		Status status{ .encounter = running(a_client.GetRunningEncounter(), true), .custody = running(a_client.GetCustody(), false) };

		const auto crimes = KeysAt(a_definitions, "/crimes");
		for (const auto& [id, form] : factions) {
			const auto known = a_client.GetIncidents(form);
			if (known.empty()) {
				continue;
			}
			JurisdictionStatus entry{ .id = id, .name = nameOf(form) };
			for (const auto incident : known) {
				entry.incidents.push_back({ .id = incident });
			}
			const auto of = [&](CnP::API::ID a_incident) {
				const auto found = std::ranges::find(entry.incidents, a_incident, &KnownIncident::id);
				return found == entry.incidents.end() ? nullptr : &*found;
			};
			for (const auto& crime : crimes) {
				for (const auto incident : a_client.GetIncidents(form, crime)) {
					if (auto* item = of(incident)) {
						item->crime = crime;
					}
				}
			}
			for (const auto& statute : KeysAt(a_law, Append(Append("/jurisdictions", id), "statutes"))) {
				for (const auto incident : a_client.GetCharges(form, statute)) {
					if (auto* item = of(incident)) {
						item->statutes.push_back(statute);
					}
				}
			}
			status.jurisdictions.push_back(std::move(entry));
		}
		return status;
	}
}
