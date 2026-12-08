# 07 — Compatibility

How mods that touch crime work with CnP and the CnP Starter Pack ([03 §5](03-engine-integration.md#5-the-original-game)). Mods named here are examples; `NM:n` is a Skyrim SE Nexus ID. What CnP does with each engine call is in
[03 §3](03-engine-integration.md#3-takeover).

## 1. Mods that use the engine's crime system

| Way of touching crime | Example | With CnP |
| --- | --- | --- |
| sets, raises or lowers crime gold | Missives (NM:17576), Face Sculptor Expanded (NM:110116) | setting it to 0 pardons the faction's jurisdiction; other changes do nothing: no charge, and no pardon. A patch reports or pardons |
| `SetPlayerEnemy` | Scion (NM:41639), Manbeast (NM:44746) | the faction is an enemy, as in the original game |
| `SendAssaultAlarm`, `SendTrespassAlarm` | Simple Hunting Overhaul (NM:95943), Campfire (NM:667) | the crime the engine reports for that alarm, which Vanilla Reports reports |
| `SendPlayerToJail` | New Beginnings (NM:4939) | the engine's jail, as in the original game: serving it leaves everything due in CnP, and an escape from it is reported. Without a real jail, it releases the player and CnP pardons the faction's jurisdiction ([03 §3.4](03-engine-integration.md#34-calls-from-scripts)) |
| `PlayerPayCrimeGold` | | nothing. A patch has the player submit, and the law decides the sentence |
| `Game.ClearPrison` | Cutting Room Floor | as in the original game, and CnP pardons the faction's jurisdiction and clears its punishments due ([03 §3.4](03-engine-integration.md#34-calls-from-scripts)) |
| `GetCrimeGold` in scripts or conditions | AJO Jobs Overhaul (NM:109363) | whether the player is wanted ([03 §3.3](03-engine-integration.md#33-crime-gold-is-an-answer)). A mod that decides from the amount needs a patch that moves the decision into the law |
| Story Manager jail and escape events | USSEP | sent as in the original game |
| edited jail data | | `cnp:jail` uses the jail markers, chests and outfits |
| bribe settings | Sensible Bribes (NM:55450) | don't apply: the bribe's price is the law's `price` of `guards:bribe` |
| alarm distance settings | Realistic AI Detection (NM:2345), USMP | bystanders and guards are alarmed at those distances; who arrests the player is the law's |
| factions that ignore crimes | NARC Remade (NM:17946) | the engine doesn't report, so Vanilla Reports doesn't either |
| changes who counts as a witness or who reports | Critters Ain't Snitches (NM:15134), Logical Crime Report (NM:45325) | Vanilla Reports reports what the engine reports ([03 §5.3](03-engine-integration.md#53-vanilla-reports)) |
| shows which witnesses have reported | Witness Indicator (NM:177592) | works: it shows the engine's own state, and Vanilla Reports pardons what the engine withdraws |
| holds back the engine's own report, such as until a witness reaches a guard | | Vanilla Reports reports when the engine's report runs |
| holds a bounty or moves crime gold itself, with witnesses of its own | Living Reputation (NM:198143), Witness - For the Prosecution (NM:192599) | its crime gold changes do nothing. Patched, it reports crimes of its own through CnP, and the law turns off Vanilla Reports' ([03 §5.3](03-engine-integration.md#53-vanilla-reports)); its rules belong in the law |
| new crime factions | Travellers of Skyrim | covered by a jurisdiction without `faction`, such as the Vanilla law's |
| new guards in a crime faction | | picked by enforcement rules for that faction's guards, like the game's own |
| a DLL that ends hostility without a bounty | Zero Bounty Hostility Fix (NM:95989) | works as in the original game, with CnP's answer as the bounty ([03 §3.3](03-engine-integration.md#33-crime-gold-is-an-answer)) |

**Arrest lines.** Vanilla Guard Scenes replaces the game's arrest conversation, so lines that mods add to the game's arrest conversation don't appear. The
fixes of USSEP and USMP are in its lines.

**The original game's scripts:** the Starter Pack's versions of the scripts that add a bounty ([03 §5.3](03-engine-integration.md#53-vanilla-reports))
are the original scripts with a report added, and Vanilla Guard Scenes' version of `WIDeadBody01`'s quest script also carries the unofficial patches'
fixes, as its lines do. The Unofficial Skyrim Special Edition Patch replaces none of these scripts. A mod that replaces one of them conflicts with it: the
one that wins in the load order is used, and a patch adds the report to the other.

**Patches** call CnP's API; CnP's log lists the calls that need one ([02 §11](02-architecture.md#11-diagnostics)).

**Not compatible:** mods that change what the engine functions CnP takes over do ([03 §4](03-engine-integration.md#4-hooks)), such as No Crime Teleport RE
(NM:71691) and PlayerPayCrimeGold Tweak (NM:76493), which hook `PayFine`. With Vanilla Guard Scenes, the move after paying is its param `moveAfterPaying`,
in the law.

## 2. Replaced by law files

For each of these mods, a law file merged into Vanilla does what the mod does, without a script or a DLL. The law files are examples, each shipped as
a separate mod ([02 §2](02-architecture.md#2-what-ships)). The mod's own settings become values in the law, which the player sets in CnP's menu.

| Mod | What it does | In the law | Example law file | Differences |
| --- | --- | --- | --- | --- |
| Vinis Crime Gold (NM:2714) | edited records with higher bounties | fines in the statutes | `example-fines` | none |
| Wergild Depreciation (NM:11452) | bounties fade per hold, only in exile, with allied holds sharing | `forget` per crime and jurisdiction, `while` away, and `share` | `example-forgetting` | an incident is forgotten whole, not reduced over time; what is forgotten stays forgotten |

## 3. Building on CnP

A mod that brings its own crime system keeps its content and moves its decisions into the player's law, where the player
decides how its crimes, NPCs, encounters and punishments fit with everything else.

| A mod that… | Provides | Adds to the law | Keeps |
| --- | --- | --- | --- |
| notices crimes of its own (ELAF Crime Report While Lockpicking NM:112271, NPCs React To Necromancy NM:70428) | crime definitions | statutes for them, which can differ per hold | noticing them, its dialogue, and reporting them |
| decides whether and when the engine's crimes are reported, such as witnesses who must reach a guard first | crime definitions of its own for the engine's crimes, and their reports ([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions)) | Vanilla Reports' crimes turned off ([04 §4.1](04-definitions-and-the-law.md#41-crimes-and-statutes)), and statutes for its own | its witnesses, and what stops them |
| defeats or captures the player (Acheron NM:108159) | a call when an NPC has defeated the player: the player submits to that NPC ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)) | — | the defeat, in an encounter or outside one |
| sends bounty hunters | its hunters, as NPCs | enforcement rules that make its hunters start an encounter, the guards' arrest or another mod's | the hunters, spawned while an enforcement rule asks for them |
| adds NPCs who arrest like guards | the NPCs | enforcement rules that make them start the guards' arrest | the NPCs |
| adds a scene for being caught | an encounter | enforcement rules that say which NPCs start it; when its responses can be used | the scene |
| adds a way out of an arrest, such as a duel | an encounter of its own, with the duel among its responses | enforcement rules that start it, with a lower `order` than the guards' arrest; when each response can be used | the encounter and the duel |
| sells permits | crimes for acting without one | statutes that read a global variable per permit | the sale, and noticing violations |
| takes tolls | a crime for passing without paying, which it reports; an encounter for the toll; collectors, if it has its own | statutes for the crime; enforcement rules that make collectors start the toll encounter for it | the toll scene |
| has its own prison, labor or execution | a punishment | statutes that impose it; conversions into it, if any | carrying it out, as its handler |
| stages trials | a presenter | its presenter for a jurisdiction; modifiers | the scene |

A mod has moved over when it doesn't call the engine's crime functions, and what it decides about crime is in the player's law, where the player can change it.
