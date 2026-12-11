# 02 — Architecture

Terms are defined in [01 §2](01-concepts.md#2-terms).

## 1. Three parts

```mermaid
flowchart TB
    L["The law (config)<br/>the player's, one per save"] --> C
    M["Mods (content)<br/>crimes, NPCs, encounters,<br/>punishments, presenters"] <--> C
    C["CnP (center)<br/>state, charges, enforcement, encounters, sentences"] <--> E[(Skyrim)]
```

## 2. What ships

| Mod | Holds |
| --- | --- |
| Crime and Punishment | `CrimeAndPunishment.dll`: the core, the engine takeover, the built-in definitions and handlers, the menu and the exported API; `CrimeAndPunishment.esm` (ESL-flagged) with the Story Manager keywords; the Papyrus API `CnP.pex` and its source; the console command's file |
| CnP Starter Pack - Vanilla Reports | an SKSE plugin, definitions, and versions of the original game's scripts: the engine's crimes, and those the original game's scripts add a bounty for, reported as the original game does ([03 §5.3](03-engine-integration.md#53-vanilla-reports)) |
| CnP Starter Pack - Vanilla Scenes | a plugin, scripts and definitions: the guards', the Companions' and the bounty collector's encounters and presenters ([03 §5.2](03-engine-integration.md#52-vanilla-scenes)) |
| CnP Starter Pack - Vanilla Law | the law file *Vanilla* ([03 §5.1](03-engine-integration.md#51-the-vanilla-law-file)) |

The Starter Pack comes in CnP's download; each part is developed as a separate mod that uses only CnP's public API. Example mods and example law
files are separate mods. A save's law starts empty: nothing is charged until the player imports a law file or sets a law up.

## 3. Layers

```mermaid
flowchart TB
    M[Mods] --> API["Public API: JSON, Papyrus, C++"]
    U[CnP's menu] --> API
    API --> CORE["Core: definitions, the law, expressions, state,<br/>enforcement, encounters, sentencing, events"]
    CORE <--> BR["Bridge: takeover hooks, built-in handlers, Papyrus, co-save, forms, conditions"]
    BR <--> ENG[(Skyrim)]
```

- **Core** has no game dependency. It treats forms as plain numbers and reaches the game through small interfaces, so it is unit tested without the
  game.
- **Bridge** is the only code that touches the engine: hooks that take over what the engine does with a crime and answer its questions, and the
  built-in handlers of the fine, confiscation and jail ([03 §3](03-engine-integration.md#3-takeover)). The engine's crimes reach the core as reports
  from a reporter, such as Vanilla Reports.
- **The menu** uses the public API, as mods do. What it shows and sends (`ui`) is kept apart from its drawing (`pages`), so both are tested off
  the game.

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
- **Papyrus is asynchronous,** so it takes part where waiting is natural. What needs an instant answer is C++ or data.
- **Enforcement rules pair NPCs and encounters:** one mod can bring NPCs and another an encounter.

## 5. Core

| Part | Role |
| --- | --- |
| **Definitions** | Has the engine's fine, confiscation and jail and the escape from the engine's jail built in, and reads the mods' definition files when the game starts. |
| **The law** | Keeps the save's law. Checks and compiles each change before it takes effect, and publishes an immutable snapshot of the law in force ([04 §5](04-definitions-and-the-law.md#5-changing-the-law)). |
| **Expressions** | Compiles expressions and finds the C++ functions they call. |
| **State** | Incidents, and which jurisdictions know of them since which day, the criminal record, the running encounter, custody, the response log, punishments due. |
| **Forgetting and sharing** | Works out what each jurisdiction knows. |
| **Charges** | Turns the open incidents a jurisdiction knows of into charges, by its statutes. |
| **Enforcement** | Works out which enforcement rules apply, chooses the NPC and begins the encounter; knows when enforcement waits. |
| **Encounters** | Fills the enforcer alias, answers which responses can be used and logs those chosen; on `SubmitTo`, ends the encounter and begins custody. |
| **Sentencing** | Runs custody, answers which modifiers and conversions are available and what the sentence is, and keeps where each value came from. |
| **Punishments** | Tells the handlers, one after the other, when each punishment begins and ends. |
| **Events** | Sent to C++ listeners, and as SKSE mod events and Story Manager events. |

Charges and the enforcement rules that apply are worked out again when an incident or the law changes, on a game-time tick, and whenever a mod asks.
The tick covers inputs that send no signal, such as conditions, global variables and C++ functions.

## 6. Lifecycle

| Phase | What happens |
| --- | --- |
| Plugin load | the engine's addresses found in the Address Library, hooks, Papyrus natives, co-save callbacks, API export |
| `kPostLoad` and later | C++ mods fetch the API and register functions and listeners |
| `kDataLoaded` | translation files read; definition files read and checked, forms resolved; CnP adds its menu's pages |
| New game or load | the law restored, or empty in a new game, and compiled; state restored, and what it has running checked; charges and enforcement worked out |

**If a check fails,** in a definition file, the law or what the save has running, or an address of the engine that the game's version lacks
([03 §4](03-engine-integration.md#4-hooks)), CnP stops for that session. It records nothing, answers the engine as if the player were wanted nowhere,
begins nothing, and its API does nothing. It shows the errors in a message box and in its menu, and when the game is saved, writes its data as it was
loaded. The player fixes the cause, such as a missing or changed mod, and loads again.

## 7. Threading

- The engine and mods call from several threads, including AI and Papyrus threads.
- **Reports are queued,** with `PardonIncident`, and handled on the main thread. A report's ID is returned at once, and its jurisdiction reads as wanted
  at once, as the engine's bounty does, until the main thread has worked out its charges.
- **The engine's questions** are answered at once from a small locked summary that the main thread keeps current.
- **The law changes on the main thread,** and callbacks to mods happen there. Papyrus calls that need a result are latent: the script waits for the
  main thread.

## 8. Saves

- **Saved:** the law; incidents and which jurisdictions know of them since which day; the criminal record; custody; the running encounter; the response log;
  punishments due.
- **Read again or worked out after a load:** definitions, from their files; the compiled law; charges; the enforcement rules that apply.
- Forms are stored as plugin name plus local ID, and forms created in play (`0xFF`) as their ID. A form the game can't find or has deleted is read as
  none. The game gives the ID of a form created in play that it deletes to forms it creates later, so what names such a form names none from its
  deletion on.
- Handlers' Papyrus scripts keep their state in the game's save.

## 9. Files

Definitions and law files are in `Data/SKSE/Plugins/CrimeAndPunishment`, in `Definitions/<mod>` and `Laws`. Exports are written to `Laws`.

## 10. Menu

CnP's pages in SKSE Menu Framework, in the order the player sets things up: **Installed**, what mods define; **Law**, a tab for each part of the law;
**Import and export**; **Status**, what CnP knows; and **Debug**, the console command's commands. They change the law on the main thread, through the
API, and read it again whenever it changes, also when a mod changes it. An entry shows its parts that are set, as the law's schema has them, and adds
any other; what names a definition or an entry of the law is chosen from those that exist. A change that fails its checks shows the error and
changes nothing, and a new entry that fails them stays as a draft until it is completed or removed.

## 11. Diagnostics

- **The log** has a validation report per definition file and per refused change of the law, and each call to the engine's crime functions that CnP
  ignored, with the script or plugin that made it ([03 §3.4](03-engine-integration.md#34-calls-from-scripts)), so that a mod that needs a patch can
  be found.
- **The console command** `cnp`, with ConsoleUtil Extended: its file ([CrimeAndPunishment.yaml](../../CrimeAndPunishment/SKSE/CustomConsole/CrimeAndPunishment.yaml))
  names a function of the Papyrus API for each command, and the menu's Debug page reads the same file and calls the same functions.
- **Shadow mode:** the engine's crime functions run as in the original game, while CnP records incidents and works out their charges, answers no
  engine question and begins nothing. It is on when `bShadowMode` under `[Diagnostics]` of `SKSE/Plugins/CrimeAndPunishment.ini` is `true` as the
  game starts.

## 12. Text and languages

Text the player sees is English in the code and data, and each language's is in files in the game's formats, which a translation adds as a mod of
its own, without changing the original's files.

| Text | Where each language's is |
| --- | --- |
| Titles, labels and descriptions in definitions and law files | a `$KEY` of `Interface/Translations/<name>_<LANGUAGE>.txt`, where `<name>` is the folder of definitions or the law file's name |
| CnP's menu, its errors, its schema's descriptions and its console command's help | `CrimeAndPunishment_<LANGUAGE>.txt`; an error's key is `$CnP_Error_<name>`, a description's `$CnP_law#` and its JSON pointer in the schema, a command's `$CnP_Command_<command>`, and an argument's `$CnP_Command_<command>_<argument>` |
| Plugins' dialogue and names | the plugin's strings files, `Strings/<plugin>_<Language>.STRINGS` and the others; a plugin with text is localized |

- **CnP reads** each translation file once the game's data is loaded: English first, then the language of the game's `sLanguage`. A key that
  language lacks shows in English, and a key without English shows as itself.
- **A localized plugin** needs strings files for every language of the game. The build writes those of the languages its text has, and copies
  English's to the others, so a translation's strings files replace them.
- **CnP and the Starter Pack** ship English and Simplified Chinese, the game's `CHINESE`; the checks hold every language they ship to every key,
  every plugin text and the guides.
- **Errors** are in the game's language: those of checks at load, of changes of the law, and of the menu. What the schema validator says
  is in English, as are the log and what the console prints; the log also has what the JSON parser and the expression parser said.
