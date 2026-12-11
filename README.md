# Crime and Punishment

English · [简体中文](README.zh-CN.md)

Crime and Punishment (CnP) is an SKSE plugin that replaces Skyrim's crime system.

In the original game, a crime adds to a hold's bounty, and the bounty is all the hold remembers. CnP keeps a record of each crime: what it was,
where it happened, against whom, and for a theft, what was taken and what it was worth. What follows is decided by a set of rules saved with each
game, which CnP calls the law. It says which crimes are charged and with what punishments, who comes after the player and when, what the player can
say to them, and what the sentence is.

The law that comes with CnP plays like the original game: guards come up to you, and you pay the fine, go to jail, resist, or try to bribe or
persuade them. Every part of it can be changed in a menu in the game, and other mods can add their own crimes, characters and scenes.

CnP is in alpha. It has been tested in the game on Skyrim 1.7.104, 1.6.1170, 1.6.640 and 1.5.97; Skyrim VR isn't supported. If something goes
wrong, please [open an issue](https://github.com/AsaChiri/CrimeAndPunishment/issues).

## What you can change

A few examples of what the menu lets you do:

- make a theft cost what the stolen goods were worth, and send repeat thieves to jail;
- have a hold forget petty crimes once you have stayed away for a week, and tell its allies about a murder;
- choose who comes after you in each hold, and whether they come at once or only for serious crimes;
- decide whether guards take bribes, what a bribe costs, and when persuasion works;
- let a fine be served as days in jail, or days in jail be bought off with gold.

The law is saved with your game. You can export it to a file, share it, and import someone else's.

## What comes with it

CnP provides the system. The original game's crimes, scenes and rules come in the CnP Starter Pack, in the same download, as three separate mods:
Vanilla Reports reports crimes the way the original game detects them, Vanilla Scenes brings the guards, the Companions and the bounty collector,
and Vanilla Law is the law file *Vanilla*, which you import in the menu to play as in the original game.

The Starter Pack uses only CnP's public API, the same one any mod can use to add crimes and report them, bring its own characters and scenes when
someone comes for the player, add punishments, or change how the player is taken into custody and sentenced. The API is stable: later versions
only add to it. The [mod author guide](docs/guide/modding.md) explains how to use it.

## Documentation

- The [player guide](docs/guide/players.md) covers installing CnP, playing with it, and changing the law in the menu.
- The [mod author guide](docs/guide/modding.md) explains how CnP works and how to build on it, and the [reference](docs/guide/reference.md) has
  the data formats, expressions and events.
- [Contributing](CONTRIBUTING.md) explains how to build and test CnP. The [design documents](docs/design/01-concepts.md) describe its concepts and
  architecture, how it takes over the engine's crime system, its data and API, the roadmap, and compatibility with other mods.
- The research behind the design covers [the original crime system](docs/research/vanilla-crime-system.md),
  [the mod ecosystem](docs/research/ecosystem.md) and [the toolchain](docs/research/toolchain.md).

## Requirements

Skyrim Special Edition or Anniversary Edition, version 1.7.104, 1.6.1170, 1.6.640 or 1.5.97, with [SKSE64](https://skse.silverlock.org/),
[Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) and
[SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352). The [player guide](docs/guide/players.md#installing) has the
details. CnP and the Starter Pack are available in English and Simplified Chinese.

## License

[GPL-3.0-or-later](LICENSE). The API, [`CnP/API.h`](CrimeAndPunishment/include/CnP/API.h) and [`CnP.psc`](CrimeAndPunishment/papyrus/CnP.psc), and
the [example mods](docs/guide/modding.md#example-mods) are [MIT](LICENSE-MIT), so that mods can use them as they are.

## Acknowledgements

CnP builds on [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG), [SKSE Menu Framework](https://github.com/QTR-Modding/SKSE-Menu-Framework-3-API),
[ConsoleUtil Extended](https://github.com/KrisV-777/ConsoleUtil-Extended), the condition parser of
[Dynamic String Distributor](https://github.com/SkyHorizon3/SSE-Dynamic-String-Distributor), [CLibUtil](https://github.com/powerof3/CLibUtil),
[MergeMapper](https://github.com/alandtse/MergeMapper), [ExprTk](https://www.partow.net/programming/exprtk/),
[Spriggit](https://github.com/Mutagen-Modding/Spriggit) and [Mutagen](https://github.com/Mutagen-Modding/Mutagen), and on the research of the
Skyrim modding community.
