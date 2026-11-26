# 07 — Compatibility

How mods that touch crime work with CnP, Guard Conversation and the Vanilla law file. Mods named here are examples; `NM:n` is a Skyrim SE Nexus ID. What CnP does
with each engine call is in [03 §3](03-engine-integration.md#3-takeover).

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
| edited crime values | Vinis Crime Gold (NM:2714) | fines in the Vanilla law file follow |
| edited jail data | | the engine's jail uses it |
| bribe settings | Sensible Bribes (NM:55450) | Guard Conversation's bribe uses the engine's price, which follows |
| alarm distance settings | Realistic AI Detection (NM:2345), USMP | bystanders are alarmed at those distances; which NPCs come for you is the law's |
| factions that ignore crimes | NARC Remade (NM:17946) | the engine doesn't report, so CnP isn't told |
| new crime factions | Travellers of Skyrim | covered by the `*` jurisdiction |
| new guards in a crime faction | | picked by enforcement rules with `"who": "guards"`, like the game's own |

**Arrest lines.** Guard Conversation replaces the game's arrest conversation, so lines added to the game's don't appear. The fixes of USSEP and USMP are in its
lines. A mod's line becomes a response added to `guards:arrest`, with a topic injected with Dynamic Dialogue Replacer.

**Not compatible:** mods that hook the same engine functions, such as No Crime Teleport RE (NM:71691) and PlayerPayCrimeGold Tweak (NM:76493). What they do
becomes part of the law.

## 2. Replaced by law files

A law file merged into Vanilla does what these mods do, without a script or a DLL. Each is an example law file, shipped as a separate mod
([02 §2](02-architecture.md#2-what-ships)). What the player could adjust in the original mod is part of the law, in CnP's menu.

| Mod | What it does | In the law | Example law file | Differences |
| --- | --- | --- | --- | --- |
| Vinis Crime Gold (NM:2714) | edited records with higher bounties | amounts in the statutes | `example-fines` | none |
| Wergild Depreciation (NM:11452) | bounties fade per hold, only in exile, with allied holds sharing | `forget` per crime and jurisdiction, `while` away, and `share` | `example-forgetting` | what is forgotten stays forgotten |
| Zero Bounty Hostility Fix (NM:95989) | a DLL that ends hostility without a bounty | none needed; guards attack over a crime only in an encounter | — | none |

## 3. Building on CnP

A mod that brings its own crime system keeps its content and moves its decisions into the player's law. No script has to poll or rewrite crime gold, and the player
decides how its crimes, NPCs, encounters and punishments fit with everything else.

| A mod that… | Provides | Adds to the law | Keeps |
| --- | --- | --- | --- |
| notices crimes of its own (ELAF Crime Report While Lockpicking NM:112271, NPCs React To Necromancy NM:70428) | crimes, in place of alarms and crime gold | statutes for them, which can differ per hold | noticing them, its dialogue, and a report |
| defeats or captures the player (Acheron NM:108159) | a call when an NPC has defeated the player: the player submits to that NPC ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)) | — | the defeat, in an encounter or outside one |
| sends bounty hunters | its hunters, as NPCs | enforcement rules that make its hunters start an encounter, the guards' arrest or another mod's | the hunters, spawned while an enforcement rule asks for them |
| adds NPCs who arrest like guards | the NPCs | enforcement rules that make them start the guards' arrest | the NPCs |
| adds a scene for being caught | an encounter | enforcement rules that say which NPCs start it; its responses | the scene |
| adds a way out of an arrest, such as a duel | a response added to an encounter, with its line | the response, and when it can be used | the duel |
| sells permits | crimes for acting without one | statutes that read a fact per permit | the sale, and noticing violations |
| takes tolls | an encounter for the toll; collectors, if it has its own | enforcement rules that say which NPCs start it | the toll scene |
| has its own prison, labor or execution | a punishment | statutes that impose it; conversions into it, or none | what happens there, as handler |
| stages trials | a presenter | its presenter for a jurisdiction; modifiers | the scene |

A mod has moved over when it doesn't call the engine's crime functions, and what it decides about crime is in the player's law, where the player can change it.
