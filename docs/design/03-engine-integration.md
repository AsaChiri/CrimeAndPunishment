# 03 — Engine Takeover & the Original Game

How CnP takes over the engine's crime system, and how the original game runs on CnP. What the engine does was read from its code and data
([research](../research/vanilla-crime-system.md)).

## 1. Goals

1. From the report on, all crime state is in CnP. Nothing CnP decides goes through the original system. Whether and when a crime is reported is the
   reporter's (§3.1).
2. Reading crime gold tells whether the player is wanted, as CnP says. CnP never acts through crime gold.
3. The original game's crime content works with CnP and the CnP Starter Pack (§5). Mods that touch crime use CnP's API (§3.4).
4. CnP can be added to a save and removed from one.
5. Records that other mods edit stay untouched. Of the original game's scripts, the Starter Pack ships versions of those that add a bounty for a crime.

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

Every crime goes through `ReportCrimeAddBounty`, except escaping from jail. Crime gold is read and written only through the player character's own
functions, and each guard decision is a function of its own. The arrest conversation is dialogue whose conditions read crime gold.

## 3. Takeover

| The engine's part | With CnP | § |
| --- | --- | --- |
| detects crimes and reports them | as in the original game. A reporter reports them to CnP: Vanilla Reports, or a mod that replaces it | 3.1 |
| alarms, chases and fights over a crime, guards included | as in the original game | 3.2 |
| a guard arrests the player: an alarmed one reaches them, or one arrests on sight | CnP begins the encounter that the law's enforcement rules give that guard; the engine's arrest doesn't run | 3.2 |
| reading crime gold | an answer CnP gives | 3.3 |
| crime functions called by scripts | clearing a faction's crime gold, or the prison, pardons its jurisdiction; other changes and payments do nothing; a jail that a script starts runs as in the original game and settles nothing in CnP | 3.4 |
| its own crime code's crime gold writes and HUD bounty lines | ignored, and the lines hidden | 3.4 |
| fine, confiscation, jail | punishments that the built-in handlers carry out | 3.5 |
| the arrest greeting and conversation | never reached: an encounter's enforcer alias brings the NPC and greets | 3.6 |

### 3.1 A reporter reports crimes

The engine detects crimes as in the original game: its alarm functions find witnesses and give warnings, and its report keeps the engine's own
record for witnesses, warnings and stolen marks. It withdraws a crime whose witnesses all die soon after it. Whether and when a crime is reported to
CnP is the reporter's: Vanilla Reports reports the engine's crimes when the engine does (§5.3), and a mod that decides otherwise reports crimes of its
own, and the law turns off Vanilla Reports'.

### 3.2 Guards arrest through CnP

The engine alarms, chases and fights as in the original game, and its guards decide from crime gold, which is CnP's answer (§3.3). Where the engine
would arrest the player, CnP asks for an encounter with that NPC (`RequestEncounter`), and the engine's arrest doesn't run: when an alarmed actor reaches
a wanted player who isn't hostile, the alarm ends without the greeting; when a guard would arrest on sight, the engine is answered no.

- **Which encounter:** the one of the first enforcement rule that applies and whose `who` matches that NPC. Without one, the NPC doesn't arrest.
- **CnP also begins encounters itself,** by the enforcement rules, with a loaded NPC a rule matches, such as a guard nearby after a crime no guard
  saw. NPCs that aren't there, such as hunters, are a mod's to bring.
- **Fights** are the engine's. An attack is reported like any crime, and the enforcement rules decide what follows. A player who yields submits
  (§5.2); a defeat mod has the player submit to the NPC who won.

### 3.3 Crime gold is an answer

Where scripts, conditions, dialogue and the journal read a faction's crime gold, they get whether the player is wanted there: its violent part is 1
while the faction's jurisdiction has a charge tagged `violent`, and its non-violent part is 1 while it has other charges or punishments due. While a
report waits for the main thread, its jurisdiction reads as wanted. Crime gold is 0 for a crime faction the law gives no jurisdiction. What the player
must pay or serve is in the sentence.

### 3.4 Calls from scripts

Charges and punishments are CnP's. Mods report crimes, have the player submit (`SubmitTo`) and pardon through CnP's API, and the Starter Pack's
versions of the original game's scripts do so for those scripts (§5.2, §5.3).

