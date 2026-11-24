# 01 — Concepts

## 1. What CnP is

*Crime and Punishment* (CnP) is an SKSE framework that replaces Skyrim's crime system. It is the authority: crimes are reported to it, it holds what is known, and it works
out what follows. Mods do the rest: they define crimes, laws and punishments, notice and report crimes, and talk to the player. The original game's content is one such mod,
*Vanilla*.

| Original game | With CnP |
| --- | --- |
| 7 hardcoded crimes | any mod defines crimes and reports them |
| one bounty per faction | each faction's **laws** turn each crime into a **charge** with its own punishments |
| a hold never forgets, and never tells another | a jurisdiction **forgets** and **shares** what it knows, by crime |
| guards react to gold thresholds | **enforcement rules** react to which charges you face |
| one arrest dialogue | **encounters** and **sentencing**, presented however a mod likes |
| fine or jail | any number of **punishments**, merged into one sentence |
| fixed at load time | everything can change during play |

| Stage | CnP | Mods |
| --- | --- | --- |
| Crime | stores incidents and which jurisdictions know of them | define crimes, notice and report them, set what is forgotten and shared |
| Law | works out the charges | supply the laws |
| Enforcement | works out which measures are active, and tells their handlers | supply the rules; carry out measures |
| Encounter | says which responses are available; decides the outcome | present the responses, carry them out |
| Sentencing | says which modifiers are available, what the sentence is, and what can be converted | choose modifiers and conversions, present, accept |
| Punishment | says what is due, and tells the handlers one after the other | define punishments; carry them out |

