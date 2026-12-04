# 05 — Extension API (sketch)

Signatures are illustrative until they are frozen at [M5](06-tooling-and-roadmap.md#4-roadmap). † marks what needs a [test in game](03-engine-integration.md#7-tests-in-game). The data formats are
in [04](04-definitions-and-the-law.md).

## 1. Which surface to use

Mods that touch crime use this API; what the engine's crime functions do when scripts call them is in [03 §3.4](03-engine-integration.md#34-calls-from-scripts).

| I want to… | Use |
| --- | --- |
| add a crime | a definition; report it from Papyrus or C++ |
| decide whether and when the engine's crimes are reported, such as by witnesses | define the engine's crimes ([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions)) and report them from C++, in place of CnP Starter Pack - Vanilla Reports ([03 §5.3](03-engine-integration.md#53-vanilla-reports)) |
| make NPCs come for the player: the game's, another mod's or my own | an enforcement rule in the law that names them. If they are my own, I provide or spawn them while `IsEnforcerWanted` |
| add what happens when they come: a conversation, a scene, an ambush | an encounter: a definition with its timeout and responses, and a quest with one enforcer alias |
| add a punishment | a definition, and a quest as its handler, or a built-in handler |
| hold custody and present sentencing | a presenter: a definition with its timeout, and a quest as its handler, with an enforcer alias if it uses the enforcer |
| decide when my content is used, and what follows | the player's law: ship a law file the player can import, or read the law and `SetLaw`, `PatchLaw` or `ImportLaw` (merged) what is missing ([04 §5.4](04-definitions-and-the-law.md#54-mods-that-change-the-law)) |
| follow world events | change the law when they happen and put back what the player had, or set a global variable of my plugin that the law reads |
| let the player set the numbers my encounter, a response or my presenter uses, such as a bribe's price | params in its definition, which the law sets |
| let the player adjust my mod | a menu of my own |
| pardon, or clear punishments due | `Pardon`, `PardonIncident` or `ClearPunishmentsDue`, from Papyrus or C++ |
| react to the player's crimes without coming for them, such as a shop that turns them away | `GetCharges`, the incidents a jurisdiction charges, or `GetIncidents`, those it knows of |
| let an NPC defeat the player, or let the player turn themselves in | `SubmitTo` that NPC, from Papyrus or C++ |
| give the law a new calculation | a C++ expression function ([§4](#4-expressions)) |
| react when something happens | Story Manager, SKSE mod event, or C++ listener |

Each mod says what happened in its own stage, and CnP runs what follows: the player submitted (`SubmitTo`) or the encounter is cancelled
(`CancelEncounter`), the sentence is accepted (`AcceptSentence`) or custody ended (`EndCustody`), the punishment is done (`PunishmentDone`).

## 2. Papyrus

While CnP is stopped by a failed check at load ([02 §6](02-architecture.md#6-lifecycle)), every call does nothing and returns 0, false, None or "".

```papyrus
Scriptname CnP Hidden

; The running encounter, custody and the punishment being carried out are named by the ID of their definition, such as "guards:arrest",
; "guards:conversation" (the presenter of custody) or "labor:service": one of each runs at a time. A name of a crime, tag or statute is read as in the
; law.

; ---- Reporting a crime: the jurisdiction knows of it now ----
; Papyrus has no maps, so a report is built in steps and then sent. BeginReport returns the incident's ID, or 0 if the crime isn't installed.
; Without a jurisdiction, the victim's crime faction; a report with neither is dropped.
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
int Function GetSentence(string[] asModifiers) global native  ; 0 if there is nothing to sentence; modifiers not available are left out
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
```

A call that names an encounter, presenter or punishment that isn't running does nothing. A sentence ID is valid until a game is loaded. Which jurisdiction an NPC stands for is defined in
[01 §6.1](01-concepts.md#61-submitting-to-an-npc). Changes to the law are checked as in
[04 §5.1](04-definitions-and-the-law.md#51-changes-and-checks), and a mod that makes them has the duties of
[04 §5.4](04-definitions-and-the-law.md#54-mods-that-change-the-law).

### Handlers

A definition names a running quest, as in `"handler": "Labor.esp|0x800"`, and CnP sends events to the scripts on it †.

| Named by | Event to the quest's scripts | The scripts then |
| --- | --- | --- |
| an encounter | `OnCnPEncounter(string asEncounter)`: an encounter begins, and the enforcer alias is filled | let the alias bring the enforcer; offer submitting and the responses that can be used; call `ChooseResponse` and carry it out; call `SubmitTo` an NPC or `CancelEncounter` |
| | `OnCnPEncounterEnded(string asEncounter)`: the encounter ended, however it ended, and the alias is cleared | stop what the encounter was doing |
| a presenter | `OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)`: the player is in custody, and the presenter's enforcer alias, if it has one, is filled | hold the player, here or elsewhere; ask for modifiers, sentence and conversions, present, call `AcceptSentence`; call `EndCustody` if the player gets away |
| | `OnCnPCustodyEnded(Faction akJurisdiction)`: custody ended, however it ended, and the alias is cleared | stop presenting |
| a punishment | `OnCnPPunishment(string asPunishment)`: its punishment is carried out now | carry it out, call `PunishmentDone` |
| | `OnCnPPunishmentEnded(string asPunishment)`: the punishment ended, however it ended: done, failed, or cleared | stop carrying it out |

### Events

Scripts listen with SKSE's `RegisterForModEvent`. The sender is the jurisdiction's faction. CnP also sends each event to the Story Manager as a Script
Event, with the keyword of the same name from `CrimeAndPunishment.esm`, so a quest can start from it without a script †.

| Event | Text argument | Number argument |
| --- | --- | --- |
| `CnP_IncidentRecorded` | crime | incident |
| `CnP_EnforcementChanged` | — | — |
| `CnP_EncounterBegan` | encounter | — |
| `CnP_EncounterEnded` | encounter | 1 if the player submitted, 0 if it was cancelled |
| `CnP_ResponseChosen` | response | — |
| `CnP_SentenceAccepted` | — | — |
| `CnP_PunishmentEnded` | punishment | 1 if it was done, 0 if it failed, -1 if it was cleared |
| `CnP_SentenceDone` | `done`, or `failed` when a punishment failed; cleared ones count as done | — |
| `CnP_LawChanged` | the path that changed, "" for the whole law (no sender) | — |

`CnP_EnforcementChanged` is sent, without a sender, when the enforcement rules that apply change, and when enforcement begins or stops waiting.

## 3. Papyrus examples

The IDs are those of the examples in [04](04-definitions-and-the-law.md).

**A crime,** reported once a Justiciar has seen it:

```papyrus
int incident = CnP.BeginReport("talos:worship", None, ThalmorFaction)
CnP.SetFieldForm(incident, "shrine", akShrine)
CnP.SendReport(incident)
```

**A jurisdiction for it,** added once the player has a law, unless that law already has one:

```papyrus
bool added

Event OnInit()
    Register()
EndEvent

Function Register()        ; also called from the player alias's OnPlayerLoadGame: mod event registrations end at each load
    if !added
        RegisterForModEvent("CnP_LawChanged", "OnLawChanged")
        AddJurisdiction()
    endif
EndFunction

Event OnLawChanged(string asEvent, string asPath, float afArg, Form akSender)
    AddJurisdiction()
EndEvent

Function AddJurisdiction()
    if CnP.ListLaw().Length == 0                      ; the player hasn't set up a law yet
        return
    endif
    if CnP.GetLaw("/jurisdictions/talos:thalmor") == ""
        string error = CnP.ImportLaw("Talos", true)    ; the jurisdiction, its code, statutes and enforcement rules
        if error != ""
            Debug.Trace("Talos: " + error)             ; tried again at the next change of the law
            return
        endif
    endif
    added = true
    UnregisterForModEvent("CnP_LawChanged")          ; once only: what the player does with it afterwards is theirs
EndFunction
```

**Martial law during a siege.** The mod puts back what the player had, unless the player has changed it since:

```papyrus
string Property Fine = "/codes/realism:whiterun/statutes/realism:theft/punishments/fine/params/gold" AutoReadOnly
string Property Tripled = "\"=floor(incident.count * incident.unitValue * 1.5)\"" AutoReadOnly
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
    RegisterForModEvent("CnP_EnforcementChanged", "OnEnforcementChanged")   ; and again from the player alias's OnPlayerLoadGame
EndEvent

Event OnEnforcementChanged(string asEvent, string asArg, float afArg, Form akSender)
    if CnP.IsEnforcerWanted(HunterLeader)          ; a placed hunter, kept disabled
        SpawnHuntersNearPlayer()
    elseif CnP.GetCustody() == "" && !IsHunter(CnP.GetEnforcer(CnP.GetRunningEncounter()))   ; keep them while one is the enforcer, and in custody
        SendHuntersHome()
    endif
EndEvent
```

**An ambush:** the encounter `ambush:roadside`. The enforcement rule picks the enforcer, such as a hunter of `example-hunters`, and the mod brings the
rest of the gang. Its quest has the enforcer alias, whose package makes the enforcer lie in wait:

```papyrus
Event OnCnPEncounter(string asEncounter)
    BringGang(CnP.GetParamFloat(asEncounter, "gang") as int)   ; as many as the law's rule sets
    WaitUntilAmbushSprung()                 ; the alias's package and scripts
    Actor ambusher = CnP.GetEnforcer(asEncounter)
    string choice = AskPlayer(ambusher, CnP.GetResponses(asEncounter))   ; the mod's own scene; it always offers surrender too
    if choice == "surrender"
        CnP.SubmitTo(ambusher)
    elseif choice == "ambush:fight" && CnP.ChooseResponse(asEncounter, choice)
        if PlayerWinsFight(ambusher)
            CnP.CancelEncounter(asEncounter)
        else
            CnP.SubmitTo(ambusher)
        endif
    endif
EndEvent

; Called when the player runs: logs `ambush:run`, and cancels the encounter if the player got away.
Function PlayerRanAway(bool abGotAway)
    if CnP.ChooseResponse("ambush:roadside", "ambush:run") && abGotAway
        CnP.CancelEncounter("ambush:roadside")
    endif
EndFunction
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
Event OnCnPPunishment(string asPunishment)
    Work(CnP.GetParamFloat(asPunishment, "days"), CnP.GetJurisdiction(asPunishment))
    CnP.PunishmentDone(asPunishment, true)
EndEvent
```

**A courtroom** as a presenter, `magistrate:court`:

```papyrus
Event OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)
    if !WalkToCourt(akEnforcer)             ; the mod's own escort, with the enforcer in its alias; false if the player ran
        ReportFlight(akJurisdiction)        ; a crime of this mod's own, which enforcement rules can match
        CnP.EndCustody("magistrate:court")
        return
    endif

    ; This mod decides which of the available modifiers to grant.
    string[] granted = HearPleas(CnP.GetModifiers())

    bool done = false
    while !done && CnP.GetCustody() == "magistrate:court"      ; custody also ends when this presenter's timeout runs out
        int sentence = CnP.GetSentence(granted)
        ReadVerdict(sentence)
        string conversion = ChooseConversion(CnP.GetConversions(sentence, "skyrim:fine"))   ; offered by their labels; "" for none
        if conversion != ""
            sentence = CnP.Convert(sentence, "skyrim:fine", conversion)
        endif
        done = CnP.AcceptSentence(sentence)
    endwhile
    ClearCourt()
EndEvent
```

## 4. Expressions

A value of the law or of a definition that starts with `=` ([04 §2](04-definitions-and-the-law.md#2-format)) is an ExprTk expression, with loops, assignment and local variables switched off, so it always ends and changes nothing. `if(condition, a, b)` is available, and text is written in single quotes: `charges('skyrim:murder')`.

| Where | Can read |
| --- | --- |
| statutes, `forget`, `share` | `incident`, `offender`, `victim`, `jurisdiction`, `record` |
| enforcement rules | `charge`, `jurisdiction`, `record`, the log, the charges |
| responses; params of encounters, responses and presenters | `offender`, `enforcer`, `jurisdiction`, `record`, the log, the charges |
| modifiers | `offender`, `jurisdiction`, `record`, the charges; the effects of one with `match` also `charge` |
| requirements, conversions | `offender`, `jurisdiction`, `sentence`, `record`, `params`, the charges; conversions also `from` |
| `merge` | `total`, `next` |
| everywhere | `global(form)`, `today()`, math such as `floor` and `clamp`, registered functions |

Statutes, `forget` and `share` make the charges, so they can't read them.

| Name | Gives |
| --- | --- |
| `incident.<field>`, `incident.days`, `incident.days_known`, `incident.id`; `incident.is(name)` | the incident a statute, `forget` or `share` looks at; `days` since it was reported, `days_known` since the jurisdiction learned of it: the same where it was reported, counted from the share where it was shared |
| `charge.<field>`, `charge.days`, `charge.days_known` | the charge an enforcement rule tests, or that a modifier with `match` changes; `days` and `days_known` as for its incident; for a punishment due, both count from when it became due |
| `roll(key, min, max)` | in statutes, `forget` and `share`: a whole number from `min` to `max`, both included, always the same for the same incident and key |
| `offender`, `victim`, `enforcer`: `.av(name)`, `.gold`, `.level` | the player, the victim, the enforcer: an actor value, such as `.av('Health')`; the gold carried; the level |
| the same actors: `.in_faction(form)`, `.has_perk(form)`, `.has_keyword(form)`, `.item_count(form)`, `.worn(form)` | 1 or 0, and `item_count` gives how many; a form list matches if any form in it does |
| `jurisdiction.is(id)`, `away()`, `incidents(name, days, from)` | the jurisdiction; whether the player is outside its territory; how many open incidents of a crime, tag or statute it knows of, or of all with `''`, reported within `days` if given, or learned of within them with `from` = `'known'` (`'report'` is the default) |
| `record.charges(name, days, from)`, `record.charges_here(name, days, from)` | how many sentenced charges of a crime, tag or statute in the whole criminal record, or of those this jurisdiction sentenced; within `days` if given, counted from the sentence, or from the report with `from` = `'report'` (`'sentence'` is the default) |
| the log: `days_since(id)` | game days since an encounter last ended or a response was last chosen, a very large number if the jurisdiction's log ([01 §5](01-concepts.md#5-encounters)) has no entry for it |
| the charges: `charges(name)` | how many charges of a crime, tag or statute the jurisdiction has, or of all with `''` |
| `sentence.value(punishment, param)`, `sentence.has(punishment)` | the sentence being worked out |
| `params.<name>`, `from.<name>` | the punishment's parameters; the part being converted |
| `total`, `next` | the value merged so far, and the next one |
| `global(form)` | the value of a global variable |
| `today()` | the current day, counted in game days, for a day a mod keeps in a global variable: `incident.days < today() - global(form)` holds for an incident reported after that day |

- **Counting:** `incidents` counts the open incidents the jurisdiction knows of, and `charges` its charges. Given a statute, `incidents` counts the
  incidents that statute's `match` matches, with the changes of the jurisdiction's code, whether or not its `when` holds, and `charges` the charges it gave.
  `incidents` and `record.charges` see what is open or sentenced at the moment, and `days` counts back from then.
- **Kinds of value:** a noun, such as `incidents`, `charges`, `.gold` or `sentence.value`, gives a number; `is`, `has`, `in_faction`, `worn` and `away` give 1 or 0; a name
  with `days` gives game days, such as 1 / 24 for an hour; `today()` is the one date.
- **Names:** wherever a crime, tag or statute can be named, a name without a colon is a tag; with one, it is a crime if one is installed with that ID,
  otherwise a statute, so a statute can't have the ID of an installed crime. With a statute, `incident.is(name)` is true when the statute's `match`
  matches the incident, whether or not its `when` holds.
- **Values:** an `int`, `float` or `bool` field or parameter gives a number, a `bool` 1 or 0. A `form` gives its form ID, and a `string` its text, which
  `==` compares with other text.
- **Creation Kit conditions** are checked on the player, with the enforcer, if any, as target. Those in an enforcement rule's `who` are checked on the NPC.
- **Functions** are built in or registered by C++ mods as `namespace.name`, such as `arson.damage`. The namespaces `cnp`, `skyrim` and those of the
  built-in names (`incident`, `charge`, `offender`, `victim`, `enforcer`, `jurisdiction`, `record`, `params`, `from`, `sentence`) are reserved.
  Functions must be quick and change nothing.

## 5. C++

C++ covers what needs no quest ([02 §4](02-architecture.md#4-extension-points)); the calls of encounters, punishments and presenters are Papyrus.

A single MIT-licensed header. Forms are passed as form IDs, so it works with any CommonLib fork. Versioned pure-virtual interfaces
that only grow; no STL types, exceptions or ownership transfer across the boundary.

```cpp
namespace CnP::API
{
    using FormID = std::uint32_t;
    using ID     = std::uint32_t;

    // ---- Implemented by mods ----
    class IFunction  { public: virtual double Call(const IArgs&, const IExprContext&) const noexcept = 0; };   // quick, and changes nothing
    class IListener  { public: virtual void   OnEvent(const Event&) noexcept = 0; };

    // ---- Provided by CnP ----
    class IAPI1
    {
    public:
        virtual bool RegisterFunction(const char* name, IFunction*) noexcept = 0;   // "arson.damage", for the law's expressions; false if taken or not namespaced
        virtual void Listen(IListener*, EventMask) noexcept = 0;

        // Any thread, queued in order with reports.
        virtual ID   Report(const IncidentDesc&) noexcept = 0;
        virtual void PardonIncident(ID incident) noexcept = 0;                            // as in Papyrus

        // Everything below: main thread only.
        virtual void   Pardon(FormID jurisdiction, const char* name) noexcept = 0;        // a crime, tag or statute; "" = all
        virtual void   ClearPunishmentsDue(FormID jurisdiction, const char* punishment) noexcept = 0;
        virtual bool   SubmitTo(FormID npc) noexcept = 0;                 // as in Papyrus

        // The law: the same calls as in Papyrus. Paths are JSON Pointers.
        virtual const char* GetLaw(const char* path, IScratch&) const noexcept = 0;
        virtual void        ListLaw(const char* path, IStringSink&) const noexcept = 0;
        virtual bool        SetLaw(const char* path, const char* json, IErrorSink*) noexcept = 0;
        virtual bool        PatchLaw(const char* path, const char* patch, IErrorSink*) noexcept = 0;
        virtual bool        ImportLaw(const char* file, bool merge, IErrorSink*) noexcept = 0;
        virtual bool        ExportLaw(const char* file, IErrorSink*) const noexcept = 0;
        virtual const char* GetDefinition(const char* path, IScratch&) const noexcept = 0;   // "/encounters/guards:arrest/responses"
        virtual void        ListDefinitions(const char* path, IStringSink&) const noexcept = 0;

    };

    IAPI1* Request() noexcept;   // nullptr when CnP isn't installed
}
```

The DLL exports `CnP_RequestAPI(version)`, and the header finds it with `GetModuleHandle` and `GetProcAddress`. Call `Request` at `kPostLoad` or later.

## 6. Example mods

One per extension point. Each is a separate mod. The example law files that reproduce other mods are in [07 §2](07-compatibility.md#2-replaced-by-law-files).

| Example | Shows | Needs |
| --- | --- | --- |
| `example-talos` | a new crime, and a jurisdiction for it merged into the law | JSON, Papyrus, plugin |
| `example-vigilants` | a law file alone: Vigilants start the guards' arrest for crimes tagged `heresy` | JSON |
| `example-hunters` | NPCs of its own, spawned while an enforcement rule asks for them | Papyrus, plugin |
| `example-ambush` | an encounter with an enforcer alias and responses of its own, ending in custody or cancelled | JSON, Papyrus, plugin |
| `example-war` | changing the player's law during a siege, and putting it back | Papyrus, plugin |
| `example-favor` | modifiers merged into the law, one of them available once the player has done a quest of its plugin (a Creation Kit condition) | JSON, Papyrus, plugin |
| `example-labor` | a new punishment, and a law file that converts fines into it | JSON, Papyrus, plugin |
| `example-magistrate` | custody as an escort to court, with an escape, and sentencing as a courtroom scene | JSON, Papyrus, plugin |
| `example-defeat` | a lost fight outside any encounter that ends with the player submitting to the winner | Papyrus, plugin |
| `example-cpp` | a crime detected and reported by a DLL, an expression function, a listener | JSON, C++ |
