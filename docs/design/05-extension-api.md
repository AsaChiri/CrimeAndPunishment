# 05 — Extension API (sketch)

Signatures are illustrative until they are frozen at M5. † marks what still needs a [test in game](03-engine-integration.md#7-tests-in-game). The data formats are
in [04](04-definitions-and-the-law.md).

## 1. Which surface to use

| I want to… | Use |
| --- | --- |
| add a crime | a definition; report it from Papyrus or C++ |
| make NPCs come for the player: the game's, another mod's or my own | an enforcement rule in the law that names them. If they are my own, I provide or spawn them while `IsEnforcerWanted` |
| add what happens when they come: a conversation, a scene, an ambush | an encounter: a definition with its timeout and responses, and a quest with one enforcer alias |
| add a response or a line to another mod's encounter | add the response to that encounter in my definitions, and show it by that mod's means |
| add a punishment | a definition, and a quest as its handler, or a built-in handler |
| hold custody and present sentencing | a presenter: a definition with its timeout, and a quest as its handler, with an enforcer alias if it uses the enforcer |
| decide when my content is used, and what follows | the player's law: ship a law file the player can import, or change the law through the API |
| bring my content into the player's law | read the law, then `SetLaw` or `PatchLaw` what is missing, or `ImportLaw` a file of mine merged into it |
| follow world events | change the law when they happen and put back what the player had, or set a fact the law reads |
| let the player adjust my mod | a menu of my own |
| pardon, set a fact | Papyrus or C++ |
| let an NPC defeat the player, or let the player turn themselves in | `SubmitTo` that NPC, from Papyrus or C++ |
| give the law a new calculation | a C++ expression function |
| react when something happens | Story Manager, SKSE mod event, or C++ listener |

Each part says what happened in its own part: `SubmitTo` or `CancelEncounter`, `AcceptSentence`, `PunishmentDone`. CnP then runs what follows.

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
Function SendReport(int aiIncident) global native
Function Pardon(Faction akJurisdiction, string asCrimeOrTag = "") global native      ; "" = everything

; ---- Facts ----
Function SetFact(string asFact, float afValue) global native
float Function GetFact(string asFact) global native

; ---- The law ----
; A path is a JSON Pointer into the law, such as "/jurisdictions/skyrim:whiterun"; "" is the whole law.
string Function GetLaw(string asPath = "") global native                ; that part as JSON, "" if there is nothing
string[] Function ListLaw(string asPath = "") global native             ; the names in that part
; These return "" when the change is accepted, otherwise the error; the law then stays as it was.
string Function SetLaw(string asPath, string asJson) global native      ; replaces that part; "null" removes it; missing objects on the way are created
string Function PatchLaw(string asPath, string asPatch) global native   ; merges a JSON Merge Patch into that part
string Function ImportLaw(string asFile, bool abMerge = false) global native   ; Laws/<asFile>.json: replaces the law, or is merged into it
string Function ExportLaw(string asFile) global native                  ; writes the law to Laws/<asFile>.json

; ---- Definitions ----
string[] Function ListDefinitions(string asKind) global native          ; installed: "crimes", "encounters", "punishments", "presenters"
string[] Function ListResponses(string asEncounter) global native       ; an encounter's responses, with those other mods add
string Function GetTitle(string asId) global native                     ; of a crime, statute or punishment
string Function GetResponseLabel(string asResponse) global native

; ---- Charges and enforcement ----
int Function CountCharges(Faction akJurisdiction, string asCrimeOrTag = "") global native
float Function GetOwed(Faction akJurisdiction, string asPunishment, string asParam) global native
bool Function IsEnforcerWanted(Actor akNpc) global native                 ; an enforcement rule that applies now would pick this NPC, were it near; false while enforcement waits
Function EnforcerSawPlayer(Actor akNpc, Faction akJurisdiction) global native   ; forgetting starts again

; ---- Encounters ----
; CnP begins encounters. This asks it to begin one with this NPC now, for example when the player talks to a guard.
; 0 if no enforcement rule that applies picks the NPC, or an encounter runs.
int Function RequestEncounter(Actor akNpc) global native
int Function GetRunningEncounter() global native                          ; 0 if none
string Function GetEncounterDefinition(int aiEncounter) global native     ; the ID of its definition, such as "guards:arrest"
string Function GetEncounterState(int aiEncounter) global native          ; running, submitted, cancelled
Actor Function GetEnforcer(int aiEncounter) global native
string[] Function GetResponses(int aiEncounter) global native             ; those that can be used now
bool Function CanRespond(int aiEncounter, string asResponse) global native
bool Function ChooseResponse(int aiEncounter, string asResponse) global native   ; false if it can't be used now; otherwise logged
; How an encounter ends is said by the code that carries out the response:
;   custody: SubmitTo(enforcer), below.
;   without custody, the charges stay: CancelEncounter.
;   nothing settled, the player chooses again: no call.
Function CancelEncounter(int aiEncounter) global native
; For a response added to another mod's encounter, when nothing is settled: hands back to the encounter's mod, which shows the choices again.
Function ResponseDone(int aiEncounter, string asResponse) global native

; ---- Custody ----
; The player submits to this NPC: custody of the jurisdiction the NPC stands for, with the NPC as enforcer. A running encounter ends,
; the presenter's enforcer alias gets the NPC, and sentencing begins.
; The one way into custody. It works in an encounter and outside one. False, and nothing happens, if that jurisdiction has nothing to sentence.
bool Function SubmitTo(Actor akNpc) global native
bool Function IsInCustody(Faction akJurisdiction) global native
; For the presenter: custody is over without a sentence, such as when the player got away. CnP does the same when the presenter's timeout runs out.
Function EndCustody(Faction akJurisdiction) global native

; ---- Sentencing ----
; Ask as often as you like, with different modifiers and conversions.
string[] Function GetModifiers(Faction akJurisdiction) global native      ; available now
string Function GetModifierLabel(string asModifier) global native
int Function GetSentence(Faction akJurisdiction, string[] asModifiers) global native  ; 0 if there is nothing to sentence
string[] Function GetPunishments(int aiSentence) global native
float Function GetSentenceValue(int aiSentence, string asPunishment, string asParam) global native
bool Function MeetsRequirement(int aiSentence, string asPunishment) global native       ; its `requires`, e.g. enough gold for the fine
string[] Function GetConversions(int aiSentence, string asPunishment) global native     ; available now
string Function GetConversionLabel(string asPunishment, string asConversion) global native
; The sentence with this conversion, as a new sentence. afAmount is the part to convert; 0 = all.
int Function Convert(int aiSentence, string asPunishment, string asConversion, float afAmount = 0.0) global native
int Function GetSentenceCharges(int aiSentence) global native             ; how many
string Function GetChargeCrime(int aiSentence, int aiCharge) global native
string Function GetChargeStatute(int aiSentence, int aiCharge) global native
float Function GetChargeValue(int aiSentence, int aiCharge, string asPunishment, string asParam) global native
string Function GetSentenceText(int aiSentence) global native             ; ready-made summary
bool Function AcceptSentence(int aiSentence) global native                ; false: out of date, ask again

; ---- For handlers ----
Faction Function GetJurisdiction(int aiId) global native                  ; of an encounter, sentence or punishment
float Function GetParamFloat(int aiId, string asParam) global native      ; of a punishment
string Function GetParamString(int aiId, string asParam) global native
Form Function GetParamForm(int aiId, string asParam) global native
Function PunishmentDone(int aiPunishment, bool abSuccess) global native
```

Calls on something that has ended do nothing. A sentence ID is valid until a game is loaded. Which jurisdiction an NPC stands for is defined in
[01 §6.1](01-concepts.md#61-submitting-to-an-npc). Changes to the law are checked as in
[04 §5.1](04-definitions-and-the-law.md#51-changes-and-checks), and a mod that makes them has the duties of
[04 §5.4](04-definitions-and-the-law.md#54-mods-that-change-the-law).

### Handlers

A definition names a running quest, as in `"handler": "Labor.esp|0x800"`, and CnP sends events to the scripts on it †.

| Named by | Event on your script | You then |
| --- | --- | --- |
| an encounter | `OnCnPEncounter(int aiEncounter)`: an encounter begins, and the enforcer alias is filled | let the alias bring the enforcer; offer submitting and the responses that can be used; call `ChooseResponse` and carry it out; call `SubmitTo` the enforcer or `CancelEncounter` |
| a presenter | `OnCnPSentencing(Faction akJurisdiction, Actor akEnforcer)`: the player is in custody, and the presenter's enforcer alias, if it has one, is filled | hold the player, here or elsewhere; ask for modifiers, sentence and conversions, present, call `AcceptSentence`; call `EndCustody` if the player gets away |
| a punishment | `OnCnPPunishment(int aiPunishment, string asPunishment)` | carry it out, call `PunishmentDone` |

Whoever provides a response carries it out: the encounter's mod for its own, and a mod for one it added, when it sees `CnP_ResponseChosen`. An encounter's mod
also offers submitting, whatever responses the law allows ([01 §5](01-concepts.md#5-encounters)). CnP cancels an encounter, and ends custody, when the
timeout in its definition runs out.

### Events

Scripts listen with SKSE's `RegisterForModEvent`. The sender is the jurisdiction's faction. The Story Manager gets the same events as script events, with CnP's
keywords of the same names, so a quest can react without a script †.

| Event | Text argument | Number argument |
| --- | --- | --- |
| `CnP_IncidentRecorded` | crime | incident |
| `CnP_EnforcementChanged` | — (the enforcement rules that apply have changed, or enforcement began or stopped waiting) | — |
| `CnP_EncounterChanged` | state: running, submitted or cancelled | encounter |
| `CnP_ResponseChosen` | response | encounter |
| `CnP_ResponseDone` | response (handed back: show the choices again) | encounter |
| `CnP_SentenceAccepted` | — | encounter, or 0 |
| `CnP_PunishmentDone` | punishment | punishment's ID |
| `CnP_SentenceDone` | — (all its punishments are done or failed) | — |
| `CnP_LawChanged` | the path that changed, "" for the whole law (no sender) | — |

## 3. Papyrus examples

The IDs are those of the examples in [04](04-definitions-and-the-law.md).

**A crime,** reported once a Justiciar has seen it:

```papyrus
int incident = CnP.BeginReport("talos:worship", None, ThalmorFaction)
CnP.SetFieldForm(incident, "shrine", akShrine)
CnP.SendReport(incident)
```

**A jurisdiction for it,** added to the law once per save, unless the player's law already has one:

```papyrus
Event OnInit()
    if CnP.GetLaw("/jurisdictions/talos:thalmor") == ""
        CnP.ImportLaw("Talos", true)    ; the jurisdiction, its code, statutes and enforcement rules
    endif
EndEvent
```

**Martial law during a siege.** The mod puts back what the player had, unless the player has changed it since:

```papyrus
string Property Fine = "/codes/realism:whiterun/statutes/realism:theft/punishments/fine/params/gold" AutoReadOnly
string Property Tripled = "\"=3 * let.base\"" AutoReadOnly
string before

Function SiegeBegins()
    before = CnP.GetLaw(Fine)           ; "" if Whiterun's code has no value of its own
    CnP.SetLaw(Fine, Tripled)
EndFunction

Function SiegeEnds()
    if CnP.GetLaw(Fine) == Tripled
        if before == ""
            CnP.SetLaw(Fine, "null")
        else
            CnP.SetLaw(Fine, before)
        endif
    endif
EndFunction
```

**Hunters:** a mod that only brings NPCs. An enforcement rule of the player's law names their faction; the mod spawns them while it applies. CnP chooses one, and
begins whichever encounter it names:

```papyrus
Event OnInit()
    RegisterForModEvent("CnP_EnforcementChanged", "OnEnforcementChanged")
EndEvent

Event OnEnforcementChanged(string asEvent, string asArg, float afArg, Form akSender)
    if CnP.IsEnforcerWanted(HunterTemplate)
        SpawnHuntersNearPlayer()
    else
        SendHuntersHome()
    endif
EndEvent
```

**An ambush:** the encounter `ambush:roadside`, from a mod that brings no NPCs. Its quest has the enforcer alias, whose package makes the enforcer lie in
wait:

```papyrus
Event OnCnPEncounter(int aiEncounter)
    WaitUntilAmbushSprung()                 ; the alias's package and scripts
    Actor ambusher = CnP.GetEnforcer(aiEncounter)
    string choice = AskPlayer(ambusher, CnP.GetResponses(aiEncounter))   ; the mod's own scene; it always offers surrender too
    if choice == "surrender"
        CnP.SubmitTo(ambusher)
    elseif choice == "ambush:fight" && CnP.ChooseResponse(aiEncounter, choice)
        if PlayerWinsFight(ambusher)
            CnP.CancelEncounter(aiEncounter)
        else
            CnP.SubmitTo(ambusher)
        endif
    endif
EndEvent

; Noticed, not picked.
Function PlayerRanAway(int aiEncounter, bool abGotAway)
    if CnP.ChooseResponse(aiEncounter, "ambush:run") && abGotAway
        CnP.CancelEncounter(aiEncounter)
    endif
EndFunction
```

**A duel:** the response `duels:honor`, which the duel mod's definitions add to `guards:arrest`. Once per save, the mod lists it in the player's law, if the law uses
that encounter:

```papyrus
Event OnInit()
    RegisterForModEvent("CnP_EncounterChanged", "OnEncounterChanged")
    RegisterForModEvent("CnP_ResponseChosen", "OnResponseChosen")
    string path = "/encounters/guards:arrest/responses"
    if CnP.GetLaw(path) != "" && CnP.GetLaw(path + "/duels:honor") == ""
        CnP.SetLaw(path + "/duels:honor", "{}")
    endif
EndEvent

; The mod's line in the guard conversation, injected with DDR, is conditioned on this global.
Event OnEncounterChanged(string asEvent, string asState, float afEncounter, Form akJurisdiction)
    DuelCanBeOffered.SetValue(CnP.CanRespond(afEncounter as int, "duels:honor") as int)
EndEvent

; Fragment of that line.
CnP.ChooseResponse(CnP.GetRunningEncounter(), "duels:honor")

; The mod carries out its own response, whoever showed it, and says how it ends.
Event OnResponseChosen(string asEvent, string asResponse, float afEncounter, Form akJurisdiction)
    if asResponse == "duels:honor"
        int encounter = afEncounter as int
        Actor guard = CnP.GetEnforcer(encounter)
        if !GuardAcceptsDuel(guard)
            CnP.ResponseDone(encounter, asResponse)     ; nothing settled: the guard conversation shows the choices again
        elseif PlayerWinsDuel(guard)
            CnP.CancelEncounter(encounter)
        else
            CnP.SubmitTo(guard)
        endif
    endif
EndEvent
```

**A defeat:** a mod that stops a fight the player has lost. Whoever won, and however the fight began, the player submits to that NPC:

```papyrus
Function PlayerDefeatedBy(Actor akWinner)
    if !CnP.SubmitTo(akWinner)
        HandleDefeatMyself(akWinner)        ; nothing to sentence there
    endif
EndFunction
```

**Labor** as a punishment, `labor:service`:

```papyrus
Event OnCnPPunishment(int aiPunishment, string asPunishment)
    Work(CnP.GetParamFloat(aiPunishment, "days"), CnP.GetJurisdiction(aiPunishment))
    CnP.PunishmentDone(aiPunishment, true)
EndEvent
```

**A courtroom** as a presenter, `magistrate:court`:

```papyrus
Event OnCnPSentencing(Faction akJurisdiction, Actor akEnforcer)
    if !WalkToCourt(akEnforcer)             ; the mod's own escort, with the enforcer in its alias; false if the player ran
        ReportFlight(akJurisdiction)        ; a crime of this mod's own, which enforcement rules can match
        CnP.EndCustody(akJurisdiction)
        return
    endif

    ; This mod decides which of the available modifiers to grant.
    string[] granted = HearPleas(CnP.GetModifiers(akJurisdiction))

    bool done = false
    while !done && CnP.IsInCustody(akJurisdiction)      ; custody also ends when this presenter's timeout runs out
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

C++ covers what needs no quest: reporting crimes a DLL detects, expression functions, listening to events, facts, pardons, submitting, and reading or changing
the law.
Encounters, punishments and presenters are quests with scripts, so their calls are Papyrus.

A single MIT-licensed header. Game types are forward-declared and forms are passed as IDs, so it works with any CommonLib fork. Versioned pure-virtual interfaces
that only grow; no STL types, exceptions or ownership transfer across the boundary.

```cpp
namespace CnP::API
{
    using FormID = std::uint32_t;
    using ID     = std::uint32_t;

    // ---- Implemented by mods ----
    class IFunction  { public: virtual double Call(const IArgs&, const IExprContext&) const noexcept = 0; };   // pure
    class IListener  { public: virtual void   OnEvent(const Event&) noexcept = 0; };

    // ---- Provided by CnP ----
    class IAPI1
    {
    public:
        virtual bool RegisterFunction(const char* name, IFunction*) noexcept = 0;   // "arson.damage", for the law's expressions
        virtual void Listen(IListener*, EventMask) noexcept = 0;

        // Any thread.
        virtual ID   Report(const IncidentDesc&) noexcept = 0;
        virtual void SetFact(const char* fact, double value) noexcept = 0;

        // Everything below: main thread only.
        virtual void   Pardon(FormID jurisdiction, const char* crimeOrTag) noexcept = 0;
        virtual double GetFact(const char* fact) const noexcept = 0;
        virtual bool   SubmitTo(FormID npc) noexcept = 0;                 // as in Papyrus

        // The law: the same calls as in Papyrus. Paths are JSON Pointers.
        virtual const char* GetLaw(const char* path, IScratch&) const noexcept = 0;
        virtual void        ListLaw(const char* path, IStringSink&) const noexcept = 0;
        virtual bool        SetLaw(const char* path, const char* json, IErrorSink*) noexcept = 0;
        virtual bool        PatchLaw(const char* path, const char* patch, IErrorSink*) noexcept = 0;
        virtual bool        ImportLaw(const char* file, bool merge, IErrorSink*) noexcept = 0;
        virtual bool        ExportLaw(const char* file, IErrorSink*) const noexcept = 0;
        virtual const char* GetDefinition(const char* path, IScratch&) const noexcept = 0;   // "/encounters/guards:arrest/responses"

        // State, to read.
        virtual std::uint32_t CountCharges(FormID jurisdiction, const char* crimeOrTag) const noexcept = 0;
        virtual double        GetOwed(FormID jurisdiction, const char* punishment, const char* param) const noexcept = 0;
        virtual bool          IsEnforcerWanted(FormID npc) const noexcept = 0;
        virtual void          EnforcerSawPlayer(FormID npc, FormID jurisdiction) noexcept = 0;
    };

    IAPI1* Request() noexcept;   // nullptr when CnP isn't installed
}
```

The DLL exports `CnP_RequestAPI(version)`, and the header finds it with `GetModuleHandle` and `GetProcAddress`. Call `Request` at `kPostLoad` or later.

## 5. Example mods

One per extension point. Each is a separate mod. The example law files that reproduce other mods are in [07 §2](07-compatibility.md#2-replaced-by-law-files).

| Example | Shows | Needs |
| --- | --- | --- |
| `example-talos` | a new crime, and a jurisdiction for it merged into the law | JSON, Papyrus |
| `example-vigilants` | a law file alone: Vigilants start the guards' arrest for crimes tagged `heresy` | JSON |
| `example-hunters` | NPCs of its own, spawned while an enforcement rule asks for them | Papyrus, plugin |
| `example-ambush` | an encounter with an enforcer alias and responses of its own, ending in custody or cancelled | JSON, Papyrus, plugin |
| `example-duel` | a response added to the guards' arrest, with its own dialogue line, listed in the player's law | JSON, Papyrus, DDR |
| `example-war` | changing the player's law during a siege, and putting it back | Papyrus |
| `example-favor` | modifiers merged into the law, one of them earned through a fact | JSON, Papyrus |
| `example-labor` | a new punishment, and a law file that converts fines into it | JSON, Papyrus |
| `example-magistrate` | custody as an escort to court, with an escape, and sentencing as a courtroom scene | JSON, Papyrus, plugin |
| `example-defeat` | a lost fight outside any encounter that ends with the player submitting to the winner | Papyrus |
| `example-cpp` | a crime detected and reported by a DLL, an expression function, a listener | JSON, C++ |
