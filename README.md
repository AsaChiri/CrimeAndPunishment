# Crime and Punishment

An SKSE framework (CommonLibSSE-NG) that replaces Skyrim's crime system:

**crime → law → enforcement → encounter → sentence → punishment**

It takes over the engine's crime functions, holds all crime state and works out the rules, which are data and can change during play. Mods define crimes, laws and
punishments, and talk to the player, through JSON, Papyrus or C++. The original game's content is one such mod, *Vanilla*.

**Status:** design phase. Nothing is implemented or tested in game. Developed for Skyrim 1.6.1170.

| Design | |
| --- | --- |
| [01 — Concepts](docs/design/01-concepts.md) | what CnP does, terms, encounters, sentencing |
| [02 — Architecture](docs/design/02-architecture.md) | layers, extension points, threading, saves |
| [03 — Engine takeover and the Vanilla mod](docs/design/03-engine-integration.md) | what CnP replaces, hooks, Vanilla, tests to run in game |
| [04 — Definitions and laws](docs/design/04-definitions-and-laws.md) | the data format, changing rules during play |
| [05 — Extension API](docs/design/05-extension-api.md) | Papyrus and C++ sketches, mods to ship |
| [06 — Tooling and roadmap](docs/design/06-tooling-and-roadmap.md) | versions, dependencies, milestones, risks |
| [07 — Compatibility](docs/design/07-compatibility.md) | mods that keep working, are replaced by rules, or can build on CnP |

Research: [vanilla crime system](docs/research/vanilla-crime-system.md) · [mod ecosystem](docs/research/ecosystem.md) · [toolchain](docs/research/toolchain.md)
