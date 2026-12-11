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

	// Main thread only, except where a function says otherwise.
	class Core final : public IExprHost
	{
	public:
		explicit Core(IGame& a_game);

		Definitions& GetDefinitions() { return _definitions; }
		const Definitions& GetDefinitions() const { return _definitions; }

		// NewGame and Load check the definitions, the law and what the save has running. If anything fails, CnP stops for the
		// session: every call does nothing, and Save gives back what was loaded.
		void NewGame();
		Json Save() const;
		bool Load(const Json& a_saved, Problems& a_problems);  // a save without CnP's state is a new game
		bool Stopped() const { return _stopped; }
		// What fails when the game starts, such as an address of the engine that this version of the game lacks: NewGame and Load stop with it.
		void FailAtStart(Problems a_errors) { _startErrors = std::move(a_errors); }
		// Shadow mode: incidents are recorded and charged, but no encounter or custody begins.
		void SetShadow(bool a_shadow) { _shadow = a_shadow; }
		bool Shadow() const { return _shadow; }
		const Problems& Errors() const { return _errors; }
		// Problems as the player reads them, in the game's language; and as the log has them, in English with what libraries said.
		std::string Say(const Problems& a_problems) const;
		std::string Logged(const Problems& a_problems) const;
		// Call on each game-time tick.
		void Update();

		const Json& LawSource() const { return _lawSource; }
		std::shared_ptr<const CompiledLaw> Law() const { return _law; }
		std::uint64_t LawVersion() const { return _lawVersion; }
		std::string GetLaw(std::string_view a_path) const;  // "" if there is nothing
		std::vector<std::string> ListLaw(std::string_view a_path) const;
		// "" when the change is accepted, otherwise the error, and the law stays as it was.
		std::string SetLaw(std::string_view a_path, std::string_view a_json);
		std::string PatchLaw(std::string_view a_path, std::string_view a_patch);
		std::string ImportLaw(const Json& a_file, bool a_merge);
		std::string ImportLawFile(const std::filesystem::path& a_file, bool a_merge);
		std::string ExportLawFile(const std::filesystem::path& a_file) const;

		std::string GetDefinition(std::string_view a_path) const;  // "" if there is nothing

		std::vector<std::string> ListDefinitions(std::string_view a_path) const;

		// Any thread: 0 if the crime isn't registered or the law has no jurisdiction for the report's crime faction. The ID is reserved now; the
		// incident is recorded at the next Update or Flush, if its crime is still registered and the law still has the jurisdiction then.
		std::uint32_t QueueReport(Report a_report);
		// Any thread: whether the crime is registered, so that its reports are taken: a mod defines it, and the law doesn't turn it off.
		bool Registered(std::string_view a_crime) const;
		// Any thread: the crime faction a report is made to: the one it names, else its victim's.
		FormID MadeTo(const Report& a_report) const;
		// Any thread: an ID for a report built in steps, 0 if the crime isn't registered or the law has no jurisdiction for the crime faction
		// it is made to; QueueReport(id, report) sends it.
		std::uint32_t ReserveReport(std::string_view a_crime, FormID a_jurisdiction);
		void QueueReport(std::uint32_t a_id, Report a_report);
		std::uint32_t ReportNow(const Report& a_report);  // main thread: 0 if the report isn't taken
		// Closes the open incidents of a crime, tag or statute ("": all). Punishments due stay due.
		void Pardon(FormID a_jurisdiction, std::string_view a_name);
		// Any thread: closes the incident in every jurisdiction. Queued with reports, so it never overtakes one.
		void PardonIncident(std::uint32_t a_incident);
		// Any thread: the game has deleted a form created in play, and gives its ID to the forms it creates later. From then on, what named the form
		// names none. Queued with reports, so that one naming the form before it was deleted names none too.
		void FormDeleted(FormID a_form);
		// "": all. Incidents stay. Clearing the punishment being carried out ends it, and the next one due starts.
		void ClearPunishmentsDue(FormID a_jurisdiction, std::string_view a_punishment = {});

		void Flush();

		const std::vector<Charge>& Charges(FormID a_jurisdiction) const;
		// Each ID once; with a name, those that incidents(name) or charges(name) count.
		std::vector<std::uint32_t> GetIncidents(FormID a_jurisdiction, std::string_view a_name = {}) const;
		std::vector<std::uint32_t> GetCharges(FormID a_jurisdiction, std::string_view a_name = {}) const;
		bool IsEnforcerWanted(FormID a_npc) const;
		bool IsWaiting() const;
		std::vector<std::pair<FormID, const Rule*>> ApplyingRules() const;
		std::vector<FormID> KnownJurisdictions() const;
		const JurisdictionState* StateOf(FormID a_jurisdiction) const;
		const Incident* FindIncident(std::uint32_t a_id) const;
		const std::vector<RecordEntry>& CriminalRecord() const { return _record; }

		// The running encounter, the custody and the punishment being carried out are named by their definition's ID: one of each
		// runs at a time. A call naming one that isn't running does nothing.
		Id RequestEncounter(FormID a_npc);  // "" if none began
		Id GetRunningEncounter() const;     // "" if none
		const Encounter* FindEncounter(std::string_view a_id) const;
		std::vector<Id> GetResponses(std::string_view a_encounter) const;
		bool ChooseResponse(std::string_view a_encounter, std::string_view a_response);
		void CancelEncounter(std::string_view a_encounter);
		// The NPC in the encounter's alias, which its mod may have changed since CnP filled it.
		FormID GetEnforcer(std::string_view a_encounter) const;
		// While an encounter runs, its jurisdiction; otherwise that of the NPC's crime faction; 0 for none.
		FormID StandsFor(FormID a_npc) const;

		bool SubmitTo(FormID a_npc);
		Id GetCustody() const;  // the presenter; "" if the player isn't in custody
		const std::optional<Custody>& CustodyState() const { return _custody; }
		void EndCustody(std::string_view a_presenter);

		// During custody, for its jurisdiction; otherwise nothing or 0.
		std::vector<Id> GetModifiers() const;
		std::uint32_t GetSentence();
		// A new sentence: a_sentence with the modifier as well; 0 if the modifier isn't available.
		std::uint32_t ApplyModifier(std::uint32_t a_sentence, std::string_view a_modifier);
		const Sentence* FindSentence(std::uint32_t a_id) const;
		std::vector<Id> GetPunishments(std::uint32_t a_sentence) const;
		double GetSentenceValue(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_param) const;
		bool MeetsRequirement(std::uint32_t a_sentence, std::string_view a_punishment) const;
		std::vector<Id> GetConversions(std::uint32_t a_sentence, std::string_view a_punishment) const;
		std::uint32_t Convert(std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_conversion, double a_amount);
		std::size_t GetSentenceCharges(std::uint32_t a_sentence) const;
		Id GetChargeCrime(std::uint32_t a_sentence, std::size_t a_charge) const;
		Id GetChargeStatute(std::uint32_t a_sentence, std::size_t a_charge) const;
		double GetChargeValue(std::uint32_t a_sentence, std::size_t a_charge, std::string_view a_punishment, std::string_view a_param) const;
		bool AcceptSentence(std::uint32_t a_sentence);

		// Of the running encounter, one of its responses, the custody's presenter or the punishment being carried out; 0 for any other.
		FormID GetJurisdiction(std::string_view a_of) const;
		Id CurrentPunishment() const;  // "" if none
		const Due* FindDue(std::uint32_t a_punishment) const;
		// Params of what GetJurisdiction names. A punishment's are its accepted terms; the others are worked out now from the law, an
		// encounter's from the enforcement rule that began it while the law still has it. A param nothing sets has its type's empty value.
		double GetParamFloat(std::string_view a_of, std::string_view a_param) const;  // int and bool too
		std::string GetParamString(std::string_view a_of, std::string_view a_param) const;
		FormID GetParamForm(std::string_view a_of, std::string_view a_param) const;
		void PunishmentDone(std::string_view a_punishment, bool a_success);
		const std::optional<PunishmentStage>& GetStage() const { return _stage; }

		// Each event goes to the game, then to the observers in the order they were added.
		std::size_t Observe(std::function<void(const Event&)> a_observer);
		void Unobserve(std::size_t a_observer);

		// Any thread. A report counts at once: until the main thread has recorded it, its jurisdiction reads as wanted, as the engine's bounty does
		// as soon as the engine reports a crime.
		CrimeGoldAnswer GetCrimeGold(FormID a_faction) const;

		// The engine's crime functions that scripts call, and its jail.
		// The player escaped from the engine's jail of this faction, whoever started it: skyrim:jail_escape is recorded there, and a jail
		// punishment of cnp:jail fails and stays due.
		void Escaped(FormID a_prisonFaction);
		// A script cleared the faction's crime gold or its prison: its jurisdiction is pardoned, and its punishments due are cleared.
		void ClearedByScript(FormID a_faction);

		bool JurisdictionIs(FormID a_jurisdiction, std::string_view a_id) const override;
		bool NameIs(FormID a_jurisdiction, const IncidentView& a_view, bool a_charge, std::string_view a_name) const override;
		double CountOpen(FormID a_jurisdiction, std::string_view a_name, double a_days, bool a_byLearned) const override;
		double CountCharges(FormID a_jurisdiction, std::string_view a_name) const override;
		double CountRecord(std::string_view a_name, double a_withinDays, bool a_byReport, FormID a_only) const override;
		double DaysSince(FormID a_jurisdiction, std::string_view a_id) const override;
		bool Away(FormID a_jurisdiction) const override;
		double SentenceValue(const void* a_sentence, std::string_view a_punishment, std::string_view a_param) const override;

	private:
		enum class NameKind
		{
			kAll,  // ""
			kTag,
			kCrime,
			kStatute
		};

		std::uint32_t NextId() { return _nextId++; }
		std::uint32_t Keep(std::shared_ptr<Sentence> a_sentence);  // gives it its ID
		double Now() const { return _game.Now(); }
		ExprContext Context(FormID a_jurisdiction) const;
		const std::vector<Id>& TagsOf(const Id& a_crime) const;
		IncidentView ViewOf(const Incident& a_incident, double a_learned) const;
		IncidentView ViewOf(const Charge& a_charge) const;
		NameKind KindOf(std::string_view a_lowerName) const;
		bool ChargeIs(const Charge& a_charge, std::string_view a_name) const;
		bool IncidentIs(FormID a_jurisdiction, const Incident& a_incident, std::string_view a_name) const;

		void Reset();
		void Stop(Problems a_errors);
		void LogNewDefinitionReports();
		void CheckSaved(Problems& a_errors) const;
		Problems CheckStart() const;  // what fails at start, and the definitions' check
		std::string CommitLaw(Json a_candidate, std::string_view a_path);
		std::string Refused(std::string_view a_path, const Problems& a_problems);  // logs them, and returns them as the player reads them
		std::string StoppedText() const;
		bool Record(const Report& a_report, std::uint32_t a_id);  // false if the law has no jurisdiction for its crime faction
		void ProcessQueue();
		// Any thread: counts a report in its jurisdiction's crime gold until it is recorded, where the law has the jurisdiction; whether it did.
		bool CountReport(FormID a_jurisdiction);
		void PardonNow(std::uint32_t a_incident);
		void ClearForm(FormID a_form);
		bool IsFormField(const Id& a_crime, std::string_view a_field) const;
		bool IsFormParam(const Id& a_punishment, std::string_view a_param) const;
		Params ParamsOf(std::string_view a_of) const;
		void Invalidate() const;
		void Refresh();
		void Forget(double a_days);
		void Share();
		// By a report or a share: the days counted toward forgetting the incidents under the same forget entry start again.
		void Learned(FormID a_jurisdiction, const Incident& a_incident);
		void DropUnknown();
		// Only the law's jurisdictions hold crimes: a crime faction the law gives none loses what it knows, its punishments due and its log.
		void DropWithoutJurisdiction();
		const ForgetEntry* ForgetEntryFor(const Jurisdiction& a_jurisdiction, const Incident& a_incident) const;
		std::vector<Charge> ComputeCharges(FormID a_jurisdiction) const;
		bool HasSomethingToSentence(FormID a_jurisdiction) const;
		void UpdateCrimeGold();
		CrimeGoldAnswer ComputeCrimeGold(FormID a_jurisdiction) const;
		void Send(EventType a_type, FormID a_jurisdiction, std::string a_text = {}, double a_number = 0.0, bool a_success = true);

		void TryBegin();
		bool Begin(const Rule& a_rule, FormID a_jurisdiction, FormID a_npc);
		void EndEncounter(bool a_submitted);
		void CheckRunning();
		FormID EnforcerOfCustody() const;
		bool InCustodyOf(FormID a_jurisdiction) const;
		void EndCustodyNow();
		void CloseCustody();  // while in custody

		Params Merge(const Id& a_punishment, const Params& a_left, const Params& a_right) const;
		void Normalize(const Id& a_punishment, Params& a_params) const;
		Params EmptyParams(const Id& a_punishment) const;
		Params EvaluateTerms(const Id& a_punishment, const Terms& a_terms, const ExprContext& a_context) const;
		Params EvaluateTerms(const ParamDefs& a_declared, const Terms* a_terms, const ExprContext& a_context) const;  // no terms: empty values
		Params Merged(const Part& a_part) const;
		std::shared_ptr<Sentence> BuildSentence(FormID a_jurisdiction, const std::vector<Id>& a_modifiers) const;
		bool ModifierAvailable(const Modifier& a_modifier, FormID a_jurisdiction) const;
		std::vector<Id> AvailableModifiers(FormID a_jurisdiction) const;
		const Sentence* SentenceInCustody(std::uint32_t a_sentence) const;
		std::vector<Id> ConversionsOf(const Sentence& a_sentence, std::string_view a_punishment) const;
		std::shared_ptr<Sentence> ApplyConversion(const Sentence& a_sentence, std::string_view a_punishment, std::string_view a_conversion, double a_amount) const;
		bool IsCurrent(const Sentence& a_sentence) const;
		void Accept(const Sentence& a_sentence);
		Sentence* SentenceById(std::uint32_t a_id);
		const Sentence* SentenceById(std::uint32_t a_id) const;

		void StartNextPunishment();
		void FinishRunningPunishment(std::uint32_t a_due, bool a_success);
		enum class PunishmentOutcome
		{
			kCleared = -1,
			kFailed = 0,
			kDone = 1
		};
		void PunishmentEnded(const Id& a_punishment, FormID a_jurisdiction, PunishmentOutcome a_outcome);
		void EndStage(bool a_done = true);
		Due* DueById(std::uint32_t a_id);
		bool HasHandler(const Id& a_punishment, std::string_view a_handler) const;
		const Due* RunningJail() const;  // the punishment being carried out, if cnp:jail handles it
		// Puts the law in force, and registers the installed crimes it doesn't turn off.
		void InForce(std::shared_ptr<const CompiledLaw> a_law);

		IGame& _game;
		Definitions _definitions;

		Json _lawSource = Json::object();
		std::shared_ptr<const CompiledLaw> _law;
		std::atomic<std::shared_ptr<const std::set<Id>>> _registered;    // the registered crimes, which reports read on any thread
		std::atomic<std::shared_ptr<const CompiledLaw>> _lawForReports;  // the law in force, which reports read on any thread
		std::uint64_t _lawVersion = 0;

		bool _stopped = false;
		bool _shadow = false;
		Problems _errors;
		Problems _startErrors;
		std::size_t _reportsLogged = 0;
		Json _loaded;  // saved again while stopped

		std::map<std::uint32_t, Incident> _incidents;
		std::map<FormID, JurisdictionState> _states;
		// The jurisdictions left knowing nothing by forgetting or a pardon: Refresh clears their logs once what ran for them has ended.
		std::set<FormID> _logsToClear;
		// During a pass of forgetting or sharing: what the jurisdictions knew before it, which `count` reads.
		const std::map<FormID, JurisdictionState>* _knownBefore = nullptr;
		std::vector<RecordEntry> _record;
		std::optional<Encounter> _encounter;
		std::optional<Custody> _custody;
		std::optional<PunishmentStage> _stage;
		std::map<std::uint32_t, std::shared_ptr<Sentence>> _sentences;
		double _lastUpdate = -1.0;
		std::atomic<std::uint32_t> _nextId{ 1 };

		// From any thread, in order: a report; without one, the pardon of the incident `id`, or a form the game deleted.
		struct Queued
		{
			std::uint32_t id = 0;
			std::optional<Report> report;
			bool counted = false;  // in _reported
			FormID deleted = 0;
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

		// Read by GetCrimeGold from any thread: the answers, and the reports queued for a jurisdiction that the answers don't include yet.
		mutable std::mutex _goldLock;
		std::map<FormID, CrimeGoldAnswer> _gold;
		std::map<FormID, std::size_t> _reported;
		std::vector<FormID> _recorded;  // on the main thread: the counted reports recorded since the answers were last worked out
	};
}
