# 02 — Architecture

Terms are defined in [01 §2](01-concepts.md#2-terms).

## 1. Three parts

```mermaid
flowchart TB
    L["The law (config)<br/>the player's, one per save"] --> C
    M["Mods (content)<br/>crimes, NPCs, encounters,<br/>punishments, presenters"] <--> C
    C["CnP (center)<br/>state, charges, enforcement, encounters, sentences"] <--> E[(Skyrim)]
```

| Part | Holds |
| --- | --- |
| **CnP** | all crime state; the engine's crime functions; the answer to every question about crime; the choice of the NPC that starts an encounter; the definitions of what the engine provides; the menu and API that change the law |
| **The law** | every decision: what is charged, forgotten and shared, in which case which NPCs start which encounter, which responses can be used, modifiers, merging, conversions, order |
| **Mods** | reports; NPCs; encounters; punishments; presenters; their own options, in their own menus. A mod changes when its content is used by changing the law |

## 2. What ships

| CnP | |
| --- | --- |
| `CrimeAndPunishment.dll` | core, engine takeover, built-in definitions and handlers ([04 §3.4](04-definitions-and-the-law.md#34-built-in-definitions)), menu, exported API |
| `CrimeAndPunishment.esm` (ESL-flagged) | Story Manager keywords |
| `Scripts/CnP.psc` | Papyrus API |
| SDK | C++ header; JSON Schemas for definitions and the law; a guide per task of [05 §1](05-extension-api.md#1-which-surface-to-use), a player's guide to the law in the menu, and a reference |

| Mods on top | |
| --- | --- |
| Guard Conversation | a plugin, scripts and definitions, without a DLL: the guards' arrest conversation as an encounter and as a presenter ([03 §5.2](03-engine-integration.md#52-guard-conversation)) |
| — the Vanilla law file | installed by Guard Conversation, whose definitions it names: the original game ([03 §5.1](03-engine-integration.md#51-the-vanilla-law-file)) |
| Example law files | separate mods, each a law file to merge into Vanilla that reproduces another mod: `example-fines`, `example-forgetting` ([07 §2](07-compatibility.md#2-replaced-by-law-files)) |
| Example mods | separate mods, one per extension point ([05 §5](05-extension-api.md#5-example-mods)) |

Law files come from mods and players. The player imports them: a save's law starts empty, and nothing is charged until the player imports a law file or sets a law up.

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
- **Bridge** is the only code that touches the engine. Its hooks report the engine's crimes and answer its questions, and its built-in handlers run the engine's
  routines ([03 §3](03-engine-integration.md#3-takeover)).
- **CnP's menu** reads and changes the law through the public API, as mods do.

## 4. Extension points

| Extension point | Definitions (JSON) | Papyrus | C++ |
| --- | --- | --- | --- |
| Crimes | define | report | report |
| NPCs to be chosen as enforcers | — (enforcement rules name them) | provide or spawn them | |
| Encounters | define | the quest with the enforcer alias | |
| Responses added to another mod's encounter | define | show and carry out | |
| Punishments | define | handler | |
| Presenters | define | the quest, with an enforcer alias if it uses the enforcer | |
| Expression functions | | | register |
| Pardons, facts | | ✔ | ✔ |
| Submitting to an NPC, such as on defeat | | ✔ | ✔ |
| The law | law files | read, change, import, export | read, change, import, export |
| Events | Story Manager | SKSE mod events | listener |

- **A handler is a running quest** that a definition names. CnP sends events to its scripts.
- **C++ is for what needs no quest:** detecting and reporting, expression functions, listening, facts, pardons, submitting, and reading and changing the law.
- **Papyrus is asynchronous,** so it takes part where waiting is natural. What needs an instant answer is C++ or data.
- **Enforcement rules pair NPCs and encounters:** one mod can bring NPCs and another an encounter.

## 5. Core

| Part | Role |
| --- | --- |
| **Definitions** | Has the engine's built in, and reads the mods' definition files when the game loads. Finds the handler each definition names; a definition whose handler is missing is disabled. |
| **The law** | Keeps the save's law. Checks and compiles each change before it takes effect, and publishes an immutable snapshot of the law in force ([04 §5](04-definitions-and-the-law.md#5-changing-the-law)). |
| **Expressions and facts** | Compiles expressions, finds the C++ functions they call, and knows which facts each one reads. |
| **State** | Incidents and who knows of them, the criminal record, the running encounter, custody, the response log, punishments due. Sentenced incidents keep only crime, statute and day. |
| **Forgetting and sharing** | Works out what each jurisdiction knows. |
| **Charges** | Turns the open incidents a jurisdiction knows of into charges, by its statutes. |
| **Enforcement** | Works out which enforcement rules apply, chooses the NPC and begins the encounter. Knows when enforcement waits ([01 §4](01-concepts.md#4-enforcement), [04 §4.3](04-definitions-and-the-law.md#43-enforcement)). |
| **Encounters** | Has the bridge fill the enforcer alias, and tells the encounter's quest. Answers which responses can be used, from the law, and logs each one chosen. Ends the encounter when a mod cancels it or its timeout runs out. When a mod says that the player submits, begins custody and moves the enforcer to the presenter's alias. |
| **Sentencing** | Tells the presenter when custody begins, and ends custody when its timeout runs out. Answers which modifiers and conversions are available and what the sentence is. Keeps where each value came from. |
| **Punishments** | Tells the handlers, one after the other, with the terms of the accepted sentence. |
| **Events** | Sent to C++ listeners in full, and the main ones as SKSE mod events and Story Manager events ([05 §2](05-extension-api.md#events)). |

Charges and the enforcement rules that apply are worked out again when an incident, a fact or the law changes, on a game-time tick, and whenever a mod asks. The tick covers
inputs that send no signal, such as conditions and C++ functions.

## 6. Lifecycle

| Phase | What happens |
| --- | --- |
| Plugin load | hooks, Papyrus natives, co-save callbacks, API export |
| `kPostLoad` and later | C++ mods fetch the API and register functions and listeners |
| `kDataLoaded` | definition files read, forms resolved |
| New game or load | the law restored, or empty in a new game, and compiled; state and facts restored; charges calculated; enforcement worked out |

## 7. Threading

- The engine and mods call from several threads, including AI and Papyrus threads.
- **Reports and facts are queued** and handled on the main thread. `Report` returns an ID reserved in advance.
- **The engine's questions** are answered at once from a small locked summary that the main thread keeps current. A crime gold answer includes changes that still wait.
- **The law changes on the main thread.**
- Papyrus calls that need a result are latent: the script waits for the main thread.
- Callbacks to mods happen on the main thread.

## 8. Saves

| Saved | Reloaded or recalculated |
| --- | --- |
| the law | definitions, from their files |
| incidents and who knows of them, the criminal record, custody, the running encounter, the response log | the compiled law |
| punishments due, facts | charges, the enforcement rules that apply |

- IDs are strings. Each record has its own version number.
- Forms are stored as plugin name plus local ID. An entry whose plugin is missing stays dormant until the plugin returns. Forms created in play (`0xFF`) are stored
  raw and checked on load.
- After a load, Papyrus scripts continue from the save.

## 9. Files

```text
Data/SKSE/Plugins/CrimeAndPunishment/
├── Definitions/<mod>/*.json   a mod's definitions, split in any way
└── Laws/<name>.json           law files: mods', shared ones, and exports
```

## 10. Menu

CnP's pages in SKSE Menu Framework.

- **The law:** every section, each part editable. Choices come from the installed definitions; a response is shown with its label and description. The page also shows definitions the law doesn't use yet, such as a
  new crime without a statute or a response the law doesn't list, and flags parts of the law that name something not installed. A change that fails its checks
  shows the error and changes nothing.
- **Import and export** of law files, replacing the law or merging a file into it. While the law is empty, the menu opens here.
- **State:** incidents, charges, the enforcement rules that apply, the running encounter, punishments due.
- **CnP's own settings,** such as logging.

Without the framework, the law can be imported, exported and changed in the console.

## 11. Diagnostics

- A log with a validation report per definition file, and per change of the law that fails.
- `cnp law <path>` prints a part of the law. `cnp why <incident>` prints the statute, values and merges behind a charge.
- Console commands to report crimes, request encounters, submit to an NPC, ask for sentences, set facts, and change, import and export the law.
- **Shadow mode:** the original functions run and CnP compares each charge with the bounty the engine adds.
