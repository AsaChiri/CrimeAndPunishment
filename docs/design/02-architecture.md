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
| SDK | C++ header; JSON Schemas for definitions and the law; a guide for each task in [05 §1](05-extension-api.md#1-which-surface-to-use), a player's guide to setting the law in CnP's menu, and a reference for the API, the data formats and the expression functions |

| Mods on top | |
| --- | --- |
| The CnP Starter Pack | three separate mods that reproduce the original game ([03 §5](03-engine-integration.md#5-the-original-game)). CnP's Nexus page lists them as requirements, each of which another mod can replace; a player who doesn't replace one installs it |
| — CnP Starter Pack - Vanilla Reports | an SKSE plugin and definitions: the engine's crimes, reported as the original game does ([03 §5.3](03-engine-integration.md#53-vanilla-reports)) |
| — CnP Starter Pack - Vanilla Guard Scenes | a plugin, scripts and definitions, without a DLL: the guards' arrest conversation as an encounter and as a presenter, their attack as an encounter, and its versions of the original game's scripts that need CnP ([03 §5.2](03-engine-integration.md#52-vanilla-guard-scenes)) |
| — CnP Starter Pack - Vanilla Law | the law file *Vanilla*: the original game's values and options ([03 §5.1](03-engine-integration.md#51-the-vanilla-law-file)) |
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
- **CnP's menu** reads and changes the law through the public API, as mods do.

## 4. Extension points

| Extension point | JSON | Papyrus | C++ |
| --- | --- | --- | --- |
| Crimes | define | report | report |
| NPCs to be chosen as enforcers | named by enforcement rules | provide or spawn them | |
| Encounters | define | the quest with the enforcer alias | |
| Punishments | define | handler | |
| Presenters | define | the quest, with an enforcer alias if it uses the enforcer | |
| Expression functions | | | register |
| Charges and open incidents | | read | |
| Pardons, clearing punishments due | | ✔ | ✔ |
| Submitting to an NPC, such as on defeat | | ✔ | ✔ |
| The law | law files | read, change, import, export | read, change, import, export |
| Events | | SKSE mod events; Story Manager events for quests | listener |

- **A handler is a running quest** that a definition names, and CnP sends events to its scripts; or one of CnP's built-in handlers, such as `cnp:fine`.
- **C++ covers what needs no quest:** detecting and reporting, expression functions, listening, pardons, clearing punishments due, submitting, and reading
  and changing the law. A mod's handlers are quests, so their calls are Papyrus.
- **Papyrus is asynchronous,** so it takes part where waiting is natural. What needs an instant answer is C++ or data.
- **Enforcement rules pair NPCs and encounters:** one mod can bring NPCs and another an encounter.

## 5. Core

| Part | Role |
| --- | --- |
| **Definitions** | Has the engine's fine, confiscation and jail and the escape from its jail built in, and reads the mods' definition files when the game starts. Finds the handler each definition names, and checks every file ([04 §3](04-definitions-and-the-law.md#3-definitions)). |
| **The law** | Keeps the save's law. Checks and compiles each change before it takes effect, and publishes an immutable snapshot of the law in force ([04 §5](04-definitions-and-the-law.md#5-changing-the-law)). |
| **Expressions** | Compiles expressions and finds the C++ functions they call. |
| **State** | Incidents, and which jurisdictions know of them since which day, the criminal record, the running encounter, custody, the response log, punishments due. Sentenced incidents keep only their crime, statutes, the days of the report and of the sentence, and the jurisdiction that sentenced them. |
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
| `kPostLoad` and later | C++ mods fetch the API and register functions and listeners |
| `kDataLoaded` | definition files read and checked, forms resolved |
| New game or load | the law restored, or empty in a new game, and compiled; state restored, and what it has running checked ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)); charges calculated; enforcement worked out |

**If a check fails,** in a definition file, the law or what the save has running, CnP stops for that session. It records nothing, answers the engine as if
the player were wanted nowhere, begins nothing, and its API does nothing. It shows the errors in a message box and in its menu, and when the game is saved, writes
its data as it was loaded. The player fixes the cause, such as a missing or changed mod, and loads again.

## 7. Threading

- The engine and mods call from several threads, including AI and Papyrus threads.
- **Reports are queued** and handled on the main thread. A report's ID is reserved in advance and returned at once (`Report` in C++, `BeginReport` in Papyrus).
  `PardonIncident` is queued with them, so it never overtakes a report still waiting.
- **The engine's questions** are answered at once from a small locked summary that the main thread keeps current.
- **The law changes on the main thread.**
- Papyrus calls that need a result are latent: the script waits for the main thread.
- Callbacks to mods happen on the main thread.

## 8. Saves

- **Saved:** the law; incidents and which jurisdictions know of them since which day; the criminal record; custody; the running encounter; the response log;
  punishments due.
- **Read again or worked out after a load:** definitions, from their files; the compiled law; charges; the enforcement rules that apply.
- Definition and law IDs are strings; incidents and sentences are numbered. Each co-save record has its own version number.
- Forms are stored as plugin name plus local ID, and forms created in play (`0xFF`) as their ID. A form that no longer exists, such as the victim of an old
  incident, is read as none.
- Handlers' Papyrus scripts keep their state in the game's save and continue from it after a load.

## 9. Files

```text
Data/SKSE/Plugins/CrimeAndPunishment/
├── Definitions/<mod>/*.json   a mod's definitions, split in any way
└── Laws/<name>.json           law files: mods', shared ones, and exports
```

## 10. Menu

CnP's pages in SKSE Menu Framework.

- **The law:** every section, each part editable. Choices come from the installed definitions; a response is shown with its label and description. The page also shows definitions the law doesn't use yet, such as a
  new crime without a statute or a response the law doesn't list. A change that fails its checks shows the error and changes nothing. When CnP stops at
  load, the menu shows the errors, and the law can't be changed.
- **Import and export** of law files, replacing the law or merging a file into it. While the law is empty, the menu opens here.
- **State:** incidents, charges, the enforcement rules that apply, the running encounter, punishments due. Incidents can be pardoned and punishments due cleared here.
- **CnP's own settings,** such as logging.

Without the framework, the law can be imported, exported and changed in the console.

## 11. Diagnostics

- A log with a validation report per definition file, and per change of the law that fails. It lists each script call to the engine's crime functions
  that CnP ignored ([03 §3.4](03-engine-integration.md#34-calls-from-scripts)), so that a mod that needs a patch can be found.
- `cnp law <path>` prints a part of the law. `cnp why <incident>` prints the statute, values and merges behind a charge.
- Console commands to report crimes, pardon incidents (one, or those of a crime), clear punishments due, request encounters, submit to an NPC, ask for sentences, and change, import and export the law.
- **Shadow mode:** the engine's crime functions run as in the original game, while CnP records incidents and works out their charges. It answers no
  engine question and begins nothing.
