; SPDX-License-Identifier: MIT
; Crime and Punishment's Papyrus API (docs/design/05-extension-api.md §2). Handlers receive the events OnCnPEncounter, OnCnPEncounterEnded,
; OnCnPCustody, OnCnPCustodyEnded, OnCnPPunishment and OnCnPPunishmentEnded on their quest's scripts; CnP's events come as SKSE mod events.

Scriptname CnP Hidden

; The running encounter, custody and the punishment being carried out are named by the ID of their definition, such as "guards:arrest",
; "guards:conversation" (the presenter of custody) or "labor:service": one of each runs at a time. A name of a crime, tag or statute is read as in the
; law.

; ---- Reporting a crime: the jurisdiction knows of it now ----
; Report sends a report without fields. Papyrus has no maps, so a report with fields is built in steps and then sent. Both return the
; incident's ID, or 0 if the crime isn't registered (no mod defines it, or the law turns it off), or the law has no jurisdiction for
; the crime faction: akJurisdiction, else the victim's.
int Function Report(string asCrime, Form akVictim = None, Faction akJurisdiction = None) global native
int Function BeginReport(string asCrime, Form akVictim = None, Faction akJurisdiction = None) global native
; Fields the crime doesn't declare are ignored; values take the declared type, so a `bool` field is set with SetFieldInt.
Function SetFieldForm(int aiIncident, string asField, Form akValue) global native
Function SetFieldInt(int aiIncident, string asField, int aiValue) global native
Function SetFieldFloat(int aiIncident, string asField, float afValue) global native
Function SetFieldString(int aiIncident, string asField, string asValue) global native
Function SendReport(int aiIncident) global native

; ---- Pardons and punishments due ----
Function Pardon(Faction akJurisdiction, string asName = "") global native     ; incidents of a crime, tag or statute; "" = every incident it knows of
; One incident, by the ID its report returned: closed in every jurisdiction that knows of it. Nothing once it is sentenced.
; Queued with reports, so it never overtakes a report still waiting.
Function PardonIncident(int aiIncident) global native
; "" = all of them. Clearing the punishment being carried out ends it, and CnP goes on with the next.
Function ClearPunishmentsDue(Faction akJurisdiction, string asPunishment = "") global native

; ---- The law ----
; A path is a JSON Pointer into the law, such as "/jurisdictions/skyrim:whiterun"; "" is the whole law.
string Function GetLaw(string asPath = "") global native                ; that part as JSON, "" if there is nothing
string[] Function ListLaw(string asPath = "") global native             ; the names in that part
; These return "" on success, otherwise the error; a change that fails leaves the law as it was.
string Function SetLaw(string asPath, string asJson) global native      ; replaces that part; "null" removes it; missing objects on the way are created
string Function PatchLaw(string asPath, string asPatch) global native   ; merges a JSON Merge Patch into that part
string Function ImportLaw(string asFile, bool abMerge = false) global native   ; Laws/<asFile>.json: replaces the law, or is merged into it
string Function ExportLaw(string asFile) global native                  ; writes the law to Laws/<asFile>.json

; ---- Definitions ----
; The same for the installed definitions, such as "/encounters/guards:arrest/responses/guards:bribe/label".
string Function GetDefinition(string asPath = "") global native
string[] Function ListDefinitions(string asPath = "") global native

