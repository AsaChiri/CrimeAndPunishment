# 05 — Extension API (sketch)

Signatures are illustrative until they are frozen at M5. † marks what still needs a [test in game](03-engine-integration.md#7-tests-in-game).

## 1. Which surface to use

| I want to… | Use |
| --- | --- |
| add or change crimes, laws, awareness, enforcement, responses, modifiers, conversions | JSON |
| let the player adjust something | a setting in JSON, shown in CnP's menu; or your own menu and `SetFact` |
| change rules when the world changes | JSON amendments with facts, or `Amend` |
| report a crime, pardon | Papyrus or C++ |
| carry out a measure, response or punishment | a handler in Papyrus or C++, or a built-in one named in JSON |
| present an encounter or sentencing | a presenter in Papyrus or C++ |
| add a line to Vanilla's guard conversation | a topic in your plugin that calls CnP, injected with DDR |
| give laws a new calculation | a C++ function |
| react when something happens | Story Manager, SKSE mod event, or C++ listener |

## 2. Papyrus

```papyrus
Scriptname CnP Hidden

; ---- Reporting a crime: the jurisdiction knows of it now ----
; Papyrus has no maps, so a report is built in steps and then sent. Its ID is the incident's ID.
int Function BeginReport(string asCrime, Form akVictim = None, Faction akJurisdiction = None) global native
Function SetFieldForm(int aiIncident, string asField, Form akValue) global native
Function SetFieldInt(int aiIncident, string asField, int aiValue) global native
Function SetFieldFloat(int aiIncident, string asField, float afValue) global native
Function SetFieldString(int aiIncident, string asField, string asValue) global native
Function Submit(int aiIncident) global native
Function Pardon(Faction akJurisdiction, string asCrimeOrTag = "") global native      ; "" = everything

; ---- Facts, settings included ----
Function SetFact(string asFact, float afValue) global native
float Function GetFact(string asFact) global native

; ---- Changing the rules ----
; akOwner is any form of your plugin; akOwner + asKey identify the amendment. The same pair replaces it. asTarget "" patches everything.
; Returns "" when accepted, otherwise the error.
string Function Amend(Form akOwner, string asKey, string asTarget, string asPatchJson, int aiPriority = 0) global native
bool Function RemoveAmendment(Form akOwner, string asKey) global native

; ---- Charges and measures ----
int Function CountCharges(Faction akJurisdiction, string asCrimeOrTag = "") global native
float Function GetOwed(Faction akJurisdiction, string asPunishment, string asParam) global native
bool Function IsMeasureActive(Faction akJurisdiction, string asMeasureType) global native
Function ReportSighting(Actor akEnforcer, Faction akJurisdiction) global native      ; your enforcer saw the player; forgetting starts again

; ---- Encounters ----
int Function OpenEncounter(Actor akEnforcer, Faction akJurisdiction, string asEncounter = "") global native   ; 0 if nothing is charged
int Function GetOpenEncounter() global native                             ; 0 if none
string Function GetEncounterState(int aiEncounter) global native          ; open, responding, custody, averted, sentenced, undecided
Actor Function GetEnforcer(int aiEncounter) global native
string[] Function GetResponses(int aiEncounter) global native             ; available now
string Function GetResponseLabel(int aiEncounter, string asResponse) global native
float Function GetResponseValue(int aiEncounter, string asResponse, string asParam) global native
Function ChooseResponse(int aiEncounter, string asResponse) global native
Function ResponseDone(int aiEncounter, string asResponse, bool abSuccess) global native
Function CloseEncounter(int aiEncounter) global native                    ; undecided

; ---- Sentencing ----
; Ask as often as you like, with different modifiers and conversions.
string[] Function GetModifiers(Faction akJurisdiction) global native      ; available now
string Function GetModifierLabel(string asModifier) global native
int Function GetSentence(Faction akJurisdiction, string[] asModifiers) global native  ; 0 if there is nothing to sentence
string[] Function GetPunishments(int aiSentence) global native
float Function GetSentenceValue(int aiSentence, string asPunishment, string asParam) global native
bool Function CanCarryOut(int aiSentence, string asPunishment) global native            ; e.g. enough gold for the fine
string[] Function GetConversions(int aiSentence, string asPunishment) global native     ; available now
string Function GetConversionLabel(string asPunishment, string asConversion) global native
; The sentence with this conversion, as a new sentence. afAmount is the part to convert; 0 = all.
int Function Convert(int aiSentence, string asPunishment, string asConversion, float afAmount = 0.0) global native
int Function GetSentenceCharges(int aiSentence) global native             ; how many
string Function GetChargeCrime(int aiSentence, int aiCharge) global native
string Function GetChargeLaw(int aiSentence, int aiCharge) global native
float Function GetChargeValue(int aiSentence, int aiCharge, string asPunishment, string asParam) global native
string Function GetTitle(string asId) global native                       ; of a crime, law or punishment
string Function GetSentenceText(int aiSentence) global native              ; ready-made summary
bool Function AcceptSentence(int aiSentence) global native                ; false: out of date, ask again

; ---- For handlers ----
Faction Function GetJurisdiction(int aiId) global native                  ; of an encounter, sentence, measure or punishment
float Function GetParamFloat(int aiId, string asParam) global native      ; of a measure or punishment
string Function GetParamString(int aiId, string asParam) global native
Form Function GetParamForm(int aiId, string asParam) global native
Function PunishmentDone(int aiPunishment, bool abSuccess) global native
```

Calls on something that has ended do nothing. A sentence ID is valid until a game is loaded.

### Handlers and presenters

A definition names a running quest, as in `"handler": "Duels.esp|0x800"`, and CnP sends events to the scripts on it †.

| Named by | Event on your script | You then |
| --- | --- | --- |
| a measure | `OnCnPMeasure(int aiMeasure, string asMeasureType, bool abActive)`, again when its parameters change | carry it out or stop |
| a response | `OnCnPResponse(int aiEncounter, string asResponse)` | carry it out, call `ResponseDone` |
| a punishment | `OnCnPPunishment(int aiPunishment, string asPunishment)` | carry it out, call `PunishmentDone` |
| an encounter, as presenter | `OnCnPEncounter(int aiEncounter)` | ask for the responses, present, call `ChooseResponse` |
| a jurisdiction, for sentencing | `OnCnPSentencing(Faction akJurisdiction, int aiEncounter)` | ask for modifiers, sentence and conversions, present, call `AcceptSentence` |

### Events

Scripts listen with SKSE's `RegisterForModEvent`. The sender is the jurisdiction's faction. The Story Manager gets the same events as script events, with CnP's keywords of the
same names, so a quest can react without a script †.

| Event | Text argument |
| --- | --- |
| `CnP_IncidentRecorded` | crime |
| `CnP_MeasureStarted`, `CnP_MeasureEnded` | measure type |
| `CnP_EncounterChanged` | state |
| `CnP_SentenceAccepted` | — |
| `CnP_PunishmentDone` | punishment |
| `CnP_SentenceDone` | — (all its punishments are done or failed) |
| `CnP_RulesChanged` | — (no sender) |

## 3. Papyrus examples

A crime, once a Justiciar has seen it:

```papyrus
int incident = CnP.BeginReport("talos:worship", None, ThalmorFaction)
CnP.SetFieldForm(incident, "shrine", akShrine)
CnP.Submit(incident)
```

The jarl doubles every theft fine until you apologize:

```papyrus
string error = CnP.Amend(self, "angry", "codes/realism:whiterun", \
    "{\"laws\":{\"realism:theft\":{\"punishments\":{\"fine\":{\"params\":{\"gold\":\"=2 * let.base\"}}}}}}")
; later
CnP.RemoveAmendment(self, "angry")
```

A duel as a response:

```papyrus
; Fragment of the mod's own line in the guard conversation.
CnP.ChooseResponse(CnP.GetOpenEncounter(), "duel")

; On the quest named as handler.
Event OnCnPResponse(int aiEncounter, string asResponse)
    CnP.ResponseDone(aiEncounter, asResponse, FightDuel(CnP.GetEnforcer(aiEncounter)))
EndEvent
```

Labor as a punishment:

```papyrus
Event OnCnPPunishment(int aiPunishment, string asPunishment)
    Work(CnP.GetParamFloat(aiPunishment, "days"), CnP.GetJurisdiction(aiPunishment))
    CnP.PunishmentDone(aiPunishment, true)
EndEvent
```

A courtroom:

```papyrus
Event OnCnPSentencing(Faction akJurisdiction, int aiEncounter)
    WalkToCourt(CnP.GetEnforcer(aiEncounter))

    ; This mod decides which of the available modifiers to grant.
    string[] granted = HearPleas(CnP.GetModifiers(akJurisdiction))

    bool done = false
    while !done && CnP.GetEncounterState(aiEncounter) == "custody"
        int sentence = CnP.GetSentence(akJurisdiction, granted)
        ReadVerdict(sentence)
        if PlayerWantsToServe(CnP.GetConversions(sentence, "skyrim:fine"))
            sentence = CnP.Convert(sentence, "skyrim:fine", "serve")
        endif
        done = CnP.AcceptSentence(sentence)
    endwhile
    ClearCourt()
EndEvent
```

## 4. C++

A single MIT-licensed header. Game types are forward-declared and forms are passed as IDs, so it works with any CommonLib fork. Versioned pure-virtual interfaces that only
grow; no STL types, exceptions or ownership transfer across the boundary.

```cpp
namespace CnP::API
{
    using FormID = std::uint32_t;
    using ID     = std::uint32_t;

    // ---- Implemented by mods ---- (resumed: the save was loaded while it was open)
    class IFunction  { public: virtual double Call(const IArgs&, const IExprContext&) const noexcept = 0; };   // pure
    class IListener  { public: virtual void   OnEvent(const Event&) noexcept = 0; };
    class IMeasure   { public: virtual void   Update(ID measure, const IParams&, bool active) noexcept = 0; };
    class IResponse  { public: virtual void   Begin(ID encounter, const char* response, bool resumed) noexcept = 0; };   // then ResponseDone
    class IPunishment{ public: virtual void   Begin(ID punishment, const IParams&, bool resumed) noexcept = 0; };        // then PunishmentDone
    class IPresenter
    {
    public:
        virtual void Encounter(ID encounter, bool resumed) noexcept = 0;
        virtual void Sentencing(FormID jurisdiction, ID encounter, bool resumed) noexcept = 0;
    };

    // ---- Provided by CnP ----
    class IAPI1
    {
    public:
        virtual bool Register(Kind kind, const char* id, void* implementation) noexcept = 0;

        // Any thread.
        virtual ID   Report(const IncidentDesc&) noexcept = 0;
        virtual void SetFact(const char* fact, double value) noexcept = 0;

        // Everything below: main thread only.
        virtual void   Pardon(FormID jurisdiction, const char* crimeOrTag) noexcept = 0;
        virtual double GetFact(const char* fact) const noexcept = 0;

        virtual bool        Amend(const Amendment&, IErrorSink*) noexcept = 0;
        virtual bool        RemoveAmendment(FormID owner, const char* key) noexcept = 0;
        virtual const char* GetInForce(const char* path, IScratch&) const noexcept = 0;

        virtual std::uint32_t CountCharges(FormID jurisdiction, const char* crimeOrTag) const noexcept = 0;
        virtual double        GetOwed(FormID jurisdiction, const char* punishment, const char* param) const noexcept = 0;
        virtual bool          IsMeasureActive(FormID jurisdiction, const char* measureType) const noexcept = 0;
        virtual void          ReportSighting(FormID enforcer, FormID jurisdiction) noexcept = 0;

        virtual ID   OpenEncounter(FormID enforcer, FormID jurisdiction, const char* encounter) noexcept = 0;
        virtual ID   GetOpenEncounter() const noexcept = 0;
        virtual const IEncounterView* GetEncounter(ID) const noexcept = 0;             // state, enforcer, responses
        virtual void ChooseResponse(ID encounter, const char* response) noexcept = 0;
        virtual void ResponseDone(ID encounter, const char* response, bool success) noexcept = 0;
        virtual void CloseEncounter(ID encounter) noexcept = 0;

        virtual void GetModifiers(FormID jurisdiction, IStringSink&) const noexcept = 0;
        virtual ID   GetSentence(FormID jurisdiction, const char* const* modifiers, std::uint32_t count) noexcept = 0;
        virtual ID   Convert(ID sentence, const char* punishment, const char* conversion, double amount) noexcept = 0;
        virtual const ISentenceView* ViewSentence(ID) const noexcept = 0;              // charges, punishments, conversions, origins
        virtual bool AcceptSentence(ID sentence) noexcept = 0;
        virtual void PunishmentDone(ID punishment, bool success) noexcept = 0;

        virtual void Listen(IListener*, EventMask) noexcept = 0;
    };

    IAPI1* Request() noexcept;   // nullptr when CnP isn't installed
}
```

The DLL exports `CnP_RequestAPI(version)`, and the header finds it with `GetModuleHandle` and `GetProcAddress`. Call `Request` at `kPostLoad` or later.

## 5. Mods to ship

| Mod | Shows | Needs |
| --- | --- | --- |
| Vanilla | the original game | JSON, Papyrus, plugin |
| `rules-*` | fines, bribes, forgetting and sharing, with settings ([07 §2](07-compatibility.md#2-replaced-by-rules)) | JSON |
| `example-war` | laws that follow world events | JSON, one script line |
| `example-talos` | a new crime and jurisdiction (Thalmor) | JSON, Papyrus |
| `example-hunters` | a new measure | JSON, quest |
| `example-duel` | a new response with its own dialogue line | JSON, Papyrus, DDR |
| `example-favor` | modifiers, one of them earned through a fact | JSON, Papyrus |
| `example-labor` | a new punishment, and a conversion of fines into it | JSON, Papyrus |
| `example-magistrate` | sentencing as a courtroom scene | Papyrus, plugin |
| `example-cpp` | a report, an expression function, a message-box presenter | C++ |

Documentation: a guide per task (one for each row of §1), and a reference for the JSON Schemas, `CnP.psc` and the C++ header.
