# 06 — Tooling & Roadmap

## 1. Project choices

| Topic | Choice |
| --- | --- |
| License | DLL GPL-3.0-or-later (required by CommonLibSSE-NG); the API's sources and the example mods MIT |
| Name | *Crime and Punishment*, with a subtitle on Nexus |
| Offender | the player |
| Hosting | public GitHub repository |
| Text | English in the code and data, each language in the game's translation formats ([02 §12](02-architecture.md#12-text-and-languages)); CnP and the Starter Pack ship English and Simplified Chinese; development is in English |
| Game version | developed on Steam 1.6.1170 with SKSE 2.2.8; the tests in the game also run on 1.6.640 with SKSE 2.2.3. Address Library IDs only, built for the Anniversary Edition's runtimes. SE 1.5.97 and VR need their own IDs |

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
| CnP's settings file | the SimpleIni that CLibUtil bundles |
| Menu | API header of SKSE Menu Framework 3 (LGPL-2.1) |
| Console command | ConsoleUtil Extended (GPL-3.0), which runs a command that a file declares as functions of a Papyrus script; yaml-cpp (MIT), with which the menu's Debug page reads the same file |
| Tests | Catch2, for the core and in the game with the Skyrim Test Framework (MIT), a repository of its own; CnP's menu pages drawn off the game with Dear ImGui and cimgui (MIT) at SKSE Menu Framework's version, in place of the framework's DLL, and used with Dear ImGui Test Engine, whose license is free for open-source projects |
| Lint | clang-format and clang-tidy, which Visual Studio 2022 ships; remark-cli with remark-validate-links; yaml, which reads the console command's file |
| Papyrus and plugins | the Creation Kit's Papyrus compiler, papyrus-lang, the Spriggit CLI as a .NET tool, xEdit; Mutagen (GPL-3.0), which comes with Spriggit, for a plugin's SEQ file and for voice files copied from the game's archives |
| Building, deploying | CMake: custom commands for the scripts and plugins, an install component per mod, and a target that deploys each into Mod Organizer 2 |

| Runtime | Status | For |
| --- | --- | --- |
| SKSE64, Address Library | required | |
| SKSE Menu Framework 3 | required | CnP's menu, where the player sets the law |
| powerofthree's Tweaks | recommended | editor IDs in data files |
| ConsoleUtil Extended | recommended | the console command `cnp` |
| MergeMapper | supported | forms and conditions in data that name a plugin merged into another |

## 3. Repository

[CONTRIBUTING](../../CONTRIBUTING.md) describes the folders, building and testing. The layers of [02 §3](02-architecture.md#3-layers) are `core`,
`bridge` and `plugin` in `CrimeAndPunishment/src`, with `ui`, what CnP's menu shows and sends, and `pages`, its drawing. The plugins are kept as
text, which Spriggit builds them from; they are changed in the Creation Kit or xEdit and written back to text with Spriggit.

## 4. Roadmap

| # | Milestone | Done when |
| --- | --- | --- |
| **M0** ✔ | Toolchain, empty plugin | the plugin logs in game |
| **M1** ✔ | Core without the game, built-in definitions, the CnP Starter Pack's definitions and its Vanilla law file | tests show the original game's flow with the Vanilla law file, and changing the law mid-scenario behaves as in [04 §5.5](04-definitions-and-the-law.md#55-what-a-change-affects) |
| **M2** ✔ | Hooks in shadow mode, Vanilla Reports with its versions of the original game's scripts, API, saves, the console command | for every crime the engine reports, Vanilla Reports reports it once, with its fields, and each of its versions of a script reports that script's crime once |
| **M3** ✔ | Takeover of arrests and crime gold; the menu; crimes the law turns off | a script that clears crime gold pardons, its other changes do nothing, and reading it gives CnP's answer; where the engine's guards would arrest the player CnP begins the law's encounter instead, and a change made in the menu takes effect at once |
| **M4** ✔ | Encounters, sentencing, punishments; Vanilla Scenes | a guard chosen by an enforcement rule walks up, and an arrest runs from response to punishment; `guards:attack` ends when the player yields; refusing the guard in `WIDeadBody01` ends in custody, and running from Cidhna Mine's ambush leads into its story under any law |
| **M5** ✔ | NPCs other than guards as enforcers, mods' encounters and presenters; API frozen | the example mods work against the released API; the bounty collector is an encounter of Vanilla Scenes, whose payment the law prices and which pardons |
| **M6** | The remaining example mods (`example-talos`, `example-favor`, `example-labor`, `example-defeat`) and example law files (`example-fines`, `example-forgetting`); CnP's download, with the Starter Pack | a new author adds a crime, an encounter and a punishment using only the docs, and a player brings them into the law in the menu |

Not yet checked in the game:

- guards help a victim who fights back;
- the Orc strongholds' guards pass `IsGuard`;
- Vanilla Scenes' lines show CnP's current answers, such as the bribe's price, after the alias is cleared and filled again;
- the alias takes an NPC a mod requests while it is in a scene or in combat.

## 5. Risks

| Risk | Response |
| --- | --- |
| The engine arrests the player by a way that isn't hooked | hook that way |
| An enforcer in the alias doesn't approach: another quest's packages, a scene, combat | the encounter's timeout cancels it, and enforcement goes on with the rules that apply then; encounters' quests have a high priority |
| Mods that change what the functions CnP takes over do | declared incompatible ([07 §1](07-compatibility.md#1-mods-that-use-the-engines-crime-system)); a mod that reports the engine's crimes itself defines crimes of its own, and the law turns off Vanilla Reports' |
| Editing a whole law in a game menu is too much for players | they start from a law file, Vanilla or a shared one, and change only what they want; the JSON stays editable |
| A game version's code differs where CnP hooks it | each hook logs its first call, and the reports tests show whether the hooks see what they should |
