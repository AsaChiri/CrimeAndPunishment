# Research — Toolchain

> As of 2026-11-23. **[C]** checked in the source; the rest is reported elsewhere, not re-checked.

## CommonLibSSE-NG

- **[C]** alandtse/CommonLibSSE-NG, branch `ng`, v16.11.1 (2026-11-22), C++23. Runtimes include 1.5.97, 1.6.1170, 1.6.1179, 1.7.104 and VR 1.4.15.
- **[C]** GPL-3.0-or-later with the exceptions in `EXCEPTIONS.md`.
- **[C]** Hooking helpers are vtable, call-site and branch writes. There are no function detours.
- **[C]** Declares `RegisterLatentFunction`, `IVirtualMachine::SendEvent` and `BGSStoryEventManager::AddEvent`. Its registration classes deliver events to a form's scripts
  with the same `SendEvent`, by the form's handle.
- **[C]** Its README asks for Visual Studio 2022 with the C++ workload. Prebuilt packages use 17.14; other toolsets build from source.
- The vcpkg and xmake packages stopped at 3.7.0 in 2023, so use a submodule.

## Libraries [C]

| Library | Checked |
| --- | --- |
| nlohmann-json | `merge_patch` present |
| json-schema-validator, Detours | vcpkg ports, MIT |
| ExprTk | MIT; control structures, assignment and local variables can be disabled; names may contain dots |
| CLibUtil | MIT; no port, use as submodule |
| Catch2, magic-enum, unordered-dense, SimpleIni, spdlog | vcpkg ports |

**SKSE Menu Framework 3** (NM:120352, [source](https://github.com/QTR-Modding/SKSE-Menu-Framework-3) GPL-3.0, [API header](https://github.com/QTR-Modding/SKSE-Menu-Framework-3-API)
LGPL-2.1): pages are drawn with ImGui in a C++ render function. The header finds the framework's DLL at run time, and `IsInstalled()` tells if it is there. There is no Papyrus or
data interface.

TrueHUD, Precision and OAR export an API-request function found with `GetProcAddress`, returning versioned pure-virtual interfaces.

## Co-save

- SKSE remaps FormIDs when plugins are reordered, including light plugins.
- If a plugin is missing, `ResolveFormID` fails. A raw ID saved again would later be read against a different load order. (Reasoned from how the remapping works, not tested.)
- IDs starting with `0xFF` are created in play and may be gone.
