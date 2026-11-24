# 03 — Engine Takeover & the Vanilla Mod

Read from the engine's code and data ([research](../research/vanilla-crime-system.md)). † marks what still needs a [test in game](#7-tests-in-game).

## 1. Goals

1. All crime state is in CnP. Nothing goes through the original system.
2. An engine routine that a built-in handler runs can't change CnP's state. It carries out one punishment and is done.
3. Guards, dialogue conditions, quests and other mods that use the engine's crime functions keep working.
4. CnP can be added to a save and removed from one.
5. Records that other mods edit stay untouched.

## 2. How the original game works

```mermaid
flowchart TB
    A[Alarm function of the crime] -->|witnessed| R[ReportCrimeAddBounty]
    R --> G[(Crime gold)]
    S[Scripts] --> G
    A --> N[Guards nearby are alerted]
    G --> Q[Arrest on sight<br/>Attack on sight]
    N --> C[Guard reaches the player]
    Q --> C
    C -->|no bounty| E[Alarm ends]
    C -->|hostile| H[Attack]
    C -->|otherwise| F[Greeting:<br/>pay, jail, resist, bribe, persuade, guild]
```

- Every crime goes through `ReportCrimeAddBounty`, except escaping from jail, which adds its own bounty.
- Crime gold is read and written only through the player's own functions.
- Each guard decision is a function of its own.
- The arrest conversation is dialogue whose conditions read crime gold. Solstheim has its own.

## 3. Takeover

### 3.1 Reports become incidents

