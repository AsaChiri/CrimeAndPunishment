# Research — Toolchain

> As of 2026-11-23. **[C]** checked in the source; the rest is reported elsewhere, not re-checked.

## CommonLibSSE-NG

- **[C]** alandtse/CommonLibSSE-NG, branch `ng`, v20.0.0 (2026-12-08), C++23. Runtimes include 1.5.97, 1.6.1170, 1.6.1179, 1.7.104 and VR 1.4.15.
- **[C]** GPL-3.0-or-later with the exceptions in `EXCEPTIONS.md`.
- **[C]** `REX` comes from libxse/commonlib-shared (GPL-3.0-or-later with its exceptions), which the CMake build fetches at the commit
  `cmake/ports/commonlib-shared/pin.cmake` names; it logs wide strings, so spdlog needs its `wchar` feature.
- **[C]** A build for SE and AE sizes a type whose size differs between them for the larger, so `new` of an engine type such as
  `ExtraDataList` allocates enough on both.
- **[C]** Hooking helpers are vtable, call-site and branch writes. There are no function detours.
- **[C]** Declares `RegisterLatentFunction`, `IVirtualMachine::SendEvent` and `BGSStoryEventManager::AddEvent`. Its registration classes deliver events to a form's scripts
  with the same `SendEvent`, by the form's handle.
- **[C]** Its README asks for Visual Studio 2022 with the C++ workload. Prebuilt packages use 17.14; other toolsets build from source.
- The vcpkg and xmake packages stopped at 3.7.0 in 2023, so use a submodule.

## Libraries [C]

| Library | Checked |
| --- | --- |
| nlohmann-json | `merge_patch` and `json_pointer` (parsing with `~0` and `~1`, `back`, `pop_back`, `/=`, `to_string`) present; `merge_patch` matches keys by case |
| json-schema-validator, Detours, yaml-cpp | vcpkg ports, MIT |
| ExprTk | MIT; control structures, assignment and local variables can be disabled; names may contain dots. Its lexer, `exprtk::lexer::generator`, is public: it gives the tokens of a text, string literals with their escapes resolved |
| CLibUtil | MIT; no port, use as submodule. `distribution::get_record` reads `0x123~Plugin.esp`, a form ID with its load-order index (`0x` and hex digits only), a plugin name or else an editor ID; `string::to_num`, which it uses, throws on text that isn't a number. `string.hpp` includes CommonLib's `RE/G/GColor.h`; `hash.hpp` (FNV-1a) and `rng.hpp` (Xoshiro256**) need nothing of the game. `simpleINI.hpp` bundles SimpleIni 4.26 (MIT) and reads values with `ini::get_value` |
| Dynamic String Distributor | SkyHorizon3/SSE-Dynamic-String-Distributor, GPL-3.0, maintained (2026-12-04). Its `ConditionParser` (`include/ConditionParser.h`, `src/ConditionParser.cpp`) is LightPlacer's, built on CommonLibSSE-NG 16.11.1 with CLibUtil's string and distribution helpers, Boost.Regex, MergeMapper's API and its own `RE::stringToObjectType` (`src/RE.cpp`). A condition is `Subject Function Param [Param] Op Value [AND\|OR]`: the subject is required, `NONE` fills a parameter the function doesn't take, forms are `0x123~Plugin.esp`, a form ID, an editor ID or `PlayerRef`, and function names match case. `BuildCondition` appends an item to the list for each line it reads; it skips a line it can't read, leaves a form or name it doesn't find unset, and throws where CLibUtil's `to_num` does. Its own form lookup is private |
| MergeMapper | alandtse/MergeMapper, Apache-2.0, 1.6.2. `MergeMapperPluginAPI.h` and `.cpp` ask the MergeMapper plugin for its interface by SKSE message, which maps a merged plugin's forms to the merge |
| Boost.Regex, Boost.Algorithm | vcpkg ports, BSL-1.0 |
| Catch2 | catchorg/Catch2, BSL-1.0, 3.11.0; maintained, 3.16.1 on 2026-10-08. On Windows it sets the process's unhandled-exception filter while a test case runs and calls the one before it; built with `CATCH_CONFIG_NO_WINDOWS_SEH`, which is compiled into the library, it sets none. Test specs given as separate arguments must all match, a comma separates alternatives within one, `~` excludes; a tag that begins with a dot hides a test unless a spec names it. The JUnit, XML and JSON reporters redirect `std::cout` and `std::cerr` while a test runs, and the JSON reporter writes no expressions or messages; `CATCH_REGISTER_REPORTER` adds a reporter |
| magic-enum, unordered-dense, SimpleIni, spdlog | vcpkg ports |
| Dear ImGui, cimgui | ocornut/imgui and cimgui/cimgui, MIT, maintained. SKSE Menu Framework 3's DLL is built from ImGui 1.90.8 (docking) with cimgui (its repository's `imgui/imgui.h` and `include/cimgui.h`, 2026-12-07); cimgui's tag `1.90.8dock`, which has that ImGui as a submodule, is used as a submodule |
| Dear ImGui Test Engine | ocornut/imgui_test_engine, its own license (v1.04): free for individuals, not-for-profit and educational use, open-source projects and companies with a turnover under 2 million USD, paid otherwise; maintained (2026-12-02), tagged per ImGui version, used as a submodule at `v1.90.8`. It drives an ImGui program as a user: it finds items by label, `**/` matching any parent, clicks, types, opens and closes them, and captures windows to PNG through a function the program gives, which reads its frame back. A test runs as a coroutine, on a thread of its own with `IMGUI_TEST_ENGINE_ENABLE_COROUTINE_STDTHREAD_IMPL`. `ImGuiTestContext` and the engine's functions are exported with `IMGUI_API` |
| Skyrim Test Framework | MIT, a repository of its own, maintained with CnP; used as a submodule. Runs Catch2 test cases in the game from an SKSE plugin; needs the `CommonLibSSE::CommonLibSSE` target, and Catch2 built with `CATCH_CONFIG_NO_WINDOWS_SEH` |