; ---- Incidents and enforcement ----
; The IDs of the open incidents the jurisdiction knows of; with a crime, tag or statute, those `incidents(name)` counts.
int[] Function GetIncidents(Faction akJurisdiction, string asName = "") global native
; The IDs of the open incidents the jurisdiction charges, each once; with a crime, tag or statute, those of the charges `charges(name)` counts.
int[] Function GetCharges(Faction akJurisdiction, string asName = "") global native
bool Function IsEnforcerWanted(Actor akNpc) global native                 ; true if an enforcement rule that applies now names this NPC by the `faction` and `keyword` of its `who` (its `conditions` aren't checked); false while enforcement waits

; ---- Encounters ----
; Asks CnP to begin an encounter with this NPC now, for example when the player talks to a guard. Returns the encounter begun, or "" if no
; enforcement rule that applies picks the NPC, or enforcement waits. Here the NPC may be in combat or in a scene.
string Function RequestEncounter(Actor akNpc) global native
string Function GetRunningEncounter() global native                       ; "" if none
Actor Function GetEnforcer(string asEncounter) global native               ; the NPC in its enforcer alias
string[] Function GetResponses(string asEncounter) global native           ; those that can be used now
bool Function ChooseResponse(string asEncounter, string asResponse) global native   ; false if it can't be used now; otherwise logged
; How an encounter ends is said by the code that carries out the response:
;   custody: SubmitTo(an NPC), below.
;   without custody, the charges stay: CancelEncounter.
;   nothing settled, the player chooses again: no call.
Function CancelEncounter(string asEncounter) global native

; ---- Custody ----
; The player submits to this NPC, in an encounter or outside one: the one way into custody, of the jurisdiction the NPC stands for. A running
; encounter ends, the presenter's enforcer alias gets the NPC, and sentencing begins. False, and nothing happens, if that jurisdiction has nothing
; to sentence (no charge and no punishment due), the NPC stands for no jurisdiction, or the player is already in custody or being punished.
bool Function SubmitTo(Actor akNpc) global native
string Function GetCustody() global native                                ; its presenter; "" if the player isn't in custody
; For the presenter: custody is over without a sentence, such as when the player got away.
Function EndCustody(string asPresenter) global native

; ---- Sentencing ----
; During custody only; otherwise these return 0, nothing or false. A presenter can ask any number of times, with different
; modifiers and conversions. Labels are read with GetLaw, as JSON strings, such as "/modifiers/vanilla:guild_influence/label" or
; "/punishments/skyrim:fine/conversions/serve/label".
string[] Function GetModifiers() global native      ; available now
int Function GetSentence() global native             ; 0 if there is nothing to sentence
; The sentence with this modifier as well, as a new sentence; 0 if the modifier isn't available now. Modifiers apply before conversions: 0
; too if a conversion the sentence has can't be made again with it, such as one of a punishment the modifier removes.
int Function ApplyModifier(int aiSentence, string asModifier) global native
string[] Function GetPunishments(int aiSentence) global native
float Function GetSentenceValue(int aiSentence, string asPunishment, string asParam) global native
bool Function MeetsRequirement(int aiSentence, string asPunishment) global native       ; its `requires`, e.g. enough gold for the fine
string[] Function GetConversions(int aiSentence, string asPunishment) global native     ; available now
; The sentence with this conversion, as a new sentence; 0 if it isn't available. afAmount is how much of the conversion's `partial` parameter to
; convert, such as 2 days; 0, or more than there is, converts all. Without `partial`, all is converted.
int Function Convert(int aiSentence, string asPunishment, string asConversion, float afAmount = 0.0) global native
int Function GetSentenceCharges(int aiSentence) global native             ; how many; charges are numbered from 0
string Function GetChargeCrime(int aiSentence, int aiCharge) global native
string Function GetChargeStatute(int aiSentence, int aiCharge) global native
float Function GetChargeValue(int aiSentence, int aiCharge, string asPunishment, string asParam) global native   ; after modifiers that match charges
; False when out of date: the law, a charge, a value or the punishments due changed, a chosen modifier stopped being available, or the custody it
; was asked in ended. Ask again.
bool Function AcceptSentence(int aiSentence) global native

; ---- For handlers ----
; By ID: the running encounter, the custody's presenter, or the punishment being carried out.
Faction Function GetJurisdiction(string asOf) global native
; The params of those, or of one of the running encounter's responses. Those of a punishment are the accepted terms; the others are worked out now
; from the law. The empty value if none of these has that ID.
; `int` and `bool` params are read with GetParamFloat.
float Function GetParamFloat(string asOf, string asParam) global native
string Function GetParamString(string asOf, string asParam) global native
Form Function GetParamForm(string asOf, string asParam) global native
Function PunishmentDone(string asPunishment, bool abSuccess) global native
