# 06 — Tooling & Roadmap

## 1. Project choices

| Topic | Choice |
| --- | --- |
| License | DLL GPL-3.0-or-later (required by CommonLibSSE-NG); SDK header MIT; schemas, data and docs permissive |
| Name | *Crime and Punishment*, with a subtitle on Nexus |
| Offender | the player |
| Hosting | public GitHub repository |
| Text | translatable, English first |

CnP is developed and tested on **Steam 1.6.1170 with SKSE 2.2.8**. It uses Address Library IDs only, so the same DLL may load on 1.6.1179 (GOG) and
1.7.104, untested. SE 1.5.97 and VR need their own IDs and are left for later.

## 2. Dependencies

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
| SKSE Menu Framework 3 | recommended | CnP's menu, with the modules' settings |
| Dynamic Dialogue Replacer | required by mods that add lines to a guard conversation | injecting topics |

## 3. Repository

```text
CrimeAndPunishment/
├── extern/       CommonLibSSE-NG, CLibUtil (submodules)
├── include/      public SDK header
├── src/core/     no game dependency
├── src/bridge/   takeover hooks, Papyrus, co-save
├── src/plugin/   entry point, API export
├── tests/        core tests
├── papyrus/      CnP.psc
├── plugin/       the ESM as text (Spriggit)
├── schemas/      JSON Schemas
├── mods/         Vanilla, the rule modules and the examples, each a separate mod
└── docs/
```

## 4. Roadmap

| # | Milestone | Done when |
| --- | --- | --- |
| **M0** | Toolchain, empty plugin | the plugin logs in game |
| **M1** | Core without the game | tests show the original amounts, and changing a law mid-scenario behaves as in [04 §5.3](04-definitions-and-laws.md#53-what-a-change-affects) |
| **M2** | Hooks in shadow mode, API, saves, Vanilla's crimes and laws | for every original crime, the charge equals the bounty the engine adds |
| **M3** | Takeover of reports, guard decisions and crime gold; menu with settings | the engine has no bounty for the player, and guards react as Vanilla's enforcement rules say |
| **M4** | Encounters, sentencing, punishments; Vanilla complete | an arrest in Vanilla's guard conversation runs from response to punishment |
| **M5** | Custom responses, modifiers and presenters; API frozen | `example-duel`, `example-war`, `example-magistrate` and `example-cpp` work against the released API |
| **M6** | Remaining examples and conversions, guides | a new author adds a crime, a response and a punishment using only the docs |

To build: Visual Studio 2022 with the C++ workload, CMake, Ninja and a current vcpkg. To work on the plugins: the Creation Kit or xEdit.

The engine's part is tested in game at the milestones listed in [03 §7](03-engine-integration.md#7-tests-in-game), and against the mods in [07](07-compatibility.md).

## 5. Risks

| Risk | Response |
| --- | --- |
| A refused greeting leaves the guard in a bad state (T4) | Vanilla opens the encounter from a package of its own, and the alarm ends at once |
| The guard conversation misbehaves (T5, T6) | a message box presents instead |
| The engine's fine or jail routines misbehave under CnP's answers (T7) | Vanilla does it in scripts |
| The code of 1.6.1170 differs from the code that was read | unlikely, as sizes and unwind data agree; T1 and shadow mode show it at M2 |
| Mods that hook the same functions (No Crime Teleport RE, PlayerPayCrimeGold Tweak) | declared incompatible; their features become settings |
| Bethesda updates | 1.6.1170 stays the target; Address Library IDs only |