The engine keeps detecting: alarm functions still find witnesses and give warnings. Where they would add a bounty, the engine's report becomes an incident, in the
jurisdiction of the faction that would hold the bounty. Each engine crime has a fixed ID ([04 §4.5](04-definitions-and-laws.md#45-built-in-handlers-and-the-engines-reports));
if no module defines it, it is not a crime. An unnoticed act is not reported; if the engine reports it later, through a late witness, it becomes an incident then.

The engine keeps its own crime records for witnesses, warnings, anger and stolen marks. CnP fills in a record as the engine would, with an
amount of at least 1: 0 would mean that the crime isn't reported yet, and each further witness would report it again. The Story Manager's crime gold event also carries the amount.

The engine would withdraw a crime whose witnesses all die soon after it. CnP answers that it isn't withdrawn, so a report stands.

### 3.2 Guards ask CnP

This is the built-in handler `cnp:guards`. It stands for every active measure that names it.

| The engine asks | CnP answers |
| --- | --- |
| may this guard arrest on sight? | is one with `onSight` active? |
| may this guard attack on sight? is the faction hostile? | is one with `lethal` active? |
| is the faction an enemy? | one with `lethal` is active, or a script made it one |
| does this crime alert those nearby? | yes, if the crime is defined |
| an alarmed guard has reached the player | one is active: an encounter opens, or the guard attacks if it is `lethal`. None: the alarm ends |

- Being asked counts as the guard seeing you, so forgetting starts again.
- **The greeting:** the engine starts it with one call, which CnP refuses. A refusal is normal for the engine, as when another conversation is open: the guard stays alarmed
  beside you and tries again †. Once the encounter has ended, CnP's next answer ends the alarm or lets the guard attack. Ending an alarm also ends a conversation with that guard.
- Others who are alarmed find that you owe nothing, and stop. Victims' and witnesses' own anger, such as an owner fighting a thief, stays in the engine.

### 3.3 Crime gold is an answer

Scripts, conditions and dialogue text that ask for crime gold get what is owed
([04 §4.5](04-definitions-and-laws.md#45-built-in-handlers-and-the-engines-reports)). Guards don't act on it. When it changes, CnP sends the engine's bounty event, which feeds
the bounty statistics.

### 3.4 Other calls

Scripts and mods can still call the engine's crime functions. CnP takes a call as news and decides what it means.

| Someone calls | It means | CnP |
| --- | --- | --- |
| a function that raises crime gold | a bounty was set | records an incident of `skyrim:bounty` or `skyrim:bounty_violent` |
| a function that lowers it | part of it was forgiven | pardons the incidents behind it, and records a bounty for what remains |
| `PayFine` | the player accepts and pays | accepts the sentence without modifiers. Its arguments set the fine's `toJail`, and whether stolen goods are taken |
| `GoToPrison` | the player accepts and serves | the same, with everything converted that can be converted into a punishment of `cnp:jail`. During one: back to the cell |
| `SetPlayerIsResistingArrestFromMyFaction` | the player resists | chooses the open encounter's response `skyrim:resist`, if it has one |
| `SetEscaping`, when the escape succeeds | the player escaped | the jail punishment failed; records an incident of `skyrim:jail_escape`; sends the engine's escape event and the Story Manager's |
| `Game.ServeTime` | the player serves the time | the running jail punishment goes on; otherwise nothing |
| `Game.ClearPrison`, `GoToPrison` without `realJail` | the player is released and forgiven | the jail punishment is done; pardons that jurisdiction |

If nothing is owed, `GoToPrison` is one day of `skyrim:jail`, as in the original game, and `PayFine` does nothing.

The engine's own crime code also writes crime gold and makes factions enemies. Those writes are ignored. `SetPlayerEnemy` called by a script works as before.

Infamy is no longer counted. The game's own data and scripts don't read it.

### 3.5 Built-in handlers for punishments

| Handler | Engine routine | What it does |
| --- | --- | --- |
| `cnp:fine` | `PayFine` | takes the gold, stops combat and alarms; with `toJail`, moves the player to the jail's release marker |
| `cnp:confiscate` | confiscate | moves stolen goods to the evidence chest |
| `cnp:jail` | `GoToPrison` | takes the player to the cell, takes belongings, puts on the jail outfit |
| | `ServePrisonTime` | passes the days, takes skill progress, gives belongings back, releases the player |

A handler runs its routine when its punishment is due. `ServePrisonTime` runs when the player sleeps in the cell (`Game.ServeTime()`); when it ends, the jail punishment
is done, and
CnP goes on with the next one. What a routine does to crime state on the way is ignored †:

| The routine | CnP |
| --- | --- |
| reads crime gold | answers the punishment's `gold` |
| clears crime gold, or the resisting, escaping and enemy flags | ignores it |
| sets or clears the engine's prison faction and sentence | sets both to the running jail punishment again |

- The engine doesn't check that the fine is affordable. `cnp:fine` does, and fails if it isn't.
- `cnp:jail` and `toJail` need the faction's jail marker, which the nine holds have. Without one, `cnp:jail` fails and `toJail` is ignored. A mod's handler can imprison anywhere.
- `PayFine` runs without confiscating. `GoToPrison` confiscates when it takes belongings; `belongings: false` turns off both.
- Some steps come late and are recognized as CnP's own: the release move of `toJail`, `GoToPrison` during a paired animation, and `ServePrisonTime`, which first opens the
  loading menu and works on the second call.
- `GetDaysInJail`, pickpocketing and lockpicking read the prison faction or sentence directly, and stay correct.

A successful `SetEscaping` and the engine's greeting never run.

## 4. Hooks

Microsoft Detours on the functions themselves. Thread-local markers tell apart CnP's own calls, calls from the engine's crime code (H1, H2, H7, H11, H13) and calls from others.

| ID | Function | AE | Taken over as | From |
| --- | --- | --- | --- | --- |
| H1 | alarm functions | 37422, 37423, 37425–37428 | run for detection; mark the engine crime | M2 |
| H2 | `ReportCrimeAddBounty` | 37679 | report; fills in the crime record | M2 |
| H3 | `Set`/`Mod`/`RemoveCrimeGoldValue`, `ClearAllCrimeGold` | 40638–40640, 40653 | news | M3 |
| H4 | `GetCrimeGoldValue`, violent, non-violent | 40641–40643 | question | M3 |
| H5 | arrest on sight; attack on sight, for guards; faction hostile; is enemy, set enemy | 39748; 37566; 37429; 24504, 24505 | question; set enemy ignored from crime code | M3 |
| H6 | `AlertCrimeResponders` | 39695 | question | M3 |
| H7 | `ConfrontAlarmTarget`; `SetDialogueWithPlayer` | 40076; 37200 | runs, with CnP answering its questions; the greeting inside it opens the encounter and is refused | M4 |
| H8 | `PayFine`, `GoToPrison` | 40659, 40655 | news; run only for CnP's punishments | M4 |
| H9 | `ServePrisonTime` | 40657 | runs only for CnP's jail punishment | M4 |
| H10 | `SetEscaping` | 40660 | success: news. Otherwise runs; it only sets a flag | M4 |
| H11 | `SetPlayerIsResistingArrestFromMyFaction` | 37430 | news | M4 |
| H12 | jail release, `ClearPrison` | 40661, 40709 | late step of CnP's own, or news | M4 |
| H13 | `StartAlarm`; is a crime withdrawn? | 37554; 42509 | runs, marks crime code; runs for its event, answers no | M3 |

| CnP also calls | AE | For |
| --- | --- | --- |
| bounty event source, send | 41061, 41036 | crime gold changed |
| jail escape event source, send | 41065, 41040 | an escape |
| `BGSStoryEventManager::AddEvent` | 32359 | the escape event (32311) |
| Papyrus virtual machine | — | events to quests (`SendEvent`), CnP's Story Manager events (`Keyword.SendStoryEvent`) † |

These functions were read in 1.7.104. In 1.6.1170 they have the same size and the same unwind data; only 32311 has no entry to compare.

## 5. Vanilla

A mod on CnP without a DLL: the `skyrim` module, a plugin and scripts.

| Crime | Reported by the engine as | Fine | Violent |
| --- | --- | --- | --- |
| `skyrim:theft` | steal | ⌊count × value × faction multiplier⌋ (0.5), at least 1. A horse's value is `iCrimeGoldStealHorse` (100) | no |
| `skyrim:pickpocket` | pickpocket | faction value (25) | no |
| `skyrim:trespass` | trespass | faction value (5) | no |
| `skyrim:assault` | attack | faction value (40) | yes |
| `skyrim:murder` | murder | faction value (1000) | yes |
| `skyrim:werewolf` | werewolf | faction value (1000) | no |
| `skyrim:jail_escape` | escape | faction value (100; the Reach 0) | no |
| `skyrim:bounty`, `skyrim:bounty_violent` | a bounty set by a script | the amount set by the script | no, yes |

- **Jurisdictions:** the nine holds, and one for every other crime faction. Nothing is forgotten or shared.
- **Laws** read faction values live through `crime_value(...)`. Violent crimes carry the tag `violent`.
- **Enforcement:** `skyrim:confront`, with `cnp:guards`, while anything is owed. `onSight` above 1000 non-violent or 999 violent, and for a day after a violent crime.
  `lethal` above 2999 violent.
- **Modifier:** Thieves Guild, in five holds: half.
- **Punishments:** `skyrim:fine`, `skyrim:confiscation` and `skyrim:jail`, with the built-in handlers. The fine requires enough gold, and can be converted, as a whole, to
  jail for `clamp(gold / iCrimeDaysInPrisonMod, 1, iCrimeMaxNumberofDaysinJail)` days (100 and 7 by default). Confiscation can't be converted. Paying an alarmed guard
  also moves you to the jail. Winterhold's jail leaves you your belongings.
- **Scripts:** the "bounty added" HUD line, Cidhna Mine's setup in the Reach, and the Thieves Guild's check when you are jailed.

| Response | Available | Result |
| --- | --- | --- |
| submit | always | sentencing |
| resist | always | averted; a lethal `skyrim:confront` for about two hours, like the original's timer |
| bribe | guild member, or Bribery perk and nothing violent; below the `onSight` amounts; not trespassing; once per guard | averted; alarms end |
| persuade | nothing violent; not trespassing; Speech 75 or the Amulet of Articulation | averted; alarms end |
| influence | Thane, once per hold, below 2000 | averted; pardons the hold's crimes |
| never mind | guard not alarmed, 100 or less | averted; that guard lets it go for a day |

**Presenting.** Vanilla presents in the guards' conversation with its own topics, whose fragments call CnP. They include the arrest fixes of the unofficial patches.

- **The game's arrest quests,** `DialogueCrimeGuards` and Solstheim's `DLC2DialogueCrimeGuards`, are stopped, because their lines read crime gold. Nothing else needs them running;
  the functions that Cidhna Mine's quest calls still work. Dragonborn's main quest starts Solstheim's again, so Vanilla checks after loading and
  when an encounter opens. Vanilla brings its own lines for chases and for talking to a guard while wanted †.
- **Starting:** Vanilla's script sets the globals its topics use in conditions and text, then activates the guard. Activating doesn't depend on the alarm †.
- **Refreshing:** the engine builds the list of lines again after each answer, and checks the conditions each time. With DDR installed, text is kept while the same
  answer is repeated, so Vanilla gives each step an answer of its own.
- **Ending:** fragments report at the end of the guard's answer, because the alarm's end closes the conversation.
- **Other mods' lines** are injected with Dynamic Dialogue Replacer (DDR), or linked in a plugin. Vanilla itself doesn't need DDR.

## 6. Saves and proof

- **Adding:** bounties from before aren't carried over, and the engine's own record stays as it was. CnP is best added without a bounty and outside jail.
- **Removal:** the engine has what it had before CnP. After Vanilla is removed, the arrest quests are started again in the console (`startquest`).
- **Proof:** Vanilla's laws are right when a tour of all crimes in shadow mode shows no difference.

## 7. Tests in game

| ID | Test | Milestone |
| --- | --- | --- |
| T1 | every hook is installed on 1.6.1170 and sees the calls it should | M2 |
| T2 | events reach the scripts of a running quest, also after a load; the Story Manager gets CnP's events and the escape event | M2 |
| T3 | crime records that are never withdrawn leave nothing behind | M3 |
| T4 | a guard whose greeting is refused waits beside the player and starts no fight, and the alarm ends with the encounter | M4 |
| T5 | activating that guard starts Vanilla's conversation, with refreshed lines and amounts | M4 |
| T6 | with the arrest quests stopped, guards still chase and speak, also with Guard Dialogue Overhaul | M4 |
| T7 | fine, jail and serving time behave as read, under CnP's answers | M4 |