| A script calls | With CnP |
| --- | --- |
| `SetCrimeGold(0)`, `SetCrimeGoldViolent(0)`, `Game.ClearPrison`, or `SendPlayerToJail` without a real jail | CnP pardons the faction's jurisdiction and clears its punishments due, a running jail punishment included |
| another change to crime gold | nothing in CnP |
| `PlayerPayCrimeGold` | nothing |
| `SendPlayerToJail` | the engine's jail, as in the original game; it settles nothing in CnP. During a jail punishment of `cnp:jail`, nothing |
| `Game.ServeTime` | as in the original game, settling nothing in CnP. During a jail punishment of `cnp:jail`, it serves that punishment |

- **A jail that a script starts,** such as Cidhna Mine's or a mod's start in jail, is the engine's. Enforcement waits while the player is in it, and an
  escape from it is reported as from any jail (§3.5).
- **The engine's own crime code** also writes crime gold and shows bounty lines on the HUD: the writes are ignored, and the lines hidden.
- **CnP's log** lists each other call it ignores, with the script or plugin that made it.

### 3.5 Built-in handlers for punishments

The built-in handlers do what the original game's fine, confiscation and jail do, with the punishment's own values where the original reads crime
gold.

- **`cnp:fine`** fails if the player can't pay; otherwise it takes the gold as the engine's payment does, with its HUD line, Story Manager event and
  statistic, and stops combat and alarms.
- **`cnp:confiscation`** moves stolen goods to the evidence chest.
- **`cnp:jail`** runs the engine's jail for the punishment's `days`, with its `skillLoss` and, unless `keepBelongings`, the jail's chest and outfit.
  The player serves it by sleeping in the cell: when the engine releases them, the punishment is done. An escape fails it. Clearing it ends the
  engine's jail where the player is. It needs the faction's jail marker, which the nine holds and Raven Rock have.
- **An escape from the engine's jail,** whoever started the jail, is reported as `skyrim:jail_escape` to the prison faction's jurisdiction.

### 3.6 Beginning an encounter

An encounter names a reference alias on its quest. CnP begins the encounter by filling it with the chosen NPC (`ForceRefTo`), once it is free and
enforcement isn't waiting, if the rule still applies, and clears it when the encounter ends. The mod puts everything on the alias: packages, dialogue
conditions (`GetIsAliasRef`), scripts. If another quest holds the NPC in an alias with packages, the quest with the higher priority wins, so an
encounter's quest has a high priority. On `SubmitTo`, CnP clears the encounter's alias and fills the presenter's with the NPC in one step.

## 4. Hooks

CnP hooks the engine's functions themselves with Microsoft Detours: the alarms, the report and its withdrawal, the crime gold reads and writes, arrest
on sight, the alarmed actor's greeting, the payment, the jail and serving time, the escape, `ClearPrison` and the HUD notification.
[`Hooks.cpp`](../../CrimeAndPunishment/src/bridge/Hooks.cpp) describes each. Thread-local markers tell apart CnP's own calls, calls from the engine's crime
code and calls from others; while the Papyrus virtual machine calls a native function, a marker names it and the script that called it, for the log.
In shadow mode, every hook runs the original function.

