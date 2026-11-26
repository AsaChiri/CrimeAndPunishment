# 06 — Tooling & Roadmap

## 1. Project choices

| Topic | Choice |
| --- | --- |
| License | DLL GPL-3.0-or-later (required by CommonLibSSE-NG); SDK header MIT; schemas, data and docs permissive |
| Name | *Crime and Punishment*, with a subtitle on Nexus |
| Offender | the player |
| Hosting | public GitHub repository |
| Text | translatable, English first |
| Game version | developed and tested on Steam 1.6.1170 with SKSE 2.2.8. Address Library IDs only, so the same DLL may load on 1.6.1179 (GOG) and 1.7.104, untested. SE 1.5.97 and VR need their own IDs and come later |

## 2. Dependencies

Checked versions and licenses are in the [toolchain research](../research/toolchain.md).

| Build | Choice |
| --- | --- |
| Game API | CommonLibSSE-NG (alandtse, `ng`), submodule pinned to a release |
| Build system | CMake, Ninja, vcpkg manifest |
| Compiler | Visual Studio 2022, C++23 |
| Function hooks | Microsoft Detours |
| JSON, merge patch | nlohmann-json |
| Schema checks | json-schema-validator |
| Expressions | ExprTk |
| Creation Kit conditions in data | powerof3's `ConditionParser` (GPL-3.0), copied in |
| Menu | API header of SKSE Menu Framework 3 (LGPL-2.1) |
| Helpers | CLibUtil (submodule), magic-enum, unordered-dense, SimpleIni, spdlog |
| Tests | Catch2 |
| Papyrus and plugins | CK compiler, Pyro, papyrus-lang, Spriggit, xEdit |

| Runtime | Status | For |
| --- | --- | --- |
| SKSE64, Address Library | required | |
| powerofthree's Tweaks | recommended | editor IDs in data files |
| SKSE Menu Framework 3 | recommended | CnP's menu |
| Dynamic Dialogue Replacer | required by mods that add lines to Guard Conversation | injecting topics |

## 3. Repository

```text
CrimeAndPunishment/
├── extern/       CommonLibSSE-NG, CLibUtil (submodules)
├── include/      public SDK header
├── src/core/     no game dependency
├── src/bridge/   takeover hooks, built-in handlers, Papyrus, co-save
├── src/plugin/   entry point, API export
├── tests/        core tests
├── papyrus/      CnP.psc
├── plugin/       the ESM as text (Spriggit)
├── schemas/      JSON Schemas for definitions and the law
├── mods/         Guard Conversation with the Vanilla law file; the example mods and example law files, each a separate mod
└── docs/
```

Building is described in the [README](../../README.md#building). Working on the plugins needs the Creation Kit or xEdit.

## 4. Roadmap

| # | Milestone | Done when |
| --- | --- | --- |
| **M0** | Toolchain, empty plugin | the plugin logs in game |
| **M1** | Core without the game | tests show the original amounts with the Vanilla law file, and changing the law mid-scenario behaves as in [04 §5.5](04-definitions-and-the-law.md#55-what-a-change-affects) |
| **M2** | Hooks in shadow mode, API, saves, built-in definitions, the Vanilla law file | for every original crime, the charge equals the bounty the engine adds |
| **M3** | Takeover of reports, guard decisions and crime gold; menu with the law, import and export | the engine has no bounty for the player, the engine's guards do nothing on their own, and a change made in the menu takes effect at once |
| **M4** | Encounters, sentencing, punishments; Guard Conversation | a guard chosen by an enforcement rule walks up, and an arrest in Guard Conversation runs from response to punishment; `skyrim:attack` ends when the player yields |
| **M5** | NPCs other than guards as enforcers, mods' encounters, responses added to an encounter, modifiers; API frozen | `example-vigilants`, `example-hunters`, `example-ambush`, `example-duel`, `example-war`, `example-magistrate` and `example-cpp` work against the released API |
| **M6** | Remaining examples and conversions, guides | a new author adds a crime, an encounter and a punishment using only the docs, and a player brings them into the law in the menu |

The engine's part is tested in game at the milestones listed in [03 §7](03-engine-integration.md#7-tests-in-game), and against the mods in
[07](07-compatibility.md).

## 5. Risks

| Risk | Response |
| --- | --- |
| Guards still act on their own under CnP's answers (T4) | hook the function that still acts |
| The DLL can't fill a mod's alias reliably (T5) | the encounter's script fills it when CnP tells it the NPC; PapyrusUtil's package overrides as a second way |
| An enforcer in the alias doesn't approach: another quest's packages, a scene, combat (T8) | the encounter's timeout cancels it and another NPC is chosen; encounters' quests have a high priority |
| The engine's attack on sight can't be limited to one NPC, or yielding isn't noticed (T8) | `skyrim:attack` gets a quest and alias in CnP's plugin, with a combat package |
| The guard conversation misbehaves (T5, T6) | the encounter shows a message box |
| The engine's fine or jail routines misbehave under CnP's answers (T7) | punishments for fine and jail with handlers in scripts, which the Vanilla law file then names |
| The code of 1.6.1170 differs from the code that was read | unlikely, as sizes and unwind data agree; T1 and shadow mode show it at M2 |
| Mods that hook the same functions | declared incompatible ([07 §1](07-compatibility.md#1-keeps-working-unchanged)) |
| Editing a whole law in a game menu is too much for players | they start from a law file, Vanilla or a shared one, and change only what they want; the JSON stays editable |
| Bethesda updates | 1.6.1170 stays the target; Address Library IDs only |
