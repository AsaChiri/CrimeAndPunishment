# Mod author guide

Crime and Punishment (CnP) keeps a record of every crime, works out charges and sentences, and decides when each piece of content is used,
following the rules of the player's law. The content comes from mods: crimes and their reports, the NPCs who come for the player and what happens
when they do, punishments, and how the player is held and sentenced. The original game's content is made the same way: the CnP Starter Pack uses
only the API this guide describes.

The [reference](reference.md) has the data formats, the expressions and the events; the functions are in [`CnP.psc`](../../CrimeAndPunishment/papyrus/CnP.psc)
and [`CnP/API.h`](../../CrimeAndPunishment/include/CnP/API.h).

## How CnP works

```mermaid
flowchart LR
    R[Your mod or Vanilla Reports<br/>reports a crime] --> I[Incident, known to<br/>a jurisdiction]
    I --> C[Charges,<br/>by the statutes]
    C --> E[Enforcement rules:<br/>which NPCs, which encounter]
    E --> N[Encounter:<br/>the NPC comes, responses]
    N -->|cancelled| E
    N -->|the player submits| S[Custody and sentencing,<br/>by the presenter]
    S --> P[Punishments]
```

1. **A crime is reported** to a **jurisdiction**, the law's rules for a crime faction, such as a hold. It becomes an **incident**.
2. The jurisdiction's **statutes** turn each incident into **charges**, with punishments.
3. **Enforcement rules** say in which case which NPCs start which **encounter**. CnP picks a loaded NPC and fills the encounter's alias with it.
4. The encounter's mod brings the NPC and offers its **responses**. It ends when the player **submits** to an NPC, or when the mod cancels it.
5. Submitting puts the player in **custody**: the jurisdiction's **presenter** shows the **sentence**, applies modifiers and conversions, and has it
   accepted.
6. CnP tells each **punishment**'s handler to carry it out, one after the other.

| Who | Decides |
| --- | --- |
| CnP | everything in between: incidents, charges, which rule applies, which NPC, which responses can be used, the sentence, the order of punishments |
| The law, the player's | which crimes are charged with what, who comes when, which responses can be used, the numbers |
| Your mod | what your content is and does: when a crime happens, what the NPC says, what a response does, how a punishment is carried out |

Your content is used only when the player's law names it. Each save's law starts empty, and the player imports one, such as *Vanilla*, so ship a
law file that names your content, for the player to import or for your mod to merge in, as shown below.

Each part tells CnP what happened in that part, and CnP runs what follows: an encounter's mod says that the player submitted (`SubmitTo`) or that
the encounter is cancelled (`CancelEncounter`), a presenter that the sentence is accepted (`AcceptSentence`) or that custody ended
(`EndCustody`), and a punishment's handler that it is done (`PunishmentDone`).

The engine's crime functions don't drive CnP. Setting crime gold, paying it and `SendPlayerToJail` do nothing in CnP, and clearing a faction's
crime gold pardons its jurisdiction. Use the API to report crimes, to pardon, and to have the player submit.

## What to use

| I want to… | Use |
| --- | --- |
| add a crime | a definition, and a report from Papyrus or C++ |
| decide whether and when the engine's crimes are reported, such as by witnesses | crimes of my own for them, reported from C++, and a law that turns off Vanilla Reports' |
| make NPCs come for the player | an enforcement rule that names them. If they are my own, I bring them near the player while `IsEnforcerWanted` |
| add what happens when they come: a conversation, a scene, an ambush | an encounter: a definition, and a quest with one enforcer alias |
| add a punishment | a definition, and a quest as its handler |
| hold custody and present the sentence | a presenter: a definition, and a quest, with an enforcer alias if it uses the NPC |
| let the player set the numbers my content uses, such as a bribe's price | params in its definition, which the law sets |
| decide when my content is used | a law file the player imports, or one my mod merges into the law |
| follow world events, such as a war | change the law when they happen and put back what the player had, or set a global variable that the law reads |
| let an NPC defeat the player, or the player turn themselves in | `SubmitTo` that NPC |
| react to the player's crimes without coming for them, such as a shop | `GetCharges` or `GetIncidents` |
| give the law a calculation | a C++ expression function |
| react when something happens | an SKSE mod event, a Story Manager event, or a C++ listener |
| let the player adjust my mod | a menu of my own |

## Your mod's files

```text
Data/
├── MyMod.esp                                         quests, NPCs, dialogue
├── Scripts/, Source/Scripts/                         compiled against CnP.psc, which CnP installs in Source/Scripts
└── SKSE/Plugins/CrimeAndPunishment/
    ├── Definitions/MyMod/*.json                      your crimes, encounters, punishments, presenters
    └── Laws/MyMod.json                               your law file
```

