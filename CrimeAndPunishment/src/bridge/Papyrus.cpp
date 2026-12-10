// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Papyrus.h"

#include "bridge/Runtime.h"
#include "core/Types.h"
#include "ui/Client.h"

// The natives of Scriptname CnP (05 §2). Each calls the function of the C++ API of the same name, with the game's types, so that the C++ API
// has every call of the Papyrus API. The report built in steps is Papyrus's way to pass fields: the runtime keeps it until it is sent, into
// the queue that Report uses. They run on the main thread: a script that calls one waits for it.
namespace cnp::bridge
{
	namespace
	{
		using Tag = RE::StaticFunctionTag;
		using Strings = std::vector<std::string>;
		using ui::IdsOf;
		using ui::NamesOf;
		using ui::OutcomeOf;
		using ui::TextOf;

		CnP::API::IAPI1& Api() { return Runtime::Get().GetApi(); }

		FormID IdOf(const RE::TESForm* a_form) { return a_form ? a_form->GetFormID() : 0; }

		template <class T>
		T* FormOf(FormID a_form)
		{
			return a_form ? RE::TESForm::LookupByID<T>(a_form) : nullptr;
		}

		std::uint32_t Number(std::int32_t a_value) { return a_value < 0 ? 0 : static_cast<std::uint32_t>(a_value); }

		std::vector<std::int32_t> Ints(const std::vector<CnP::API::ID>& a_values) { return { a_values.begin(), a_values.end() }; }

		// ---- Reporting ----

		std::int32_t BeginReport(Tag*, RE::BSFixedString a_crime, RE::TESForm* a_victim, RE::TESFaction* a_jurisdiction)
		{
			return static_cast<std::int32_t>(Runtime::Get().BeginReport(a_crime.c_str(), IdOf(a_victim), IdOf(a_jurisdiction)));
		}

		void SetFieldForm(Tag*, std::int32_t a_report, RE::BSFixedString a_field, RE::TESForm* a_value)
		{
			Runtime::Get().SetField(Number(a_report), a_field.c_str(), static_cast<double>(IdOf(a_value)));
		}

		void SetFieldInt(Tag*, std::int32_t a_report, RE::BSFixedString a_field, std::int32_t a_value)
		{
			Runtime::Get().SetField(Number(a_report), a_field.c_str(), static_cast<double>(a_value));
		}

		void SetFieldFloat(Tag*, std::int32_t a_report, RE::BSFixedString a_field, float a_value)
		{
			Runtime::Get().SetField(Number(a_report), a_field.c_str(), static_cast<double>(a_value));
		}

		void SetFieldString(Tag*, std::int32_t a_report, RE::BSFixedString a_field, RE::BSFixedString a_value)
		{
			Runtime::Get().SetField(Number(a_report), a_field.c_str(), std::string(a_value.c_str()));
		}

		void SendReport(Tag*, std::int32_t a_report)
		{
			Runtime::Get().SendReport(Number(a_report));
		}

		std::int32_t Report(Tag*, RE::BSFixedString a_crime, RE::TESForm* a_victim, RE::TESFaction* a_jurisdiction)
		{
			return static_cast<std::int32_t>(Api().Report({ .crime = a_crime.c_str(), .victim = IdOf(a_victim), .jurisdiction = IdOf(a_jurisdiction), .fields = nullptr, .fieldCount = 0 }));
		}

		// ---- Pardons and punishments due ----

		void Pardon(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_name) { Api().Pardon(IdOf(a_jurisdiction), a_name.c_str()); }

		void PardonIncident(Tag*, std::int32_t a_incident) { Api().PardonIncident(Number(a_incident)); }

		void ClearPunishmentsDue(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_punishment)
		{
			Api().ClearPunishmentsDue(IdOf(a_jurisdiction), a_punishment.c_str());
		}

		// ---- The law and the definitions ----

		std::string GetLaw(Tag*, RE::BSFixedString a_path)
		{
			return TextOf([&](auto& a_scratch) { return Api().GetLaw(a_path.c_str(), a_scratch); });
		}

		Strings ListLaw(Tag*, RE::BSFixedString a_path)
		{
			return NamesOf([&](auto& a_names) { Api().ListLaw(a_path.c_str(), a_names); });
		}

		// The game keeps one copy of each Papyrus string, in the case it had first, so a script's null, true or false can come in another
		// case, such as NULL.
		std::string JsonOf(const RE::BSFixedString& a_json)
		{
			for (const std::string_view literal : { "null", "true", "false" }) {
				if (IEquals(a_json.c_str(), literal)) {
					return std::string(literal);
				}
			}
			return a_json.c_str();
		}

		// The changes return "" on success, otherwise the error.
		std::string SetLaw(Tag*, RE::BSFixedString a_path, RE::BSFixedString a_json)
		{
			return OutcomeOf([&](auto* a_errors) { return Api().SetLaw(a_path.c_str(), JsonOf(a_json).c_str(), a_errors); });
		}

