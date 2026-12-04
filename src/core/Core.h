// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Definitions.h"
#include "core/Expression.h"
#include "core/Game.h"
#include "core/Law.h"
#include "core/State.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <mutex>

namespace cnp
{
	struct Report
	{
		Id crime;
		FormID victim = 0;
		FormID jurisdiction = 0;  // 0: the victim's crime faction
		Params fields;
	};

	struct CrimeGoldAnswer
	{
		double violent = 0.0;
		double nonviolent = 0.0;
		double Total() const { return violent + nonviolent; }
	};

	// The center: all crime state, and the law applied to it. No game dependency: it reaches the game through IGame.
	// Everything runs on the main thread, except where a function says otherwise.
	class Core final : public IExprHost
	{
	public:
		explicit Core(IGame& a_game);

		Definitions& GetDefinitions() { return _definitions; }
		const Definitions& GetDefinitions() const { return _definitions; }

		// ---- Lifecycle ----
		// A new game and a load check the definitions, the law and what the save has running. If anything fails, CnP stops for
		// the session: nothing is recorded or enforced, every call does nothing, and a save gets back what was loaded.
		void NewGame();                       // an empty law and no state; false from Stopped() if it runs
		Json Save() const;
		bool Load(const Json& a_saved, Problems& a_problems);  // a save without CnP's state is a new game
		bool Stopped() const { return _stopped; }
		const Problems& Errors() const { return _errors; }   // why it stopped
		// Queued reports, forgetting and sharing, timeouts and enforcement. Call on a game-time tick.
		void Update();

		// ---- The law ----
		const Json& LawSource() const { return _lawSource; }
		std::shared_ptr<const CompiledLaw> Law() const { return _law; }
		std::uint64_t LawVersion() const { return _lawVersion; }
		std::string GetLaw(std::string_view a_path) const;          // "" if there is nothing
		std::vector<std::string> ListLaw(std::string_view a_path) const;
		// These return "" when the change is accepted, otherwise the error; the law then stays as it was.
		std::string SetLaw(std::string_view a_path, std::string_view a_json);
		std::string PatchLaw(std::string_view a_path, std::string_view a_patch);
		std::string ImportLaw(const Json& a_file, bool a_merge);
		std::string ImportLawFile(const std::filesystem::path& a_file, bool a_merge);
		std::string ExportLawFile(const std::filesystem::path& a_file) const;

		// ---- Definitions: the same for the installed definitions ----
		std::string GetDefinition(std::string_view a_path) const;  // "" if there is nothing
		std::vector<std::string> ListDefinitions(std::string_view a_path) const;

		// A name of a crime, tag or statute: without a colon a tag; with one a crime if one is installed with that ID, otherwise a
		// statute. "" is everything.

		// ---- Crimes ----
		// Any thread. The ID is reserved now; the incident is recorded on the next update or flush.
		std::uint32_t QueueReport(Report a_report);
		std::uint32_t ReportNow(Report a_report);  // records it at once
		// Closes the jurisdiction's open incidents of a crime or tag, or charged under a statute ("": all of them). Punishments due stay due.
		void Pardon(FormID a_jurisdiction, std::string_view a_name);
		// Any thread: one incident, closed in every jurisdiction that knows of it. Queued with reports, so it never overtakes one.
		void PardonIncident(std::uint32_t a_incident);
		// Removes the jurisdiction's punishments due of a punishment ("": all of them). Incidents stay. Clearing the one being carried
		// out ends it: its handler is told, and CnP goes on with the next one due.
		void ClearPunishmentsDue(FormID a_jurisdiction, std::string_view a_punishment = {});

		void Flush();  // records queued reports and works out what follows