Measures and punishments can also name one of CnP's built-in handlers, which use the engine: its guards, its fine, its confiscation and its jail
([04 §4.5](04-definitions-and-laws.md#45-built-in-handlers-and-the-engines-reports)).

## 2. Principles

1. **All crime state is in CnP.** The engine's crime functions stay callable, with CnP behind them.
2. **Each part only says that its own part is done.** CnP decides when a stage is over and what comes next, because several parts can be involved.
3. **CnP has no crimes, laws, dialogue or scenes of its own, and detects nothing.** The engine and mods report. Vanilla is a mod like any other.
4. **A report stands.** It ends with a sentence, a pardon, or by being forgotten.
5. **Crimes don't merge.** Each incident is its own charge. Punishments and measures merge.
6. **Rules are data and can change during play.** The rules in force apply until a sentence is accepted.
7. **Enforcers don't judge.** They bring you to sentencing or fail to.
8. **Reuse before build.**

## 3. Overview

```mermaid
flowchart LR
    R[Engine or mod<br/>reports a crime] --> I[Incident, known to<br/>a jurisdiction]
    I --> C[Charges<br/>from the laws]
    C --> M[Measures from the<br/>enforcement rules]
    M --> N[Encounter]
    N -->|averted| M
    N -->|sentencing| S[Sentencing]
    S --> P[Punishments]
```

## 4. Terms

| Term | Meaning |
| --- | --- |
| **Crime** | A kind of crime, e.g. `skyrim:theft`. |
| **Incident** | One reported occurrence of a crime: whom, where, when, details. |
| **Jurisdiction** | A legal authority, backed by a faction: a hold, the Thalmor, a guild. |
| **Awareness** | Which incidents a jurisdiction knows of: reported to it or shared with it, and not forgotten. |
| **Law** | A rule that turns a matching incident into a charge. |
| **Code** | The set of laws a jurisdiction applies. Codes can extend other codes. |
| **Charge** | One law of a jurisdiction applied to one incident it knows of. |
| **Criminal record** | The incidents you have been sentenced for. |
| **Enforcement rules** | Per jurisdiction: which charges lead to which measures. |
| **Measure** | Something a jurisdiction does about you: confront, send hunters, put up posters. |
| **Encounter** | An enforcer (guard, hunter, …) confronting you. |
| **Response** | What you do in an encounter: submit, resist, flee, bribe, persuade. |
| **Custody** | From an encounter's `sentencing` outcome until the sentence is accepted. |
| **Modifier** | Something that changes a sentence: a jarl's mercy, guild influence. |
| **Punishment** | A kind of consequence, e.g. `skyrim:fine`, `skyrim:jail`, `labor:service`. |
| **Sentence** | The merged punishments of all charges, with the chosen modifiers and conversions. |
| **Conversion** | Turning a punishment, or part of it, into another, if its definition allows: serve days to avoid paying, pay to reduce the days. |
| **Presenter** | The mod that shows an encounter or sentencing to the player. |
| **Handler** | What carries out a measure, response or punishment: a mod's code, or one built into CnP. |
| **Fact** | A named number that rules read and mods set, e.g. `civilwar:whiterun_siege`. |
| **Setting** | A fact that the player can change in CnP's menu. |
| **Amendment** | A removable change on top of the definitions. |
| **Module** | A folder of definitions. A mod ships one or more. |

## 5. Crimes, laws and charges

A crime definition declares what can be reported:

```jsonc
{ "crimes": { "skyrim:theft": {
    "title": "$CnP_Crime_Theft",
    "tags": ["property"],
    "fields": { "item": "form", "count": "int", "unit_value": "int", "owner": "form" } } } }
```

A report tells a jurisdiction what happened. It is made when the jurisdiction learns of the crime, which may be later than the crime. Noticing the crime, and witnesses who
may still be stopped on their way to a guard, are up to the reporter. The engine reports the original game's crimes; mods report
their own.

The jurisdiction is the one named in the report, else by the crime's definition, else the victim's crime faction.

A law matches **one incident** and produces **one charge**. 47 thefts are 47 charges; a presenter may show them as "Theft ×47". Charges follow the laws in force: when
a law changes, so do the charges of open incidents.

An incident is `open`, then `sentenced` or `pardoned`. Only open incidents are judged.

### 5.1 Awareness

| A jurisdiction… | How |
| --- | --- |
| **forgets** | some crimes after some days, and others never: petty theft after a week, murder never. The days can count only under a condition, such as while you stay away. They start again when an enforcer sees you, or when you commit another such crime |
| **shares** | some of its crimes with other jurisdictions, after some days and under a condition: allied holds tell each other of murders |

- A forgotten incident is no charge any more, and measures based on it end. One that no jurisdiction knows of any more is dropped. Punishments due aren't forgotten.
- A jurisdiction that hears of an incident elsewhere judges it by its own laws, which may ignore it. Only the jurisdiction where it happened shares it.
- A sentence settles an incident everywhere. So does a pardon from where it happened; another jurisdiction's pardon counts only there.

## 6. Enforcement

```jsonc
{ "enforcement": { "realism:hold": { "rules": {
    "petty": {
      "match": { "tags": ["property"] },
      "measures": { "stop": { "type": "skyrim:confront" } } },
    "murder": {
      "match": { "crimes": ["skyrim:murder"] },
      "measures": {
        "stop": { "type": "skyrim:confront", "params": { "onSight": true, "lethal": true } },
        "hunt": { "type": "hunters:dispatch", "afterDays": 7 } } },
    "unpaid": {
      "match": { "due": true },
      "measures": { "stop": { "type": "skyrim:confront" } } },
    "other": {
      "match": { "unmatched": true },
      "measures": { "stop": { "type": "skyrim:confront" } } } } } } }
```

- **Matching** is by crime, tag, law, punishment or expression. `due` matches punishments still owed from an earlier sentence. `unmatched` covers everything else, so crimes
  from unknown mods are handled too.
- **Measures of the same type merge.** 200 lockpickings stay non-lethal, one murder is lethal.
- **Volume counts only when a rule says so:** `"when": "=count('burglary:lockpick') >= 50"`.
- **Time:** `afterDays` delays a measure. When rules differ, the earliest start applies.
- **Carrying out:** a measure's handler carries it out. With the built-in `cnp:guards`, the engine's guards do, asking CnP before they arrest or attack.

## 7. Encounters

```mermaid
sequenceDiagram
    participant E as Enforcer
    participant C as CnP
    participant P as Presenter
    participant H as Handler
    E->>C: has reached you
    C->>P: present the encounter
    P->>C: which responses are available?
    C-->>P: responses
    P->>C: this one was chosen
    C->>H: carry it out
    H->>C: succeeded or failed
    Note over C: decides the outcome
```

| Outcome | Meaning | Examples |
| --- | --- | --- |
| `sentencing` | you are in custody | submit, surrender, being subdued |
| `averted` | no sentencing now; the charges stay | flee, resist, bribe, persuade |
| `continue` | nothing is settled, choose again | failed persuasion, not enough gold |

- **A response is data:** when it is available, its values (such as a bribe's price), and the outcome and effects of success and failure. The handler only says whether it
  succeeded. Without a handler it succeeds at once, like submitting.
- **Any mod can add, remove or restrict responses.**
- **Some responses are noticed, not picked,** such as running.
- **Effects:** suspend a measure for some hours, start one for some hours, or report a crime.
- **A response can be allowed in custody,** so escaping on the way to court is possible.
- **One encounter at a time.** It ends undecided when its presenter closes it, when another opens, or when no charges are left.

## 8. Sentencing

The laws determine the sentence: the punishments of all charges, merged by type. Two things can change it, modifiers and conversions.

```mermaid
sequenceDiagram
    participant P as Presenter
    participant C as CnP
    P->>C: which modifiers are available?
    C-->>P: modifiers
    Note over P: chooses none, one or several
    P->>C: what is the sentence with these?
    C-->>P: charges, laws, punishments,<br/>and which can be converted
    Note over P: presents it
    P->>C: what is it with this conversion?
    C-->>P: the changed sentence
    P->>C: accepted
    Note over C: if still valid: incidents are<br/>sentenced, punishments are due
```

- **Asking changes nothing.** If the rules or charges change before the sentence is accepted, or custody ends, CnP refuses it and the presenter asks again.
- **Merging:** each punishment type defines how its parameters combine.
- **Modifiers** scale, add or remove punishments, of selected charges or of the whole sentence, in that order. The presenter decides which to apply: it may ask the player,
  run a speech check, or always grant a jarl's mercy. One that must be earned depends on a fact: a trial-by-combat mod sets `trial:won`.
- **Conversions** belong to a punishment's definition: into what, at which rate, whole or in part, and when. Many punishments have none, and any
  mod can add one. What was converted can't be converted again.
- **A punishment can require something,** such as enough gold for a fine, so the presenter knows what can be carried out now. Accepted anyway, it fails and stays due.
- **Every value keeps the charges, modifiers and conversions that produced it,** so it can be explained.
- **No encounter is needed.** A mod can ask for a sentence at any time, for example when you turn yourself in.

| Merged by the laws | Conversion | Result |
| --- | --- | --- |
| fine 150, confiscation | fine → jail, whole | jail 1 day, confiscation |
| jail 5 days | jail → fine, 2 days | jail 3 days, fine 400 |
| execution | none | execution |

### 8.1 Presenters

The presenter owns everything the player sees and hears: a conversation with the enforcer, a message box, or a courtroom scene where you plead, the verdict is read and
you choose how to settle it.

Each encounter names its presenter, and each jurisdiction the one for sentencing, so two mods never present the same thing. CnP tells it when to begin. Where none is
named, the mod that opened the encounter can present it; one opened by the engine's guards ends undecided.

### 8.2 Punishments

- Punishments are carried out **one at a time, in their order.** A handler only says that its own punishment is done or failed.
- **The stage is over when every punishment is done or failed.** CnP then sends an event. Until then, that jurisdiction's measures pause.
- **A failed or interrupted punishment stays due.** You broke out of jail: the jail time is still owed. It is part of the next sentence, and enforcement rules can act on it.
- A punishment whose handler is missing fails.

## 9. Example: the original game

1. You steal a 300-gold necklace from Belethor's shop. The engine notices that a guard saw it, and reports.
2. CnP records `skyrim:theft { count: 1, unit_value: 300 }` in Whiterun. The engine adds no bounty.
3. Vanilla's theft law gives a fine of ⌊1 × 300 × 0.5⌋ = 150, using the faction's multiplier, and confiscation.
4. Vanilla's enforcement rules make `skyrim:confront` active, which `cnp:guards` carries out. The engine alerts the guards nearby.
5. A guard reaches you. Instead of the engine's greeting, CnP opens an encounter. Vanilla starts a conversation, asks for the responses and shows them as lines.
6. You submit. Vanilla asks for the modifiers; you aren't in the Thieves Guild, so there are none. It asks for the sentence: a fine of 150, which can be
   converted to 1 day in jail, and confiscation. It shows: pay 150, or serve 1 day.
7. You pay. CnP marks the incident `sentenced`. `cnp:confiscate` moves the stolen goods to the evidence chest, then `cnp:fine` takes 150 gold. The next guard who asks is told no.

| Original option | In CnP |
| --- | --- |
| Resist arrest, bribe, persuade | responses; the outcome is `averted` |
| "Never mind" for a petty bounty | response; that guard lets it go for a day |
| Thane's influence, once per hold | response whose handler pardons |
| Thieves Guild | modifier `skyrim:guild_influence` |
| Pay | the sentence as it is |
| Go to jail | the fine, converted to jail |