		std::string PatchLaw(Tag*, RE::BSFixedString a_path, RE::BSFixedString a_patch)
		{
			return OutcomeOf([&](auto* a_errors) { return Api().PatchLaw(a_path.c_str(), JsonOf(a_patch).c_str(), a_errors); });
		}

		std::string ImportLaw(Tag*, RE::BSFixedString a_file, bool a_merge)
		{
			return OutcomeOf([&](auto* a_errors) { return Api().ImportLaw(a_file.c_str(), a_merge, a_errors); });
		}

		std::string ExportLaw(Tag*, RE::BSFixedString a_file)
		{
			return OutcomeOf([&](auto* a_errors) { return Api().ExportLaw(a_file.c_str(), a_errors); });
		}

		std::string GetDefinition(Tag*, RE::BSFixedString a_path)
		{
			return TextOf([&](auto& a_scratch) { return Api().GetDefinition(a_path.c_str(), a_scratch); });
		}

		Strings ListDefinitions(Tag*, RE::BSFixedString a_path)
		{
			return NamesOf([&](auto& a_names) { Api().ListDefinitions(a_path.c_str(), a_names); });
		}

		// ---- Incidents and enforcement ----

		std::vector<std::int32_t> GetIncidents(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_name)
		{
			return Ints(IdsOf([&](auto& a_ids) { Api().GetIncidents(IdOf(a_jurisdiction), a_name.c_str(), a_ids); }));
		}

		std::vector<std::int32_t> GetCharges(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_name)
		{
			return Ints(IdsOf([&](auto& a_ids) { Api().GetCharges(IdOf(a_jurisdiction), a_name.c_str(), a_ids); }));
		}

		bool IsEnforcerWanted(Tag*, RE::Actor* a_npc) { return Api().IsEnforcerWanted(IdOf(a_npc)); }

		// ---- Encounters ----

		std::string RequestEncounter(Tag*, RE::Actor* a_npc)
		{
			return TextOf([&](auto& a_scratch) { return Api().RequestEncounter(IdOf(a_npc), a_scratch); });
		}

		std::string GetRunningEncounter(Tag*)
		{
			return TextOf([&](auto& a_scratch) { return Api().GetRunningEncounter(a_scratch); });
		}

		RE::Actor* GetEnforcer(Tag*, RE::BSFixedString a_encounter) { return FormOf<RE::Actor>(Api().GetEnforcer(a_encounter.c_str())); }

		Strings GetResponses(Tag*, RE::BSFixedString a_encounter)
		{
			return NamesOf([&](auto& a_responses) { Api().GetResponses(a_encounter.c_str(), a_responses); });
		}

		bool ChooseResponse(Tag*, RE::BSFixedString a_encounter, RE::BSFixedString a_response)
		{
			return Api().ChooseResponse(a_encounter.c_str(), a_response.c_str());
		}

		void CancelEncounter(Tag*, RE::BSFixedString a_encounter) { Api().CancelEncounter(a_encounter.c_str()); }

		// ---- Custody ----

		bool SubmitTo(Tag*, RE::Actor* a_npc) { return Api().SubmitTo(IdOf(a_npc)); }

		std::string GetCustody(Tag*)
		{
			return TextOf([&](auto& a_scratch) { return Api().GetCustody(a_scratch); });
		}

		void EndCustody(Tag*, RE::BSFixedString a_presenter) { Api().EndCustody(a_presenter.c_str()); }

		// ---- Sentencing ----

		Strings GetModifiers(Tag*)
		{
			return NamesOf([&](auto& a_modifiers) { Api().GetModifiers(a_modifiers); });
		}

		std::int32_t GetSentence(Tag*) { return static_cast<std::int32_t>(Api().GetSentence()); }

		std::int32_t ApplyModifier(Tag*, std::int32_t a_sentence, RE::BSFixedString a_modifier)
		{
			return static_cast<std::int32_t>(Api().ApplyModifier(Number(a_sentence), a_modifier.c_str()));
		}

		Strings GetPunishments(Tag*, std::int32_t a_sentence)
		{
			return NamesOf([&](auto& a_punishments) { Api().GetPunishments(Number(a_sentence), a_punishments); });
		}

		float GetSentenceValue(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment, RE::BSFixedString a_param)
		{
			return static_cast<float>(Api().GetSentenceValue(Number(a_sentence), a_punishment.c_str(), a_param.c_str()));
		}

		bool MeetsRequirement(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment)
		{
			return Api().MeetsRequirement(Number(a_sentence), a_punishment.c_str());
		}

		Strings GetConversions(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment)
		{
			return NamesOf([&](auto& a_conversions) { Api().GetConversions(Number(a_sentence), a_punishment.c_str(), a_conversions); });
		}

		std::int32_t Convert(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment, RE::BSFixedString a_conversion, float a_amount)
		{
			return static_cast<std::int32_t>(Api().Convert(Number(a_sentence), a_punishment.c_str(), a_conversion.c_str(), a_amount));
		}

