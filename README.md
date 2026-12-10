# Crime and Punishment

An SKSE framework (CommonLibSSE-NG) that replaces Skyrim's crime system:

**crime → charge → enforcement → encounter → sentence → punishment**

- **CnP is the center, from the report on.** It takes over what the engine does by itself with a crime, holds all crime state and applies the law. It defines
  the engine's fine, confiscation and jail, and escaping the engine's jail as a crime. Whether and when a crime is reported is the reporter's: the engine and the mod
  that reports it.
- **The law is the player's config:** one per save, set in CnP's menu, imported and exported as JSON, and changed by mods through the same API. It decides when
  content is used: which crimes are charged with which punishments, in which case which NPCs start which encounter, and which responses can be used.
- **Mods provide the content:** crimes and their reports, NPCs, encounters (an arrest, an ambush) with their responses, punishments, and presenters.

The original game comes with CnP, as the *CnP Starter Pack*. *Vanilla Reports* defines the engine's crimes, and those the original game's scripts add a
bounty for, and reports them as the original game does. *Vanilla Scenes* is the guards' arrest conversation and attack, the Companions'
confrontation in Jorrvaskr, and the bounty collector. *Vanilla Law* is the *Vanilla* law file, which plays like the original game: its fines, guards and arrest options. Each is
developed as a separate mod that uses only CnP's public API, and the law decides which of their content is used.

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
| `CrimeAndPunishment` | CnP: its DLL's sources in `src`, a folder per layer of [02 §3](docs/design/02-architecture.md#3-layers), `ui` for what its menu shows and sends and `pages` for its drawing; the C++ and Papyrus APIs in `include` and `papyrus`; its ESM as Spriggit text in `plugin`; the JSON Schemas in `schemas`; the console command's file in `SKSE` |
| `mods` | the CnP Starter Pack and the example mods, a folder per mod: `src` and `plugin` as in CnP's folder, `SKSE` for the data files installed as they are, and `Source/Scripts` for its versions of the original game's scripts |
| `tests` | `unit`: the tests of the core and of `ui`, and their data; `menu`: CnP's menu pages drawn off the game, in a stand-in for SKSE Menu Framework's DLL, and used with Dear ImGui Test Engine; `game`: CnP Game Tests, the plugin that runs tests in the game; `lint`: the checks |
| `cmake` | CMake helpers, which also compile the mods' scripts, build their plugins and deploy them, and the vcpkg triplet |
| `.config` | the .NET tools the build uses: the Spriggit CLI |
| `docs` | the design and the research |
| `extern` | third-party code and the Skyrim Test Framework, which CnP Game Tests run with, as Git submodules |

## Building

Needs Visual Studio 2022 with the C++ workload, CMake 3.25 and a current, complete clone of vcpkg. In an x64 Native Tools prompt, which sets a `VCPKG_ROOT` of its own:

```text
set VCPKG_ROOT=<your vcpkg>
git submodule update --init --recursive
cmake --workflow --preset release
```

The workflow configures, builds and runs the tests; `cmake --preset release` and `cmake --build --preset release` configure and build alone. The build folder
follows the source tree: CnP's DLL is in `build/release/CrimeAndPunishment/src/plugin`, Vanilla Reports' DLL in
`build/release/mods/VanillaReports`, the core's tests are `build/release/tests/unit/cnp_tests.exe`, the menu's are `build/release/tests/menu/cnp_menu_tests.exe`, which
writes what it draws to `captures` there, and the plugin that runs tests in game is in `build/release/tests/game`. The first build compiles CommonLibSSE-NG and takes a while.

`ctest --test-dir build/release` runs the core's and the menu's tests and the checks, `-L lint` the checks alone; `cmake --build --preset release --target format`
formats the C++ sources.

### The mods

Each mod is an install component: `CrimeAndPunishment`, the Starter Pack's `VanillaReports`, `VanillaScenes` and `VanillaLaw`, and `CnPGameTests`.
`cmake --install build/release --component <mod> --prefix <folder>` lays a mod out in `<folder>` as in the game's `Data` folder. The build also makes
their scripts and plugins, once it finds what they need:

