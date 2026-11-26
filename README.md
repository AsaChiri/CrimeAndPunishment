# Crime and Punishment

An SKSE framework (CommonLibSSE-NG) that replaces Skyrim's crime system:

**crime → charge → enforcement → encounter → sentence → punishment**

- **CnP is the center.** It takes over the engine's crime functions, holds all crime state and applies the law. It defines what the engine provides.
- **The law is the player's config:** one per save, set in CnP's menu, imported and exported as JSON, and changed by mods through the same API. It decides when
  content is used: which crimes are charged with which punishments, in which case which NPCs start which encounter, and which responses can be used.
- **Mods provide the content:** crimes, NPCs, encounters (an arrest, an ambush) with their responses, punishments, and presenters.

The original game's arrest conversation is a mod, *Guard Conversation*, and its values are the *Vanilla* law file that comes with that mod.

**Status:** early development. The design is written; the plugin so far only loads ([roadmap](docs/design/06-tooling-and-roadmap.md#4-roadmap)). Developed for
Skyrim 1.6.1170.

| Design | |
| --- | --- |
| [01 — Concepts](docs/design/01-concepts.md) | the three parts, terms, and each stage from crime to punishment |
| [02 — Architecture](docs/design/02-architecture.md) | what ships, layers, extension points, core, threading, saves, files, menu, diagnostics |
| [03 — Engine takeover and the original game](docs/design/03-engine-integration.md) | what CnP replaces in the engine, hooks, the original game on CnP, tests in game |
| [04 — Definitions and the law](docs/design/04-definitions-and-the-law.md) | the reference for definitions, the law, changing the law, and expressions |
| [05 — Extension API](docs/design/05-extension-api.md) | Papyrus and C++ sketches, examples |
| [06 — Tooling and roadmap](docs/design/06-tooling-and-roadmap.md) | project choices, dependencies, repository, milestones, risks |
| [07 — Compatibility](docs/design/07-compatibility.md) | mods that keep working, are replaced by law files, or can build on CnP |

Research: [vanilla crime system](docs/research/vanilla-crime-system.md) · [mod ecosystem](docs/research/ecosystem.md) · [toolchain](docs/research/toolchain.md)

## Building

Needs Visual Studio 2022 with the C++ workload, CMake 3.25 and a current, complete clone of vcpkg. In an x64 Native Tools prompt, which sets a `VCPKG_ROOT` of its own:

```text
set VCPKG_ROOT=<your vcpkg>
git submodule update --init extern/CommonLibSSE-NG
cmake --preset release
cmake --build --preset release
```

The DLL is in `build/release/src/plugin`. The first build compiles CommonLibSSE-NG and takes a while.

## License

GPL-3.0-or-later ([LICENSE](LICENSE)). The SDK header will be MIT.