		std::int32_t GetSentenceCharges(Tag*, std::int32_t a_sentence) { return static_cast<std::int32_t>(Api().GetSentenceCharges(Number(a_sentence))); }

		// A charge's number below 0 names none, as one past the last does.
		std::string GetChargeCrime(Tag*, std::int32_t a_sentence, std::int32_t a_charge)
		{
			return a_charge < 0 ? std::string() : TextOf([&](auto& a_scratch) { return Api().GetChargeCrime(Number(a_sentence), Number(a_charge), a_scratch); });
		}

		std::string GetChargeStatute(Tag*, std::int32_t a_sentence, std::int32_t a_charge)
		{
			return a_charge < 0 ? std::string() : TextOf([&](auto& a_scratch) { return Api().GetChargeStatute(Number(a_sentence), Number(a_charge), a_scratch); });
		}

		float GetChargeValue(Tag*, std::int32_t a_sentence, std::int32_t a_charge, RE::BSFixedString a_punishment, RE::BSFixedString a_param)
		{
			return a_charge < 0 ? 0.0f : static_cast<float>(Api().GetChargeValue(Number(a_sentence), Number(a_charge), a_punishment.c_str(), a_param.c_str()));
		}

		bool AcceptSentence(Tag*, std::int32_t a_sentence) { return Api().AcceptSentence(Number(a_sentence)); }

		// ---- For handlers ----

		RE::TESFaction* GetJurisdiction(Tag*, RE::BSFixedString a_of) { return FormOf<RE::TESFaction>(Api().GetJurisdiction(a_of.c_str())); }

		float GetParamFloat(Tag*, RE::BSFixedString a_of, RE::BSFixedString a_param)
		{
			return static_cast<float>(Api().GetParamFloat(a_of.c_str(), a_param.c_str()));
		}

		std::string GetParamString(Tag*, RE::BSFixedString a_of, RE::BSFixedString a_param)
		{
			return TextOf([&](auto& a_scratch) { return Api().GetParamString(a_of.c_str(), a_param.c_str(), a_scratch); });
		}

		RE::TESForm* GetParamForm(Tag*, RE::BSFixedString a_of, RE::BSFixedString a_param)
		{
			return FormOf<RE::TESForm>(Api().GetParamForm(a_of.c_str(), a_param.c_str()));
		}

		void PunishmentDone(Tag*, RE::BSFixedString a_punishment, bool a_success) { Api().PunishmentDone(a_punishment.c_str(), a_success); }
	}

	bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
	{
		constexpr auto kClass = "CnP"sv;
#define CNP_NATIVE(a_name) a_vm->RegisterFunction(#a_name##sv, kClass, a_name)
		CNP_NATIVE(BeginReport);
		CNP_NATIVE(SetFieldForm);
		CNP_NATIVE(SetFieldInt);
		CNP_NATIVE(SetFieldFloat);
		CNP_NATIVE(SetFieldString);
		CNP_NATIVE(SendReport);
		CNP_NATIVE(Report);
		CNP_NATIVE(Pardon);
		CNP_NATIVE(PardonIncident);
		CNP_NATIVE(ClearPunishmentsDue);
		CNP_NATIVE(GetLaw);
		CNP_NATIVE(ListLaw);
		CNP_NATIVE(SetLaw);
		CNP_NATIVE(PatchLaw);
		CNP_NATIVE(ImportLaw);
		CNP_NATIVE(ExportLaw);
		CNP_NATIVE(GetDefinition);
		CNP_NATIVE(ListDefinitions);
		CNP_NATIVE(GetIncidents);
		CNP_NATIVE(GetCharges);
		CNP_NATIVE(IsEnforcerWanted);
		CNP_NATIVE(RequestEncounter);
		CNP_NATIVE(GetRunningEncounter);
		CNP_NATIVE(GetEnforcer);
		CNP_NATIVE(GetResponses);
		CNP_NATIVE(ChooseResponse);
		CNP_NATIVE(CancelEncounter);
		CNP_NATIVE(SubmitTo);
		CNP_NATIVE(GetCustody);
		CNP_NATIVE(EndCustody);
		CNP_NATIVE(GetModifiers);
		CNP_NATIVE(GetSentence);
		CNP_NATIVE(ApplyModifier);
		CNP_NATIVE(GetPunishments);
		CNP_NATIVE(GetSentenceValue);
		CNP_NATIVE(MeetsRequirement);
		CNP_NATIVE(GetConversions);
		CNP_NATIVE(Convert);
		CNP_NATIVE(GetSentenceCharges);
		CNP_NATIVE(GetChargeCrime);
		CNP_NATIVE(GetChargeStatute);
		CNP_NATIVE(GetChargeValue);
		CNP_NATIVE(AcceptSentence);
		CNP_NATIVE(GetJurisdiction);
		CNP_NATIVE(GetParamFloat);
		CNP_NATIVE(GetParamString);
		CNP_NATIVE(GetParamForm);
		CNP_NATIVE(PunishmentDone);
#undef CNP_NATIVE
		return true;
	}
}
