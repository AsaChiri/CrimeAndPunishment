# 03 — Engine Takeover & the Original Game

Read from the engine's code and data ([research](../research/vanilla-crime-system.md)). † marks what still needs a [test in game](#7-tests-in-game). Numbers in
parentheses are Address Library IDs for AE.

## 1. Goals

1. From the report on, all crime state is in CnP. Nothing CnP decides goes through the original system. Whether and when a crime is reported is the
   reporter's (§3.1).
2. Reading crime gold tells whether the player is wanted, as CnP says. CnP never acts through crime gold.
3. The original game's crime content works with CnP and the CnP Starter Pack, whose three mods are *Vanilla Reports*, *Vanilla Guard Scenes* and
   *Vanilla Law* (§5). Mods that touch crime use CnP's API (§3.4).
4. CnP can be added to a save and removed from one.
5. Records that other mods edit stay untouched. Vanilla Guard Scenes replaces only the original game's scripts that need CnP (§5.2).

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
- Crime gold is read and written only through the player character's own functions.
- Each guard decision is a function of its own.
- The arrest conversation is dialogue whose conditions read crime gold. Solstheim has its own.

## 3. Takeover

| The engine's part | With CnP | § |
| --- | --- | --- |
| detects crimes and reports them | as in the original game. A reporter reports them to CnP: Vanilla Reports, or a mod that replaces it | 3.1, [5.3](#53-vanilla-reports) |
| guards decide from crime gold to arrest or attack | guards ask CnP, which answers no. They act only as enforcers | 3.2 |
| bystanders are alarmed by a crime | as in the original game; the alarm ends when the bystander reaches the player | 3.2 |
| reading crime gold | an answer CnP gives | 3.3 |
| crime functions called by scripts | those that change crime gold or the jail do nothing, except `Game.ServeTime`, which serves a jail punishment of `cnp:jail` | 3.4 |
| writes crime gold, makes factions enemies and shows bounty lines on the HUD in its own crime code, its report and withdrawal included | its crime gold writes and enemy flags are ignored, and the lines are hidden | 3.4 |
| fine, confiscation, jail | punishments that the built-in handlers carry out. The engine's jail is used only by `cnp:jail` | 3.5 |
| the arrest greeting and conversation | never reached. An encounter's enforcer alias brings the NPC and greets | 3.6, [5.2](#52-vanilla-guard-scenes) |
| attack on sight | Vanilla Guard Scenes' encounter `guards:attack` | 3.6, [5.2](#52-vanilla-guard-scenes) |

### 3.1 A reporter reports crimes

The engine detects crimes as in the original game: its alarm functions find witnesses and give warnings, and where they would add a bounty, its report
(`ReportCrimeAddBounty`) keeps a `Crime` entry for witnesses, warnings, anger and stolen marks. The engine withdraws a crime whose witnesses all die soon
after it.

Whether and when a crime is reported to CnP is the reporter's: a mod that reports it through CnP's API (`BeginReport` in
[05 §2](05-extension-api.md#2-papyrus), `Report` in [05 §5](05-extension-api.md#5-c)). Any mod can report a crime that is installed, whichever mod
defines it. Vanilla Reports defines the engine's crimes and reports them as the
original game does, and a mod that decides otherwise is installed in its place (§5.3).

### 3.2 Guards ask CnP

The engine's guards decide through functions of their own. CnP answers them so that no guard arrests or attacks over a crime outside an encounter †:

| The engine asks | CnP answers |
| --- | --- |
| may this guard arrest on sight? (39748) | no |
| may this guard attack on sight? (37566) | no |
| is the faction hostile now? (37429) | no |
| is the faction an enemy? (24504) | only if a script made it one |
| who responds to this crime? (39695) | runs as in the original game for those who aren't guards: they are alarmed. Guards are left out: an alarm isn't started for a guard (37554) † |
| an alarmed actor has reached the player (40076) | crime gold is 0, so the alarm ends, as the engine does for a player who isn't wanted. The greeting isn't reached |

- **Guards as enforcers:** an enforcement rule picks them by their crime faction and the condition `IsGuard` ([04 §4.3](04-definitions-and-the-law.md#43-enforcement), §5.1).
- **Resisting:** the engine's responders start combat when the player is resisting arrest for that crime. Resisting in Vanilla Guard Scenes is a response,
  which doesn't call the engine's resist function, so responders are only alarmed †.
- **Fights outside an encounter:** a guard whom the player attacks fights back through the engine's combat, which CnP leaves alone †. The attack is
  reported like any crime, and the enforcement rules decide what follows. When the player yields to that guard, Vanilla Guard Scenes says that
  the player submits to the guard (§5.2).
- **Defeat:** in the original game the player dies. A defeat mod has the player submit to the NPC who won ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)).
- **Anger:** victims' and witnesses' own anger, such as an owner fighting a thief, stays in the engine: for those who aren't guards, attack on sight isn't changed.

### 3.3 Crime gold is an answer

Where scripts, conditions, dialogue text and the journal read a faction's crime gold, they get whether the player is wanted there: whether that
faction's jurisdiction has charges or punishments due. Crime gold is its two parts together:

| Part | Is |
| --- | --- |
| violent | 1 while the jurisdiction has a charge tagged `violent`, otherwise 0 |
| non-violent | 1 while it has other charges or punishments due, otherwise 0 |

Crime gold is 0 for a crime faction that the law gives no jurisdiction.

What the player must pay or serve is in the sentence, which the presenter shows in custody ([05 §2](05-extension-api.md#2-papyrus)). Mods made for CnP
read the charges and the open incidents (`GetCharges`, `GetIncidents`). A script's change to crime gold does nothing (§3.4).

### 3.4 Calls from scripts

The engine's crime functions that change crime gold or the jail do nothing when a script calls them: charges and punishments are CnP's, and the engine's jail is
`cnp:jail`'s (§3.5). Mods that touch crime use CnP's API ([05](05-extension-api.md)), and Vanilla Guard Scenes' versions of the original game's scripts
call it (§5.2). CnP's log lists each call from a script that it ignores.

| A script calls | With CnP |
| --- | --- |
| a function that sets, raises or lowers crime gold | nothing. Reading crime gold gives CnP's answer (§3.3) |
| `PayFine` (Papyrus `PlayerPayCrimeGold`), `GoToPrison` (Papyrus `SendPlayerToJail`), `Game.ClearPrison` | nothing. A mod reports a crime and has the player submit (`SubmitTo`), and the law decides the sentence. A mod ends a jail punishment by clearing it (`ClearPunishmentsDue`) |
| `SetPlayerIsResistingArrestFromMyFaction` (Papyrus `SetPlayerResistingArrest`) | nothing |
| `Game.ServeTime` | during a jail punishment of `cnp:jail`, serves it (§3.5); otherwise nothing |

- **A quest's own prison:** a quest that locks the player up as part of its story, such as Cidhna Mine's, moves the player in and out itself. CnP
  doesn't track it.
- The engine's own crime code, its report and withdrawal included, also writes crime gold, makes factions enemies and shows bounty lines on the HUD. Its
  crime gold writes and enemy flags are ignored, and CnP hides the lines †; the line shown is Vanilla Guard Scenes' (§5.2). `SetPlayerEnemy` called by a script works as in the
  original game.
- Infamy isn't counted.

### 3.5 Built-in handlers for punishments

The built-in handlers carry out the fine and the jail themselves, doing what the original game's fine and jail do. `cnp:confiscation` uses the engine's
routine that moves stolen goods.

| Handler | What it does |
| --- | --- |
| `cnp:fine` | fails if the player can't pay; takes the gold; stops combat and alarms |
| `cnp:confiscation` | moves stolen goods to the evidence chest |
| `cnp:jail` | stops combat and alarms, dispels magic, and moves the player to the cell; unless `keepBelongings`, stores their belongings in the jail's chest and puts on the jail outfit |
| | when the player serves the time: passes the days, takes a skill's progress `skillLoss` times †, gives belongings back, and moves the player to the release marker |

- **The engine's jail is `cnp:jail`'s.** While a jail punishment of `cnp:jail` runs, CnP sets the engine's prison faction and sentence to that punishment's jurisdiction and days, and clears them
  when it ends. `GetDaysInJail`, pickpocketing, lockpicking and travel read them, and the engine's jail acts for that punishment:
  - **Serving:** the player serves the time by sleeping in the cell (`Game.ServeTime()`), and `cnp:jail` does what serving does. The punishment is
    done, and CnP goes on with the next one.
  - **Escaping:** when the engine finds that the player has escaped (`SetEscaping`), the punishment fails and `skyrim:jail_escape` is reported. CnP sends the
    engine's escape event and the Story Manager's; the engine adds no bounty.
  - **Clearing:** when a mod clears the punishment (`ClearPunishmentsDue`), it ends where the player is, and their belongings stay in the jail's chest.
- Each handler sends the Story Manager event and counts the statistics that the original does †.
- `cnp:jail` needs the faction's jail marker, which the nine holds and Raven Rock have. Without one, it fails.

### 3.6 Beginning an encounter

CnP chooses the NPC by the enforcement rules
([04 §4.3](04-definitions-and-the-law.md#43-enforcement)); the encounter's quest does the rest.

- **The enforcer alias:** an encounter names a reference alias on its quest ([04 §3.2](04-definitions-and-the-law.md#32-encounters)). CnP begins the
  encounter by filling it with the chosen NPC (`ForceRefTo`) †, and clears it when the encounter ends. The mod puts everything on the alias: the packages that
  bring the enforcer to the player and greet, dialogue conditions (`GetIsAliasRef`), scripts.
- **Timeout:** CnP cancels the encounter when the time its definition gives runs out ([01 §5](01-concepts.md#5-encounters)).
- **Submitting:** CnP clears the encounter's alias and fills the presenter's with the NPC submitted to, in one step † ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)).
- **Other quests:** if another quest holds the NPC in an alias with packages, the quest with the higher priority wins. An encounter's quest needs a high
  priority †.
- **Waiting:** CnP fills the alias once it is free and enforcement isn't waiting ([01 §4](01-concepts.md#4-enforcement)), if the enforcement rule still applies.

## 4. Hooks

Microsoft Detours on the functions themselves. Thread-local markers tell apart CnP's own calls, calls from the engine's crime code (H1, H2, H6, H7, H12) and
calls from others.

| ID | Function | AE | Taken over as | From |
| --- | --- | --- | --- | --- |
| H1 | alarm functions | 37422, 37423, 37425–37428 | run for detection; mark crime code | M2 |
| H2 | `ReportCrimeAddBounty` | 37679 | runs; marks crime code. Vanilla Reports hooks it too (§5.3) | M2 |
| H3 | `Set`/`Mod`/`RemoveCrimeGoldValue`, `ClearAllCrimeGold` | 40638–40640, 40653 | ignored | M3 |
| H4 | `GetCrimeGoldValue`, violent, non-violent | 40641–40643 | question | M3 |
| H5 | arrest on sight; attack on sight, for guards; faction hostile; is enemy, set enemy | 39748; 37566; 37429; 24504, 24505 | question; set enemy ignored from crime code | M3 |
| H6 | `AlertCrimeResponders` | 39695 | runs; marks crime code, so that H12 can leave guards out | M3 |
| H7 | `ConfrontAlarmTarget` | 40076 | runs; marks crime code, so that H4 answers 0 and the alarm ends before the greeting (37200, not hooked) | M3 |
| H8 | `PayFine`, `GoToPrison` | 40659, 40655 | do nothing | M4 |
| H9 | `ServePrisonTime` | 40657 | during a jail punishment of `cnp:jail`, serves it. Doesn't run | M4 |
| H10 | `SetEscaping` | 40660 | during a jail punishment of `cnp:jail`, success: the punishment fails, and it doesn't run. Otherwise runs | M4 |
| H11 | `ClearPrison` | 40709 | does nothing | M4 |
| H12 | `StartAlarm` | 37554 | runs, marks crime code, but not for a guard alerted by a crime † | M3 |
| H13 | `SetPlayerIsResistingArrestFromMyFaction` | 37430 | does nothing | M3 |
| H14 | the bounty HUD lines of the report (37679) and of the withdrawal (41363) † | — | not shown | M3 |

| CnP also calls | AE | For |
| --- | --- | --- |
| jail escape event source, send | 41065, 41040 | an escape |
| `BGSStoryEventManager::AddEvent` | 32359 | the escape event (32311); the events for paying a fine, going to jail and serving time † |
| the game's statistics † | — | what the original fine, jail and escape count |
| Papyrus virtual machine | — | events to quests (`SendEvent`), CnP's Story Manager events (`Keyword.SendStoryEvent`) † |

These functions were read in 1.7.104. In 1.6.1170 they have the same size and the same unwind data; only 32311 has no entry to compare.

## 5. The original game

Four parts reproduce it: CnP's built-in definitions and handlers, and the three separate mods of the CnP Starter Pack.
[02 §2](02-architecture.md#2-what-ships) says what ships where.

| Part | Kind | Holds |
| --- | --- | --- |
| CnP's built-in definitions and handlers | what the engine provides | the punishments `skyrim:fine`, `skyrim:confiscation` and `skyrim:jail`, and the crime `skyrim:jail_escape`, which CnP's jail reports ([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions)) |
| Vanilla Reports | content | the engine's crimes, reported as the original game does (§5.3) |
| Vanilla Guard Scenes | content | the encounter `guards:arrest`, with the original responses, and the presenter `guards:conversation`, both in a conversation with the enforcer; the encounter `guards:attack` (§5.2) |
| Vanilla Law | config | the law file *Vanilla*: the original game's values and options, for the player to import (§5.1). Once imported, it names Vanilla Reports' crimes and Vanilla Guard Scenes' definitions, so without one of them it doesn't resolve, and CnP stops at load and lists what is missing ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)) |

### 5.1 The Vanilla law file

Vanilla Law installs the file, and the player imports it ([04 §5.3](04-definitions-and-the-law.md#53-law-files)).

**Statutes,** one per crime of the original game, with the game's default values:

| Crime | The engine's crime type | Fine | Violent |
| --- | --- | --- | --- |
| `skyrim:theft` | steal | ⌊count × value × 0.5⌋, at least 1. The report gives a horse the value 100, so stealing one costs 50 | no |
| `skyrim:pickpocket` | pickpocket | 25 | no |
| `skyrim:trespass` | trespass | 5 | no |
| `skyrim:assault` | attack | 40 | yes |
| `skyrim:murder` | murder | 1000 | yes |
| `skyrim:werewolf` | werewolf | 1000 | no |
| `skyrim:jail_escape` | escape | 100; none in the Reach, whose code leaves it out | no |

Each statute also imposes `skyrim:confiscation`.

- **Jurisdictions:** the nine holds, Raven Rock and the Orc strongholds, and one without `faction` for every other crime faction, which has no
  enforcement. Nothing is forgotten or shared. Each names the presenter `guards:conversation`, with its param `moveAfterPaying` true; in the Orc
  strongholds, which have no jail, it is false.
- **Enforcement rules:** a set per hold, for Raven Rock and for the Orc strongholds †, whose `who` is that crime faction with the conditions `IsGuard` and
  seeing or being near the player. By order:
  1. Guards who see the player start `guards:attack` when the player is charged with three murders or more, and for about two hours after the response
     `guards:resist`, like the original's timer.
  2. Guards who see the player start `guards:arrest` for a murder or a werewolf sighting, and for a day after an assault.
  3. Guards within 4000 units, the engine's alert distance, start `guards:arrest` when a crime has been reported since the last arrest ended.
  4. A guard the player talks to (`IsInDialogueWithPlayer`) starts `guards:arrest` while there are charges or punishments due, except within a day
     after the player chose `guards:never_mind` in that hold.
- **Modifiers:**
  - `vanilla:guild_influence`, the Thieves Guild's payoff in the five holds where the guild's quests unlocked it (the game's `TGCrime<Hold>Taken` global
    variables): half the fine, rounded down, and stolen goods are kept.
- **Punishments:** confiscation, then the fine, then jail. Where there is a jail, in the nine holds and Raven Rock, the fine can be converted, as a whole,
  to jail for `clamp(1, trunc(gold / 100), 7)` days, losing a skill's progress once per 10 gold, as in the original game. Confiscation can't be converted.
  Winterhold's jail leaves the player their belongings (`keepBelongings`).
- **Responses** of `guards:arrest`: the table below. Coming quietly is submitting, which Vanilla Guard Scenes always offers. In the Orc strongholds, as in
  the original, only `guards:resist` can be used.

| Response | Can be used (the law) | Vanilla Guard Scenes also |
| --- | --- | --- |
| `guards:resist` | always | cancels the encounter; the enforcement rules above then start the attack |
| `guards:bribe` | a Thieves Guild member or the Bribery perk; no murder; not trespassing now | offers it only to a guard not bribed or persuaded before; takes `price` gold, which the Vanilla law sets to 100 per open incident; cancels the encounter |
| `guards:persuade` | nothing violent; not trespassing now; Speech 75 or an Amulet of Articulation | offers it only to a guard not bribed or persuaded before; runs the persuasion; cancels the encounter if it works |
| `guards:influence` | always | offers it to a Thane with the favor unused in that hold; uses the favor; pardons the hold's crimes and clears its punishments due; cancels the encounter |
| `guards:never_mind` | only thefts, pickpocketing and trespassing | offers it when the player started the conversation; cancels the encounter; the hold's guards let it go for a day (rule 4) |

### 5.2 Vanilla Guard Scenes

Vanilla Guard Scenes replaces the game's arrest conversation, which reads crime gold, perks and Speech and acts through the engine's functions, with topics of
its own: their lines show what CnP answers, and their fragments call CnP. They include the arrest fixes of the unofficial patches.

Its definitions are the encounters `guards:arrest` and `guards:attack`, and the presenter `guards:conversation`, with the param `moveAfterPaying` (`bool`). Each has an enforcer alias on a quest of Vanilla Guard Scenes, and a timeout of one game hour.

- **The game's arrest quests:** Vanilla Guard Scenes stops `DialogueCrimeGuards` and Solstheim's `DLC2DialogueCrimeGuards`. Dragonborn's main quest starts
  Solstheim's again, so Vanilla Guard Scenes stops it again after loading and when an encounter begins. It brings its own lines for chases and for talking to a
  guard while wanted †; when the player talks to a guard, it asks CnP for an encounter with that guard (`RequestEncounter`).
- **Starting:** the enforcer alias carries a package that walks the enforcer up to the player and forces a greeting †. When the encounter begins, the quest's
  script sets the globals its topics use in conditions and text.
- **Refreshing:** the engine builds the list of lines again after each answer, and checks the conditions each time. Dynamic Dialogue Replacer keeps a line's
  text while the same response repeats, so each step of the conversation uses a response of its own.
- **Ending:** its fragments call CnP (`SubmitTo`, `CancelEncounter`) at the end of the enforcer's answer.
- **Submitting:** the line for coming quietly calls `SubmitTo`. CnP clears the encounter's alias and fills the presenter's with the guard, and the next topic presents the
  sentence: the conversation goes on †.
- **The attack:** `guards:attack` has a quest of its own, without responses. Its enforcer alias carries a combat package against the player †. The quest
  brings the other guards of the enforcer's crime faction who see the player into the fight with a reference collection alias of its own, filled again
  while the fight goes on †. When the enforcer dies, it puts another attacker in the alias. When the player yields by sheathing their weapons †, it calls
  `SubmitTo` with the nearest attacker and stops the fight. When no attacker is left, it cancels the encounter.
- **Responses:** its scripts carry them out, and say that the player submits to an NPC or cancel the encounter. The bribe's price is its param `price`.
  The persuasion check, the Thane's favor and which guards were already bribed or persuaded are Vanilla Guard Scenes' own.
- **Yielding:** when the player yields by sheathing their weapons to a guard who fights them outside an encounter †, it calls `SubmitTo` with that guard
  and stops the fight.
- **Paying:** when a guard came for the player and the sentence is accepted with a fine, Vanilla Guard Scenes moves the player to the jail's release
  marker if the param `moveAfterPaying` is true, as the original does, unless the guild's payoff was used.
- **The original game's scripts:** where the original changes crime gold or calls the jail's functions, such as the quests that clear a bounty and
  `WIDeadBody01`, Vanilla Guard Scenes' versions of those scripts call CnP: a pardon, or a report of one of the engine's crimes by its ID, such as
  `skyrim:murder`, which the installed reporter defines †. Its versions of the scripts of Cidhna Mine's quests `MS01` and `MS02`
  take the player into the mine and out of it themselves (§3.4). When the player is taken in, and again when the player gets out, they pardon the
  Reach and clear its punishments due, so no enforcement runs in the mine and the player leaves with nothing due there, as in the original †.
- **Jail:** when it accepts a sentence with jail, it runs the Thieves Guild's check and, in the Reach, sets up Cidhna Mine, as the original jail lines do.
- **A HUD line naming the crime** is shown by its script on CnP's event when an incident is recorded; the engine's own bounty lines are hidden (§3.4).
- **Any NPC:** its topics are conditioned on the alias (`GetIsAliasRef`), so an enforcement rule can give `guards:arrest` to Vigilants or a mod's hunters.

### 5.3 Vanilla Reports

Vanilla Reports is an SKSE plugin with a definitions file. It defines the engine's crimes ([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions))
and reports them when the engine does, as the original game adds a bounty then.

| Hook | AE | What it does |
| --- | --- | --- |
| `ReportCrimeAddBounty` | 37679 | runs as in the original game, and reports the crime to CnP: the crime and its fields, the victim, and the crime faction the engine records it under |
| taking a withdrawn crime's amount off | 41363 | runs as in the original game, and pardons that crime's incident (`PardonIncident`) † |

- **What is reported:** what the engine reports: a witnessed theft, pickpocketing, trespass, attack, murder or werewolf sighting, a stolen item kept after a
  warning, and a crime a late witness reports. An act no one witnessed isn't reported.
- **The engine's `Crime` entry:** the engine fills it in with its own bounty, so its own uses of it, such as the Story Manager's crime gold event, see the
  original amount. Vanilla Reports keeps, in its own saved data, which incident each entry became, and reports each entry once †.
- **Withdrawal:** when the engine withdraws a crime (42509, §3.1), Vanilla Reports pardons the incident its entry became, so killing every witness
  right after a crime clears it, as in the original game †.
- **Replacing it:** a mod that decides whether and when the engine's crimes are reported, such as one where witnesses must reach a guard first, defines them
  and reports them itself, and is installed in place of Vanilla Reports ([07 §3](07-compatibility.md#3-building-on-cnp)). Two mods that define the engine's
  crimes are a load error. Without a reporter, the engine's crimes aren't defined or reported.

## 6. Saves and proof

- **Adding:** bounties from before aren't carried over, and the engine's own record stays as it was. CnP is best added without a bounty and outside jail.
- **Removal:** the engine has the crime gold it had before CnP. The Starter Pack's mods are uninstalled as any mod the law names
  ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)); after Vanilla Guard Scenes, the arrest quests are started again in the console
  (`startquest`).
- **Proof:** the Vanilla law file is right when a tour of all crimes in shadow mode shows no difference.

## 7. Tests in game

| ID | Test | Milestone |
| --- | --- | --- |
| T1 | every hook of CnP and of Vanilla Reports is installed on 1.6.1170 and sees the calls it should | M2 |
| T2 | events reach the scripts of a running quest, also after a load; the Story Manager gets CnP's events and the escape event | M2 |
| T3 | Vanilla Reports reports each crime the engine reports, once, with its fields; killing every witness right after a crime pardons its incident, as the original withdraws it | M2 |
| T4 | with CnP's answers, guards neither arrest nor attack on their own after a witnessed crime and aren't alarmed by it; bystanders are alarmed as in the original game, start no fight, and stop on reaching the player; the engine's bounty HUD lines don't show (H14) | M3 |
| T5 | an NPC that the DLL forces into Vanilla Guard Scenes' alias walks up and greets with its lines, their text showing CnP's current answers, such as the bribe's price; the alias is cleared and filled again; when the player submits, the NPC moves to the presenter's alias and the conversation goes on | M4 |
| T6 | with the arrest quests stopped, guards still chase and speak, also with Guard Dialogue Overhaul; the Orc strongholds' guards pass `IsGuard` | M4 |
| T7 | CnP's fine, jail and serving time do what the original ones do: the gold, cell, belongings, outfit, days, skill progress, release, Story Manager events and statistics; scripts' calls to the engine's payment and jail do nothing, during a jail punishment too; a cleared jail punishment leaves the player where they are, out of the prison faction | M4 |
| T8 | the alias works for an NPC held by another quest's alias with packages, and for one a mod requests while it is in a scene or in combat; `guards:attack` brings the guards of the enforcer's crime faction in sight into the fight while others in the area stay calm, another attacker takes the alias when the enforcer dies, and yielding ends the fight with all of them; yielding to a guard who fights the player outside an encounter is noticed, and the fight stops | M4 |
