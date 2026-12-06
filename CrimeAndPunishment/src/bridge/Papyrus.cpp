// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Papyrus.h"

#include "bridge/Runtime.h"

// The natives of Scriptname CnP (05 §2). They run on the main thread: a script that calls one waits for it.
namespace cnp::bridge
{
	namespace
	{
		using Tag = RE::StaticFunctionTag;
		using Strings = std::vector<std::string>;

		Core* CoreIfRunning()
		{
			auto& core = Runtime::Get().GetCore();
			return core.Stopped() ? nullptr : &core;
		}

		FormID IdOf(const RE::TESForm* a_form) { return a_form ? a_form->GetFormID() : 0; }

		template <class T>
		T* FormOf(FormID a_form)
		{
			return a_form ? RE::TESForm::LookupByID<T>(a_form) : nullptr;
		}

		std::string_view Text(const RE::BSFixedString& a_text) { return { a_text.c_str(), a_text.size() }; }

		template <class R>
		std::vector<std::int32_t> Ints(const std::vector<R>& a_values)
		{
			return { a_values.begin(), a_values.end() };
		}

		struct Errors final : CnP::API::IErrorSink
		{
			void Error(const char* a_text) noexcept override { text = a_text; }
			std::string text;
		};

		// ---- Reporting ----

		std::int32_t BeginReport(Tag*, RE::BSFixedString a_crime, RE::TESForm* a_victim, RE::TESFaction* a_jurisdiction)
		{
			return CoreIfRunning() ? static_cast<std::int32_t>(Runtime::Get().BeginReport(Text(a_crime), IdOf(a_victim), IdOf(a_jurisdiction))) : 0;
		}

		void SetFieldForm(Tag*, std::int32_t a_report, RE::BSFixedString a_field, RE::TESForm* a_value)
		{
			Runtime::Get().SetField(static_cast<std::uint32_t>(a_report), Text(a_field), static_cast<double>(IdOf(a_value)));
		}

		void SetFieldInt(Tag*, std::int32_t a_report, RE::BSFixedString a_field, std::int32_t a_value)
		{
			Runtime::Get().SetField(static_cast<std::uint32_t>(a_report), Text(a_field), static_cast<double>(a_value));
		}

		void SetFieldFloat(Tag*, std::int32_t a_report, RE::BSFixedString a_field, float a_value)
		{
			Runtime::Get().SetField(static_cast<std::uint32_t>(a_report), Text(a_field), static_cast<double>(a_value));
		}

		void SetFieldString(Tag*, std::int32_t a_report, RE::BSFixedString a_field, RE::BSFixedString a_value)
		{
			Runtime::Get().SetField(static_cast<std::uint32_t>(a_report), Text(a_field), std::string(Text(a_value)));
		}

		void SendReport(Tag*, std::int32_t a_report)
		{
			Runtime::Get().SendReport(static_cast<std::uint32_t>(a_report));
		}

		// ---- Pardons and punishments due ----

		void Pardon(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_name)
		{
			if (auto* core = CoreIfRunning()) {
				core->Pardon(IdOf(a_jurisdiction), Text(a_name));
			}
		}

		void PardonIncident(Tag*, std::int32_t a_incident)
		{
			if (auto* core = CoreIfRunning()) {
				core->PardonIncident(static_cast<std::uint32_t>(a_incident));
			}
		}

		void ClearPunishmentsDue(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_punishment)
		{
			if (auto* core = CoreIfRunning()) {
				core->ClearPunishmentsDue(IdOf(a_jurisdiction), Text(a_punishment));
			}
		}

		// ---- The law and the definitions ----

		std::string GetLaw(Tag*, RE::BSFixedString a_path)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetLaw(Text(a_path)) : std::string();
		}

		Strings ListLaw(Tag*, RE::BSFixedString a_path)
		{
			auto* core = CoreIfRunning();
			return core ? core->ListLaw(Text(a_path)) : Strings();
		}

		std::string SetLaw(Tag*, RE::BSFixedString a_path, RE::BSFixedString a_json)
		{
			auto* core = CoreIfRunning();
			return core ? core->SetLaw(Text(a_path), Text(a_json)) : std::string();
		}

