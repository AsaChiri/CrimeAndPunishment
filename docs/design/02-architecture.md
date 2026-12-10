# 02 — Architecture

Terms are defined in [01 §2](01-concepts.md#2-terms).

## 1. Three parts

```mermaid
flowchart TB
    L["The law (config)<br/>the player's, one per save"] --> C
    M["Mods (content)<br/>crimes, NPCs, encounters,<br/>punishments, presenters"] <--> C
    C["CnP (center)<br/>state, charges, enforcement, encounters, sentences"] <--> E[(Skyrim)]
```

The parts are described in [01 §1](01-concepts.md#1-what-cnp-is).

## 2. What ships

| CnP | |
| --- | --- |
| `CrimeAndPunishment.dll` | core, engine takeover, built-in definitions and handlers ([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions)), menu, exported API |
| `CrimeAndPunishment.esm` (ESL-flagged) | Story Manager keywords |
| `Scripts/CnP.pex`, with its source `Source/Scripts/CnP.psc` | Papyrus API |
| `SKSE/CustomConsole/CrimeAndPunishment.yaml` | the console command `cnp`, which ConsoleUtil Extended runs (§11) |
| SDK | C++ header; JSON Schemas for definitions and the law; a guide for each task in [05 §1](05-extension-api.md#1-which-surface-to-use), a player's guide to setting the law in CnP's menu, and a reference for the API, the data formats and the expression functions |

| The CnP Starter Pack, in CnP's download | three parts that reproduce the original game ([03 §5](03-engine-integration.md#5-the-original-game)), each developed as a separate mod that uses only CnP's public API. The law decides which of their content is used |
| --- | --- |
| CnP Starter Pack - Vanilla Reports | an SKSE plugin, definitions, and versions of the original game's scripts: the engine's crimes, and those the original game's scripts add a bounty for, reported as the original game does ([03 §5.3](03-engine-integration.md#53-vanilla-reports)) |
| CnP Starter Pack - Vanilla Scenes | a plugin, scripts and definitions, without a DLL: the guards' arrest conversation as an encounter and as a presenter, their attack as an encounter, a Reach guard for Cidhna Mine's frame, its version of `WIDeadBody01`'s script, the Companions' confrontation in Jorrvaskr as an encounter and a presenter, and the bounty collector, who comes in the wilderness, as an encounter ([03 §5.2](03-engine-integration.md#52-vanilla-scenes)) |
| CnP Starter Pack - Vanilla Law | the law file *Vanilla*: the original game's values and options ([03 §5.1](03-engine-integration.md#51-the-vanilla-law-file)) |

| Separate mods | |
| --- | --- |
| Example law files | separate mods, each a law file that reproduces another mod when merged into Vanilla: `example-fines`, `example-forgetting` ([07 §2](07-compatibility.md#2-replaced-by-law-files)) |
| Example mods | separate mods, one per extension point ([05 §6](05-extension-api.md#6-example-mods)) |

Law files come from mods and players. The player imports them, and a mod can merge one of its own into the law once the player has set up a law ([05 §3](05-extension-api.md#3-papyrus-examples)). A save's law starts empty, and nothing is charged until the player imports a law file or sets a law up.

## 3. Layers

```mermaid
flowchart TB
    M[Mods] --> API["Public API: JSON, Papyrus, C++"]
    U[CnP's menu] --> API
    API --> CORE["Core: definitions, the law, expressions, state,<br/>enforcement, encounters, sentencing, events"]
    CORE <--> BR["Bridge: takeover hooks, built-in handlers, Papyrus, co-save, forms, conditions"]
    BR <--> ENG[(Skyrim)]
```

- **Core** has no game dependency. It treats forms as plain numbers and reaches the game through small interfaces, so it can be unit tested.
- **Bridge** is the only code of CnP that touches the engine. Its hooks take over what the engine does with a crime and answer its questions, and its built-in
  handlers carry out the fine, confiscation and jail ([03 §3](03-engine-integration.md#3-takeover)). The engine's crimes reach the core as reports from a
  reporter, such as Vanilla Reports.
- **CnP's menu** reads the law, the definitions, the running encounter, custody and what the jurisdictions know of, and changes the law, through the
  public API, as mods do. What it shows and what it sends is kept apart from drawing, without the game, so it can be unit tested; its pages are drawn
  with SKSE Menu Framework's ImGui, also without the game, so the menu tests draw them off the game and use them as a player does. The console command
  is a file of ConsoleUtil Extended's that names functions of the Papyrus API (§11); the menu's Debug page reads the same file and calls the same
  functions in C++.

## 4. Extension points

| Extension point | JSON | Papyrus | C++ |
| --- | --- | --- | --- |
| Crimes | define | report | report |
| NPCs to be chosen as enforcers | named by enforcement rules | provide or spawn them | |
| Encounters | define | the quest with the enforcer alias | |
| Punishments | define | handler | |
| Presenters | define | the quest, with an enforcer alias if it uses the enforcer | |
| The calls of encounters, presenters and punishments: responses, sentencing, params, done | | ✔ | ✔ |
| Expression functions | | | register |
| Charges, open incidents, the running encounter and custody | | read | read |
| Pardons, clearing punishments due | | ✔ | ✔ |
| Submitting to an NPC, such as on defeat | | ✔ | ✔ |
| The law | law files | read, change, import, export | read, change, import, export |
| Events | | SKSE mod events; Story Manager events for quests | listener |

- **A handler is a running quest** that a definition names, and CnP sends events to its scripts; or one of CnP's built-in handlers, such as `cnp:fine`.
- **The C++ API has each call of the Papyrus API,** whose functions call it, and what only C++ has: expression functions, listeners, the law files
  and why CnP stopped at load. A mod's handlers are quests; their calls come from the quest's scripts or from the mod's C++.
- **Papyrus is asynchronous,** so it takes part where waiting is natural. What needs an instant answer is C++ or data.
- **Enforcement rules pair NPCs and encounters:** one mod can bring NPCs and another an encounter.

## 5. Core

| Part | Role |
| --- | --- |
| **Definitions** | Has the engine's fine, confiscation and jail and the escape from the engine's jail built in, and reads the mods' definition files when the game starts. Finds the handler each definition names, and checks every file ([04 §3](04-definitions-and-the-law.md#3-definitions)). |
| **The law** | Keeps the save's law. Checks and compiles each change before it takes effect, and publishes an immutable snapshot of the law in force ([04 §5](04-definitions-and-the-law.md#5-changing-the-law)). |
| **Expressions** | Compiles expressions and finds the C++ functions they call. |
| **State** | Incidents, and which jurisdictions know of them since which day, the criminal record, the running encounter, custody, the response log, punishments due. |
| **Forgetting and sharing** | Works out what each jurisdiction knows. |
| **Charges** | Turns the open incidents a jurisdiction knows of into charges, by its statutes. |
| **Enforcement** | Works out which enforcement rules apply, chooses the NPC and begins the encounter. Knows when enforcement waits ([01 §4](01-concepts.md#4-enforcement), [04 §4.3](04-definitions-and-the-law.md#43-enforcement)). |
| **Encounters** | Has the bridge fill the enforcer alias, and tells the encounter's quest when it begins and ends. Answers which responses can be used, from the law, and logs each one chosen. When a mod says that the player submits, ends the encounter, begins custody and puts the NPC submitted to in the presenter's alias. Also ends the encounter when a mod cancels it, its timeout runs out or nothing is left to sentence. |
| **Sentencing** | Tells the presenter when custody begins and ends, and ends custody when its timeout runs out or nothing is left to sentence. Answers which modifiers and conversions are available and what the sentence is. Keeps where each value came from. |
| **Punishments** | Tells the handlers, one after the other, when each punishment begins, with the terms of the accepted sentence, and when it ends. |
| **Events** | Sent to C++ listeners in full, and the main ones as SKSE mod events and Story Manager events ([05 §2](05-extension-api.md#events)). |

Charges and the enforcement rules that apply are worked out again when an incident or the law changes, on a game-time tick, and whenever a mod asks. The tick covers
inputs that send no signal, such as conditions, global variables and C++ functions.

## 6. Lifecycle

| Phase | What happens |
| --- | --- |
| Plugin load | hooks, Papyrus natives, co-save callbacks, API export |
| `kPostLoad` and later | C++ mods fetch the API and register functions and listeners; CnP adds its menu's pages |
| `kDataLoaded` | definition files read and checked, forms resolved |
| New game or load | the law restored, or empty in a new game, and compiled; state restored, and what it has running checked ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)); charges calculated; enforcement worked out |

**If a check fails,** in a definition file, the law or what the save has running, CnP stops for that session. It records nothing, answers the engine as if
the player were wanted nowhere, begins nothing, and its API does nothing. It shows the errors in a message box and in its menu, and when the game is saved, writes
its data as it was loaded. The player fixes the cause, such as a missing or changed mod, and loads again.

## 7. Threading

- The engine and mods call from several threads, including AI and Papyrus threads.
- **Reports are queued,** with `PardonIncident`, and handled on the main thread. A report's ID is returned at once, and its jurisdiction reads as wanted
  at once, as the engine's bounty does when the engine reports a crime, until the main thread has worked out its charges.
- **The engine's questions** are answered at once from a small locked summary that the main thread keeps current.
- **The law changes on the main thread.**
- Papyrus calls that need a result are latent: the script waits for the main thread.
- Callbacks to mods happen on the main thread.

## 8. Saves

- **Saved:** the law; incidents and which jurisdictions know of them since which day; the criminal record; custody; the running encounter; the response log;
  punishments due.
- **Read again or worked out after a load:** definitions, from their files; the compiled law; charges; the enforcement rules that apply.
- Forms are stored as plugin name plus local ID, and forms created in play (`0xFF`) as their ID. A form the game can't find or has deleted, such as the
  victim of an old incident, is read as none. The game gives the ID of a form created in play that it deletes to forms it creates later, so
  what names such a form names none from its deletion on (`TESFormDeleteEvent`).
- Handlers' Papyrus scripts keep their state in the game's save and continue from it after a load.

## 9. Files

```text
Data/SKSE/Plugins/CrimeAndPunishment/
├── Definitions/<mod>/*.json   a mod's definitions, split in any way
└── Laws/<name>.json           law files: mods', shared ones, and exports
```

## 10. Menu

CnP's pages in SKSE Menu Framework, in the order the player sets things up: what mods installed, then the law, then what CnP knows. They change the law
on the main thread, and read it again when it changes, also when a mod changes it, and read what the Status page shows again whenever CnP sends an
event. A change that fails its checks shows the error and changes nothing. When CnP stops at load, the pages show the errors, and the law can't be changed.

- **Installed:** what mods define, a tab each for crimes, encounters, presenters and punishments, in the order a crime goes through them. Each shows its
  title, the params it takes, and the entries of the law that name it:
  - a crime: whether it is registered, and the statutes that charge it, with a new statute for one that none charges;
  - an encounter: the enforcement rules that start it, and its responses, each with whether it can be used;
  - a presenter: the jurisdictions that use it, which set its params;
  - a punishment: the statutes, conversions and modifiers that give it.
- **Law:** a tab for each part of the law other than crimes, each after what it names: statutes, codes, enforcement, encounters (when each response can be
  used, and its params), jurisdictions, modifiers, punishments (their order, how their params merge, and their conversions). An entry shows its parts that
  are set, as the law's schema has them, and adds any other. What names a definition or an entry of the law is chosen from those installed or in the law,
  and a new entry that names one, such as a statute's punishment, starts from choosing it, which also names the entry. Other new entries are named by the
  player, and start from what the schema requires. A new entry that fails its checks stays in the menu as a draft, which shows why, until the player
  completes it, removes it or the entry holding it, or imports a law file in place of the law. Removing an entry asks first. The jurisdictions tab
  lists the game's factions that track crime, don't ignore every crime and have no jurisdiction, each with a new jurisdiction for it. While the law is empty,
  this page shows import and export.
- **Import and export** of law files, replacing the law or merging a file into it. Exporting over a law file asks first.
- **Status,** read only: the running encounter and the presenter of the player's custody, as `GetRunningEncounter` and `GetCustody` give them; and each
  jurisdiction of the law that knows of open incidents, by its crime faction's name in the game, with each incident's crime and the statutes it is
  charged by, as `GetIncidents` and `GetCharges` give them for each crime and statute.
- **Debug:** the console command's commands (§11), read from its file, to test with. A jurisdiction is chosen among the law's; a crime, tag, statute or
  punishment among those installed and in the law; an incident among the open ones; and a reference is typed as a form, or left empty for the
  console's selected reference. The page shows what each call returns.

## 11. Diagnostics

- A log with a validation report per definition file, and per change of the law that fails. It lists each call to the engine's crime functions
  that CnP ignored, with the script or plugin that made it ([03 §3.4](03-engine-integration.md#34-calls-from-scripts)), so that a mod that needs a patch can be found.
- **The console command** `cnp` (`CrimeAndPunishment`), with ConsoleUtil Extended installed: its file
  ([CrimeAndPunishment.yaml](../../CrimeAndPunishment/SKSE/CustomConsole/CrimeAndPunishment.yaml)) names a function of the Papyrus API for each command,
  and the console prints what the function returns. It shows what a jurisdiction knows of and charges, and reports, pardons, clears
  punishments due and submits, to test with; the law is changed in the menu, whose Debug page offers the same commands. A `<jurisdiction>` is its
  crime faction, as a form ID such as `0x267ea` or `0x267ea|skyrim.esm`, and a `<name>` is a crime, tag or statute. `cnp` alone lists the commands.
  ConsoleUtil Extended passes a reference only once the game has a script object for it, which the game makes when a script gets the reference:
  `cnp submit` takes an NPC that has an `Actor` object, and `cnp report` a victim with an object of any type. The Debug page takes any reference.

  | Command | Calls |
  | --- | --- |
  | `cnp incidents <jurisdiction> [<name>]`, `cnp charges <jurisdiction> [<name>]` | `GetIncidents`, `GetCharges` |
  | `cnp report <crime> [-v <victim>] [-j <jurisdiction>]` | `Report`, against the selected reference or the victim given |
  | `cnp pardon <jurisdiction> [<name>]`, `cnp pardonincident <incident>` | `Pardon`, `PardonIncident` |
  | `cnp clearpunishments <jurisdiction> [<punishment>]` | `ClearPunishmentsDue` |
  | `cnp submit` | `SubmitTo` the selected NPC |

- **Shadow mode:** the engine's crime functions run as in the original game, while CnP records incidents and works out their charges. It answers no
  engine question and begins nothing. It is on when `bShadowMode` in `[Diagnostics]` of `SKSE/Plugins/CrimeAndPunishment.ini` is `true` as the game
  starts, and off otherwise.
