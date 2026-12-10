# Research — Vanilla crime system

> As of 2026-12-07. **[D]** read in the decompiled code of 1.7.104, matched by Address Library ID. **[P]** name and address agree between the 1.6.1170 PDB (Nexus 59818) and
> Address Library. **[E]** read in Skyrim.esm or Dragonborn.esm. **[C]** read in the source named. **[R]** reported elsewhere, not re-checked.
> **[T]** seen in the in-game tests. IDs are for AE.

Sources: CommonLibSSE-NG v16.11.1 · [SkyrimCoop notes](https://github.com/blockheads/SkyrimCoop/blob/HEAD/docs/re/systems/crime.md) ·
[vanilla scripts](https://github.com/digital-apple/TESVScripts) · [UESP](https://en.uesp.net/wiki/Skyrim:Crime) · the game's data files.

**1.6.1170 and 1.7.104.** The code was read in 1.7.104 and compared with 1.6.1170 by the function tables. Of 88,772 functions that both versions share, 97% have the same size. Every function
listed in §2 and [03 §4](../design/03-engine-integration.md#4-hooks) that has a table entry has the same size and the same unwind data (prologue, saved registers, stack use).
Equal size and unwind data make equal code very likely, but don't prove it.

## 1. Data

- Crime types: steal 0, pickpocket 1, trespass 2, attack 3, murder 4, escape 5, werewolf 6. Attack and murder are violent **[D]**.
- `TESFaction`: crime values, jail marker, evidence and belongings chests, jail outfit, crime group **[C]**.
- `PlayerCharacter`: crime gold map with infamy, prison faction, sentence, flags for escaping and going to jail **[C]**.

`Crime`, from its constructor (42502) and users **[D]**:

| Offset | Member | Offset | Member |
| --- | --- | --- | --- |
| 00 | number of witnesses ever | 48 | running number, unique and saved (§9) |
| 04 | type | 4C | flag, read for trespass |
| 08 | victim or target handle | 50, 54 | date; timer value when it happened |
| 0C | criminal handle | 58 | **amount; 0 means not reported yet** |
| 10 | reported after a warning | 60 | crime faction |
| 18, 20 | item (the base form), count | 68 | final: can't be withdrawn |
| 28 | witness handles | 6A | comments made |
| 40 | owner | 6C | lock |

The amount is written by 37679 and, for an owner who isn't found, by the trespass alarm 37427; both keep its low 16 bits. It is read by 37554, 39631
(reports only while it is 0), 41363 and 42509.

## 2. Functions

| Function | AE | |
| --- | --- | --- |
| `SetCrimeGoldValue`, `ModCrimeGoldValue`, `RemoveCrimeGoldValue` | 40638, 40639, 40640 | [P] |
| `GetCrimeGoldValue`, violent, non-violent | 40641, 40642, 40643 | [P] |
| `ClearAllCrimeGold(faction)` | 40653 | [P] |
| `GoToPrison(faction, removeInventory, realJail)` | 40655 | [P] |
| `ServePrisonTime` | 40657 | [P] |
| `PayFine(faction, goToJail, removeStolenItems)` | 40659 | [P] |
| `SetEscaping(flag, escaped)` | 40660 | [P] |
| jail release; clear prison (`Game.ClearPrison`) | 40661; 40709 | [D] |
| confiscate | 16120 | [D] |
| `StealAlarm`, pickpocket, assault, murder, trespass, werewolf alarms | 37422, 37423, 37425–37428 | [P] for 37422, else [D] |
| `ReportCrimeAddBounty`; amount of a crime | 37679; 37680 | [D] |
| `AlertCrimeResponders` | 39695 | [D] |
| `StartAlarm`; end an alarm | 37554; 37474 | [D] |
| `ConfrontAlarmTarget`; `SetDialogueWithPlayer` | 40076; 37200 | [D] |
| arrest on sight | 39748 | [D] |
| attack on sight (`Actor::AttackPlayerOnSight`) | 37566 | [D] |
| faction hostile now; faction is enemy; set enemy | 37429; 24504; 24505 | [D] |
| withdraw crimes; is a crime withdrawn? | 41363; 42509 | [D] |
| a crime's value; violent?; add a crime to `ProcessLists`; find one by type and number | 42513; 42510; 41349; 41359 | [D] |
| save, load a crime; all crimes | 42511, 42512; 41414, 41415 | [D] |
| `TESForm::GetGoldValue` | 14978 | [P] |
| `SetPlayerIsResistingArrestFromMyFaction` | 37430 | [D] |
| bounty event: source, send; jail escape event: source, send | 41061, 41036; 41065, 41040 | [D] |
| events of Fines Paid, Times Jailed, Days Jailed: source, send | 41063, 41038; 41066, 41041; 41062, 41037 | [D] |
| `BGSStoryEventManager::AddEvent`; Story Manager events of paying a fine, the jail, serving time, escaping: constructors; paying a fine's index | 32359; 32308–32311; 380089 | [C]; [D] |
| take gold from an actor (with the player's HUD line) | 37511 | [D] |
| the jail's belongings, lockpick and outfit; skill loss; the skill with the least progress above 0 | 40746; 41568; 41583 | [D] |
| stop combat and alarms on an actor; is an actor in a paired animation (manager 401100) | 41340; 32808 | [D] |
| Papyrus `SendPlayerToJail`'s call of `GoToPrison`, which the game makes later (`SendPlayerToJailFunctor`) | 55790 | [D] |

37474 differs by 6 bytes between the two versions; CnP doesn't hook it.

## 3. From crime to arrest

1. An alarm function finds the owner or witnesses. Detection results up to 2 seconds old count. **[C]**
   A witness in a faction that ignores the crime doesn't report it: the patients of Whiterun's temple, in `WhiterunWounded`, which ignores stealing, trespass
   and pickpocketing, report no theft. **[E] [T]**
2. The first two noticed thefts only lead to a warning. Unnoticed theft only adds to the unwitnessed stolen value. **[C]**
3. A witnessed crime goes through 37679, which fills in the record, adds crime gold, shows the HUD line and, for violent crimes, makes the faction an enemy. Theft, pickpocket,
   assault, murder, trespass and werewolf all do; so do a kept item after a warning (37474) and a late witness (39631). `SetEscaping` adds its own bounty. **[D]**
4. Guards are alerted, or decide when they see the player: **[D]**

| Decision | Function | Rule |
| --- | --- | --- |
| responding to a crime | 39695 | guards within 4000 units in the same crime faction, and others willing to: combat if the player is resisting for that crime, otherwise an alarm. No bounty read |
| arrest on sight | 39748 | not in jail, faction not hostile, and: the faction is an enemy with any bounty, or non-violent gold above 1000, or violent above 999 |
| attack on sight | 37566 | angry; a guard with violent gold above 2999 (the non-violent threshold is 0, which turns it off); for others, the faction is an enemy or the crimes they witnessed add up to 100 |
| faction hostile | 37429 | the enemy flag is fresh and the player resisted within `fResistArrestTimer`, or is fighting a guard |
| reaching the player | 40076 | any alarmed actor; see below |

5. Reaching the player (40076): follows the alarm's target, the process's `target`, when further than 500 units, handles trespass, sends the Story Manager arrest
   event. Then, when the target is the player: no bounty, the alarm ends; a sleeping player is woken; hostile, attack; otherwise the greeting,
   `SetDialogueWithPlayer(true, true)`. If it succeeds, the enemy flag is cleared and combat stopped. If it fails, nothing happens, and the next update tries again.
   Ending an alarm also ends a conversation with that actor. **[D]**
6. A guard of another faction takes a crime over, moving the amount in the record (37554). **[D]**
7. 42509 decides whether a crime is withdrawn: from 1 until `fKillWitnessesTimerSetting` (30, by its name a time) after it, if every witness is dead and none still has the crime
   pending. 41363 then takes the amount off and shows a HUD line. After that time 42509 marks the record final and sends the Story Manager's crime gold event with the amount. **[D]**
8. The assault and murder alarms also make the faction an enemy themselves. **[D]**

**Who reads what [D].** The scan covers direct calls, virtual calls and field offsets; code that reaches the fields another way would be missed.

| State | Readers |
| --- | --- |
| crime gold map | only the player's getters and setters, infamy getters, save and load |
| crime gold | Papyrus, console and condition functions, dialogue text (35305), 39748, 37566, 40076, `PayFine`, `GoToPrison`, `ServePrisonTime` |
| prison faction, sentence | jail and travel functions, `GetDaysInJail`, pickpocketing, lockpicking, 39748 |
| on-sight thresholds | 39748 and 37566 only |
| infamy | condition and Papyrus functions only, which the game's data and scripts don't use |
| bounty event | `BountyToMiscStatHandler`, the bounty statistics. Sent by the setters of crime gold |
| crime gold event | no quest in the game's data |

## 4. The arrest conversation

Quest `DialogueCrimeGuards` (267EB, priority 90, starts with the game) **[E]**. Its lines need `IsGuard` and `GuardDialogueFaction` (2BE3B). The only other record that names it is the quest MS02, for a function. Dragonborn has
`DLC2DialogueCrimeGuards`, which its quest DLC2MQ04 starts again.

| Topic | Conditions |
| --- | --- |
| forced greeting | alarmed, crime gold above 0. One case each for the guard ambush of MS01 and for TG00 |
| blocking hello → "wanted" | not alarmed, crime gold above 0, not in jail; a day since the guard let it go, or crime gold above 100 |
| pay | enough gold. Alarmed: `PlayerPayCrimeGold()`, which also moves the player to the jail; else `(true, false)` |
| jail | per hold: `TGArrestedCheck()`, then `SendPlayerToJail()`. Winterhold keeps the inventory; the Reach calls `SetupCidhnaMine()` |
| resist | `SetPlayerResistingArrest()` |
| bribe | not trespassing, the bribe succeeds (`GetBribeSuccess`), guard not bribed yet; either a guild member below 999 violent and 1000 non-violent, or the Bribery perk, nothing violent and below 1000 |
| persuade | not trespassing, nothing violent, guard not bribed yet; Speech 75 or an Amulet of Articulation |
| influence | Thane's favor unused in that hold, crime gold below 2000: sets crime gold to 0, uses the favor |
| guild payoff | Reach, Rift, Haafingar, Eastmarch, Whiterun, once unlocked: halves the bounty, pays without confiscation |
| never mind | offered when not alarmed and crime gold 100 or less: the guard's `Variable03` is set to tomorrow |
| chasing | the pursue topic (02C15F): four lines a guard shouts while it pursues the player, such as "Stop, in the name of the Jarl!", and four to a criminal nearby while it arrests (`GetArrestingActor`) |

- Bribing and persuading mark the guard as bribed and call `StopCombatAlarm()`. Crime gold stays.
- **Conditions in detail [E].** "Not trespassing" is `IsTrespassing` on the player now, not a trespass on the record. The guild bribe needs crime gold below 999
  violent and 1000 non-violent; the perk bribe needs violent crime gold 0 and non-violent below 1000. Persuasion needs violent crime gold 0, and Speech 75
  (`SpeechHard`) or one of the seven amulets in the form list `TGAmuletofArticulationList` equipped.
- **Guild payoff [E].** Unlocked per hold by a global set to 1 by the guild's quests: `TGCrimeMarkarthTaken`, `TGCrimeRiftenTaken`, `TGCrimeWhiterunTaken`,
  `TGCrimeSolitudeTaken`, `TGCrimeWindhelmTaken`. No line checks membership. The price, `GuildCost`, is half the bounty, rounded down; paying removes the whole bounty
  and pays that half without confiscation and without the trip to the jail.
- **Influence [E].** Per hold and per side: the guard's `CWImperialFaction` or `CWSonsFaction` and the variable `::<Hold><Imp|Sons>GetOutofJail_var` of
  `FavorJarlsMakeFriends`: 1 when the player becomes Thane, 2 once used.
- **Solstheim [E]:** the same lines without influence and guild payoff. **Orc strongholds:** pay, or resist; no jail.
- **MS01's ambush [E][C].** `MS01GuardAmbushQuest` (210CD) has topics of its own. Its guard's forced greeting, in the shrine once MS01 is at stage 90,
  adds 1000 violent crime gold in the Reach. Coming quietly sets stage 100, which sets MS02's stage 5, the jail of its story; refusing sets stage 10, which
  calls `SetPlayerResistingArrest()` on the guard and puts two guards in `PlayerEnemyFaction`. While stage 10 is done and 100 isn't, the Reach's arrest
  lines refuse the fine and the Thane's favor, and its jail line sets stage 100. MS02's stage 5 calls `SendPlayerToJail()`, then sets the ambush's
  stage 100. MS02's two endings, stages 100 and 250, complete it and call `ClearPrison()`; their lines that set the Reach's crime gold to 0 are commented out.
- `GetCrimeGold` is a condition on 41 dialogue lines, 9 Story Manager nodes and 1 quest; `GetAlarmed` on 20 lines.
- **Other callers [C]:** `SendPlayerToJail` in MS02 and WIDeadBody01, `ClearPrison` in MS02, `SetCrimeGold(0)` in quests, `SetPlayerEnemy` in the vampire, werewolf and Dark
  Brotherhood scripts. No vanilla script lowers a bounty partly, except the guild line; mods do. Mods also call `SendPlayerToJail` with `abRealJail` off to release the
  player, and during jail to return them to the cell.
- **Scripts that raise crime gold [C][E]:** `T01QuestScript.StuffHitsTheFan`, which the fragments of Hamal's three lines (`TIF__0006C9EA`,
  `TIF__0006C9EB`, `TIF__000B785F`) call when the priestesses of *The Heart of Dibella* find the player in the Inner Sanctum; Commander Maro's ambush
  scene in *To Kill an Empire* (`SF_DB09MaroAmbushScene_00064269`, Haafingar, 1500); `WIRemoveItem01`'s `TIF__0002C6AA` (10) when the player refuses a
  guard who wants 50 gold for a dropped weapon ("disturbing the Jarl's peace"), which also shows a bounty message; `WIDeadBody01`'s
  `QF_WIDeadBody01_0003833C` (100), started when an NPC of a hold's crime faction dies, when the player refuses a guard's questions over the body, and
  before `SendPlayerToJail` if they come quietly; MS01's ambush (above); and a testing stage of MS02. The Unofficial Skyrim Special Edition Patch changes
  none of these scripts; it edits the lines 6C9EA and 6C9EB and keeps their fragments.
  `WEBountyCollectorScript` takes the bounty it reads, times a modifier, in gold and lowers crime gold by the bounty. Its quest, `WEBountyCollectorQST`,
  starts from the Story Manager's wilderness encounters when a hold's crime gold is at least `WEbountyCollectorCrimeGoldRequirement` (1000), with a
  chance of 25%, and creates the collector at the encounter's center marker.

**Starting and refreshing [D].** `TESNPC::Activate` (24715) tests sleep and combat, but not the alarm, before it starts a conversation. The list of lines is built
again after each answer (35287, 35304), and each line's conditions are checked as it is added (35303). A line is added only when one of its
responses has text (35303, 35254). A line that shares another's reads that line's responses from its plugin, at the file offset kept with it
(`TESTopicInfo` +0x40, 25626), without checking that line's conditions. In game, the offset is 0 for the lines of `WEBountyCollectorQST`, which
hasn't run, so a line that shares one is never added.

## 5. What the engine routines do [D]

Effects on crime state are in bold.

| Routine | Effects |
| --- | --- |
| confiscate | moves owned, non-quest items to a container |
| `PayFine` | reads crime gold once; Story Manager event (the player, the NPC the player talks to, the faction, the gold) and Fines Paid; takes that gold without checking the player has it, **sets the prison faction**, ends sneaking; with `removeStolenItems` and an evidence chest, confiscates; **clears crime gold**; then, with `goToJail`, queues the trip to the release marker and leaves the sentence as it was, else `ClearPrison`; stops combat and alarms |
| `GoToPrison` | during a paired animation, the call is kept and made again from the player's update. Clears escaping, stops combat and alarms, **sets the prison faction**, dispels magic, Story Manager event (the guard, the faction, the location, the gold) and Times Jailed, also without a jail marker. With a jail marker that has a teleport: **sentence** = clamp(gold / `iCrimeDaysInPrisonMod`, 1, `iCrimeMaxNumberofDaysinJail`); with `removeInventory`, moves stolen goods to the evidence chest if the faction has one, stores belongings in the jail's chest, adds a lockpick and dresses the player; queues the trip to the cell. With `realJail` off, all of this runs, then `ClearPrison` |
| `ServePrisonTime` | needs the prison faction. The first call opens the loading menu; the game's idle loop calls it again. Then: Story Manager event (the location, the faction, the gold, the days) and Days Jailed, autosave when `bSaveOnWait` is on, passes the days, skill loss: floor(gold × `fCrimeGoldSkillPenaltyMult`) times, the skill with the least progress above 0 loses its progress; returns belongings, then the release (40661): the trip to the release marker, stops combat, **clears enemy flag, sentence, crime gold and prison faction** |
| `SetEscaping` | not escaped: only sets a flag. Escaped: **adds the escape bounty (non-violent)**, HUD line, Story Manager event, escape event and statistic, **enemy flag** if fighting a guard, **clears prison faction and sentence**. Nothing happens if the faction's escape value is 0. Mods start quests from its Story Manager event. Called by doors (trying, and passing through), lockpicking, 39651 and when alarms stop |
| `ClearPrison` (`Game.ClearPrison`) | **clears enemy flag, sentence, crime gold and prison faction**, and the queued trip. Only `Game.ClearPrison`, `PayFine` and `GoToPrison` call it |

The queued trip goes to the cell if the sentence isn't 0, else to the release marker.

**Jails [E]:** the nine hold factions and Raven Rock's have a jail marker. Winterhold has no chests; the Reach has its own outfit. A few Dark Brotherhood contract
factions have one too. The Imperial, Stormcloak, Orc and guild factions have none. The marker's teleport leads to a hidden door without a name in the jail's
cell (`PrisonMarker`), where `GoToPrison` puts the player; no actor can activate a door without a name (`TESObjectREFR::Activate`, 19796).

## 6. Locations [E]

- In Skyrim.esm 9 of 638 locations name a crime faction: the nine holds. Cities, towns and dungeons are inside them.
- Of 11,187 exterior cells of Tamriel, 930 have a location, and 911 lead to a hold. Of 590 interiors, 548 do. Open wilderness mostly has none.
- Solstheim's locations name no crime faction.

## 7. Numbers

| Setting | Default | Setting | Default |
| --- | --- | --- | --- |
| `iCrimeGoldAttack` | 40 | `iCrimeGoldEscape` | 100 |
| `iCrimeGoldMurder` | 1000 | `fCrimeGoldSteal` | 0.5 |
| `iCrimeGoldPickpocket` | 25 | `iCrimeGoldTrespass` | 5 |
| `iCrimeGoldWerewolf` | 1000 **[E]** | `iCrimeGoldStealHorse` | 100 **[E]** |
| `iCrimeDaysInPrisonMod` | 100 | `iCrimeMaxNumberofDaysinJail` | 7 |

- Holds use the defaults; the Reach has escape 0 and isn't flagged to use the defaults. Winterhold's guards don't attack on sight (its attack-on-sight value is 0).
- A theft is value × count × the faction's multiplier, at least 1 gold when the multiplier isn't 0. A horse's value is `iCrimeGoldStealHorse`, so stealing one costs 50. **[D]**

## 8. Records [E]

**Crime factions [E] [C]:** Skyrim and its DLCs have 74. 26 ignore every crime, among them the Thieves Guild's, the Dark Brotherhood's and its contracts', and
Serana's. Of the other 48, the ones with guards (members of `IsGuardFaction`, 86EEE) are:

| Crime factions | Guards | Crime values | What reads their crime gold |
| --- | --- | --- | --- |
| the nine holds, Raven Rock | 9 to 100 each | arrest, attack on sight (Winterhold's off) | the guards' dialogue (`DialogueCrimeGuards`, `DLC2DialogueCrimeGuards`) and scripts |
| the Orc strongholds | 35 | arrest, attack on sight | `DialogueCrimeOrcs` |
| the Imperial Legion's, the Stormcloaks' | 48 each; 21 and 46 of them in `GuardDialogueFaction` | attack on sight, no arrest; no jail | the guards' dialogue, whose quest needs only `IsGuard` and `GuardDialogueFaction`. A crime in their camps makes their soldiers attack **[R]** |
| the Companions' | 8, without guard dialogue | arrest | `DialogueCompanionsJorrvaskr` and `CompanionsDialogueScript`: after thefts in Jorrvaskr, a member takes the stolen value, or attacks |

The other 34, among them each housecarl's and hireling's, the Khajiit caravans', the Skaal's, the Volkihar's and quests' groups, have no guards, and no
dialogue or script reads their crime gold: they keep crimes against their members from the hold's crime faction.

| Record | ID | Record | ID |
| --- | --- | --- | --- |
| `CrimeFactionWhiterun` | Skyrim.esm 267EA | `CrimeFactionReach` | Skyrim.esm 2816C |
| `CrimeFactionRift` | Skyrim.esm 2816B | `CrimeFactionHjaalmarch` | Skyrim.esm 2816D |
| `CrimeFactionHaafingar` | Skyrim.esm 29DB0 | `CrimeFactionPale` | Skyrim.esm 2816E |
| `CrimeFactionEastmarch` | Skyrim.esm 267E3 | `CrimeFactionWinterhold` | Skyrim.esm 2816F |
| `CrimeFactionFalkreath` | Skyrim.esm 28170 | `DLC2CrimeRavenRockFaction` | Dragonborn.esm 18279 |
| `ThievesGuildFaction` | Skyrim.esm 29DA9 | `Bribery` (perk) | Skyrim.esm 58F72 |
| `TGAmuletofArticulationList` | Skyrim.esm F759C | `FavorJarlsMakeFriends` | Skyrim.esm 87E24 |
| `DialogueCrimeGuards` | Skyrim.esm 267EB | `DLC2DialogueCrimeGuards` | Dragonborn.esm 2C0A5 |

## 9. The report, the withdrawal and the alarms [D]

Signatures as a hook declares them: x64, types as CommonLibSSE-NG names them. Every function named in this section that has a table entry has the
same size and unwind data in 1.6.1170, except 37474 (§2).

| Function | AE | Signature |
| --- | --- | --- |
| `ReportCrimeAddBounty` | 37679 | `void(Actor* a_actor, Crime* a_crime)` |
| amount of a crime | 37680 | `std::uint16_t(Actor* a_actor, PackageNS::CRIME_TYPE a_type, TESFaction* a_faction, std::uint32_t a_value)` |
| withdraw crimes | 41363 | `void(ProcessLists* a_this)` |
| is a crime withdrawn? | 42509 | `bool(Crime* a_crime)` |
| `StealAlarm` **[C]** | 37422 | `void(Actor* a_this, TESObjectREFR* a_ref, TESForm* a_object, std::int32_t a_num, std::int32_t a_total, TESForm* a_owner, bool a_allowWarning)` |
| pickpocket alarm | 37423 | `void(Actor* a_thief, TESObjectREFR* a_target, TESForm* a_object, std::int32_t a_num)` |
| assault alarm | 37425 | `void(Actor* a_victim, Actor* a_attacker, bool, std::int32_t)` |
| murder alarm | 37426 | `void(Actor* a_victim, TESObjectREFR* a_killer)` |
| `TrespassAlarm` **[C]** | 37427 | `void(Actor* a_this, TESObjectREFR* a_ref, TESForm* a_ownership, std::int32_t a_crime)` |
| werewolf alarm | 37428 | `void(Actor* a_witness, Actor* a_werewolf)` |

- `Actor::SendAssaultAlarm` (37424) jumps into 37425 and passes the victim's Aggression as the last argument. 37427 starts a crime when `a_crime` is −1, and
  otherwise goes on with the trespass that has that running number. 37428 acts only when `a_werewolf` is the player.
- 37680 returns the faction's crime value for the type; for theft, `a_value` times the steal multiplier, at least 1 when the multiplier isn't 0. It uses
  `a_actor`'s crime faction when `a_faction` is null. Its callers, 37679 and 37427, keep the low 16 bits.

**The report.** The alarm function creates the record (42502) and, for a crime of the player, adds it to `ProcessLists::globalCrimes[type]` (41349)
before it calls 37679; 37427 can also go on with a trespass already in the list. The end of a steal warning (37474) passes a record from the actor's
`ExtraPlayerCrimeList`; a late witness (39631) passes its `HighProcessData::crimeToReactTo`.

| Crime | `a_actor` | Victim (08) | Owner (40) |
| --- | --- | --- | --- |
| theft | an actor of the owner | `a_ref` | `a_owner` as passed, which can be null |
| pickpocket | the victim | `a_target` | none |
| attack, murder | the victim | the victim | none |
| trespass | an actor of the owner | `a_ref` | none |
| werewolf | `a_witness` | `a_witness` | none |

1. 37679 sets the crime faction (60): the record's own, which the alarm sets and a guard among the witnesses can change; otherwise `a_actor`'s; otherwise one
   found through `a_actor`'s owner (20194). Without one it returns and changes nothing.
2. Only when the criminal (0C) is the player: amount = 37680(`a_actor`, type, faction, 42513 of the record), written to 58. Then the player's
   `ModCrimeGoldValue` (vtable 0x5B0, 40639), an enemy faction for attack and murder (42510), and, if the amount isn't 0, the HUD line
   "amount `sAddCrimeGold` faction" through `DebugNotification` (52933).

After the call, the record passed in holds the faction and the amount. 37679 can run more than once for a record: 39631 calls it while the amount is 0, and
37474 checks only the flag at 10, which it sets after the call.

**A theft's value (42513):** no item, 0; a horse (the item is an NPC), `iCrimeGoldStealHorse`; otherwise `TESForm::GetGoldValue` (14978) of the item times
the count. 14978 reads the base form only: its `TESValueForm` value, or a magic item's cost. The record keeps the base form and the count, nothing of the stolen
object's extra data such as an enchantment or tempering. 37679 receives no total; it computes the value when it reports. `StealAlarm` without an object stores
`a_total` as the count. CommonLibSSE-NG's `TESForm::GetGoldValue` is its own, through `InventoryEntryData::GetValue` **[C]**.

**The withdrawal.** 41363 calls 42509 on each record of `globalCrimes`; nothing else calls 42509. For each record that 42509 accepts, 41363 calls the
criminal's `RemoveCrimeGoldValue` (vtable 0x5B8, 40640) with minus the amount if the record has a faction, unlinks the witnesses (42508), takes the record out
of the list, destroys it (42503) and frees it. A record for which 42509 returned true is gone when 41363 returns, and 41363 removes no other. It then shows
one HUD line, "`sWitnessKilled` sum `sRemoveCrimeGold` faction", for the amounts of the records that had witnesses and of attacks. 42509 also marks records
final and sends the crime gold event (§3).

**Identity.** The engine deletes records elsewhere too: 41332 those whose criminal or victim is a given reference, 41417 all of them, resetting the
counter, and 39673, 40590 and 41288, which weren't read. Loading a save creates new records (41415). A record's running number (48) identifies it across
these: one counter at `ProcessLists` 0x18 numbers every record, the save keeps the counter and each number (41414, 42511), and the engine finds a record
by type and number (41359).

## 10. Signatures of the crime functions [D]

Signatures as a hook declares them, as in §9. Each has the same size and unwind data in 1.6.1170.

| Function | AE | Signature |
| --- | --- | --- |
| `SetCrimeGoldValue` | 40638 | `void(PlayerCharacter* a_this, TESFaction* a_faction, bool a_violent, std::uint32_t a_amount)` |
| `ModCrimeGoldValue` | 40639 | `std::int32_t(PlayerCharacter* a_this, TESFaction* a_faction, bool a_violent, std::int32_t a_amount)`, the new value; CommonLibSSE-NG declares it `void` |
| `RemoveCrimeGoldValue` | 40640 | `void(PlayerCharacter* a_this, TESFaction* a_faction, bool a_violent, std::int32_t a_amount)` |
| `GetCrimeGoldValue`, violent, non-violent | 40641, 40642, 40643 | `std::uint32_t(const PlayerCharacter* a_this, const TESFaction* a_faction)` |
| `ClearAllCrimeGold` | 40653 | `void(PlayerCharacter* a_this, TESFaction* a_faction)` |
| arrest on sight | 39748 | `bool(Actor* a_guard, Actor* a_target)`; false unless `a_target` is the player |
| attack on sight | 37566 | `bool(Actor* a_this)` |
| faction hostile now | 37429 | `bool(Actor* a_this)` |
| set enemy | 24505 | `void(TESFaction* a_this, bool a_enemy)` |
| `SetPlayerIsResistingArrestFromMyFaction` | 37430 | `void(Actor* a_this, bool a_resisting, TESFaction* a_faction)`; `a_this` isn't used |
| `StartAlarm` | 37554 | `void(Actor* a_actor, Crime* a_crime, std::int32_t, bool, TESObjectREFR*)`; the one caller that keeps a result (39359) drops it |
| `ConfrontAlarmTarget` | 40076 | `void(AIProcess* a_this, Actor* a_actor)`, `a_actor` the alarmed actor, whose process `a_this` is; its target is `a_this->target` |
| `DebugNotification` **[C]** | 52933 | `void(const char* a_text, const char* a_sound, bool a_cancelIfQueued)` |
| `NativeFunctionBase::Call` **[C]** | 104651 | `CallResult(NativeFunctionBase* a_this, const BSTSmartPointer<Stack>& a_stack, ErrorLogger*, Internal::VirtualMachine*, bool)` |

- **Crime gold:** no code calls 40638 or 40653 directly; they are reached through the player's vtable, as 40639 reaches 40638.
- **Enemy flags:** the engine's code makes a faction an enemy, or not, only through 24505: the alarms 37425 and 37426, the report 37679, 40076, the
  yield 37681, the jail's functions, and the destructor of a crime (42503), which clears the flag when no other crime of the faction is left. 24504
  reads the flag and expires it.
- **Resisting:** 37430 is called by the Papyrus function, console and condition functions, a `BSTaskPool` task (36991) and the engine's yield to guards
  (40590), which calls it and 37681 only while 37429 is true.
- **HUD lines:** 37679 and 41363 each call 52933 once, for their bounty lines; many others call it.
- **Guards:** 37917 marks an actor as a guard (`Actor::IsGuard`) when it is in the guard faction, a default object, and has a crime faction. 37554 and
  39695 read the mark.
- **Papyrus:** 104651 runs every native function the virtual machine calls. The stack's top frame is the native function's, and the frame before it is
  its caller's, if a script called it.
