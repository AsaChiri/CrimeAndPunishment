# 07 — Compatibility

How mods that touch crime work with CnP and Vanilla. Mods named here are examples; `NM:n` is a Skyrim SE Nexus ID.

## 1. Keeps working unchanged

| Way of touching crime | Example | With CnP |
| --- | --- | --- |
| raises crime gold | Missives (NM:17576) | a bounty |
| lowers it a little | | pardon and a smaller bounty |
| sets it to 0 | Face Sculptor Expanded (NM:110116) | pardon |
| `SetPlayerEnemy` | Scion (NM:41639), Manbeast (NM:44746) | the faction is hostile, as before |
| `SendAssaultAlarm`, `SendTrespassAlarm` | Simple Hunting Overhaul (NM:95943), Campfire (NM:667) | the crime the engine reports for that alarm |
| sets crime gold, then `SendPlayerToJail` | New Beginnings (NM:4939) | jail, with the bounty in the sentence |
| `SendPlayerToJail` with `abRealJail` off | | released and forgiven |
| `ClearPrison` | Cutting Room Floor | released and forgiven |
| `GetCrimeGold` in scripts or conditions | AJO Jobs Overhaul (NM:109363) | what is owed |
| Story Manager jail and escape events | USSEP | still sent |
| edited crime values | Vinis Crime Gold (NM:2714) | fines follow |
| edited jail data | | the engine's jail uses it |
| bribe settings | Sensible Bribes (NM:55450) | the bribe's price follows |
| alarm distance settings | Realistic AI Detection (NM:2345), USMP | alerting follows |
| factions that ignore crimes | NARC Remade (NM:17946) | the engine doesn't report, so CnP isn't told |
| new crime factions | Travellers of Skyrim | covered by the `*` jurisdiction |

**Arrest lines.** Vanilla replaces the game's arrest conversation, so lines added to it don't appear. The fixes of USSEP and USMP are in Vanilla's lines. Other mods' lines can be
injected with Dynamic Dialogue Replacer.

**Not compatible:** mods that hook the same engine functions, such as No Crime Teleport RE (NM:71691) and PlayerPayCrimeGold Tweak (NM:76493).

## 2. Replaced by rules

A small module of JSON does what these mods do, without a script or a DLL. What the player could adjust in them is a setting in CnP's menu.

| Mod | What it does | Rule | Module | Differences |
| --- | --- | --- | --- | --- |
| Vinis Crime Gold (NM:2714) | edited records with higher bounties | amounts in the laws | `rules-fines` | none |
| Sensible Bribes (NM:55450) | bribe settings that depend on Speech | the price of `skyrim:bribe` as an expression | `rules-bribes` | none |
| Wergild Depreciation (NM:11452) | bounties fade per hold, only in exile, with allied holds sharing | `forget` per crime and jurisdiction, `while` away, and `share` | `rules-memory` | what is forgotten stays forgotten |
| Zero Bounty Hostility Fix (NM:95989) | a DLL that ends hostility without a bounty | none needed; guards ask CnP | — | none |

## 3. Building on CnP

A mod that brings its own crime system keeps its content, and moves its rules to CnP: no script has to poll or rewrite crime gold, and other mods can change the rules.

| A mod that… | Declares | Keeps |
| --- | --- | --- |
| notices crimes of its own (ELAF Crime Report While Lockpicking NM:112271, NPCs React To Necromancy NM:70428) | crimes, and laws that can differ per hold, in place of alarms and crime gold | noticing them, its dialogue, and a report |
| defeats or captures the player (Acheron NM:108159) | a response with outcome `sentencing` | the defeat; it chooses the response |
| sends bounty hunters | a measure, and its own encounter | the hunters, as handler and presenter |
| sells permits | a fact per permit; crimes for acting without one | the sale, and noticing violations |
| takes tolls | a measure | the toll, as handler |
| has its own prison, labor or execution | a punishment, and conversions into it or none | what happens there, as handler |
| stages trials | a presenter for sentencing, modifiers | the scene |

A mod has moved over when it no longer calls the engine's crime functions, and its settings change CnP's rules during play.
