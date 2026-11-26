# 03 — Engine Takeover & the Original Game

Read from the engine's code and data ([research](../research/vanilla-crime-system.md)). † marks what still needs a [test in game](#7-tests-in-game). Numbers in
parentheses are Address Library IDs for AE.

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

| The engine's part | With CnP | § |
| --- | --- | --- |
| detects crimes and reports them | reports to CnP: incidents of the built-in crimes | 3.1 |
| guards decide from crime gold to arrest or attack | guards ask CnP, which answers no. They act only as enforcers | 3.2 |
| bystanders are alarmed by a crime | as in the engine; the alarm ends when the bystander reaches the player | 3.2 |
| crime gold | an answer CnP gives | 3.3 |
| crime functions called by scripts and mods | news that CnP interprets | 3.4 |
| fine, confiscation, jail | punishments that the built-in handlers carry out with the engine's routines | 3.5 |
| the arrest greeting and conversation | never reached. An encounter's enforcer alias brings the NPC and greets | 3.6, [5.2](#52-guard-conversation) |
| attack on sight | the built-in encounter `skyrim:attack`, for its enforcer only | 3.6 |

### 3.1 Reports become incidents

The engine keeps detecting: alarm functions still find witnesses and give warnings. Where they would add a bounty, the engine's report becomes an incident, in the
jurisdiction of the faction that would hold the bounty. Each engine crime has a built-in definition
([04 §3.4](04-definitions-and-the-law.md#34-built-in-definitions)). An unnoticed act is not reported; if the engine reports it later, through a late witness, it
becomes an incident then.

The engine keeps its own crime records for witnesses, warnings, anger and stolen marks. CnP fills in a record as the engine would, with an amount of at least 1: 0
would mean that the crime isn't reported yet, and each further witness would report it again. The Story Manager's crime gold event also carries the amount.

The engine would withdraw a crime whose witnesses all die soon after it. CnP answers that it isn't withdrawn.

### 3.2 Guards ask CnP

The engine's guards decide through functions of their own. CnP answers them so that no guard arrests or attacks over a crime outside an encounter †:

| The engine asks | CnP answers |
| --- | --- |
| may this guard arrest on sight? (39748) | no |
| may this guard attack on sight? (37566) | no; yes for the enforcer of a running `skyrim:attack` encounter (§3.6) |
| is the faction hostile now? (37429) | no |
| is the faction an enemy? (24504) | only if a script made it one |
| who responds to this crime? (39695) | runs as in the engine for those who aren't guards: they are alarmed. Guards are left out: an alarm isn't started for a guard (37554) † |
| an alarmed actor has reached the player (40076) | nothing is owed, so the alarm ends, as the engine does without a bounty. The greeting isn't reached |

- **Guards as enforcers:** an enforcement rule picks them with `"who": "guards"` (§3.6).
- **Seeing:** being asked whether to arrest on sight counts as that guard seeing you, so forgetting starts again.
- **Alarms:** an alarmed bystander comes after the player as in the engine, and on reaching them finds that nothing is owed: the alarm ends, with
  no greeting, arrest or fight. The same goes for an actor alarmed by a script.
- **Resisting:** the engine's responders start combat when the player is resisting arrest for that crime. CnP takes the resist call as news and doesn't pass it on
  (§3.4), so the engine never sees the player resisting, and responders are only alarmed †.
- **Fights outside an encounter:** a guard whom the player attacks fights back through the engine's combat, which CnP leaves alone †. The attack is
  reported like any crime, and the enforcement rules decide what follows.
- **Defeat:** the engine has none; the player dies. A defeat mod that stops the fight says that the player submits to the NPC who won (`SubmitTo`), which works
  in an encounter and outside one ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)).
- **Anger:** victims' and witnesses' own anger, such as an owner fighting a thief, stays in the engine: for those who aren't guards, attack on sight isn't changed.

### 3.3 Crime gold is an answer