		// ---- Charges and enforcement ----
		const std::vector<Charge>& Charges(FormID a_jurisdiction) const;
		// The IDs of the open incidents the jurisdiction knows of, or charges (each once); with a name, those incidents(name) or charges(name)
		// counts.
		std::vector<std::uint32_t> GetIncidents(FormID a_jurisdiction, std::string_view a_name = {}) const;
		std::vector<std::uint32_t> GetCharges(FormID a_jurisdiction, std::string_view a_name = {}) const;
		bool IsEnforcerWanted(FormID a_npc) const;
		bool IsWaiting() const;
		std::vector<std::pair<FormID, const Rule*>> ApplyingRules() const;
		std::vector<FormID> KnownJurisdictions() const;
		const JurisdictionState* StateOf(FormID a_jurisdiction) const;
		const Incident* FindIncident(std::uint32_t a_id) const;
		const std::vector<RecordEntry>& CriminalRecord() const { return _record; }

		// ---- Encounters ----
		// The running encounter, the custody and the punishment being carried out are named by the ID of their definition: one of each
		// runs at a time. A call naming one that isn't running does nothing.
		Id RequestEncounter(FormID a_npc);  // the encounter begun; "" if none
		Id GetRunningEncounter() const;     // "" if none
		const Encounter* FindEncounter(std::string_view a_id) const;  // the running encounter, if it has this ID
		std::vector<Id> GetResponses(std::string_view a_encounter) const;
		bool ChooseResponse(std::string_view a_encounter, std::string_view a_response);
		void CancelEncounter(std::string_view a_encounter);
		// The NPC in the encounter's alias, which its mod may have changed since CnP filled it; 0 if the encounter isn't running.
		FormID GetEnforcer(std::string_view a_encounter) const;
		// The jurisdiction an NPC stands for: while an encounter runs, its jurisdiction; else that of the NPC's crime faction; 0 for none.
		FormID StandsFor(FormID a_npc) const;

		// ---- Custody ----
		bool SubmitTo(FormID a_npc);
		Id GetCustody() const;  // its presenter; "" if the player isn't in custody
		const std::optional<Custody>& CustodyState() const { return _custody; }
		void EndCustody(std::string_view a_presenter);

		// ---- Sentencing ----
		// During custody, for its jurisdiction; otherwise nothing or 0.
		std::vector<Id> GetModifiers() const;
		std::uint32_t GetSentence(const std::vector<Id>& a_modifiers);
		const Sentence* FindSentence(std::uint32_t a_id) const;
		std::vector<Id> GetPunishments(std::uint32_t a_sentence) const;
		double GetSentenceValue(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_param) const;
		bool MeetsRequirement(std::uint32_t a_sentence, std::string_view a_punishment) const;
		std::vector<Id> GetConversions(std::uint32_t a_sentence, std::string_view a_punishment) const;
		std::uint32_t Convert(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_conversion, double a_amount);
		std::size_t GetSentenceCharges(std::uint32_t a_sentence) const;  // charges are numbered from 0
		Id GetChargeCrime(std::uint32_t a_sentence, std::size_t a_charge) const;
		Id GetChargeStatute(std::uint32_t a_sentence, std::size_t a_charge) const;
		double GetChargeValue(std::uint32_t a_sentence, std::size_t a_charge, std::string_view a_punishment, std::string_view a_param) const;
		bool AcceptSentence(std::uint32_t a_sentence);

		// ---- Punishments ----
		// Of the running encounter, one of its responses, the custody's presenter or the punishment being carried out, by ID; 0 for any other.
		FormID GetJurisdiction(std::string_view a_of) const;
		Id CurrentPunishment() const;  // the punishment being carried out; "" if none
		const Due* FindDue(std::uint32_t a_punishment) const;
		// Params, by the definition ID of what they belong to: the running encounter, one of its responses, the presenter of the
		// custody, or the punishment being carried out. A punishment's are its accepted terms; the others are worked out now from
		// the law, an encounter's from the enforcement rule that began it (empty values once the law no longer has that rule).
		// A declared param nothing sets has its type's empty value. None for any other ID.
		double GetParamFloat(std::string_view a_of, std::string_view a_param) const;  // int and bool too
		std::string GetParamString(std::string_view a_of, std::string_view a_param) const;
		FormID GetParamForm(std::string_view a_of, std::string_view a_param) const;
		void PunishmentDone(std::string_view a_punishment, bool a_success);
		const std::optional<PunishmentStage>& GetStage() const { return _stage; }