		std::string PatchLaw(Tag*, RE::BSFixedString a_path, RE::BSFixedString a_patch)
		{
			auto* core = CoreIfRunning();
			return core ? core->PatchLaw(Text(a_path), Text(a_patch)) : std::string();
		}

		std::string ImportLaw(Tag*, RE::BSFixedString a_file, bool a_merge)
		{
			Errors errors;
			if (CoreIfRunning()) {
				Runtime::Get().GetApi().ImportLaw(a_file.c_str(), a_merge, &errors);
			}
			return errors.text;
		}

		std::string ExportLaw(Tag*, RE::BSFixedString a_file)
		{
			Errors errors;
			if (CoreIfRunning()) {
				Runtime::Get().GetApi().ExportLaw(a_file.c_str(), &errors);
			}
			return errors.text;
		}

		std::string GetDefinition(Tag*, RE::BSFixedString a_path)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetDefinition(Text(a_path)) : std::string();
		}

		Strings ListDefinitions(Tag*, RE::BSFixedString a_path)
		{
			auto* core = CoreIfRunning();
			return core ? core->ListDefinitions(Text(a_path)) : Strings();
		}

		// ---- Incidents and enforcement ----

		std::vector<std::int32_t> GetIncidents(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_name)
		{
			auto* core = CoreIfRunning();
			return core ? Ints(core->GetIncidents(IdOf(a_jurisdiction), Text(a_name))) : std::vector<std::int32_t>();
		}

		std::vector<std::int32_t> GetCharges(Tag*, RE::TESFaction* a_jurisdiction, RE::BSFixedString a_name)
		{
			auto* core = CoreIfRunning();
			return core ? Ints(core->GetCharges(IdOf(a_jurisdiction), Text(a_name))) : std::vector<std::int32_t>();
		}

		bool IsEnforcerWanted(Tag*, RE::Actor* a_npc)
		{
			auto* core = CoreIfRunning();
			return core && core->IsEnforcerWanted(IdOf(a_npc));
		}

		// ---- Encounters ----

		std::string RequestEncounter(Tag*, RE::Actor* a_npc)
		{
			auto* core = CoreIfRunning();
			return core ? core->RequestEncounter(IdOf(a_npc)) : std::string();
		}

		std::string GetRunningEncounter(Tag*)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetRunningEncounter() : std::string();
		}

		RE::Actor* GetEnforcer(Tag*, RE::BSFixedString a_encounter)
		{
			auto* core = CoreIfRunning();
			return core ? FormOf<RE::Actor>(core->GetEnforcer(Text(a_encounter))) : nullptr;
		}

		Strings GetResponses(Tag*, RE::BSFixedString a_encounter)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetResponses(Text(a_encounter)) : Strings();
		}

		bool ChooseResponse(Tag*, RE::BSFixedString a_encounter, RE::BSFixedString a_response)
		{
			auto* core = CoreIfRunning();
			return core && core->ChooseResponse(Text(a_encounter), Text(a_response));
		}

		void CancelEncounter(Tag*, RE::BSFixedString a_encounter)
		{
			if (auto* core = CoreIfRunning()) {
				core->CancelEncounter(Text(a_encounter));
			}
		}

		// ---- Custody ----

		bool SubmitTo(Tag*, RE::Actor* a_npc)
		{
			auto* core = CoreIfRunning();
			return core && core->SubmitTo(IdOf(a_npc));
		}

		std::string GetCustody(Tag*)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetCustody() : std::string();
		}

		void EndCustody(Tag*, RE::BSFixedString a_presenter)
		{
			if (auto* core = CoreIfRunning()) {
				core->EndCustody(Text(a_presenter));
			}
		}

		// ---- Sentencing ----

		Strings GetModifiers(Tag*)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetModifiers() : Strings();
		}

		std::int32_t GetSentence(Tag*, std::vector<std::string> a_modifiers)
		{
			auto* core = CoreIfRunning();
			return core ? static_cast<std::int32_t>(core->GetSentence(a_modifiers)) : 0;
		}

		Strings GetPunishments(Tag*, std::int32_t a_sentence)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetPunishments(static_cast<std::uint32_t>(a_sentence)) : Strings();
		}

		float GetSentenceValue(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment, RE::BSFixedString a_param)
		{
			auto* core = CoreIfRunning();
			return core ? static_cast<float>(core->GetSentenceValue(static_cast<std::uint32_t>(a_sentence), Text(a_punishment), Text(a_param))) : 0.0f;
		}

		bool MeetsRequirement(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment)
		{
			auto* core = CoreIfRunning();
			return core && core->MeetsRequirement(static_cast<std::uint32_t>(a_sentence), Text(a_punishment));
		}

		Strings GetConversions(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetConversions(static_cast<std::uint32_t>(a_sentence), Text(a_punishment)) : Strings();
		}

		std::int32_t Convert(Tag*, std::int32_t a_sentence, RE::BSFixedString a_punishment, RE::BSFixedString a_conversion, float a_amount)
		{
			auto* core = CoreIfRunning();
			return core ? static_cast<std::int32_t>(core->Convert(static_cast<std::uint32_t>(a_sentence), Text(a_punishment), Text(a_conversion), a_amount)) : 0;
		}

		std::int32_t GetSentenceCharges(Tag*, std::int32_t a_sentence)
		{
			auto* core = CoreIfRunning();
			return core ? static_cast<std::int32_t>(core->GetSentenceCharges(static_cast<std::uint32_t>(a_sentence))) : 0;
		}

		std::string GetChargeCrime(Tag*, std::int32_t a_sentence, std::int32_t a_charge)
		{
			auto* core = CoreIfRunning();
			return core && a_charge >= 0 ? core->GetChargeCrime(static_cast<std::uint32_t>(a_sentence), static_cast<std::size_t>(a_charge)) : std::string();
		}

		std::string GetChargeStatute(Tag*, std::int32_t a_sentence, std::int32_t a_charge)
		{
			auto* core = CoreIfRunning();
			return core && a_charge >= 0 ? core->GetChargeStatute(static_cast<std::uint32_t>(a_sentence), static_cast<std::size_t>(a_charge)) : std::string();
		}

		float GetChargeValue(Tag*, std::int32_t a_sentence, std::int32_t a_charge, RE::BSFixedString a_punishment, RE::BSFixedString a_param)
		{
			auto* core = CoreIfRunning();
			return core && a_charge >= 0 ? static_cast<float>(core->GetChargeValue(static_cast<std::uint32_t>(a_sentence), static_cast<std::size_t>(a_charge),
											   Text(a_punishment), Text(a_param)))
										 : 0.0f;
		}

		bool AcceptSentence(Tag*, std::int32_t a_sentence)
		{
			auto* core = CoreIfRunning();
			return core && core->AcceptSentence(static_cast<std::uint32_t>(a_sentence));
		}

		// ---- For handlers ----

		RE::TESFaction* GetJurisdiction(Tag*, RE::BSFixedString a_of)
		{
			auto* core = CoreIfRunning();
			return core ? FormOf<RE::TESFaction>(core->GetJurisdiction(Text(a_of))) : nullptr;
		}

		float GetParamFloat(Tag*, RE::BSFixedString a_of, RE::BSFixedString a_param)
		{
			auto* core = CoreIfRunning();
			return core ? static_cast<float>(core->GetParamFloat(Text(a_of), Text(a_param))) : 0.0f;
		}

		std::string GetParamString(Tag*, RE::BSFixedString a_of, RE::BSFixedString a_param)
		{
			auto* core = CoreIfRunning();
			return core ? core->GetParamString(Text(a_of), Text(a_param)) : std::string();
		}

		RE::TESForm* GetParamForm(Tag*, RE::BSFixedString a_of, RE::BSFixedString a_param)
		{
			auto* core = CoreIfRunning();
			return core ? FormOf<RE::TESForm>(core->GetParamForm(Text(a_of), Text(a_param))) : nullptr;
		}

		void PunishmentDone(Tag*, RE::BSFixedString a_punishment, bool a_success)
		{
			if (auto* core = CoreIfRunning()) {
				core->PunishmentDone(Text(a_punishment), a_success);
			}
		}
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