Use a namespace of your own for IDs, such as `mymod:smuggling`. A C++ mod copies [`CnP/API.h`](../../CrimeAndPunishment/include/CnP/API.h), which is
MIT, as are the [example mods](#example-mods), whose files you can take as they are.

## A crime

Define it, with the fields a report carries:

```jsonc
// Definitions/Talos/crimes.json
{ "crimes": {
    "talos:worship": { "title": "$Talos_Worship", "tags": ["heresy"], "fields": { "shrine": "form" } } } }
```

Report it when it happens, to the crime faction that learns of it. A report without fields is one call, `CnP.Report`:

```papyrus
int incident = CnP.BeginReport("talos:worship", None, ThalmorFaction)
CnP.SetFieldForm(incident, "shrine", akShrine)
CnP.SendReport(incident)
```

`BeginReport` returns 0 when the crime isn't registered, or the law has no jurisdiction for the crime faction. Then ship a law file that gives the
jurisdictions a statute that charges the crime and the rules that send someone, and adds a jurisdiction where it needs one. Here the Thalmor's Justiciars arrest with the guards'
conversation of Vanilla Scenes; a statute's ID can't be a crime's:

```jsonc
// Laws/Talos.json. Editor IDs, such as ThalmorFaction, need powerofthree's Tweaks; 0x123~Plugin.esp works without.
{ "jurisdictions": { "talos:thalmor": { "faction": "ThalmorFaction", "presenter": "guards:conversation",
    "statutes": { "talos:heresy": { "title": "$Talos_Heresy", "match": { "crimes": ["talos:worship"] },
                                    "punishments": { "fine": { "punishment": "skyrim:fine", "params": { "gold": 500 } } } } },
    "enforcement": {
      "justiciars": { "order": 10, "who": { "faction": "ThalmorFaction" }, "encounter": "guards:arrest" } } } } }
```

To add the jurisdiction once the player has a law, and never again after that, so that what the player removes stays removed:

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
        string error = CnP.ImportLaw("Talos", true)    ; merged into the law
        if error != ""
            Debug.Trace("Talos: " + error)             ; tried again at the next change of the law
            return
        endif
    endif
    added = true
    UnregisterForModEvent("CnP_LawChanged")
EndFunction
```

## NPCs who come for the player

Any NPC can be an enforcer: an enforcement rule's `who` names them, by faction, keyword and conditions. CnP chooses among loaded NPCs, so a mod
with NPCs of its own brings them while a rule asks for them, as [`example-hunters`](../../mods/ExampleHunters) does:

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

The rule names whichever encounter they start: the guards' arrest, or one of another mod.

## An encounter

An encounter is a quest with one reference alias, the **enforcer alias**. CnP begins the encounter by filling it with the NPC it chose, and clears it
when the encounter ends. Everything the enforcer does is on the alias: packages that bring them to the player and greet, dialogue conditioned on the
alias (`GetIsAliasRef`), scripts. Give the quest a high priority, so that its packages win over other quests'.

The definition names the quest, the alias, the timeout and the responses ([reference](reference.md#definitions)). The quest's script, as in
[`example-ambush`](../../mods/ExampleAmbush):

```papyrus
Event OnCnPEncounter(string asEncounter)
    string[] usable = CnP.GetResponses(asEncounter)
    CnPExampleAmbushFight.SetValue((usable && usable.Find("ambush:fight") >= 0) as int)   ; the condition of the line for fighting
    CnPExampleAmbushRun.SetValue((usable && usable.Find("ambush:run") >= 0) as int)
    BringGang(CnP.GetParamFloat(asEncounter, "gang") as int)   ; as many as the law's rule sets
EndEvent

Function Surrender()       ; always offered
    CnP.SubmitTo(Ambusher.GetActorReference())
EndFunction

Function Fight()
    if CnP.ChooseResponse("ambush:roadside", "ambush:fight")
        StartFight()   ; bringing the ambusher down calls CnP.CancelEncounter, and losing calls CnP.SubmitTo
    endif
EndFunction
```

The law decides which of your responses can be used, and submitting is always offered. A response ends in one of three ways: the player submits
to an NPC (`SubmitTo`), the encounter is cancelled and the charges stay (`CancelEncounter`), or nothing is settled and the player chooses again,
with no call. CnP cancels the encounter itself when its timeout runs out or nothing is left to sentence; if the enforcer dies, your mod decides
what happens.

What follows a response is up to the law. CnP logs each response the player chooses, and enforcement rules can read the log, as in
`days_since('guards:resist') < 2 / 24`.

## A punishment

A quest whose script carries it out when CnP says so, then says how it went:

```papyrus
Event OnCnPPunishment(string asPunishment)
    Work(CnP.GetParamFloat(asPunishment, "days"), CnP.GetJurisdiction(asPunishment))
    CnP.PunishmentDone(asPunishment, true)      ; false when it failed: it stays due, with those after it
EndEvent
```

A punishment begins where sentencing left the player. `OnCnPPunishmentEnded` tells the script to stop, also when a mod clears it.

## A presenter

The presenter owns custody: everything the player sees from submitting until the sentence is accepted, on the spot or somewhere else. Each
jurisdiction names one. If the definition declares an alias, CnP puts the NPC the player submitted to in it. As in
[`example-magistrate`](../../mods/ExampleMagistrate), whose bailiff walks the player to court:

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
            CnP.SendReport(CnP.BeginReport("magistrate:flight", None, jurisdiction))   ; a crime of its own, which rules can match
            CnP.EndCustody("magistrate:court")
        elseif AtCourt()
            Present()
        else
            RegisterForSingleUpdate(1.0)
        endif
    EndEvent
EndState

Function Present()
    sentence = CnP.GetSentence()
    served = CnP.Convert(sentence, "skyrim:fine", ConversionToJail(sentence))   ; 0 when the law has no such conversion
    merciful = CnP.ApplyModifier(sentence, "magistrate:mercy")                  ; 0 when the modifier isn't available
    ShowAnswers()
EndFunction

Function Accept(int aiWay)
    if !CnP.AcceptSentence(SentenceOf(aiWay))   ; out of date: ask again
        Present()
        CnP.AcceptSentence(SentenceOf(aiWay))
    endif
EndFunction
```

A presenter can offer any modifier the law makes available, by its label, and any conversion.

## A defeat

However a fight began, and with or without an encounter, the player who loses can submit to the winner. `SubmitTo` returns false when that NPC's
jurisdiction has nothing to sentence:

```papyrus
Function PlayerDefeatedBy(Actor akWinner)
    if !CnP.SubmitTo(akWinner)
        HandleDefeatMyself(akWinner)
    endif
EndFunction
```

## Changing the player's law

The law is the player's, so a mod that changes it:

- reads what the player has set, and changes only what it needs;
- adds its content once, so that what the player removes stays removed;
- puts something back only if the player hasn't changed it since.

[`example-war`](../../mods/ExampleWar) triples Whiterun's theft fine during a siege. It puts `war:theft`, a copy of Whiterun's theft statute
with the higher fine, in place of theft, and puts theft back when the siege ends, unless the player has taken `war:theft` out or put theft back since:

```papyrus
string Property Statutes = "/jurisdictions/skyrim:whiterun/statutes/" AutoReadOnly
string Property Tripled = "{ \"punishments\": { \"fine\": { \"params\": { \"gold\": \"=max(1, floor(incident.count * incident.unitValue * 1.5))\" } } } }" AutoReadOnly
string before   ; Whiterun's theft statute as JSON, while martial law runs

Function SiegeBegins()
    string theft = CnP.GetLaw(Statutes + "vanilla:theft")
    if theft == "" || CnP.GetLaw(Statutes + "war:theft") != ""
        return
    endif
    CnP.SetLaw(Statutes + "war:theft", theft)
    CnP.PatchLaw(Statutes + "war:theft", Tripled)
    CnP.SetLaw(Statutes + "vanilla:theft", "null")
    before = theft
EndFunction

Function SiegeEnds()
    if CnP.GetLaw(Statutes + "war:theft") != "" && CnP.GetLaw(Statutes + "vanilla:theft") == ""
        CnP.SetLaw(Statutes + "vanilla:theft", before)
        CnP.SetLaw(Statutes + "war:theft", "null")
    endif
    before = ""
EndFunction
```

A mod can also add, once, a part of the law that reads a global variable of its plugin, and from then on only set the variable:
`"when": "=global('0x802~MyMod.esp') == 1"`.

## C++

An SKSE plugin has every call of the Papyrus API, and also registers expression functions and listens to events. As in
[`example-cpp`](../../mods/ExampleCpp):

```cpp
// At kPostLoad or later. nullptr when CnP isn't installed.
api = CnP::API::Request();
api->RegisterFunction("necromancy.skill", &skill);  // its law file: "gold": "=100 + 4 * necromancy.skill(incident.effect)"
api->Listen(&sentenceAccepted, CnP::API::MaskOf(CnP::API::EventType::kSentenceAccepted));

// When the player's raising spell is applied to a dead NPC of a hold.
const CnP::API::Field fields[]{ { .name = "effect", .number = static_cast<double>(effect->GetFormID()), .text = nullptr } };
api->Report({ .crime = "necromancy:raising", .victim = dead->GetFormID(), .jurisdiction = hold->GetFormID(), .fields = fields, .fieldCount = 1 });
```

Functions and listeners are called on the main thread. An expression function is quick and changes nothing.

## Translating

Write your mod's text in English, and put each language's in the game's formats. CnP and the game show the game's language where it has the
text, and English where it doesn't.

- **Definitions and law files:** a title, label or description is a `$KEY`, such as `"title": "$MyMod_Smuggling"`. CnP finds it in
  `Interface/Translations/<name>_<LANGUAGE>.txt`, where `<name>` is your folder of definitions, `MyMod`, or your law file's name, and
  `<LANGUAGE>` is the game's, such as `ENGLISH` or `CHINESE`. A file is UTF-16 LE with a BOM, a line per text: the key, a tab, and the text.
- **Your plugin:** mark it localized, and give each text its languages. The game reads `Strings/MyMod_<Language>.STRINGS` and the two other
  strings files of its language, and shows nothing for a language that has none, so ship every language's, copied from English where you have no
  translation.
- **Translating someone else's mod:** make a mod with the translation files and strings files of your language, under the same names, to be
  installed after it. It changes none of the original's files.

## Example mods

Each is a separate mod in [`mods`](../../mods), tested in the game. The example mods' download installs any of them, with their sources.

| Example | Shows | Uses |
| --- | --- | --- |
| [`example-vigilants`](../../mods/ExampleVigilants) | a law file alone: the Vigilants of Stendarr start the guards' arrest for crimes tagged `heresy` | JSON |
| [`example-hunters`](../../mods/ExampleHunters) | NPCs of its own, brought while an enforcement rule asks for them | Papyrus, plugin |
| [`example-ambush`](../../mods/ExampleAmbush) | an encounter with its own responses, ending in custody or cancelled, and a law file that pairs it with `example-hunters` | JSON, Papyrus, plugin |
| [`example-war`](../../mods/ExampleWar) | changing the player's law during a siege, and putting it back | Papyrus, plugin |
| [`example-magistrate`](../../mods/ExampleMagistrate) | custody as an escort to court, with an escape, and sentencing as a courtroom scene | JSON, Papyrus, plugin |
| [`example-cpp`](../../mods/ExampleCpp) | a crime reported by a DLL, an expression function, a listener | JSON, C++ |

## Testing your mod

- **CnP's menu:** the *Installed* page shows your definitions and what in the law uses them, the *Status* page what CnP knows, and the *Debug*
  page reports, pardons and submits.
- **The console command** `cnp`, with ConsoleUtil Extended: `cnp report <crime>` against the selected reference, `cnp charges <jurisdiction>` for a
  jurisdiction's charges, `cnp submit` to the selected NPC. `cnp` alone lists the commands.
- **The log,** `CrimeAndPunishment.log` in the SKSE log folder: the errors in definition files and refused changes of the law, and each call to the
  engine's crime functions that CnP ignored, with the script that made it.
- **Shadow mode:** with `bShadowMode = true` under `[Diagnostics]` in `SKSE/Plugins/CrimeAndPunishment.ini`, the engine's crime system runs as in
  the original game while CnP records incidents and works out charges, without acting.
- **Automated tests in the game:** CnP's own run on the [Skyrim Test Framework](../../extern/SkyrimTestFramework), which runs Catch2 tests
  from an SKSE plugin.

## Common issues

| What happens | Why, and what to do |
| --- | --- |
| A report returns 0 | the crime isn't registered (not defined, or the law turns it off), or the law has no jurisdiction for that crime faction |
| Nothing comes of a report | none of the jurisdiction's statutes matches it, or no enforcement rule applies. The player's law must name your content |
| "CnP stopped at load" | a definition file doesn't match its schema or names something missing, or the law names something not installed. The log and the menu list each error |
| Your quest gets no events | the handler quest isn't running, or the definition names another form. An alias is found by name, ignoring case |
| The enforcer doesn't come | another quest holds the NPC in an alias with packages and a higher priority. Give your quest a high priority. CnP doesn't choose an NPC in combat or in a scene |
| Mod events stop after a load | registrations end at each load: register again from a player alias's `OnPlayerLoadGame` |
| A quest's dialogue doesn't load | a quest that starts with the game and has topics needs its plugin's SEQ file, which the Creation Kit writes |
| A line's conditions see old values | CnP's event can reach the script after the line has begun. Ask CnP again in the line's fragment |
| `AcceptSentence` returns false | the sentence is out of date: something it was worked out from changed. Ask for it again |
| A sentence ID stops working | sentence IDs last until a game is loaded |
| An `int` or `bool` param reads 0 | read them with `GetParamFloat` |
| A change of the law is refused | the error says why. The law must still match the schema, name only what exists, and compile; a statute the law names elsewhere can't be taken out of the last jurisdiction that has it |
| Every call returns 0, `""` or `None` | CnP stopped at load |