		// ---- Events: each one CnP sends goes to the game and then to every observer, in the order they were added ----
		std::size_t Observe(std::function<void(const Event&)> a_observer);
		void Unobserve(std::size_t a_observer);

		// ---- The engine's questions: any thread ----
		CrimeGoldAnswer GetCrimeGold(FormID a_faction) const;

		// ---- The engine's jail, which is cnp:jail's (03 §3.4, §3.5) ----
		// The engine's crime functions that change crime gold or the jail do nothing when scripts call them. A mod ends a jail
		// punishment by clearing it (ClearPunishmentsDue).
		// A successful SetEscaping while a jail punishment of cnp:jail runs: it fails and stays due, and an incident of skyrim:jail_escape
		// is recorded. Otherwise nothing.
		void Escaped();
		// "May this guard arrest on sight?": no.
		bool MayArrestOnSight(FormID a_guard);

		// ---- IExprHost ----
		bool JurisdictionIs(FormID a_jurisdiction, std::string_view a_id) const override;
		bool NameIs(FormID a_jurisdiction, const IncidentView& a_view, bool a_charge, std::string_view a_name) const override;
		double CountOpen(FormID a_jurisdiction, std::string_view a_name, double a_days, bool a_byLearned) const override;
		double CountCharges(FormID a_jurisdiction, std::string_view a_name) const override;
		double CountRecord(std::string_view a_name, double a_withinDays, bool a_byReport, FormID a_only) const override;
		double DaysSince(FormID a_jurisdiction, std::string_view a_id) const override;
		bool Away(FormID a_jurisdiction) const override;
		double SentenceValue(const void* a_sentence, std::string_view a_punishment, std::string_view a_param) const override;

	private:
		// What a name of a crime, tag or statute is.
		enum class NameKind
		{
			kAll,  // ""
			kTag,
			kCrime,
			kStatute
		};

		std::uint32_t NextId() { return _nextId++; }
		double Now() const { return _game.Now(); }
		ExprContext Context(FormID a_jurisdiction) const;
		const std::vector<Id>& TagsOf(const Id& a_crime) const;
		IncidentView ViewOf(const Incident& a_incident, double a_learned) const;  // a_learned: when the jurisdiction learned of it
		IncidentView ViewOf(const Charge& a_charge) const;
		NameKind KindOf(std::string_view a_name) const;  // a_name in lower case
		bool ChargeIs(const Charge& a_charge, std::string_view a_name) const;
		bool IncidentIs(FormID a_jurisdiction, const Incident& a_incident, std::string_view a_name) const;  // statutes as its code matches

		void Reset();
		void Stop(Problems a_errors);
		void LogDefinitionReports();  // those not logged yet
		void CheckSaved(Problems& a_errors) const;
		std::string CommitLaw(Json a_candidate, std::string_view a_path);
		std::string Refused(std::string_view a_path, std::string a_report);  // logs a refused change of the law; returns the report
		void Record(const Report& a_report, std::uint32_t a_id);
		void ProcessQueue();
		void PardonNow(std::uint32_t a_incident);
		Params ParamsOf(std::string_view a_of) const;
		void Invalidate() const;
		void Refresh();
		void Forget(double a_days);
		void Share();
		// The jurisdiction learns of another incident, by a report or a share: the days of those under the same forget entry start again.
		void Learned(FormID a_jurisdiction, const Incident& a_incident);
		void DropUnknown();
		const ForgetEntry* ForgetEntryFor(const Jurisdiction& a_jurisdiction, const Incident& a_incident) const;
		std::vector<Charge> ComputeCharges(FormID a_jurisdiction) const;
		bool HasSomethingToSentence(FormID a_jurisdiction) const;
		void UpdateCrimeGold();
		CrimeGoldAnswer ComputeCrimeGold(FormID a_jurisdiction) const;
		void Send(EventType a_type, FormID a_jurisdiction, std::string a_text = {}, double a_number = 0.0, bool a_success = true);

