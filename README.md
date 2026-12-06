# Crime and Punishment

An SKSE framework (CommonLibSSE-NG) that replaces Skyrim's crime system:

**crime → charge → enforcement → encounter → sentence → punishment**

- **CnP is the center, from the report on.** It takes over what the engine does by itself with a crime, holds all crime state and applies the law. It defines
  the engine's fine, confiscation and jail, and escaping its jail as a crime. Whether and when a crime is reported is the reporter's: the engine and the mod
  that reports it.
- **The law is the player's config:** one per save, set in CnP's menu, imported and exported as JSON, and changed by mods through the same API. It decides when
  content is used: which crimes are charged with which punishments, in which case which NPCs start which encounter, and which responses can be used.
- **Mods provide the content:** crimes and their reports, NPCs, encounters (an arrest, an ambush) with their responses, punishments, and presenters.

The original game comes as three separate mods, the *CnP Starter Pack*. *Vanilla Reports* defines the engine's crimes and reports them as the original game
does. *Vanilla Guard Scenes* is the guards' arrest conversation and attack, with its versions of the original game's scripts that need CnP. *Vanilla Law* is the *Vanilla* law file, which plays like the original game: its fines, guards and
arrest options. CnP's Nexus page lists the three as requirements, each of which another mod can replace; a player who doesn't replace one installs it.

**Status:** early development ([roadmap](docs/design/06-tooling-and-roadmap.md#4-roadmap)). Developed for Skyrim 1.6.1170.

| Design | |
| --- | --- |
| [01 — Concepts](docs/design/01-concepts.md) | the three parts, terms, and each stage from crime to punishment |
| [02 — Architecture](docs/design/02-architecture.md) | what ships, layers, extension points, core, lifecycle, threading, saves, files, menu, diagnostics |
| [03 — Engine takeover and the original game](docs/design/03-engine-integration.md) | what CnP replaces in the engine, hooks, the original game on CnP, tests in game |
| [04 — Definitions and the law](docs/design/04-definitions-and-the-law.md) | what definitions and the law are for, and changing the law |
| [05 — Extension API](docs/design/05-extension-api.md) | Papyrus, expressions and C++, examples |
| [06 — Tooling and roadmap](docs/design/06-tooling-and-roadmap.md) | project choices, dependencies, repository, milestones, risks |
| [07 — Compatibility](docs/design/07-compatibility.md) | how mods that use the engine's crime system work with CnP, which are replaced by law files, and how mods build on CnP |

Research: [vanilla crime system](docs/research/vanilla-crime-system.md) · [mod ecosystem](docs/research/ecosystem.md) · [toolchain](docs/research/toolchain.md)

## Repository

| Folder | |
| --- | --- |
| `CrimeAndPunishment` | CnP: its DLL's sources in `src`, a folder per layer of [02 §3](docs/design/02-architecture.md#3-layers); the C++ and Papyrus APIs in `include` and `papyrus`; its ESM as Spriggit text in `plugin`; the JSON Schemas in `schemas` |
| `mods` | the CnP Starter Pack, a folder per mod: `src` and `plugin` as in CnP's folder, and `SKSE` for the data files installed as they are |
| `tests` | `unit`: the core's tests and their data; `game`: CnP Game Tests, the plugin that runs tests in the game; `lint`: the checks |
| `cmake` | CMake helpers and the vcpkg triplet |
| `docs` | the design and the research |
| `extern` | third-party code and GameTest, the framework CnP Game Tests run with, as Git submodules |

## Building

Needs Visual Studio 2022 with the C++ workload, CMake 3.25 and a current, complete clone of vcpkg. In an x64 Native Tools prompt, which sets a `VCPKG_ROOT` of its own:

```text
set VCPKG_ROOT=<your vcpkg>
git submodule update --init
cmake --preset release
cmake --build --preset release
```

The build folder follows the source tree: CnP's DLL is in `build/release/CrimeAndPunishment/src/plugin`, Vanilla Reports' DLL in
`build/release/mods/VanillaReports`, the core's tests are `build/release/tests/unit/cnp_tests.exe`, and the plugin that runs tests in game is in
`build/release/tests/game`. The first build compiles CommonLibSSE-NG and takes a while.

`ctest --test-dir build/release` runs the core's tests and the checks, `-L lint` the checks alone; `cmake --build --preset release --target format`
formats the C++ sources.

The plugins are kept as text and built with the [Spriggit](https://github.com/Mutagen-Modding/Spriggit) CLI, which needs the .NET SDK:

```text
Spriggit.CLI deserialize -i CrimeAndPunishment/plugin -o build/plugin/CrimeAndPunishment.esm
Spriggit.CLI deserialize -i mods/VanillaGuardScenes/plugin -o build/plugin/VanillaGuardScenes.esp
```

`CnP.psc` is compiled with the Creation Kit's Papyrus compiler, against the game's script sources from `Data/Scripts.zip`:

```text
PapyrusCompiler.exe CrimeAndPunishment/papyrus/CnP.psc -f=<sources>/TESV_Papyrus_Flags.flg -i=CrimeAndPunishment/papyrus;<sources> -o=build/papyrus
```

## License

GPL-3.0-or-later ([LICENSE](LICENSE)). The API's sources, [`CnP/API.h`](CrimeAndPunishment/include/CnP/API.h) and
[`CnP.psc`](CrimeAndPunishment/papyrus/CnP.psc), are MIT.