- **Scripts:** the Creation Kit's Papyrus compiler compiles them against the game's script sources, which are in the Creation Kit's `Data/Scripts.zip`,
  and the in-game tests' scripts against SKSE's too.
- **Plugins:** the [Spriggit](https://github.com/Mutagen-Modding/Spriggit) CLI, a .NET tool of this repository that needs the .NET SDK, builds them from
  their text. A plugin changed in the Creation Kit or xEdit is written back to text with
  `dotnet tool run spriggit serialize -i <plugin> -o <its folder of text> -g SkyrimSE -p Spriggit.Yaml.Skyrim`.
- **Voice files:** a mod's `voices.json` gives its lines that say lines of the original game they can't share; the build copies those lines'
  voice files from the game's archives, in `CNP_SKYRIM_DIR`, for the mod. The repository holds none of them.

The paths of your machine go in a `CMakeUserPresets.json`, which git ignores, as cache variables of a configure preset that inherits `release` or `debug`:

| Cache variable | |
| --- | --- |
| `CNP_SKYRIM_DIR` | the game's folder, with the Creation Kit's `Papyrus Compiler` |
| `CNP_PAPYRUS_SOURCES` | the game's script sources; by default `Data/Source/Scripts` in the game's folder |
| `CNP_SKSE_SCRIPT_SOURCES` | SKSE's script sources; by default `Data/Scripts/Source` in the game's folder |
| `CNP_DEPLOY_DIR` | Mod Organizer 2's `mods` folder |
| `CNP_MO2` | `ModOrganizer.exe`, which the tests in game run in |
| `CNP_MO2_INSTANCE` | MO2's instance, unless it is portable; `Skyrim Special Edition` by default |
| `CNP_GAME_TEST_PROFILE` | the MO2 profile the tests in game run in, `CnP Tests` by default, made from the profile `Default` when it is missing |
| `CNP_GAME_TEST_MODS` | the mods besides CnP's that the tests in game enable, such as SKSE's scripts, Address Library, SKSE Menu Framework and ConsoleUtil Extended: each run turns the profile's other mods off. None: the mods of `Default` |
| `CNP_MO2_PLUGINS_OFF` | MO2's plugins turned off while the tests in game run |

```json
{
  "version": 6,
  "configurePresets": [
    {
      "name": "local",
      "inherits": "release",
      "binaryDir": "${sourceDir}/build/release",
      "environment": { "VCPKG_ROOT": "<your vcpkg>" },
      "cacheVariables": { "CNP_SKYRIM_DIR": "<the game>", "CNP_DEPLOY_DIR": "<MO2>/mods", "CNP_MO2": "<MO2>/ModOrganizer.exe" }
    }
  ],
  "buildPresets": [{ "name": "local", "configurePreset": "local" }]
}
```

`cmake --build --preset local --target deploy` builds every mod and deploys it into its folder of `CNP_DEPLOY_DIR`, such as
`CnP Starter Pack - Vanilla Reports`: it copies the files that changed and removes those it deployed that the mod doesn't have. It refuses while MO2 or the game runs,
and while a file it deployed has changed in that folder, such as a plugin saved by the Creation Kit, until the file is written back to text or deleted.
Other files there, such as MO2's `meta.ini`, stay.

`pwsh build/release/tests/game/game-tests.ps1` builds and deploys, then runs the tests in game through MO2 with the Skyrim Test Framework's launcher, in the profile
`CNP_GAME_TEST_PROFILE` with CnP Game Tests enabled, and only CnP's mods and `CNP_GAME_TEST_MODS` besides it; `-Full` runs them with every mod of `Default`, in
a profile of its own. `-Tests` selects tests with Catch2's test specs, such as a feature's tag, `-Tests "[reports]"`; the script lists its
other options. MO2 and the game must be closed.

## License

GPL-3.0-or-later ([LICENSE](LICENSE)). The API's sources, [`CnP/API.h`](CrimeAndPunishment/include/CnP/API.h) and
[`CnP.psc`](CrimeAndPunishment/papyrus/CnP.psc), are MIT, and so are the example mods, whose files other mods can take as they are.