		// Encounters
		void TryBegin();
		bool Begin(const Rule& a_rule, FormID a_jurisdiction, FormID a_npc);
		void EndEncounter(bool a_submitted);
		void CheckRunning();
		FormID EnforcerOfCustody() const;
		bool InCustodyOf(FormID a_jurisdiction) const;
		void EndCustodyNow();
		void CloseCustody();  // while in custody

		// Sentencing
		Params Merge(const Id& a_punishment, const Params& a_left, const Params& a_right) const;
		void Normalize(const Id& a_punishment, Params& a_params) const;
		Params EmptyParams(const Id& a_punishment) const;
		Params EvaluateTerms(const Id& a_punishment, const Terms& a_terms, const ExprContext& a_context) const;
		Params EvaluateTerms(const ParamDefs& a_declared, const Terms* a_terms, const ExprContext& a_context) const;  // no terms: empty values
		Params Merged(const Part& a_part) const;
		std::shared_ptr<Sentence> BuildSentence(FormID a_jurisdiction, const std::vector<Id>& a_modifiers) const;
		bool ModifierAvailable(const Modifier& a_modifier, FormID a_jurisdiction) const;
		std::vector<Id> AvailableModifiers(FormID a_jurisdiction) const;  // in custody or not
		const Sentence* InCustody(std::uint32_t a_sentence) const;        // the sentence, if its jurisdiction is in custody
		std::vector<Id> ConversionsOf(const Sentence& a_sentence, std::string_view a_punishment) const;
		std::shared_ptr<Sentence> ApplyConversion(const Sentence& a_sentence, std::string_view a_punishment, std::string_view a_conversion, double a_amount) const;
		bool IsCurrent(const Sentence& a_sentence) const;
		void Accept(const Sentence& a_sentence);
		Sentence* SentenceById(std::uint32_t a_id);
		const Sentence* SentenceById(std::uint32_t a_id) const;

		// Punishments
		void StartNextPunishment();
		void FinishPunishment(std::uint32_t a_due, bool a_success);  // the one being carried out
		// The punishment being carried out ended (1 done, 0 failed, -1 cleared): its handler and listeners are told.
		void PunishmentEnded(const Id& a_punishment, FormID a_jurisdiction, int a_outcome);
		void EndStage(bool a_done = true);
		Due* DueById(std::uint32_t a_id);
		bool HasHandler(const Id& a_punishment, std::string_view a_handler) const;
		const Due* RunningJail() const;  // the punishment being carried out, if its handler is cnp:jail

		IGame& _game;
		Definitions _definitions;

		Json _lawSource = Json::object();
		std::shared_ptr<const CompiledLaw> _law;
		std::uint64_t _lawVersion = 0;

		bool _stopped = false;
		Problems _errors;
		std::size_t _reportsLogged = 0;
		Json _loaded;  // what was loaded, saved again while stopped

		std::map<std::uint32_t, Incident> _incidents;
		std::map<FormID, JurisdictionState> _states;
		// During a pass of forgetting or sharing: what the jurisdictions knew before it, which `count` reads.
		const std::map<FormID, JurisdictionState>* _knownBefore = nullptr;
		std::vector<RecordEntry> _record;
		std::optional<Encounter> _encounter;
		std::optional<Custody> _custody;
		std::optional<PunishmentStage> _stage;
		std::map<std::uint32_t, std::shared_ptr<Sentence>> _sentences;
		double _lastUpdate = -1.0;
		std::atomic<std::uint32_t> _nextId{ 1 };

		// Queued from any thread, in order: reports, and pardons of one incident (no report).
		struct Queued
		{
			std::uint32_t id = 0;
			std::optional<Report> report;
		};
		mutable std::mutex _queueLock;
		std::vector<Queued> _queue;

		// Worked out again on each change.
		mutable std::map<FormID, std::vector<Charge>> _charges;
		std::string _applyingSignature;
		bool _wasWaiting = false;
		bool _refreshing = false;

		std::vector<std::pair<std::size_t, std::function<void(const Event&)>>> _observers;
		std::size_t _nextObserver = 1;

		// The engine's crime gold questions are answered from this.
		mutable std::mutex _goldLock;
		std::map<FormID, CrimeGoldAnswer> _gold;
	};
}
