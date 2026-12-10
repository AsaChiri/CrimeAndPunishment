# Research — Mod ecosystem

> As of 2026-11-23. **[C]** checked in the source or files; the rest is from the mods' public pages. `NM:n` is a Skyrim SE Nexus ID.

## Existing crime mods

| Mod | Approach | Meaning for CnP |
| --- | --- | --- |
| Guard Dialogue Overhaul (NM:22075) | guard dialogue edits; none in the arrest quests (3.0) **[C]** | test the guards in game with it ([design 03 §7](../design/03-engine-integration.md#7-tests-in-game)) |
| Crime Overhaul (NM:19647) | plugin and scripts | likely conflict |
| No Crime Teleport RE (NM:71691), PlayerPayCrimeGold Tweak (NM:76493) | hook `PayFine` | incompatible; their features become parts of the law |
| Zero Bounty Hostility Fix (NM:95989) | clears hostility at zero bounty | not needed; guards attack over a crime only in an encounter |
| Crime Bounty Decay (NM:25457) | Papyrus, nightly | replaced by forgetting |
| NARC Remade (NM:17946) | who reports crimes | unchanged; the engine detects, and Vanilla Reports reports what it reports |

Apart from the trials of Witness - For the Prosecution (below), no trial or sentencing mod was found on Nexus.

## Witness and reporting mods

> As of 2026-12-03, from search results that quote the mods' Nexus pages; the pages themselves weren't read, so how each changes crime gold and which
> engine functions it hooks is unconfirmed.

| Mod | What it does | Meaning for CnP |
| --- | --- | --- |
| Critters Ain't Snitches (NM:15134) | animals and creatures don't report crimes | works with Vanilla Reports |
| Logical Crime Report (NM:45325) | fixes NPCs of the Radiant Story events reporting crimes they shouldn't | works with Vanilla Reports |
| Stealth Fixes - SKSE (NM:195418) | closed-source DLL that hooks detection: no animal witnesses, guards report only what they saw, optionally alarmed NPCs too | works with Vanilla Reports if it doesn't change what CnP's hooks do |
| Baked Goods - Skyrim Engine Fixes (NM:197744) | engine fixes, among them animal witnesses and murder reports; conflicts with Stealth Fixes | as Stealth Fixes |
| Witness Indicator (NM:177592) | marks witnesses who haven't reported and those who have, from the engine's own state, which turns "reported" after `fKillWitnessesTimer` or resisting arrest | works: Vanilla Reports pardons what the engine withdraws |
| Living Reputation (NM:198143) | witnesses glow until they have talked; bribing, intimidating or persuading a witness keeps them quiet; reputation per city; the bounty is set aside when the player leaves the region | needs a patch that reports through CnP; setting aside is forgetting in the law |
| Witness - For the Prosecution (NM:192599) | Papyrus with PapyrusUtil: witnesses, grudges, blackmail, confrontation, rumors, a renown track, case files for serious crimes, trials with Aging in Skyrim | needs a patch: its witnesses decide reports; trials are a presenter |
| Disguise - Simple Disguise System (NM:133426) | disguises that decide whether the player is recognized, often by moving crime gold | crime gold changes do nothing; needs a patch |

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

- **Conditions as text:** no standalone library, and no framework parses them for other plugins at run time. The `ConditionParser` is a file of each mod
  that uses it: powerof3's LightPlacer and Papyrus Extender, and Dynamic String Distributor, whose copy is built on CommonLibSSE-NG **[C]**.
- **Form references:** mods write `0x123~Plugin.esp`, `Plugin.esp|123` or `0x123|Plugin.esp`.
- **Package overrides:** PapyrusUtil (NM:13048).