Scripts, conditions and dialogue text that ask for crime gold get what is owed ([04 §4.6](04-definitions-and-the-law.md#46-crime-gold)).
When it changes, CnP sends the engine's bounty event, which feeds the bounty statistics.

### 3.4 Other calls

Scripts and mods can still call the engine's crime functions. CnP takes a call as news and decides what it means.

| Someone calls | It means | CnP |
| --- | --- | --- |
| a function that raises crime gold | a bounty was set | records an incident of `skyrim:bounty` or `skyrim:bounty_violent` |
| a function that lowers it | part of it was forgiven | pardons the incidents behind it, and records a bounty for what remains |
| `PayFine` | the player accepts and pays | accepts the sentence without modifiers. Its arguments set the fine's `toJail`, and whether stolen goods are taken |
| `GoToPrison` | the player accepts and serves | the same, with everything converted that can be converted into a punishment of `cnp:jail`. During one: back to the cell |
| `SetPlayerIsResistingArrestFromMyFaction` | the player resists | in a running encounter of that faction's jurisdiction, chooses the response that encounter names as `resist`; its mod carries it out. Otherwise nothing |
| `SetEscaping`, when the escape succeeds | the player escaped | the jail punishment failed; records an incident of `skyrim:jail_escape`; sends the engine's escape event and the Story Manager's |
| `Game.ServeTime` | the player serves the time | the running jail punishment goes on; otherwise nothing |
| `Game.ClearPrison`, `GoToPrison` without `realJail` | the player is released and forgiven | the jail punishment is done; pardons that jurisdiction |

- If nothing is owed, `GoToPrison` is one day of `skyrim:jail`, as in the original game, and `PayFine` does nothing.
- The engine's own crime code also writes crime gold and makes factions enemies. Those writes are ignored. `SetPlayerEnemy` called by a script works as before.
- Infamy isn't counted. The game's own data and scripts don't read it.

### 3.5 Built-in handlers for punishments

| Handler | Engine routine | What it does |
| --- | --- | --- |
| `cnp:fine` | `PayFine` | takes the gold, stops combat and alarms; with `toJail`, moves the player to the jail's release marker |
| `cnp:confiscation` | confiscate | moves stolen goods to the evidence chest |
| `cnp:jail` | `GoToPrison` | takes the player to the cell, takes belongings, puts on the jail outfit |
| | `ServePrisonTime` | passes the days, takes skill progress, gives belongings back, releases the player |

A handler runs its routine when its punishment is due. `ServePrisonTime` runs when the player sleeps in the cell (`Game.ServeTime()`); when it ends, the jail
punishment is done, and CnP goes on with the next one. What a routine does to crime state on the way is ignored †:

| The routine | CnP |
| --- | --- |
| reads crime gold | answers the punishment's `gold` |
| clears crime gold, or the resisting, escaping and enemy flags | ignores it |
| sets or clears the engine's prison faction and sentence | sets both to the running jail punishment again |

- The engine doesn't check that the fine is affordable. `cnp:fine` does, and fails if it isn't.
- `cnp:jail` and `toJail` need the faction's jail marker, which the nine holds have. Without one, `cnp:jail` fails and `toJail` is ignored. A mod's handler can
  imprison anywhere.
- `PayFine` runs without confiscating. `GoToPrison` confiscates when it takes belongings; `belongings: false` turns off both.
- Some steps come late and are recognized as CnP's own: the release move of `toJail`, `GoToPrison` during a paired animation, and `ServePrisonTime`, which first
  opens the loading menu and works on the second call.
- `GetDaysInJail`, pickpocketing and lockpicking read the prison faction or sentence directly, and stay correct.

CnP runs an engine routine only when every effect it has on crime state is one CnP controls. A successful `SetEscaping` never runs.

### 3.6 Beginning an encounter

CnP chooses the NPC by the enforcement rules
([04 §4.3](04-definitions-and-the-law.md#43-enforcement)); the encounter's quest does the rest.

- **The enforcer alias:** an encounter names a reference alias on its quest ([04 §3.2](04-definitions-and-the-law.md#32-encounters)). CnP begins the
  encounter by filling it with the chosen NPC (`ForceRefTo`) †, and clears it when the encounter ends. The mod puts everything on the alias: the packages that
  bring the enforcer to the player and greet, dialogue conditions (`GetIsAliasRef`), scripts.
- **Timeout:** CnP cancels the encounter when the time its definition gives runs out ([01 §5](01-concepts.md#5-encounters)).
- **Submitting:** CnP clears the encounter's alias and fills the presenter's enforcer alias, if it has one, with the same NPC in the same step †. It clears
  that alias when custody ends, which is at the latest when the presenter's timeout runs out ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)).
- **Other quests:** if another quest holds the NPC in an alias with packages, the quest with the higher priority wins. An encounter's quest needs a high
  priority †.
- **Waiting:** CnP fills the alias once it is free and enforcement isn't waiting ([01 §4](01-concepts.md#4-enforcement)), if the enforcement rule still applies.

**`skyrim:attack`** is built in and has no quest; its handler is `cnp:attack`. For its enforcer, CnP answers yes when the engine asks whether to attack on sight (37566), and the engine's combat
does the rest †. CnP notices when the player yields by sheathing their weapons †, and takes it as submitting to the enforcer
([01 §6.1](01-concepts.md#61-submitting-to-an-npc)): the answer turns to no, combat with the enforcer is stopped, and custody begins. The attack has no responses. Who else joins the fight is the engine's.

## 4. Hooks

Microsoft Detours on the functions themselves. Thread-local markers tell apart CnP's own calls, calls from the engine's crime code (H1, H2, H6, H7, H11, H13) and
calls from others.

| ID | Function | AE | Taken over as | From |
| --- | --- | --- | --- | --- |
| H1 | alarm functions | 37422, 37423, 37425–37428 | run for detection; mark the engine crime | M2 |
| H2 | `ReportCrimeAddBounty` | 37679 | report; fills in the crime record | M2 |
| H3 | `Set`/`Mod`/`RemoveCrimeGoldValue`, `ClearAllCrimeGold` | 40638–40640, 40653 | news | M3 |
| H4 | `GetCrimeGoldValue`, violent, non-violent | 40641–40643 | question | M3 |
| H5 | arrest on sight; attack on sight, for guards and the enforcer of `skyrim:attack`; faction hostile; is enemy, set enemy | 39748; 37566; 37429; 24504, 24505 | question; set enemy ignored from crime code | M3 |
| H6 | `AlertCrimeResponders` | 39695 | runs; marks crime code, so that H13 can leave guards out | M3 |
| H7 | `ConfrontAlarmTarget` | 40076 | runs, with CnP answering that nothing is owed, so the alarm ends before the greeting (37200, not hooked) | M3 |
| H8 | `PayFine`, `GoToPrison` | 40659, 40655 | news; run only for CnP's punishments | M4 |
| H9 | `ServePrisonTime` | 40657 | runs only for CnP's jail punishment | M4 |
| H10 | `SetEscaping` | 40660 | success: news. Otherwise runs; it only sets a flag | M4 |
| H11 | `SetPlayerIsResistingArrestFromMyFaction` | 37430 | news | M4 |
| H12 | jail release, `ClearPrison` | 40661, 40709 | late step of CnP's own, or news | M4 |
| H13 | `StartAlarm`; is a crime withdrawn? | 37554; 42509 | runs, marks crime code, but not for a guard alerted by a crime †; runs for its event, answers no | M3 |

| CnP also calls | AE | For |
| --- | --- | --- |
| bounty event source, send | 41061, 41036 | crime gold changed |
| jail escape event source, send | 41065, 41040 | an escape |
| `BGSStoryEventManager::AddEvent` | 32359 | the escape event (32311) |
| Papyrus virtual machine | — | events to quests (`SendEvent`), CnP's Story Manager events (`Keyword.SendStoryEvent`) † |

These functions were read in 1.7.104. In 1.6.1170 they have the same size and the same unwind data; only 32311 has no entry to compare.

## 5. The original game

Three parts reproduce it. Each can be left out or replaced. [02 §2](02-architecture.md#2-what-ships) says what ships where.

| Part | Kind | Holds |
| --- | --- | --- |
| CnP's built-in definitions and handlers | what the engine provides | the crimes the engine reports; the encounter `skyrim:attack`; the punishments `skyrim:fine`, `skyrim:confiscation` and `skyrim:jail` ([04 §3.4](04-definitions-and-the-law.md#34-built-in-definitions)) |
| Guard Conversation | content | the encounter `guards:arrest` with the original responses, and the presenter `guards:conversation`, both in a conversation with the enforcer |
| The Vanilla law file | config | the original game's values and options, for the player to import. It names Guard Conversation's definitions |

### 5.1 The Vanilla law file

**Statutes,** one per crime the engine reports. They read faction values live through `crime_value(...)`:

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

- **Jurisdictions:** the nine holds, and one for every other crime faction. Nothing is forgotten or shared. Each names the presenter `guards:conversation`.
- **Enforcement rules,** by order:
  1. Guards who see you start `skyrim:attack` above 2999 violent, and for about two hours after the response `guards:resist`, like the original's timer.
  2. Guards who see you start `guards:arrest` above 1000 non-violent or 999 violent, and for a day after a violent crime.
  3. Guards within 4000 units, the engine's alert distance, start `guards:arrest` when a crime has been reported since the last arrest ended.
- **Modifier:** `vanilla:guild_influence`, for the Thieves Guild in five holds: half the fine.
- **Punishments:** confiscation, then the fine, then jail. The fine can be converted, as a whole, to jail for
  `clamp(1, trunc(gold / iCrimeDaysInPrisonMod), iCrimeMaxNumberofDaysinJail)` days (100 and 7 by default). Confiscation can't be converted. Paying a guard who
  came for you also moves you to the jail. Winterhold's jail leaves you your belongings.
- **Responses** of `guards:arrest`: the table below. Coming quietly is submitting, which Guard Conversation always offers.

| Response | Can be used (the law) | Guard Conversation also |
| --- | --- | --- |
| `guards:resist` | always | cancels the encounter; the enforcement rules above then start the attack |
| `guards:bribe` | guild member, or Bribery perk and nothing violent; below 1000 non-violent and 999 violent; not trespassing | takes the gold, at the engine's bribe price; offers it once per guard; cancels the encounter |
| `guards:persuade` | nothing violent; not trespassing; Speech 75 or the Amulet of Articulation | runs the persuasion; cancels the encounter if it works |
| `guards:influence` | Thane with the favor unused in that hold; below 2000 | uses the favor; pardons the hold's crimes; cancels the encounter |
| `guards:never_mind` | the player started the conversation; 100 or less | cancels the encounter; that guard lets it go for a day |

### 5.2 Guard Conversation

The game's arrest conversation decides what it offers by its own conditions on crime gold, perks and Speech, and acts through the engine's functions, so it can't
present the law. Guard Conversation presents in the guards' conversation with topics of its own, whose lines show what CnP answers and whose fragments call CnP.
They include the arrest fixes of the unofficial patches.

Its definitions are the encounter `guards:arrest`, naming `guards:resist` as the response that the engine's resist call chooses, and the presenter
`guards:conversation`. Each has an enforcer alias on Guard Conversation's quest, and a timeout of one game hour.

- **The game's arrest quests,** `DialogueCrimeGuards` and Solstheim's `DLC2DialogueCrimeGuards`, are stopped. Nothing else needs them running; the functions that
  Cidhna Mine's quest calls still work. Dragonborn's main quest starts Solstheim's again, so Guard Conversation checks after loading and when an encounter begins.
  It brings its own lines for chases and for talking to a guard while wanted †; talking to one asks CnP for the encounter (`RequestEncounter`).
- **Starting:** the enforcer alias carries a package that walks the enforcer up to the player and forces a greeting †. When the encounter begins, the quest's
  script sets the globals its topics use in conditions and text.
- **Refreshing:** the engine builds the list of lines again after each answer, and checks the conditions each time. With DDR installed, text is kept while the same
  answer is repeated, so each step has an answer of its own.
- **Ending:** fragments report at the end of the enforcer's answer.
- **Submitting:** the line for coming quietly calls `SubmitTo`. The guard moves from the encounter's alias to the presenter's, and the next topic presents the
  sentence: the conversation goes on †.
- **Responses:** its scripts carry them out, and say that the player submits to the enforcer or cancel the encounter. The bribe's price, the persuasion check, the Thane's favor and what each
  guard has already let go are its own.
- **Jail:** when it accepts a sentence with jail, it runs the Thieves Guild's check and, in the Reach, sets up Cidhna Mine, as the original jail lines do.
- **The "bounty added" HUD line** is shown by its script when an incident is recorded.
- **Any NPC:** its topics are conditioned on the alias (`GetIsAliasRef`), so an enforcement rule can give `guards:arrest` to Vigilants or a mod's hunters.
- **Other mods' lines:** a mod that adds a response adds a topic of its own, injected with Dynamic Dialogue Replacer (DDR) or linked in a plugin.

## 6. Saves and proof

- **Adding:** bounties from before aren't carried over, and the engine's own record stays as it was. CnP is best added without a bounty and outside jail.
- **Removal:** the engine has what it had before CnP. After Guard Conversation is removed, the arrest quests are started again in the console (`startquest`).
- **Proof:** the Vanilla law file is right when a tour of all crimes in shadow mode shows no difference.

## 7. Tests in game

| ID | Test | Milestone |
| --- | --- | --- |
| T1 | every hook is installed on 1.6.1170 and sees the calls it should | M2 |
| T2 | events reach the scripts of a running quest, also after a load; the Story Manager gets CnP's events and the escape event | M2 |
| T3 | crime records that are never withdrawn leave nothing behind | M3 |
| T4 | with CnP's answers, guards neither arrest nor attack on their own after a witnessed crime and aren't alarmed by it; bystanders are alarmed as in the engine, start no fight, and stop on reaching the player | M3 |
| T5 | an NPC that the DLL forces into Guard Conversation's alias walks up and greets with its lines, refreshed, with their amounts; the alias is cleared and filled again; when the player submits, the NPC moves to the presenter's alias and the conversation goes on | M4 |
| T6 | with the arrest quests stopped, guards still chase and speak, also with Guard Dialogue Overhaul | M4 |
| T7 | fine, jail and serving time behave as read, under CnP's answers | M4 |
| T8 | the alias works for NPCs that aren't guards, for one held by another quest's alias with packages, and for one chosen while in a scene or in combat; `skyrim:attack` makes only its enforcer attack, and yielding ends it | M4 |
