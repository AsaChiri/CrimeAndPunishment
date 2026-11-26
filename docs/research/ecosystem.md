# Research — Mod ecosystem

> As of 2026-11-23. **[C]** checked in the source or files; the rest is from the mods' public pages. `NM:n` is a Skyrim SE Nexus ID.

## Existing crime mods

| Mod | Approach | Meaning for CnP |
| --- | --- | --- |
| Guard Dialogue Overhaul (NM:22075) | guard dialogue edits; none in the arrest quests (3.0) **[C]** | test T6 with it |
| Crime Overhaul (NM:19647) | plugin and scripts | likely conflict |
| No Crime Teleport RE (NM:71691), PlayerPayCrimeGold Tweak (NM:76493) | hook `PayFine` | incompatible; their features become parts of the law |
| Zero Bounty Hostility Fix (NM:95989) | clears hostility at zero bounty | not needed; CnP decides hostility |
| Crime Bounty Decay (NM:25457) | Papyrus, nightly | replaced by forgetting |
| NARC Remade (NM:17946), Critters Ain't Snitches (NM:15134) | who reports crimes | unchanged; the engine detects |

No trial or sentencing mod was found on Nexus.

No Skyrim SE mod has the name. Skyrim LE has *Crime Punishment and Redemption*, Fallout 4 *Flashy(JoeR) – Crime And Punishment*, Oblivion *Crime and Punishment Overhaul COBL*.

## Dynamic Dialogue Replacer (NM:135618, v1.4.2, GPL-3.0) [C]

- It hooks the function that adds a line to the player's list. YAML `topics` entries can hide, replace or inject lines there. Which topic a guard opens with, such as a forced
  greeting or a blocking hello, isn't decided there.
- `inject` adds topics that already exist to the list of a given topic; `hide` and `replace` need `affects`.
- Conditions use Creation Kit functions, may compare with globals, and are evaluated against the current speaker.
- A line's text is kept until the answer it belongs to changes, or the dialogue menu is shown, updated or hidden. This goes for every line, also those without an entry.
- Its Papyrus functions are marked "NOT recommended" by the author.
- Builds for SE, AE and VR; its CommonLib (8.1.0) knows 1.7.104. Uses Detours.

## Other

- **Conditions as text:** no standalone library. powerof3 copies a `ConditionParser` between GPL-3.0 projects **[C]**.
- **Form references:** mods write `0x123~Plugin.esp`, `Plugin.esp|123` or `0x123|Plugin.esp`.
- **Package overrides:** PapyrusUtil (NM:13048).
