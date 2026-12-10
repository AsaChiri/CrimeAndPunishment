# 01 — Concepts

Examples are illustrative. The formats are in the [reference](../guide/reference.md).

## 1. What CnP is

*Crime and Punishment* (CnP) is an SKSE framework that replaces Skyrim's crime system:

**crime → charge → enforcement → encounter → sentence → punishment**

It has three parts:

| Part | Role |
| --- | --- |
| **CnP, the center** | From the report on: takes over what the engine does by itself with a crime and holds all crime state. It works out charges, which encounters begin, which responses can be used, and sentences and conversions; it tells handlers when to act and answers the engine's questions. It defines the engine's fine, confiscation and jail, and escaping the engine's jail as a crime. |
| **The law, the config** | Everything that decides what follows a crime. It is the player's: one per save, starting empty, set in CnP's menu, imported and exported as JSON, and changed by mods through the API the menu uses. |
| **Mods, the content** | Crimes and their reports, NPCs, encounters with their responses, punishments, and presenters. A mod's own options are in its own menu; to change when its content is used, a mod changes the law. |

The original game comes with CnP, as the *CnP Starter Pack* ([03 §5](03-engine-integration.md#5-the-original-game)): *Vanilla Reports* defines the
engine's crimes, and those the original game's scripts add a bounty for, and reports them as the original game does; *Vanilla Scenes* is the guards'
arrest conversation and attack, the Companions' confrontation in Jorrvaskr, and the bounty collector; and *Vanilla Law* is the law file *Vanilla*, which plays like the
original game: its fines, guards and arrest options. Each is developed as a separate mod that uses only CnP's public API, and the law decides which of
their content is used.

```mermaid
flowchart LR
    R[A reporter, such as Vanilla Reports,<br/>reports a crime] --> I[Incident, known to<br/>a jurisdiction]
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
| Encounter | begins it with the chosen NPC; says which responses can be used; logs the responses chosen; cancels it when its timeout runs out or nothing is left to sentence | which responses can be used, and when | define encounters; show them, carry out the responses, and say how the encounter ends |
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
| **Crime** | A kind of offense that can be reported, defined by a mod, such as Vanilla Reports for the engine's crimes (`skyrim:theft`). Any mod can report a crime that is registered: a mod defines it, and the law doesn't turn it off. CnP defines `skyrim:jail_escape`, which it reports for an escape from the engine's jail. |
| **Report** | Telling CnP that a jurisdiction has learned of a crime. The reporter makes it: Vanilla Reports when the engine reports a crime, CnP for an escape from the engine's jail, a mod for what it notices. |
| **Incident** | One reported occurrence of a crime: the victim, the jurisdiction it was reported to, when, and the crime's fields. It is open until it is sentenced or pardoned, or until no jurisdiction knows of it. |
| **Jurisdiction** | A legal authority: a crime faction with the law's rules for it, such as a hold, the Thalmor or a guild. The law gives each jurisdiction its crime faction, one to each, its statutes and its enforcement rules, and the API names a jurisdiction by its crime faction. |
| **The law** | The player's config, kept in the save. Its sections are crimes, jurisdictions, encounters, modifiers and punishments. |
| **Law file** | The law, or a part of it, as a JSON file to import or export. |
| **Statute** | An entry of a jurisdiction that turns a matching incident into a charge with punishments. Where the law names a statute, as a modifier does, it names the statute with that ID in each jurisdiction that has one. |
| **Charge** | One statute of a jurisdiction applied to one open incident it knows of. |
| **Pardon** | Closing incidents without a sentence. |
| **Criminal record** | The incidents the player has been sentenced for. |
| **Enforcement rule** | An entry of a jurisdiction that says in which case, which NPCs start which encounter. |
| **Encounter** | What happens when an NPC comes for the player: an arrest, an attack, an ambush. A mod defines it as a quest with one enforcer alias, a timeout and responses; it works with whichever NPC an enforcement rule gives it. The running encounter is the one CnP has begun, until the player submits or it is cancelled; one runs at a time. |
| **Enforcer** | The NPC in the enforcer alias of the running encounter or of the presenter: a guard, a Vigilant, a mod's hunter. CnP puts there the NPC an enforcement rule picks, or the NPC the player submits to; the mod may put another there. |
| **Enforcer alias** | The reference alias on an encounter's or a presenter's quest that CnP fills with the enforcer. Its packages and scripts say what the enforcer does. |
| **Response** | What the player does in an encounter other than submit: resist, flee, bribe, persuade, duel. Defined by the encounter; the law says whether it can be used; its mod's code says what it leads to. |
| **Response log** | Per jurisdiction: when each response was last chosen and when each encounter last ended. The law reads it. |
| **Submitting** | The player giving in to an NPC. The one way into custody ([§6.1](#61-submitting-to-an-npc)). |
| **Custody** | Being held by a jurisdiction for sentencing: from submitting to an NPC until the sentence is accepted, or until the presenter or CnP ends custody without one ([§6.1](#61-submitting-to-an-npc)). |
| **Sentencing** | The stage in which a sentence is shown, changed by modifiers and conversions, and accepted. |
| **Presenter** | A mod's way of holding the player in custody and showing sentencing. |
| **Punishment** | A kind of consequence, e.g. `skyrim:fine`, `skyrim:jail`, `labor:service`. |
| **Sentence** | The merged punishments of all the jurisdiction's charges, and its punishments still due, with the chosen modifiers and conversions. |
| **Punishment due** | A punishment of an accepted sentence that hasn't been carried out, or that failed. It stays due until it is carried out or a mod clears it, and joins the jurisdiction's next sentence. |
| **Modifier** | An entry of the law that changes a sentence: a jarl's mercy, guild influence. |
| **Conversion** | Turning a punishment, or part of it, into another, if the law allows: serve days to avoid paying, pay to reduce the days. |
| **Definition** | Content the law can name by ID: a crime, an encounter with its responses, a punishment, a presenter. CnP has those of its fine, confiscation and jail, and the crime of escaping the engine's jail; mods add theirs. |
| **Handler** | What CnP tells when to act: the quest of an encounter, a punishment or a presenter, or one built into CnP for the engine's fine, confiscation and jail. |
| **Crime gold** | The engine's number for what the player owes a faction. With CnP, it tells whether the player is wanted: above 0 while the faction's jurisdiction has charges or punishments due ([03 §3.3](03-engine-integration.md#33-crime-gold-is-an-answer)). A script's change to it does nothing ([03 §3.4](03-engine-integration.md#34-calls-from-scripts)). |

## 3. Crimes, statutes and charges

- **A crime definition** says what can be reported: its fields and tags.
- **A crime is registered** while a mod defines it and the law doesn't turn it off, and only its reports are taken. A mod that reports theft its own way
  defines a theft of its own, and the law turns off Vanilla Reports' ([reference](../guide/reference.md#crimes)).
- **A report** tells CnP that a jurisdiction knows of a crime, so it is made when the jurisdiction learns of it, which may be later than the crime. Whether and
  when a crime is reported is the reporter's: noticing it, and witnesses who may be stopped on their way to a guard. Vanilla Reports reports the engine's
  crimes when the engine does, as the original game adds a bounty then, and pardons the incident when the engine withdraws the crime because its
  witnesses died ([03 §5.3](03-engine-integration.md#53-vanilla-reports)).
- **A report is made to a crime faction:** the one it names, else the victim's. It is taken when the law has a jurisdiction for that faction, and is
  dropped otherwise, as one with neither is. Only the law's jurisdictions hold crimes: when the law loses a jurisdiction, what it knew, its punishments
  due and its log go with it, and incidents it shared stay known where they were shared. A change that leaves a crime faction its jurisdiction, such
  as other statutes or a new ID, keeps what it knows ([reference](../guide/reference.md#jurisdictions)).
- **Each statute that matches an incident makes one charge.** 47 thefts are 47 charges; a presenter may show them as "Theft ×47". An incident can have charges from
  several statutes, and one that none of the jurisdiction's statutes matches isn't charged.
- **Charges follow the law in force.** When a statute changes, so do the charges of open incidents.

### 3.1 What a jurisdiction knows

A jurisdiction knows the incidents reported to it or shared with it, until it forgets them.

| A jurisdiction… | How |
| --- | --- |
| **forgets** | some crimes after some days, and others never: petty theft after a week, murder never. The days can be set to count only while a condition holds, such as while the player stays away. They start again when it learns of another such crime |
| **shares** | some of its crimes with other jurisdictions, after some days and under a condition: allied holds tell each other of murders |

- A jurisdiction doesn't charge an incident it has forgotten, and enforcement based on it ends. An incident that no jurisdiction knows of is dropped. Forgetting
  leaves punishments due as they are.
- A jurisdiction that learns of an incident through sharing judges it by its own statutes, which may not charge it. Only the jurisdiction it was reported to shares it.
- Each jurisdiction keeps the day it learned of an incident, besides the day it was reported, and the law can count from either.
- A sentence settles an incident everywhere. So does a pardon from the jurisdiction it was reported to, and a pardon of that one incident by its ID; another
  jurisdiction's pardon counts only there.

## 4. Enforcement

An enforcement rule of a jurisdiction says **in which case, which NPCs start which encounter**:

```jsonc
{ "jurisdictions": { "skyrim:whiterun": { "faction": "CrimeFactionWhiterun", "presenter": "guards:conversation", "enforcement": {
    "vigilants": {
      "order": 40,
      "match": { "tags": ["heresy"] },
      "who": { "faction": "VigilantOfStendarrFaction" },
      "encounter": "guards:arrest" } } } } }
```

| Part | Says |
| --- | --- |
| `match`, `when` | the case: which charges or punishments due, and under which condition, such as how many days have passed |
| `who` | which NPCs: a faction, a keyword and conditions on the NPC, such as being a guard, seeing the player or being near; all that are given must match |
| `encounter` | the encounter they start |
| `order` | which one goes first when several apply: the lowest whose NPCs are there |

While an enforcement rule applies and enforcement isn't waiting, CnP looks for an NPC that the rule's `who` matches. When CnP finds one, it begins the encounter
the rule names, for the jurisdiction that applies the rule, with the nearest such NPC as enforcer ([reference](../guide/reference.md#enforcement)).

- **Any NPC can be an enforcer,** and any NPCs can be paired with any encounter: above, Vigilants arrest like guards; guards can spring a mod's ambush.
- **The engine's guards arrest only as enforcers.** Where one would arrest the player, CnP begins the encounter that the rules give it; alarms and fights,
  such as a guard defending himself, are the engine's ([03 §3.2](03-engine-integration.md#32-guards-arrest-through-cnp)).
- **A condition can count incidents:** `"when": "=incidents('burglary:lockpick') >= 50"`.
- **Time is a condition.** `charge.days` delays enforcement, and how soon NPCs come again is a `when` on the time since an encounter or a response.
- **CnP chooses among loaded NPCs.** A mod with NPCs of its own makes them available, for example by spawning hunters near the player while an enforcement rule
  asks for them (`IsEnforcerWanted`).
- **Enforcement waits,** for every jurisdiction, while an encounter runs, during custody, until the punishments are over, and while the player is in the
  engine's jail, also one that a quest's story starts ([03 §3.4](03-engine-integration.md#34-calls-from-scripts)). An escape ends the wait
  ([§6.1](#61-submitting-to-an-npc), [§7](#7-punishments)).
- A mod that reacts to the player's crimes without coming for the player, such as a shop that turns the player away, asks CnP for the
  player's charges or open incidents.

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
| the encounter's: its definition and its mod | what the enforcer does; other NPCs that take part, and who holds the alias after the start; when it ends, and how long it may take at most; what a response is, its label and description, how it is shown and carried out, and what it leads to; which params the encounter and each response have |
| the law's | which NPCs start the encounter, in which case, and with which params; whether each response can be used, when, and with which params, such as a bribe's price |

Its mod's code ends an encounter in one of two ways; CnP can also cancel it (below):

| The mod says | Meaning | Examples |
| --- | --- | --- |
| the player submits to an NPC | the encounter ends; custody and sentencing begin ([§6.1](#61-submitting-to-an-npc)) | coming quietly, surrendering, yielding, a lost duel, a defeat |
| the encounter is cancelled | no sentencing now; the charges stay | a flight, resisting, a bribe taken, a persuasion that worked |

While the mod says neither, nothing is settled and the player chooses again: the persuasion failed, the gold wasn't enough.

- **The encounter begins when CnP fills the enforcer alias.** Everything the enforcer then does is on the alias: walking up
  to the player and greeting, or lying in wait ([03 §3.6](03-engine-integration.md#36-beginning-an-encounter)).
- **One encounter at a time** ([§4](#4-enforcement)). CnP fills an alias only once it is free.
- **The player can always submit.** Every encounter's mod offers it, whatever responses the law allows.
- **What enforcement follows a response is the law's.** CnP keeps the response log, and the law can read it: guards attack for two hours after `guards:resist`.
  Each cancelled encounter is logged, CnP's own cancels included. When the player is taken into a jurisdiction's custody, its log is cleared, so the
  rules start afresh if custody ends without a sentence. The log is also cleared when everything
  the jurisdiction knows is forgotten or pardoned, after CnP cancels its encounter.
- **CnP only starts an encounter.** After that it is its mod's, until the mod says how it ends. Its quest can bring more NPCs with aliases of its own, such as
  the rest of an ambusher's gang or the guards who join `guards:attack` ([03 §5.2](03-engine-integration.md#52-vanilla-scenes)), and can put another NPC
  in the enforcer alias.
- **A mod has full control of its encounters and presenters.** Only an encounter's mod defines its responses, carries them out and says what each leads to; no
  mod adds responses to another mod's encounter. A mod with another way out of an arrest, such as a duel, brings an encounter of its own.
- **CnP cancels an encounter** when its timeout runs out or nothing is left to sentence. The encounter's definition gives the timeout; an ambush that lies
  in wait sets a long one. If the enforcer dies, the encounter's mod decides what happens.

## 6. Sentencing

The sentence is the punishments of all the jurisdiction's charges, merged per punishment by the law, with its punishments still due. Modifiers and conversions can change it.

```mermaid
sequenceDiagram
    participant P as Presenter
    participant C as CnP
    P->>C: which modifiers are available?
    C-->>P: modifiers
    P->>C: what is the sentence?
    C-->>P: charges, statutes, punishments,<br/>and which can be converted
    Note over P: chooses modifiers and conversions
    P->>C: what is it with this modifier, or this conversion?
    C-->>P: the changed sentence
    Note over P: presents it
    P->>C: accepted
    Note over C: if still valid: incidents are<br/>sentenced, punishments are due
```

- **The presenter owns custody and sentencing:** everything the player sees and hears from submitting until custody ends. Where it happens is the
  presenter's choice: on the spot, as a conversation with the enforcer or a message box, or somewhere else it takes the player its own way, such as a walk
  under escort to a courtroom. Each jurisdiction names one presenter, and sets its params, such as which courtroom a hold uses. CnP tells it when custody begins and ends ([§6.1](#61-submitting-to-an-npc)).
- **A sentence takes effect when it is accepted,** and follows the law in force until then: if anything it was worked out from changes after the presenter asked
  for it ([05 §2](05-extension-api.md#2-papyrus)), CnP refuses it and the presenter asks again. CnP also refuses a sentence once custody has ended.
- **Merging:** the law says how each punishment's parameters combine.
- **Modifiers** scale, add or remove punishments, either of the charges they match or of all the charges; those that match charges apply first
  ([reference](../guide/reference.md#modifiers-and-punishments)). They are the law's, so the player can define
  their own. The law says when each is available; the presenter decides which to apply, and can offer any of them by its label, including ones it wasn't written for. It may ask the player, run a speech check, stage a trial by combat and apply its modifier when the player wins, or always
  grant a jarl's mercy.
- **Conversions** say what a punishment can be converted into, at which rate, whole or in part, and when. What a conversion produces can't be converted again.
- **A punishment can require something,** such as enough gold for a fine, so the presenter knows what can be carried out now. If the sentence is accepted without
  it, the punishment fails when its turn comes, and stays due.
- **Every value keeps the charges, modifiers and conversions that produced it,** for the presenter to show.

| Merged from the charges | Conversion | Result |
| --- | --- | --- |
| fine 150, confiscation | fine → jail, whole | jail 1 day, confiscation |
| jail 5 days | jail → fine, 2 days | jail 3 days, fine 400 |
| execution | none | execution |

### 6.1 Submitting to an NPC

Custody begins in one way: a mod says that the player submits to an NPC. An encounter's mod says it when the player comes quietly, surrenders or loses the fight it
staged, or yields to a guard who fights them. A defeat mod says it when an NPC has beaten the player, where the original game kills them. A mod can also
let the player turn themselves in.

- **The jurisdiction an NPC stands for** is the running encounter's, whoever the NPC is; without an encounter, the jurisdiction of the NPC's crime faction. An NPC
  with neither stands for none.
- **The player is then in custody** of that jurisdiction, with the NPC as enforcer, and sentencing begins. CnP clears the encounter's alias and, if the
  presenter declares an enforcer alias, fills it with that NPC at the same moment: the encounter ends, and custody begins with the enforcer next to
  the player. CnP clears the presenter's alias when custody ends.
- **It works with or without an encounter:** in an attack, in a fight the player began, or with no fight at all.
- **Submitting does nothing** if that jurisdiction has nothing to sentence (no charge and no punishment due), or while the player is already in custody or
  being punished.
- **Custody ends** when the sentence is accepted, when the presenter ends it (`EndCustody`), or when CnP ends it: the presenter's timeout runs out or nothing is
  left to sentence. The presenter's definition gives the timeout. If the enforcer dies, the presenter decides what happens.
- **When custody ends without a sentence,** the charges stay and enforcement goes on.
- **Escaping custody is the presenter's content.** A presenter that lets the player get away says that custody has ended. To make the escape a crime, it reports
  a crime of its own, which enforcement rules can match.

## 7. Punishments

- Punishments are carried out **one at a time, in the order the law gives.** A handler says when its punishment is done or has failed.
- **The punishment stage is over when every punishment is done or cleared, or when one fails.** CnP then sends `CnP_SentenceDone`. Until then, enforcement
  waits ([§4](#4-enforcement)).
- **A mod can clear punishments due** ([05 §2](05-extension-api.md#2-papyrus)). A pardon closes incidents and leaves
  punishments due as they are. Clearing the one being carried out ends it: its handler is told, and CnP goes on with the next.
- **A failed or interrupted punishment stays due,** and so do those after it; its handler reports that it failed. When the player breaks out of jail, the jail
  time stays due, the escape is reported as a new incident, and enforcement goes on. The punishments still due join the next sentence, and enforcement rules
  can act on them and on the escape.
- **A punishment begins where sentencing left the player.** Its handler takes it from there: the built-in jail moves the player to the jail, as the original game does.

## 8. Example: the original game

With the Starter Pack installed and the Vanilla law file imported:

1. You steal a 300-gold necklace from Belethor's shop. The engine notices that a guard saw it and reports it, and Vanilla Reports reports it to CnP.
2. CnP records an incident of `skyrim:theft`, with count 1 and unit value 300, in Whiterun. The engine's own crime gold write does nothing.
3. The theft statute gives a fine of ⌊1 × 300 × 0.5⌋ = 150, half the value, and confiscation.
4. An enforcement rule applies: guards who are near start `guards:arrest`. CnP chooses the nearest guard and begins the encounter by filling
   Vanilla Scenes' enforcer alias with him.
5. The guard walks up to you and greets. Vanilla Scenes asks which responses can be used and shows them as lines, next to the line for coming quietly.
6. You come quietly: Vanilla Scenes says that you submit to the guard. The encounter ends, the guard moves to the presenter's enforcer alias, and the
   conversation goes on: Vanilla Scenes is Whiterun's presenter too. It asks for the modifiers; the Thieves Guild's payoff isn't unlocked in Whiterun, so there are none. It asks
   for the sentence: confiscation, and a fine of 150 that can be converted to 1 day in jail. It shows: pay 150, or serve 1 day.
7. You choose to pay, and Vanilla Scenes accepts the sentence as it is. CnP marks the incident sentenced. The guard came for you, so Vanilla Scenes moves you to the release marker of Whiterun's jail. `cnp:confiscation` moves the stolen goods to the evidence chest, then `cnp:fine` takes 150 gold.

| Original option | With CnP |
| --- | --- |
| Resist arrest, bribe, persuade | responses of `guards:arrest`; when one works, Vanilla Scenes cancels the encounter |
| Guards attack on sight | an enforcement rule that makes guards start Vanilla Scenes' `guards:attack` |
| The Companions ask the player to pay for thefts in Jorrvaskr | enforcement rules that make their Circle start Vanilla Scenes' `companions:confront`; its presenter `companions:payment` takes the fine |
| A bounty collector finds the player in the wilderness | enforcement rules of each hold that ask for Vanilla Scenes' collector, who starts `collector:demand`; its response `collector:pay` costs the price the law sets, and Vanilla Scenes pardons the hold's incidents |
| "Never mind" for minor crimes | a response; the hold's guards let it go for a day |
| Thane's influence, once per hold | a response; Vanilla Scenes pardons the hold's crimes |
| Killing every witness right after a crime | Vanilla Reports pardons the incident when the engine withdraws the crime |
| Thieves Guild | the modifier `vanilla:guild_influence` |
| Pay | the sentence as it is |
| Go to jail | the fine, converted to jail |
