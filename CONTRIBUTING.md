# Contributing

Thank you for helping with Crime and Punishment. Start with the design: [01 — Concepts](docs/design/01-concepts.md) and
[02 — Architecture](docs/design/02-architecture.md) explain how CnP works, and the other documents in [docs/design](docs/design) each cover one part.
Read the ones your change touches before you change it.

## What you need

| For | Install |
| --- | --- |
| Building the DLLs and running the tests | Windows x64; Visual Studio 2022 with *Desktop development with C++* and *C++ Clang tools for Windows*; a clone of [vcpkg](https://github.com/microsoft/vcpkg); Git; Node.js, for the checks |
| Building the scripts and plugins | Skyrim Special Edition 1.6.1170 with the Creation Kit; the game's script sources, extracted from the Creation Kit's `Data/Scripts.zip` into `Data/Source/Scripts`; SKSE's script sources; the .NET 10 SDK |
| Running the tests in the game | Mod Organizer 2, with SKSE, Address Library, SKSE Menu Framework and ConsoleUtil Extended installed in it; PowerShell 7 |

Without the game or the Creation Kit, the build makes the DLLs and runs the tests, and skips the scripts and plugins with a warning.

## Setting up

```text
git clone --recurse-submodules https://github.com/AsaChiri/CrimeAndPunishment.git
```

Your machine's paths go in a `CMakeUserPresets.json` at the repository's root, which git ignores. A configure preset that inherits `release`:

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
  "buildPresets": [{ "name": "local", "configurePreset": "local" }],
  "testPresets": [{ "name": "local", "configurePreset": "local", "output": { "outputOnFailure": true } }]
}
```

| Cache variable | |
| --- | --- |
| `CNP_SKYRIM_DIR` | the game's folder, with the Creation Kit's `Papyrus Compiler` |
| `CNP_PAPYRUS_SOURCES` | the game's script sources; by default `Data/Source/Scripts` in the game's folder |
| `CNP_SKSE_SCRIPT_SOURCES` | SKSE's script sources; by default `Data/Scripts/Source` in the game's folder |
| `CNP_DEPLOY_DIR` | Mod Organizer 2's `mods` folder |
| `CNP_MO2` | `ModOrganizer.exe` |
| `CNP_MO2_INSTANCE` | MO2's instance, unless it is portable; `Skyrim Special Edition` by default |
| `CNP_GAME_TEST_PROFILE` | the MO2 profile the tests in the game run in, `CnP Tests` by default, made from the profile `Default` when it is missing |
| `CNP_GAME_TEST_MODS` | the mods besides CnP's that the tests in the game enable, such as SKSE, Address Library, SKSE Menu Framework and ConsoleUtil Extended; each run turns the profile's other mods off. Empty: the mods of `Default` |
| `CNP_MO2_PLUGINS_OFF` | MO2's plugins turned off while the tests in the game run |

## Building and testing

In an *x64 Native Tools Command Prompt for VS 2022*:

```text
cmake --preset local
cmake --build --preset local
ctest --preset local
```

The first build compiles CommonLibSSE-NG and the vcpkg packages, and takes a while. `ctest` runs the core's tests, the menu's tests and the checks;
`ctest --preset local -L lint` runs the checks alone, and `cmake --build --preset local --target format` formats the C++ sources.

The build folder follows the source tree: CnP's DLL is in `CrimeAndPunishment/src/plugin`, each mod's files under `mods/<mod>`, and the menu's tests
write what they draw to `tests/menu/captures`.

## Deploying and playing

`cmake --build --preset local --target deploy` builds every mod and copies it into its folder of `CNP_DEPLOY_DIR`, such as
`CnP Starter Pack - Vanilla Reports`, copying the files that changed and removing those it deployed that the mod doesn't have. It refuses while MO2 or
the game runs, and while a file it deployed has changed there, such as a plugin saved by the Creation Kit, until that file is written back to text or
deleted. Other files there, such as MO2's `meta.ini`, stay.

`cmake --install build/release --component <mod> --prefix <folder>` lays one mod out in `<folder>` as in the game's `Data` folder. The components are
`CrimeAndPunishment`, `VanillaReports`, `VanillaScenes`, `VanillaLaw`, the example mods and `CnPGameTests`.

## Making the downloads

`cmake --build --preset local --target package` builds every mod and makes the downloads in `build/release/package`, one for each folder of
`cmake/downloads`: CnP's, with the CnP Starter Pack, and the example mods'. Each is a 7z archive with a FOMOD installer, whose `ModuleConfig.xml`
names the mods' folders, and the licenses. It clears the user's and the machine's names that
the compiled scripts keep, and refuses while a file of a download names this machine or a path in the user's folder.

## Tests in the game

```text
pwsh build/release/tests/game/game-tests.ps1 -Tests "[guards]"
```

It builds and deploys, then starts the game through MO2 in the profile `CNP_GAME_TEST_PROFILE`, with CnP's mods, CnP Game Tests and
`CNP_GAME_TEST_MODS` enabled, runs the tests, and prints the results. MO2 and the game must be closed. `-Tests` takes Catch2 test specs, such as a
feature's tag; `-Full` runs with every mod of `Default`, in a profile of its own; `-Shadow` turns shadow mode on. The script lists its other
options. The game shouldn't be used while it runs; the tests keep the display on.

Write a test in the game for what only the game can show, in the file of its feature in [tests/game/src](tests/game/src), named for what the player
or a mod does and what follows. Everything else is tested off the game: the core in [tests/unit](tests/unit), the menu's pages in
[tests/menu](tests/menu).

## Game versions

One DLL runs on every version of the game that the Address Library numbers. Each DLL lists the engine's functions and globals it uses in one table,
by name, with their Address Library IDs: CnP's [Addresses.h](CrimeAndPunishment/src/bridge/Addresses.h) and Vanilla Reports'
[Addresses.h](mods/VanillaReports/src/Addresses.h). At plugin load, the DLL finds them all in the running version's Address Library; CnP names those
it lacks, and stops. Where a version gives a function a new ID, add the ID to the function's entries from that version on
([engine/Address.h](engine/include/engine/Address.h)), and run the tests in the game on that version and the one before.

## Plugins, scripts and voices

- **Plugins** are kept as text, which [Spriggit](https://github.com/Mutagen-Modding/Spriggit) builds them from. Change a plugin in the Creation Kit
  or xEdit, then write it back to text with
  `dotnet tool run spriggit serialize -i <plugin> -o <its folder of text> -g SkyrimSE -p Spriggit.Yaml.Skyrim`.
- **Scripts** are in each mod's `Source/Scripts`, compiled by the build.
- **Voice files** that a mod's lines take from the game are listed in its `voices.json`; the build copies them from the game's archives. The
  repository holds none.

## Languages

CnP is developed in English: code, comments, documents, commits and issues. Text the player sees is English in the code and data, and each
language's is in translation files and the plugins' text ([02 §12](docs/design/02-architecture.md#12-text-and-languages)). CnP and the Starter
Pack ship English and Simplified Chinese.

- **Changing a text:** change its English, and each language's in the same change. The checks hold every shipped language to every key, every
  plugin text, and the guides and the README, which each language has in `docs/<code>/guide` and `README.<code>.md`.
- **Translation files** are UTF-16 LE with a BOM in the working tree, as the game reads them, and UTF-8 in Git, so their diffs read as text.
- **Plugin text** has a string per language in its Spriggit text, under `Values`.
- **Shipping a new language:** add it to the languages that `tests/lint/check-translations.mjs` checks, then its translation files, plugin text
  and documents.

## The repository

| Folder | |
| --- | --- |
| `CrimeAndPunishment` | CnP: its DLL's sources in `src`, a folder per layer (`core`, `bridge`, `plugin`), `ui` for what its menu shows and sends, `pages` for its drawing; the APIs in `include` and `papyrus`; its ESM as text in `plugin`; the JSON Schemas in `schemas`; the console command's file in `SKSE` |
| `mods` | the CnP Starter Pack and the example mods, a folder per mod |
| `engine` | what the DLLs share about the engine: its functions and globals by name, with their Address Library IDs by game version |
| `tests` | `unit`, the core's and the menu's logic; `menu`, the menu's pages drawn off the game; `game`, the tests in the game; `lint`, the checks |
| `cmake` | the helpers that compile the scripts, build the plugins, deploy the mods and make the downloads; the downloads' installers; the vcpkg triplet |
| `docs` | the [guides](docs/guide), the [design](docs/design) and the [research](docs/research) |
| `extern` | third-party code and the Skyrim Test Framework, as Git submodules |

## How we work

- **Prefer the simpler design** when two work, and a maintained library over new code. A new concept needs a reason the existing ones can't give.
- **Structure before prose:** let code, types, schemas, data, tests and the checks say what they can. Comments and documents say only the rest,
  briefly.
- **Documents describe the current design.** When a concept changes, update every document it touches, in the same change. Explain the change in
  the commit message, not in the documents.
- **Each source file starts with its license:** MIT for the APIs and the example mods, GPL-3.0-or-later for the rest. The checks enforce it.
- **Before a pull request,** run `ctest`, and the tests in the game for what you changed in the game. Describe what you checked.

By contributing, you agree that your contribution is licensed as the files it changes are.
