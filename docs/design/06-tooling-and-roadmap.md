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

The packages are in [vcpkg.json](../../vcpkg.json) and the submodules in [.gitmodules](../../.gitmodules); checked versions and licenses are in the
[toolchain research](../research/toolchain.md).

| Need | Choice |
| --- | --- |
| Game API | CommonLibSSE-NG (alandtse, `ng`) |
| Function hooks | Microsoft Detours |
| JSON, JSON Pointer | nlohmann-json |
| Schema checks | json-schema-validator |
| Expressions | ExprTk, whose lexer also finds the names an expression passes |
| Creation Kit conditions in data | the condition parser of Dynamic String Distributor (GPL-3.0), built unchanged |
| Forms in data | CLibUtil's reading of `0x123~Plugin.esp`, as the condition parser does, and MergeMapper's API |
| Menu | API header of SKSE Menu Framework 3 (LGPL-2.1) |
| Tests | Catch2, for the core and in the game with GameTest (MIT), a repository of its own |
| Lint | clang-format and clang-tidy, which Visual Studio 2022 ships; remark-cli with remark-validate-links |
| Papyrus and plugins | CK compiler, Pyro, papyrus-lang, Spriggit, xEdit |

| Runtime | Status | For |
| --- | --- | --- |
| SKSE64, Address Library | required | |
| powerofthree's Tweaks | recommended | editor IDs in data files |
| SKSE Menu Framework 3 | recommended | CnP's menu |
| MergeMapper | supported | forms and conditions in data that name a plugin merged into another |

## 3. Repository

The README describes the repository's [folders](../../README.md#repository) and [building](../../README.md#building). The layers of
[02 §3](02-architecture.md#3-layers) are `core`, `bridge` and `plugin` in `CrimeAndPunishment/src`; the CnP Starter Pack, the example mods and the example law files are in `mods`, each a
separate mod. The plugins are kept as text: Spriggit builds CnP's ESM and Vanilla Guard Scenes' ESP from it, and they are changed in the Creation Kit or
xEdit and written back to text with Spriggit.

## 4. Roadmap

| # | Milestone | Done when |
| --- | --- | --- |
| **M0** | Toolchain, empty plugin | the plugin logs in game |
| **M1** | Core without the game, built-in definitions, the CnP Starter Pack's definitions and its Vanilla law file | tests show the original game's flow with the Vanilla law file, and changing the law mid-scenario behaves as in [04 §5.5](04-definitions-and-the-law.md#55-what-a-change-affects) |
| **M2** | Hooks in [shadow mode](02-architecture.md#11-diagnostics), CnP Starter Pack - Vanilla Reports, the quests and aliases that Vanilla Guard Scenes' definitions name, API, saves | for every crime the engine reports, Vanilla Reports reports it once, with its fields |
| **M3** | Takeover of guard decisions and crime gold; menu with the law, import and export | scripts' changes to crime gold do nothing and reading it gives CnP's answer, the engine's guards do nothing on their own, and a change made in the menu takes effect at once |
| **M4** | Encounters, sentencing, punishments; CnP Starter Pack - Vanilla Guard Scenes | a guard chosen by an enforcement rule walks up, and an arrest in Vanilla Guard Scenes runs from response to punishment; `guards:attack` ends when the player yields |
| **M5** | NPCs other than guards as enforcers, mods' encounters and presenters; API frozen | `example-vigilants`, `example-hunters`, `example-ambush`, `example-war`, `example-magistrate` and `example-cpp` work against the released API |
| **M6** | Remaining example mods and example law files, guides | a new author adds a crime, an encounter and a punishment using only the docs, and a player brings them into the law in the menu |

The engine's part is tested in game at the milestones listed in [03 §7](03-engine-integration.md#7-tests-in-game), and against the mods in
[07](07-compatibility.md).

## 5. Risks

| Risk | Response |
| --- | --- |
| Guards still act on their own under CnP's answers (T4) | hook the function that still acts |
| The DLL can't fill a mod's alias reliably (T5) | the encounter's script fills it when CnP tells it the NPC; PapyrusUtil's package overrides as a second way |
| An enforcer in the alias doesn't approach: another quest's packages, a scene, combat (T8) | the encounter's timeout cancels it, and enforcement goes on with the rules that apply then; encounters' quests have a high priority |
| Guards brought into `guards:attack` don't fight, or yielding to a guard isn't noticed (T8) | the attack's script starts combat (`StartCombat`), and offers yielding as a line |
| Vanilla Guard Scenes' conversation misbehaves (T5, T6) | the encounter shows a message box |
| A part of the fine or jail can't be done from the DLL, such as passing the days or taking skill progress (T7) | handlers in scripts for that part, which the built-in handler starts |
| The code of 1.6.1170 differs from the code of 1.7.104 that was read | T1 and shadow mode show it at M2 |
| Mods that change what the functions CnP takes over do | declared incompatible ([07 §1](07-compatibility.md#1-mods-that-use-the-engines-crime-system)); a mod that reports the engine's crimes itself is installed in place of Vanilla Reports |
| Editing a whole law in a game menu is too much for players | they start from a law file, Vanilla or a shared one, and change only what they want; the JSON stays editable |
| Bethesda updates | 1.6.1170 stays the target; Address Library IDs only |