**SKSE Menu Framework 3** (NM:120352, [source](https://github.com/QTR-Modding/SKSE-Menu-Framework-3) GPL-3.0, [API header](https://github.com/QTR-Modding/SKSE-Menu-Framework-3-API)
LGPL-2.1): pages are drawn with ImGui in a C++ render function. The header finds the framework's DLL at run time, and `IsInstalled()` tells if it is there. There is no Papyrus or
data interface. **[C]** The API header is one file, `SKSEMenuFramework.h`, used as a submodule; its repository has two commits, of 2026-08-29. It
declares ImGui's functions in the namespace `ImGuiMCP` and looks each up in the framework's DLL, so it can be used only once that DLL is loaded, from
SKSE's `kPostLoad` on. It looks them up by cimgui's names, such as `igBeginCombo`, in the loaded module named `SKSEMenuFramework`, so any DLL of that
name that exports them, with `AddSectionItem` and `RegisterEventPriority`, takes the framework's place. `SetSection` and `AddSectionItem` add pages, whose render functions run on the render thread; `AddEvent` tells when the menu
opens and closes. It includes `<windows.h>` and names `RE::InputEvent`, which a declaration provides without CommonLibSSE. Text inputs take a fixed buffer, which grows through
`ImGuiInputTextFlags_CallbackResize`.

**Console commands [C]:** ConsoleUtil Extended (NM:133569, [source](https://github.com/KrisV-777/ConsoleUtil-Extended) GPL-3.0, 1.1.1 of 2026-09-17,
for SE, AE and VR) runs commands that YAML files in `SKSE/CustomConsole` declare: a command with an alias, its subcommands, and for each a global
function of a Papyrus script with typed arguments, which can default to the console's selected reference. It hooks the console's compile-and-run, so
its `ConsoleUtil.ExecuteCommand` runs them too, and prints what the function returns. It lowercases each argument, splits at spaces and `"`, takes a word
that starts with `-` as the name of the next argument, and reads a form as a decimal or `0x` form ID, optionally with `|` and a plugin. Without it, a
plugin takes an entry of the game's console command table that the game doesn't use, found with CommonLibSSE-NG's
`SCRIPT_FUNCTION::LocateConsoleCommand`, as powerofthree's Light Placer and Photo Mode do. Console Command Extender adds commands of its own and isn't
maintained, ConsoleUtilSSE runs commands, and NL_CMD's commands are Papyrus.

TrueHUD, Precision and OAR export an API-request function found with `GetProcAddress`, returning versioned pure-virtual interfaces.

## Tools [C]

| Tool | Checked |
| --- | --- |
| clang-format, clang-tidy | LLVM, Apache-2.0 WITH LLVM-exception, 18.1.8 as Visual Studio 2022 ships them, maintained |
| remark-cli, remark-validate-links | remarkjs (unified collective), MIT, 12.0.1 and 13.1.0, last released 2024 and 2025-02 |
| yaml | eemeli, ISC, 2.9.1, released 2026-09, maintained |
| Spriggit | Mutagen-Modding/Spriggit, GPL-3.0, CLI 0.41.0 (2026-07-02), maintained. `serialize` writes a plugin as YAML, one file per record; `deserialize` builds it back, byte for byte. It installs its Skyrim translation package from NuGet on first use, which needs the .NET SDK. Records are rebuilt sorted by editor ID. The CLI is the .NET tool `Spriggit.CLI` on NuGet, command `spriggit`, for .NET 10; 0.41.0 is its latest stable version (2026-07-08) |
| SEQ file | `SEQ/<plugin>.seq`, which the Creation Kit writes for a plugin whose quests start with the game and have topics: those quests' form IDs as the plugin numbers them, 4 bytes each, little-endian. Without it the game doesn't load the lines of those topics (seen in the in-game tests). Spriggit doesn't write it; the build does, with `cmake/SeqFile` and the Mutagen that comes with Spriggit |
| Papyrus compiler | the Creation Kit's `Papyrus Compiler/PapyrusCompiler.exe`, which isn't redistributable, and so neither are the game's script sources in the Creation Kit's `Scripts.zip`. Its exit code is not 0 when a script fails. Its output isn't reproducible: a `.pex` holds the compile time and the user's and machine's names, and the order of its strings changes between runs |

## Co-save

- SKSE remaps FormIDs when plugins are reordered, including light plugins.
- If a plugin is missing, `ResolveFormID` fails. A raw ID saved again would later be read against a different load order. (Reasoned from how the remapping works, not tested.)
- IDs starting with `0xFF` are created in play and may be gone. The game gives the ID of one it has deleted to a form it creates later.
