# 05 — Extension API

The API only grows: each function and event keeps what it takes and gives, and C++ gets new calls in a new interface version beside `IAPI1`. †
marks what needs a [test in game](03-engine-integration.md#7-tests-in-game). The data formats are in [04](04-definitions-and-the-law.md).

## 1. Which surface to use

Mods that touch crime use this API; what the engine's crime functions do when scripts call them is in [03 §3.4](03-engine-integration.md#34-calls-from-scripts).

| I want to… | Use |
| --- | --- |
| add a crime | a definition; report it from Papyrus or C++ |
| decide whether and when the engine's crimes are reported, such as by witnesses | define crimes of my own for them ([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions)), report them from C++, and have the law turn off Vanilla Reports' ([04 §4.1](04-definitions-and-the-law.md#41-crimes-and-statutes)) |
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

The functions, with what each takes and returns, are in [`CnP.psc`](../../CrimeAndPunishment/papyrus/CnP.psc).

A call that names an encounter, presenter or punishment that isn't running does nothing. A sentence ID is valid until a game is loaded. Which jurisdiction an NPC stands for is defined in
[01 §6.1](01-concepts.md#61-submitting-to-an-npc). Changes to the law are checked as in
[04 §5.1](04-definitions-and-the-law.md#51-changes-and-checks), and a mod that makes them has the duties of
[04 §5.4](04-definitions-and-the-law.md#54-mods-that-change-the-law).

### Handlers

A definition names a running quest, as in `"handler": "0x800~Labor.esp"`, and CnP sends events to the scripts on it †.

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

**A crime,** reported once a Justiciar has seen it. A report without fields is one call, `CnP.Report`:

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

**Martial law during a siege,** as [`example-war`](../../mods/ExampleWar) has it. Whiterun can share its code with other jurisdictions, as in
the Vanilla law, so while the siege lasts the mod gives it a code of its own, a copy of its code with theft's fine tripled. Afterwards it puts back
Whiterun's code, unless the player has changed it since:

```papyrus
string Property CodePath = "/jurisdictions/skyrim:whiterun/code" AutoReadOnly
; A code's entry for a statute is a merge patch on it in that code.
string Property Tripled = "{ \"punishments\": { \"fine\": { \"params\": { \"gold\": \"=max(1, floor(incident.count * incident.unitValue * 1.5))\" } } } }" AutoReadOnly
string before   ; Whiterun's code as JSON, such as "\"vanilla:hold\""

Function SiegeBegins()
    before = CnP.GetLaw(CodePath)
    string code = StringUtil.Substring(before, 1, StringUtil.GetLength(before) - 2)
    CnP.SetLaw("/codes/war:martial", CnP.GetLaw("/codes/" + code))
    CnP.PatchLaw("/codes/war:martial/statutes/vanilla:theft", Tripled)
    CnP.SetLaw(CodePath, "\"war:martial\"")
EndFunction

Function SiegeEnds()
    if CnP.GetLaw(CodePath) == "\"war:martial\""
        CnP.SetLaw(CodePath, before)
    endif
    CnP.SetLaw("/codes/war:martial", "null")   ; refused while a jurisdiction names it
EndFunction
```

**Hunters:** a mod that only brings NPCs, as [`example-hunters`](../../mods/ExampleHunters) does. An enforcement rule of the player's law names their
faction; the mod brings them while it applies. CnP chooses one, and begins whichever encounter it names:

```papyrus
Event OnInit()
    RegisterForModEvent("CnP_EnforcementChanged", "OnEnforcementChanged")   ; and again from the player alias's OnPlayerLoadGame
EndEvent

Event OnEnforcementChanged(string asEvent, string asArg, float afArg, Form akSender)
    Actor leader = Hunters[0].GetActorReference()   ; made by an alias of the quest, kept disabled
    if CnP.IsEnforcerWanted(leader)
        BringHuntersNearPlayer()
    elseif CnP.GetCustody() == "" && !IsHunter(CnP.GetEnforcer(CnP.GetRunningEncounter()))   ; keep them while one is the enforcer, and in custody
        SendHuntersHome()
    endif
EndEvent
```

**An ambush:** the encounter `ambush:roadside`, as [`example-ambush`](../../mods/ExampleAmbush) has it. The enforcement rule picks the
enforcer, such as a hunter of `example-hunters`, and the mod brings the rest of the gang. The enforcer alias's package brings the enforcer to greet the
player. The lines for fighting and running read globals that the mod sets from the law, and surrendering is always offered; each line's fragment calls
the quest:

```papyrus
Event OnCnPEncounter(string asEncounter)
    string[] usable = CnP.GetResponses(asEncounter)
    CnPExampleAmbushFight.SetValue((usable && usable.Find("ambush:fight") >= 0) as int)   ; the condition of the line for fighting
    CnPExampleAmbushRun.SetValue((usable && usable.Find("ambush:run") >= 0) as int)
    BringGang(CnP.GetParamFloat(asEncounter, "gang") as int)   ; as many as the law's rule sets
EndEvent

Function Surrender()
    CnP.SubmitTo(Ambusher.GetActorReference())
EndFunction

Function Fight()
    if CnP.ChooseResponse("ambush:roadside", "ambush:fight")
        StartFight()   ; bringing the ambusher down calls CnP.CancelEncounter, and losing calls CnP.SubmitTo
    endif
EndFunction

Function Run()
    if CnP.ChooseResponse("ambush:roadside", "ambush:run")
        StartFight()   ; getting away calls CnP.CancelEncounter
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

**A courtroom** as a presenter, `magistrate:court`, as [`example-magistrate`](../../mods/ExampleMagistrate) has it. The NPC the player submitted
to, in the presenter's enforcer alias, walks them to the courtroom that the jurisdiction's param names. Getting away is a crime of the mod's own. At the
courtroom the magistrate reads the sentence, and each of the player's answers accepts it one way:

```papyrus
Event OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)
    jurisdiction = akJurisdiction
    Courtroom.ForceRefTo(CnP.GetParamForm("magistrate:court", "courtroom") as ObjectReference)   ; where the bailiff's package walks
    GotoState("Escort")
    RegisterForSingleUpdate(1.0)
EndEvent

State Escort
    Event OnUpdate()
        if PlayerGotAway()
            CnP.SendReport(CnP.BeginReport("magistrate:flight", None, jurisdiction))   ; enforcement rules match it
            CnP.EndCustody("magistrate:court")
        elseif AtCourt()
            Present()                                 ; then the magistrate greets the player
        else
            RegisterForSingleUpdate(1.0)
        endif
    EndEvent
EndState

; The sentence as it is, served in jail by the law's conversion of the fine, and with mercy where the law makes it available (0 otherwise).
Function Present()
    sentence = CnP.GetSentence()
    served = CnP.Convert(sentence, "skyrim:fine", ConversionToJail(sentence))
    merciful = CnP.ApplyModifier(sentence, "magistrate:mercy")
    ShowAnswers()                                     ; the globals the lines' conditions and text read
EndFunction

; The answers' fragments: the sentence as it is (0), served (1) or with mercy (2), asked for again if it changed meanwhile.
Function Accept(int aiWay)
    if !CnP.AcceptSentence(SentenceOf(aiWay))
        Present()
        CnP.AcceptSentence(SentenceOf(aiWay))
    endif
EndFunction
```

## 4. Expressions

A value of the law or of a definition that starts with `=` ([04 §2](04-definitions-and-the-law.md#2-format)) is an ExprTk expression, with loops, assignment and local variables switched off, so it always ends and changes nothing. `if(condition, a, b)` is available, and text is written in single quotes: `charges('skyrim:murder')`.

Each place reads what it has, as `Place` in [`Expression.h`](../../CrimeAndPunishment/src/core/Expression.h) lists. Statutes, `forget` and
`share` make the charges, so they can't read them.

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

- **Kinds of value:** `is`, `has`, `in_faction`, `worn` and `away` give 1 or 0; a name with `days` gives game days, such as 1 / 24 for an hour.
- **Names:** wherever a crime, tag or statute can be named, a name without a colon is a tag; with one, it is a crime if one is installed with that ID,
  otherwise a statute, so a statute can't have the ID of an installed crime.
- **Functions** are built in, or registered by C++ mods as `namespace.name`, such as `necromancy.skill` ([§5](#5-c)).

## 5. C++

The header is [`CnP/API.h`](../../CrimeAndPunishment/include/CnP/API.h). It has each function of the Papyrus API, which the Papyrus functions call,
and what only C++ has: expression functions ([§4](#4-expressions)), listeners, the law files that `ImportLaw` can name (`ListLawFiles`) and why CnP
stopped at load (`ListErrors`). `Report` takes a report's fields at once. A handler is a quest ([02 §4](02-architecture.md#4-extension-points)), and
its mod makes its calls from the quest's scripts or from C++. CnP's menu uses the API as mods do.

[`example-cpp`](../../mods/ExampleCpp) reports raising a hold's dead, gives the law the skill level the raising spell needs, and lays the
dead to rest when the player accepts that hold's sentence:

```cpp
// At kPostLoad.
api = CnP::API::Request();
api->RegisterFunction("necromancy.skill", &skill);  // its law file: "gold": "=100 + 4 * necromancy.skill(incident.effect)"
api->Listen(&sentenceAccepted, CnP::API::MaskOf(CnP::API::EventType::kSentenceAccepted));

// When the player's raising spell is applied to a dead NPC of a hold.
const CnP::API::Field fields[]{ { .name = "effect", .number = static_cast<double>(effect->GetFormID()), .text = nullptr } };
api->Report({ .crime = "necromancy:raising", .victim = dead->GetFormID(), .jurisdiction = hold->GetFormID(), .fields = fields, .fieldCount = 1 });
```

## 6. Example mods

One per extension point. Each is a separate mod in [`mods`](../../mods), tested in game ([03 §7.10](03-engine-integration.md#710-the-example-mods)). The example law files that reproduce other mods are in [07 §2](07-compatibility.md#2-replaced-by-law-files).

| Example | Shows | Needs |
| --- | --- | --- |
| `example-talos` | a new crime, and a jurisdiction for it merged into the law | JSON, Papyrus, plugin |
| [`example-vigilants`](../../mods/ExampleVigilants) | a law file alone: Vigilants start the guards' arrest for crimes tagged `heresy`, which a statute of the file charges | JSON |
| [`example-hunters`](../../mods/ExampleHunters) | NPCs of its own, brought while an enforcement rule asks for them | Papyrus, plugin |
| [`example-ambush`](../../mods/ExampleAmbush) | an encounter with an enforcer alias and responses of its own, ending in custody or cancelled, and a law file that pairs it with `example-hunters` | JSON, Papyrus, plugin |
| [`example-war`](../../mods/ExampleWar) | changing the player's law during a siege of Whiterun, and putting it back | Papyrus, plugin |
| `example-favor` | modifiers merged into the law, one of them available once the player has done a quest of its plugin (a Creation Kit condition) | JSON, Papyrus, plugin |
| `example-labor` | a new punishment, and a law file that converts fines into it | JSON, Papyrus, plugin |
| [`example-magistrate`](../../mods/ExampleMagistrate) | custody as an escort to court, with an escape, and sentencing as a courtroom scene | JSON, Papyrus, plugin |
| `example-defeat` | a lost fight outside any encounter that ends with the player submitting to the winner | Papyrus, plugin |
| [`example-cpp`](../../mods/ExampleCpp) | a crime detected and reported by a DLL, an expression function, a listener | JSON, C++ |