Each DLL lists the engine's functions and globals it hooks and calls in one table, by name, each with its Address Library ID from each game version
on: SE's Address Library numbers 1.5's functions, AE's those of 1.6 and later, and a later version that gives a function a new ID adds an entry
([`engine/Address.h`](../../engine/include/engine/Address.h), CnP's [`Addresses.h`](../../CrimeAndPunishment/src/bridge/Addresses.h)). At plugin
load, the DLL finds them all in the running version's Address Library before it hooks or calls any. If one is missing, CnP hooks nothing, so the
engine's crime functions run as in the original game, and stops in every game, naming the addresses.

## 5. The original game

Four parts reproduce it: CnP's built-in definitions and handlers, and the three parts of the CnP Starter Pack, each a separate mod that uses only
CnP's public API.

### 5.1 The Vanilla law file

[Vanilla.json](../../mods/VanillaLaw/SKSE/Plugins/CrimeAndPunishment/Laws/Vanilla.json) holds the original game's values and arrest options as the law,
and its comments say what each part reproduces: a statute per crime in each jurisdiction, with its fine and confiscation; the guards' own decisions as the enforcement
rules of each crime faction with guards, for its guards; the arrest options as the responses of `guards:arrest`; the Thieves Guild's payoff as a modifier; and
going to jail as a conversion of the fine. The other crime factions have no guards, and nobody comes for them in the original game, so the file gives
them no jurisdiction. Once imported, it names Vanilla Reports' crimes and Vanilla Scenes' definitions.

### 5.2 Vanilla Scenes

Vanilla Scenes replaces the game's arrest conversation, the Companions' confrontation in Jorrvaskr and the bounty collector, which read and pay crime
gold, with encounters and presenters of its own: their lines show what CnP answers, and their fragments call CnP. Each of its scripts says what it
does.

- **The arrest:** `guards:arrest` and the presenter `guards:conversation`, one conversation with the enforcer, with the original responses and the
  unofficial patches' fixes. Vanilla Scenes stops the game's arrest quests and brings its own lines for chases and for talking to a guard while
  wanted, which asks CnP for an encounter with that guard.
- **The attack:** `guards:attack` has the enforcer fight the player, and brings the guards of its crime faction who see the player. A player who
  yields, putting their weapons away, submits to the nearest attacker, also outside an encounter.
- **The Companions:** `companions:confront` and `companions:payment`, for a member of their Circle, with the original's lines in Jorrvaskr.
- **The bounty collector:** while CnP wants him (`IsEnforcerWanted`) and the player is in the wilderness, Vanilla Scenes brings the original's
  collector near the player, and `collector:demand` offers paying his price, which pardons the hold. His lines say the original's words, and the
  build copies their voice from the game's archives ([voices.json](../../mods/VanillaScenes/voices.json)).
- **The original game's scripts** work as they are. Vanilla Scenes' version of `WIDeadBody01`'s quest script reports the obstruction and has the
  player submit at the arrest. Cidhna Mine's frame stays its story's: while its ambush waits, a Reach guard takes the player into it.
- **Any NPC:** its topics are conditioned on the alias, so an enforcement rule can give `guards:arrest` to Vigilants or a mod's hunters.
- **Dialogue:** the engine opens a conversation only when the player has a line to choose, and checks before the first line's fragment runs, so
  never mind also has a line for a guard that isn't the enforcer. The engine builds the list of lines again after each answer, and Dynamic Dialogue
  Replacer keeps a line's text while the same response repeats, so each step of the conversation uses a response of its own.

### 5.3 Vanilla Reports

Vanilla Reports is an SKSE plugin with a definitions file. It defines the engine's crimes and reports them when the engine does, as the original game
adds a bounty then: the crime and its fields, the victim, and the crime faction the engine records it under. The amount is the law's; the engine's own
record keeps its bounty, so its own uses of it see the original amount.

- **What is reported:** a witnessed theft, pickpocketing, trespass, attack, murder or werewolf sighting, a stolen item kept after a warning, and a
  crime a late witness reports. An act no one witnessed isn't reported.
- **Withdrawal:** when the engine withdraws a crime, Vanilla Reports pardons the incident, so killing every witness right after a crime clears it, as
  in the original game.
- **The original game's scripts:** where one raises a crime faction's crime gold for a crime, Vanilla Reports ships a version of it that also reports
  the crime ([Source/Scripts](../../mods/VanillaReports/Source/Scripts)); each says in its first line what it adds.

## 6. Saves and proof

- **Adding:** bounties from before aren't carried over, and the engine's own record stays as it was. CnP is best added without a bounty and outside jail.
- **Removal:** the engine has the crime gold it had before CnP. CnP and the Starter Pack are uninstalled as any mod the law names
  ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)); then the arrest quests that Vanilla Scenes stopped are started again in
  the console (`startquest`).
- **Proof:** the Vanilla law file is right when a tour of all crimes in shadow mode shows no difference.

## 7. Tests in game

What only the game can show is tested in it: the plugin CnP Game Tests ([`tests/game`](../../tests/game)), which isn't shipped, runs Catch2 test cases
in the game with the [Skyrim Test Framework](../../extern/SkyrimTestFramework). Each test is named for what the player or a mod does and what follows,
and tagged with its feature; one that changes the game's story is tagged `[story]` and runs alone. [CONTRIBUTING](../../CONTRIBUTING.md#tests-in-the-game)
says how to run them.
