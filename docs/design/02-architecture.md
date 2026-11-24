# 02 — Architecture

## 1. What ships

| CnP | |
| --- | --- |
| `CrimeAndPunishment.dll` | core, engine takeover, exported API |
| `CrimeAndPunishment.esm` (ESL-flagged) | Story Manager keywords |
| `Scripts/CnP.psc` | Papyrus API |
| SDK | C++ header, JSON Schemas, documentation |

| Mods on top | |
| --- | --- |
| Vanilla | the original game's content and guard conversation |
| Examples | one per extension point ([05 §5](05-extension-api.md#5-mods-to-ship)) |

With CnP alone, nothing is a crime. A mod that uses the original game's crimes, fines or jail depends on Vanilla and can change its rules.

## 2. Layers

```mermaid
flowchart TB
    M[Vanilla and other mods] --> API["Public API: JSON, Papyrus, C++"]
    API --> CORE["Core: definitions, expressions, state, laws,<br/>enforcement, encounters, sentencing, events"]
    CORE <--> BR["Bridge: takeover hooks, Papyrus, co-save, forms, conditions"]
    BR <--> ENG[(Skyrim)]
```

- **Core** has no game dependency. It treats forms as plain numbers and reaches the game through small interfaces, so it can be unit tested.
- **Bridge** is the only code that touches the engine. Its hooks report the engine's crimes and answer its questions, and its built-in handlers run the engine's
  routines ([03 §3](03-engine-integration.md#3-takeover)).

## 3. Extension points

| Extension point | Data | Papyrus | C++ |
| --- | --- | --- | --- |
| Crimes, jurisdictions, codes, laws, enforcement rules, encounters, modifiers, conversions, settings | define | amend | amend |
| Awareness | forget, share | | |
| Reports, pardons, facts | | ✔ | ✔ |
| Expression functions | | | ✔ |
| Measure, punishment | parameters, merge, handler | handler | handler |
| Response | availability, values, outcomes | handler | handler |
| Presenter | choose | ✔ | ✔ |
| Events | Story Manager | SKSE mod events | listener |

Papyrus is asynchronous, so it takes part where waiting is natural. Points that need an instant answer are C++ or data.

## 4. Core

| Part | Role |
| --- | --- |
| **Definitions** | Keeps definitions in layers and publishes an immutable snapshot of the rules in force. Changes are merged, checked and compiled first ([04 §5](04-definitions-and-laws.md#5-changing-definitions-during-play)). |
| **Handlers and functions** | Finds the built-in handler, C++ registration or quest a definition names. A definition whose handler or function is missing is disabled until it exists. |
| **Expressions and facts** | Compiles expressions and knows which facts each one reads. |
| **State** | Incidents and who knows of them, criminal record, the open encounter, punishments due. Sentenced incidents keep only crime, law and day. |
| **Awareness** | Works out what each jurisdiction forgets and shares. |
| **Laws** | Turns the open incidents a jurisdiction knows of into charges. |
| **Enforcement** | Matches charges to rules, merges measures and tells their handlers. |
| **Encounters** | Answers which responses are available, passes the choice to its handler, decides the outcome. |
| **Sentencing** | Answers which modifiers and conversions are available and what the sentence is. Keeps where each value came from. |
| **Punishments** | Tells the handlers, one after the other, with the terms of the accepted sentence. |
| **Events** | Sent to C++ listeners in full, and the main ones as SKSE mod events and Story Manager events ([05 §2](05-extension-api.md#events)). |

Charges and measures are worked out again when an incident, a fact or the rules change, on a game-time tick, and whenever a mod asks. The tick also covers inputs that send no
signal, such as conditions and C++ functions.

## 5. Lifecycle

| Phase | What happens |
| --- | --- |
| Plugin load | hooks, Papyrus natives, co-save callbacks, API export |
| `kPostLoad` and later | C++ mods fetch the API and register |
| `kDataLoaded` | modules read, forms resolved, rules compiled |
| New game or load | state, facts and amendments restored, charges calculated, active measures announced |

## 6. Threading

- The engine and mods call from several threads, including AI and Papyrus threads.
- **Reports and facts are queued** and handled on the main thread. `Report` returns an ID reserved in advance.
- **The engine's questions** are answered at once from a small locked summary that the main thread keeps current. A crime gold answer includes changes that still wait.
- Papyrus calls that need a result are latent: the script waits for the main thread.
- Callbacks to mods happen on the main thread.

## 7. Saves

| Saved | Reloaded or recalculated |
| --- | --- |
| incidents and awareness, criminal record, the open encounter | modules and shipped amendments |
| punishments due | compiled expressions |
| amendments made in play, facts (settings included), measure timers | charges, active measures |

- IDs are strings. Each record has its own version number.
- Forms are stored as plugin name plus local ID. An entry whose plugin is missing stays dormant until the plugin returns; the same goes for amendments, whose owner is a
  plugin. Forms created in play (`0xFF`) are stored raw and checked on load.
- After a load, C++ presenters and handlers are told again what is open. Papyrus scripts continue from the save. An encounter whose presenter or handler is gone ends undecided.

## 8. Module files

```text
Data/SKSE/Plugins/CrimeAndPunishment/Modules/<module>/
├── module.json        ID, title, version, requirements, conflicts, priority
└── *.json             definitions, split in any way
```

## 9. Menu

CnP's pages in SKSE Menu Framework:

- **A page per module** with the settings it declares ([04 §4.6](04-definitions-and-laws.md#46-settings)). A module without settings has none, and a mod with a menu of its own
  needs none.
- **State:** incidents, charges, measures, punishments due and the rules in force.
- **CnP's own settings,** such as logging.

Without the framework, settings keep their values and can be changed in the console.

## 10. Diagnostics

- A log with a validation report per module.
- `cnp dump <id>` prints a definition in force, with every layer that contributed. `cnp why <incident>` prints the law, values and merges behind a charge.
- Console commands to report crimes, open encounters, ask for sentences, set facts and apply amendments.
- **Shadow mode:** the original functions run and CnP compares each charge with the bounty the engine adds.
