# 01 — Concepts

Examples are illustrative. The formats are in [04](04-definitions-and-the-law.md).

## 1. What CnP is

*Crime and Punishment* (CnP) is an SKSE framework that replaces Skyrim's crime system:

**crime → charge → enforcement → encounter → sentence → punishment**

It has three parts:

| Part | Role |
| --- | --- |
| **CnP, the center** | Takes over the engine's crime functions and holds all crime state. It works out charges, which encounters begin, the responses that can be used, sentences and conversions, tells handlers when to act, and answers the engine's questions. It defines what the engine provides: the engine's crimes, its fine, confiscation and jail, and its attack. |
| **The law, the config** | Everything that decides what follows a crime. It is the player's: one per save, starting empty, set in CnP's menu, imported and exported as JSON, and changed by mods through the API the menu uses. |
| **Mods, the content** | Crimes and their reports, NPCs, encounters with their responses, punishments, and presenters. |

The original game's arrest conversation is a mod, *Guard Conversation*. Its bounties, thresholds and arrest options are a law
file, *Vanilla*, which comes with that mod ([03 §5](03-engine-integration.md#5-the-original-game)).

```mermaid
flowchart LR
    R[Engine or mod<br/>reports a crime] --> I[Incident, known to<br/>a jurisdiction]
    I --> C[Charges<br/>from the statutes]
    C --> M[Enforcement rules:<br/>which NPCs, which encounter]
    M --> N[Encounter:<br/>responses]
    N -->|cancelled| M
    N -->|the player submits| S[Sentencing]
    S --> P[Punishments]
```

| Stage | CnP | The law | Mods |
| --- | --- | --- | --- |
| Crime | stores incidents and which jurisdictions know of them | what each jurisdiction forgets and shares | define crimes, notice and report them |
| Charge | works out the charges | which incidents are charged, with which punishments | |
| Enforcement | works out which enforcement rules apply, and chooses the NPC | in which case which NPCs start which encounter | provide NPCs |
| Encounter | begins it with the chosen NPC; says which responses can be used; logs the responses chosen | which responses can be used, and when | define encounters; show them, carry out the responses, and say how the encounter ends |
| Sentencing | says which modifiers are available, what the sentence is, and what can be converted | modifiers, merging, conversions; which presenter | presenters show the sentence, choose modifiers and conversions, accept |
| Punishment | says what is due, and tells the handlers one after the other | the order | define punishments, carry them out |

| Original game | With CnP |
| --- | --- |
| 7 hardcoded crimes | any mod defines crimes and reports them |
| one bounty per faction | each jurisdiction's **statutes** turn each incident into a **charge** with its own punishments |
| a hold never forgets, and never tells another | a jurisdiction **forgets** and **shares** what it knows, by crime |
| guards react to gold thresholds | **enforcement rules** say in which case which NPCs start which **encounter**: an arrest, an attack, an ambush |
| one arrest dialogue | any mod's encounters, and **sentencing** shown by any presenter |
| fine or jail | any number of **punishments**, merged into one sentence |
| values fixed in the game's records | the player's **law**: set in a menu, imported, exported, changed during play |

## 2. Terms

| Term | Meaning |
| --- | --- |
| **Crime** | A kind of crime, e.g. `skyrim:theft`. |
| **Report** | Telling CnP that a jurisdiction has learned of a crime. The engine reports its own crimes; mods report theirs. |
| **Incident** | One reported occurrence of a crime: whom, where, when, details. It is open until it is sentenced, pardoned or forgotten. |
| **Jurisdiction** | A legal authority, backed by a faction: a hold, the Thalmor, a guild. |
| **The law** | The player's config, kept in the save. Its sections are jurisdictions, codes, statutes, enforcement, encounters, modifiers and punishments. |
| **Law file** | The law, or a part of it, as a JSON file to import or export. |
| **Statute** | An entry of the law that turns a matching incident into a charge with punishments. |
| **Code** | The set of statutes a jurisdiction applies. A code can extend another. |
| **Charge** | One statute of a jurisdiction applied to one open incident it knows of. |
| **Pardon** | Closing incidents without a sentence. |
| **Criminal record** | The incidents you have been sentenced for. |
| **Enforcement rule** | An entry of the law that says in which case, which NPCs start which encounter. A jurisdiction names a set of them. |
| **Encounter** | What happens when an NPC comes for you: an arrest, an attack, an ambush. A mod defines it as a quest with one enforcer alias, and responses; it works with whichever NPC an enforcement rule gives it. The running encounter is the one in progress with its enforcer, until the player submits or it is cancelled. |
| **Enforcer** | The NPC of an encounter: a guard, a Vigilant, a mod's hunter. Any NPC an enforcement rule picks. |
| **Enforcer alias** | The reference alias on an encounter's or a presenter's quest that CnP fills with the enforcer. Its packages and scripts say what the enforcer does. |
| **Response** | What you do in an encounter other than submit: resist, flee, bribe, persuade, duel. Defined by the encounter; the law says whether it can be used; its mod's code says what it leads to. |
| **Response log** | Per jurisdiction: when each response was last chosen and when each encounter last ended. The law reads it. |
| **Submitting** | The player giving in to an NPC. The one way into custody ([§6.1](#61-submitting-to-an-npc)). |
| **Custody** | Being held by a jurisdiction for sentencing: from submitting to an NPC until the sentence is accepted or custody ends without one ([§6.1](#61-submitting-to-an-npc)). |
| **Sentencing** | The stage in which a sentence is shown, changed by modifiers and conversions, and accepted. |
| **Presenter** | A mod's way of holding the player in custody and showing sentencing. |
| **Punishment** | A kind of consequence, e.g. `skyrim:fine`, `skyrim:jail`, `labor:service`. |
| **Sentence** | The merged punishments of all charges, with the chosen modifiers and conversions. |
| **Modifier** | An entry of the law that changes a sentence: a jarl's mercy, guild influence. |
| **Conversion** | Turning a punishment, or part of it, into another, if the law allows: serve days to avoid paying, pay to reduce the days. |
| **Definition** | Content the law can name by ID: a crime, an encounter with its responses, a punishment, a presenter. CnP has the engine's; mods add theirs. |
| **Handler** | What CnP tells when to act: the quest of an encounter, a punishment or a presenter, or one built into CnP for what the engine provides. |
| **Fact** | A named number that mods set and the law reads, e.g. `civilwar:whiterun_siege`. |
| **Crime gold** | The engine's number for what you owe a faction. With CnP it is an answer worked out from what is owed ([04 §4.6](04-definitions-and-the-law.md#46-crime-gold)). |

## 3. Crimes, statutes and charges

- **A crime definition** says what can be reported: its fields and tags.
- **A report** tells a jurisdiction what happened. It is made when the jurisdiction learns of the crime, which may be later than the crime. Noticing the crime, and
  witnesses who may still be stopped on their way to a guard, are the reporter's business. To CnP, a report means that the jurisdiction knows.
- **The jurisdiction** is the one the report names, else the one of the victim's crime faction.
- **A statute matches one incident and produces one charge.** 47 thefts are 47 charges; a presenter may show them as "Theft ×47". An incident that no statute of the
  jurisdiction's code matches isn't charged.
- **Charges follow the law in force.** When a statute changes, so do the charges of open incidents.
- **An incident ends** with a sentence, a pardon, or by being forgotten.

### 3.1 What a jurisdiction knows

A jurisdiction knows the incidents reported to it or shared with it, until it forgets them.

| A jurisdiction… | How |
| --- | --- |
| **forgets** | some crimes after some days, and others never: petty theft after a week, murder never. The days can count only under a condition, such as while you stay away. They start again when an enforcer sees you, or when you commit another such crime |
| **shares** | some of its crimes with other jurisdictions, after some days and under a condition: allied holds tell each other of murders |

- A forgotten incident isn't charged, and enforcement based on it ends. An incident that no jurisdiction knows of any more is dropped. Punishments due stay due.
- A jurisdiction that hears of an incident from another judges it by its own statutes, which may ignore it. Only the jurisdiction where it happened shares it.
- A sentence settles an incident everywhere. So does a pardon from where it happened; another jurisdiction's pardon counts only there.

## 4. Enforcement

An enforcement rule says **in which case, which NPCs start which encounter**:

```jsonc
{ "enforcement": { "realism:hold": {
    "vigilants": {
      "order": 40,
      "match": { "tags": ["heresy"] },
      "who": { "faction": "VigilantOfStendarrFaction" },
      "encounter": "guards:arrest" } } } }
```

| Part | Says |
| --- | --- |
| `match`, `when`, `afterDays` | the case: which charges, under which condition, from when |
| `who` | which NPCs: `guards`, a faction, a keyword, or conditions on the NPC, such as seeing you or being near |
| `encounter` | the encounter they start |
| `order` | which one wins when several would use the same NPC: the lowest |

While an enforcement rule applies, CnP looks for an NPC that its `who` matches. When it finds one, the encounter it names begins, with that NPC as enforcer
([04 §4.3](04-definitions-and-the-law.md#43-enforcement)).

- **Any NPC can be an enforcer,** and any NPCs can be paired with any encounter: above, Vigilants arrest like guards; guards can spring a mod's ambush.
- **The engine's guards act on a crime as enforcers.** A fight that starts otherwise, such as a guard defending himself, is the engine's combat
  ([03 §3.2](03-engine-integration.md#32-guards-ask-cnp)).
- **A condition can count incidents:** `"when": "=count('burglary:lockpick') >= 50"`.
- **Time is a condition.** `afterDays` delays enforcement. How soon NPCs come again is a `when` on the time since an encounter or a response.
- **A mod that brings NPCs of its own** provides them, for example by spawning hunters near you while an enforcement rule asks for them.
- **Enforcement waits,** for every jurisdiction, from the moment the player submits until custody and the punishments are over. An escape ends the wait
  ([§6.1](#61-submitting-to-an-npc), [§7](#7-punishments)).
- A mod that reacts to charges without coming for you, such as a shop that turns you away, asks CnP for the charges.

## 5. Encounters

An encounter is a mod's content: what the enforcer does, what the player sees, and the responses.

```mermaid
sequenceDiagram
    participant C as CnP
    participant V as The encounter's quest
    Note over C: an enforcement rule applies:<br/>chooses an NPC
    C->>V: the encounter begins: fills the enforcer alias
    Note over V: the alias's packages and scripts<br/>bring the enforcer
    V->>C: which responses can be used?
    C-->>V: responses, from the law
    V->>C: this one was chosen
    Note over C: logs it
    Note over V: carries it out
    V->>C: the player submits, or the encounter is cancelled
```

| Whose | What |
| --- | --- |
| the encounter's: its definition and its mod | what the enforcer does; how long the encounter may take; what a response is, its label and description, how it is shown and carried out, what it costs or tests, and what it leads to |
| the law's | which NPCs start the encounter, and in which case; whether each response can be used, and when |

An encounter ends in one of two ways, and its mod's code says which:

| The mod says | Meaning | Examples |
| --- | --- | --- |
| the player submits to the enforcer | the encounter ends; custody and sentencing begin ([§6.1](#61-submitting-to-an-npc)) | coming quietly, surrendering, yielding, a lost duel, a defeat |
| the encounter is cancelled | no sentencing now; the charges stay | a flight, resisting, a bribe taken, a persuasion that worked |

While the mod says neither, nothing is settled and the player chooses again: the persuasion failed, the gold wasn't enough.

- **The encounter begins when CnP fills the enforcer alias.** Everything the enforcer then does is on the alias: walking up
  to you and greeting, or lying in wait ([03 §3.6](03-engine-integration.md#36-beginning-an-encounter)).
- **One encounter at a time.** While one runs or the alias isn't free, enforcement waits, as it does during custody and punishment
  ([§4](#4-enforcement)).
- **The player can always submit.** Every encounter's mod offers it, whatever responses the law allows.
- **The mod carries out a response,** and its code says what it leads to. A response that gets the player away cancels the encounter. The menu shows a
  response's label and description.
- **Some responses are noticed, not picked,** such as running. The mod chooses them when they happen.
- **What follows a response is the law's.** CnP keeps the response log, and the law can read it: guards attack for two hours after `guards:resist`. The log
  holds a time for each response. A jurisdiction's log is cleared when the player submits to it, and when everything it knows is forgotten or pardoned.
- **A mod can add a response to another mod's encounter:** a duel mod adds `duels:honor` to the guards' arrest, with a line in its conversation, and carries it
  out: the player submits if the duel is lost, and the encounter is cancelled if it is won. If nothing is settled, it hands back to the encounter's mod, which
  shows the choices again. The law says when the response can be used.
- **`skyrim:attack` is built into CnP,** because the engine provides combat: the engine's attack on sight, by the enforcer. It has no responses; yielding is
  submitting to the enforcer.
- **CnP cancels an encounter** when its timeout runs out, when its mod is gone, or when nothing is left to sentence. The encounter's
  definition gives the timeout, in game hours from its beginning; an ambush that lies in wait sets a long one. If the enforcer dies, the encounter's mod decides what happens.

## 6. Sentencing

The statutes determine the sentence: the punishments of all charges, merged by type. Modifiers and conversions can change it.

```mermaid
sequenceDiagram
    participant P as Presenter
    participant C as CnP
    P->>C: which modifiers are available?
    C-->>P: modifiers
    Note over P: chooses none, one or several
    P->>C: what is the sentence with these?
    C-->>P: charges, statutes, punishments,<br/>and which can be converted
    Note over P: presents it
    P->>C: what is it with this conversion?
    C-->>P: the changed sentence
    P->>C: accepted
    Note over C: if still valid: incidents are<br/>sentenced, punishments are due
```

- **The presenter owns custody and sentencing:** everything the player sees and hears from submitting until the sentence is accepted. Where it happens is the
  presenter's choice: on the spot, as a conversation with the enforcer or a message box, or somewhere else, getting there its own way, such as an escort walk
  to a courtroom. Each jurisdiction names one presenter. CnP tells it when custody begins ([§6.1](#61-submitting-to-an-npc)).
- **The enforcer moves from the encounter to the presenter.** A presenter can declare an enforcer alias, as an encounter does. When the player submits, CnP
  clears the encounter's alias and fills the presenter's with the same NPC at the same moment: the encounter's scene ends, and the presenter's starts with the
  enforcer next to the player. CnP clears the presenter's alias when custody ends.
- **A sentence takes effect when it is accepted.** The law in force applies until then. If the law or the charges change before the sentence is accepted, or custody ends, CnP refuses it and the presenter asks again.
- **Merging:** the law says how each punishment's parameters combine.
- **Modifiers** scale, add or remove punishments, of selected charges or of the whole sentence, in that order. The presenter decides which to apply: it may ask the
  player, run a speech check, or always grant a jarl's mercy. One that must be earned depends on a fact: a trial-by-combat mod sets `trial:won`.
- **Conversions** say what a punishment can be converted into, at which rate, whole or in part, and when. A converted punishment can't be converted again.
- **A punishment can require something,** such as enough gold for a fine, so the presenter knows what can be carried out now. Accepted anyway, it fails and stays due.
- **Every value keeps the charges, modifiers and conversions that produced it,** for the presenter to show.

| Merged from the charges | Conversion | Result |
| --- | --- | --- |
| fine 150, confiscation | fine → jail, whole | jail 1 day, confiscation |
| jail 5 days | jail → fine, 2 days | jail 3 days, fine 400 |
| execution | none | execution |

### 6.1 Submitting to an NPC

Custody begins in one way: a mod says that the player submits to an NPC. An encounter's mod says it when the player comes quietly, surrenders or loses the fight it
staged. CnP's attack says it when the player yields. A defeat mod says it when a guard has beaten the player, where the original game kills them. A mod can also
let the player turn themselves in.

- **The player is then in custody** of the jurisdiction the NPC stands for, with that NPC as enforcer. The presenter's enforcer alias gets that NPC, and sentencing
  begins.
- **The jurisdiction an NPC stands for** is the running encounter's, if the NPC is its enforcer; otherwise the one of the NPC's crime faction. An NPC with
  neither stands for none.
- **It works with or without an encounter:** in an attack encounter, in a fight the player began, or with no fight at all. A running encounter of that
  jurisdiction ends there; one of another jurisdiction is cancelled.
- **If that jurisdiction has nothing to sentence,** nothing happens.
- **Custody ends** when the sentence is accepted, when the presenter says that it has ended, or when CnP ends it: the presenter's timeout runs out, its mod is
  gone, or nothing is left to sentence. The presenter's definition gives the timeout, in game hours from the beginning of custody. If the enforcer dies, the
  presenter decides what happens.
- **When custody ends without a sentence,** the charges stay and enforcement goes on.
- **Escaping custody is the presenter's content.** A presenter that lets the player get away says that custody has ended. If the flight should count, it reports
  a crime of its own, which enforcement rules can match.

## 7. Punishments

- Punishments are carried out **one at a time, in the order the law gives.** A handler says when its punishment is done or has failed.
- **The stage is over when every punishment is done or failed.** CnP then sends an event. Until then, enforcement waits ([§4](#4-enforcement)).
- **A failed or interrupted punishment stays due.** Its handler reports that it failed. You broke out of jail: the jail time is still owed, the escape is a new
  incident, and enforcement goes on. The punishment still due joins the next sentence, and enforcement rules can act on it and on the escape.
- A punishment whose handler is missing fails.
- **A punishment begins where sentencing left the player.** Its handler takes it from there: the built-in jail moves the player to the jail, as the engine does.

## 8. Example: the original game

With Guard Conversation installed and the Vanilla law file imported:

1. You steal a 300-gold necklace from Belethor's shop. The engine notices that a guard saw it, and reports.
2. CnP records an incident of `skyrim:theft`, with count 1 and unit value 300, in Whiterun. The engine adds no bounty.
3. The theft statute gives a fine of ⌊1 × 300 × 0.5⌋ = 150, using the faction's multiplier, and confiscation.
4. An enforcement rule applies: guards who are near start `guards:arrest`. CnP chooses the nearest guard and begins the encounter by filling
   Guard Conversation's enforcer alias with him.
5. The guard walks up to you and greets. Guard Conversation asks which responses can be used and shows them as lines, next to the line for coming quietly.
6. You come quietly: Guard Conversation says that you submit to the guard. The encounter ends, the guard moves to the presenter's enforcer alias, and the
   conversation goes on: Guard Conversation is Whiterun's presenter too. It asks for the modifiers; you aren't in the Thieves Guild, so there are none. It asks
   for the sentence: a fine of 150, which can be converted to 1 day in jail, and confiscation. It shows: pay 150, or serve 1 day.
7. You pay. CnP marks the incident sentenced. `cnp:confiscation` moves the stolen goods to the evidence chest, then `cnp:fine` takes 150 gold.

| Original option | With CnP |
| --- | --- |
| Resist arrest, bribe, persuade | responses of `guards:arrest`; when one works, Guard Conversation cancels the encounter |
| Guards attack on sight | an enforcement rule that makes guards start `skyrim:attack` |
| "Never mind" for a petty bounty | a response; that guard lets it go for a day |
| Thane's influence, once per hold | a response with which Guard Conversation pardons |
| Thieves Guild | the modifier `vanilla:guild_influence` |
| Pay | the sentence as it is |
| Go to jail | the fine, converted to jail |
