# 03 — Engine Takeover & the Original Game
Read from the engine's code and data ([research](../research/vanilla-crime-system.md)). † marks what still needs a [test in game](#7-tests-in-game). Numbers in
parentheses are Address Library IDs for AE.

## 1. Goals

1. From the report on, all crime state is in CnP. Nothing CnP decides goes through the original system. Whether and when a crime is reported is the
   reporter's (§3.1).
2. Reading crime gold tells whether the player is wanted, as CnP says. CnP never acts through crime gold.
3. The original game's crime content works with CnP and the CnP Starter Pack, whose three parts are *Vanilla Reports*, *Vanilla Scenes* and
   *Vanilla Law* (§5). Mods that touch crime use CnP's API (§3.4).
4. CnP can be added to a save and removed from one.
5. Records that other mods edit stay untouched. Of the original game's scripts, the Starter Pack ships versions of those that add a bounty for a crime
   (§5.2, §5.3).

## 2. How the original game works

```mermaid
flowchart TB
    A[Alarm function of the crime] -->|witnessed| R[ReportCrimeAddBounty]
    R --> G[(Crime gold)]
    S[Scripts] --> G
    A --> N[Guards nearby are alerted]
    G --> Q[Arrest on sight<br/>Attack on sight]
    N --> C[Guard reaches the player]
    Q --> C
    C -->|no bounty| E[Alarm ends]
    C -->|hostile| H[Attack]
    C -->|otherwise| F[Greeting:<br/>pay, jail, resist, bribe, persuade, guild]
```

- Every crime goes through `ReportCrimeAddBounty`, except escaping from jail, which adds its own bounty.
- Crime gold is read and written only through the player character's own functions.
- Each guard decision is a function of its own.
- The arrest conversation is dialogue whose conditions read crime gold. Solstheim has its own.

## 3. Takeover

| The engine's part | With CnP | § |
| --- | --- | --- |
| detects crimes and reports them | as in the original game. A reporter reports them to CnP: Vanilla Reports, or a mod that replaces it | 3.1, [5.3](#53-vanilla-reports) |
| alarms, chases and fights over a crime, guards included | as in the original game | 3.2 |
| a guard arrests the player: an alarmed one reaches them, or one arrests on sight | CnP begins the encounter that the law's enforcement rules give that guard; the engine's arrest doesn't run | 3.2 |
| reading crime gold | an answer CnP gives | 3.3 |
| crime functions called by scripts | clearing a faction's crime gold, or the prison, pardons its jurisdiction; other changes to crime gold, and paying it, do nothing; a jail that a script starts runs as in the original game and settles nothing in CnP | 3.4 |
| writes crime gold and shows bounty lines on the HUD in its own crime code, its report and withdrawal included | its crime gold writes are ignored, and the lines are hidden | 3.4 |
| fine, confiscation, jail | punishments that the built-in handlers carry out; `cnp:jail` runs the engine's jail | 3.5 |
| the arrest greeting and conversation | never reached. An encounter's enforcer alias brings the NPC and greets | 3.6, [5.2](#52-vanilla-scenes) |

### 3.1 A reporter reports crimes

The engine detects crimes as in the original game: its alarm functions find witnesses and give warnings, and where they would add a bounty, its report
(`ReportCrimeAddBounty`) keeps a `Crime` entry for witnesses, warnings, anger and stolen marks. The engine withdraws a crime whose witnesses all die soon
after it.

Whether and when a crime is reported to CnP is the reporter's: a mod that reports it through CnP's API (`Report` and `BeginReport` in
[05 §2](05-extension-api.md#2-papyrus), `Report` in [05 §5](05-extension-api.md#5-c)). Any mod can report a crime that is registered
([01 §3](01-concepts.md#3-crimes-statutes-and-charges)), whichever mod defines it. Vanilla Reports defines the engine's crimes and reports them as the
original game does; a mod that decides otherwise reports crimes of its own, and the law turns off Vanilla Reports' (§5.3).

### 3.2 Guards arrest through CnP

The engine alarms, chases and fights as in the original game: guards and others who respond to a crime are alarmed and come (39695), a victim fights
back, and guards help those they defend. Its guards decide from crime gold, which gives CnP's answer (§3.3), whether to arrest or attack on sight
(39748, 37566), and factions become enemies and hostile as in the original game. Where the engine would arrest the player, CnP begins an
encounter:

| The engine would arrest | With CnP |
| --- | --- |
| an alarmed actor reaches the player, who is wanted by its crime faction and not hostile, to greet them (40076) | CnP asks for an encounter with that actor (`RequestEncounter`), and the alarm ends without the greeting |
| a guard may arrest on sight (39748) | CnP asks for an encounter with that guard, and answers the engine no |

- **Which encounter:** the one of the first enforcement rule that applies and whose `who` matches that NPC ([04 §4.3](04-definitions-and-the-law.md#43-enforcement)).
  Without one, the NPC doesn't arrest.
- **Guards as enforcers:** CnP also begins encounters itself, by the enforcement rules, with a loaded NPC that a rule's `who` matches
  ([04 §4.3](04-definitions-and-the-law.md#43-enforcement)), such as a guard nearby after a crime no guard saw: the engine arrests on sight only while
  the faction is an enemy or above bounty thresholds that CnP's answer doesn't reach. An enforcement rule picks guards by their crime faction and the
  condition `IsGuard` (§5.1). NPCs that aren't there, such as hunters, are a mod's to spawn ([01 §4](01-concepts.md#4-enforcement)).
- **Fights** are the engine's: a guard whom the player attacks fights back, an owner fights a thief, and guards help a victim who fights back †. An
  attack is reported like any crime, and the enforcement rules decide what follows. When the player yields to a guard, Vanilla Scenes says that
  the player submits to the guard (§5.2).
- **Defeat:** in the original game the player dies. A defeat mod has the player submit to the NPC who won ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)).

### 3.3 Crime gold is an answer

Where scripts, conditions, dialogue text and the journal read a faction's crime gold, they get whether the player is wanted there: whether that
faction's jurisdiction has charges or punishments due. Crime gold is its two parts together:

| Part | Is |
| --- | --- |
| violent | 1 while the jurisdiction has a charge tagged `violent`, otherwise 0 |
| non-violent | 1 while it has other charges or punishments due, otherwise 0 |

While a report waits for CnP to record it, a jurisdiction that would read 0 reads 1 non-violent, so that it reads as wanted at once ([02 §7](02-architecture.md#7-threading));
what the report adds is known once it is recorded. Crime gold is 0 for a crime faction that the law gives no jurisdiction.

What the player must pay or serve is in the sentence, which the presenter shows in custody ([05 §2](05-extension-api.md#2-papyrus)). Mods made for CnP
read the charges and the open incidents (`GetCharges`, `GetIncidents`). A script that clears crime gold pardons the jurisdiction; its other changes do nothing (§3.4).

### 3.4 Calls from scripts

Charges and punishments are CnP's: a script that clears a faction's crime gold, setting it to 0 or clearing the prison, pardons that jurisdiction, and its
other changes to crime gold, and its payment, do nothing. A jail that a script starts is the engine's, as in the original game, and serving it settles nothing in CnP. CnP's
jail punishments run the engine's jail too, and serving one ends that punishment. Mods that touch crime use CnP's API ([05](05-extension-api.md)): they report a crime and
have the player submit (`SubmitTo`), and the law decides the sentence. For the original game's scripts, the Starter Pack's versions of them do: Vanilla
Reports' report the crimes they add a bounty for (§5.3), and Vanilla Scenes' version of `WIDeadBody01`'s also has the player submit (§5.2). CnP's
log lists each call it ignores, except those of the engine's crime code, with the script or plugin that made it; for a call that the game runs later,
such as `SendPlayerToJail`'s, it names the game function that runs it.

| A script calls | With CnP |
| --- | --- |
| a function that clears a faction's crime gold: `SetCrimeGold(0)` or `SetCrimeGoldViolent(0)`, each of which clears a part; `Game.ClearPrison`, which ends the engine's jail where the player is; `GoToPrison` without a real jail (`SendPlayerToJail` with `abRealJail` false), which releases the player | CnP pardons the faction's jurisdiction and clears its punishments due, a running jail punishment included. The jail's functions run as in the original game |
| a function that sets crime gold to another amount, or raises or lowers it | nothing in CnP. Where a script of the original game raises it for a crime, the Starter Pack's version of the script reports that crime (§5.3). Reading crime gold gives CnP's answer (§3.3) |
| `PayFine` (Papyrus `PlayerPayCrimeGold`) | nothing |
| `GoToPrison` (Papyrus `SendPlayerToJail`) | runs as in the original game: the engine's jail, for the days it works out from crime gold. During a jail punishment of `cnp:jail`, it does nothing |
| `ServePrisonTime` (`Game.ServeTime`) | runs as in the original game and settles nothing in CnP. During a jail punishment of `cnp:jail`, it serves that punishment (§3.5) |

- **A jail that a script starts,** such as Cidhna Mine's in its story or a mod's start in jail, is the engine's: serving it leaves everything due in CnP,
  and a script that frees the player with `Game.ClearPrison` pardons the jurisdiction, as above. Enforcement waits while the player is in it
  ([01 §4](01-concepts.md#4-enforcement)), and an escape from it is reported as from any jail (§3.5).
- The engine's own crime code, its report and withdrawal included, also writes crime gold and shows bounty lines on the HUD. Its crime gold writes are
  ignored, and CnP hides the lines; the line shown is Vanilla Scenes' (§5.2).
- Infamy isn't counted.

### 3.5 Built-in handlers for punishments

The built-in handlers do what the original game's fine, confiscation and jail do, with the punishment's own values: where the original reads crime gold for
an amount, the handler sets the punishment's. `cnp:fine` does what the engine's payment (`PayFine`) does with the gold it reads, `cnp:confiscation` runs the
routine that moves stolen goods, and `cnp:jail` runs the engine's jail (`GoToPrison`) and sets the sentence to the punishment's `days`. While the player
serves it, the punishment's `skillLoss` replaces the skill loss the engine works out from crime gold (§4). The Story Manager events of the jail and of
serving time carry crime gold, which is CnP's answer (§3.3).

| Handler | What it does |
| --- | --- |
| `cnp:fine` | fails if the player can't pay. Otherwise it takes the gold, with the engine's HUD line, sends the engine's Story Manager event with the gold, counts it in Fines Paid, and stops combat and alarms |
| `cnp:confiscation` | moves stolen goods to the evidence chest |
| `cnp:jail` | sends the player to the faction's jail for the punishment's `days`. The engine stops combat and alarms, dispels magic, sends its Story Manager event, counts Times Jailed and moves the player to the cell; unless `keepBelongings`, it stores their belongings in the jail's chest and puts on the jail outfit. Stolen goods stay with the belongings: taking them is `cnp:confiscation`'s |
| | when the player serves the time (`ServePrisonTime`), the engine passes the days, sends its Story Manager event, counts Days Jailed, gives belongings back, and moves the player to the release marker. It takes the progress of a skill `skillLoss` times, the least progress first |

- **The engine's jail acts for the punishment.** `GetDaysInJail`, pickpocketing, lockpicking and travel read it as in the original game.
  - **Serving:** the player serves the time by sleeping in the cell (`Game.ServeTime()`). When the engine releases them, that punishment is done and
    nothing else is settled; CnP goes on with the next one.
  - **Escaping:** the punishment fails when the player escapes (below).
  - **Clearing:** when a mod clears the punishment (`ClearPunishmentsDue`), CnP ends the engine's jail where the player is, and their belongings stay in
    the jail's chest.
- **An escape from the engine's jail,** whoever started the jail, is reported as `skyrim:jail_escape` to the prison faction's jurisdiction when the engine
  finds it (`SetEscaping`). The engine sends its escape events, and the bounty it adds is ignored.
- `cnp:jail` needs the faction's jail marker, which the nine holds and Raven Rock have. Without one, it fails. During a paired animation, such as a
  kill move, it waits until the animation ends, as the original jail does.

### 3.6 Beginning an encounter

CnP chooses the NPC by the enforcement rules
([04 §4.3](04-definitions-and-the-law.md#43-enforcement)); the encounter's quest does the rest.

- **The enforcer alias:** an encounter names a reference alias on its quest ([04 §3.2](04-definitions-and-the-law.md#32-encounters)). CnP begins the
  encounter by filling it with the chosen NPC (`ForceRefTo`), and clears it when the encounter ends. The mod puts everything on the alias: the packages that
  bring the enforcer to the player and greet, dialogue conditions (`GetIsAliasRef`), scripts.
- **Timeout:** CnP cancels the encounter when the time its definition gives runs out ([01 §5](01-concepts.md#5-encounters)).
- **Submitting:** CnP clears the encounter's alias and fills the presenter's with the NPC submitted to, in one step ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)).
- **Other quests:** if another quest holds the NPC in an alias with packages, the quest with the higher priority wins. An encounter's quest needs a high
  priority.
- **Waiting:** CnP fills the alias once it is free and enforcement isn't waiting ([01 §4](01-concepts.md#4-enforcement)), if the enforcement rule still applies.

## 4. Hooks

Microsoft Detours on the functions themselves. Thread-local markers tell apart CnP's own calls, calls from the engine's crime code (H1, H2, H6, H7, H10) and
calls from others; while the Papyrus virtual machine calls a native function (104651), a marker names it and the script that called it, for the log. In
[shadow mode](02-architecture.md#11-diagnostics), every hook runs the original function.

| ID | Function | AE | Taken over as | From |
| --- | --- | --- | --- | --- |
| H1 | alarm functions, `StartAlarm` | 37422, 37423, 37425–37428; 37554 | run for detection; mark crime code | M2 |
| H2 | `ReportCrimeAddBounty` | 37679 | runs; marks crime code and its bounty line. Vanilla Reports hooks it too (§5.3) | M2 |
| H3 | `Set`/`Mod`/`RemoveCrimeGoldValue`, `ClearAllCrimeGold` | 40638–40640, 40653 | ignored. A script's `SetCrimeGold(0)` or `SetCrimeGoldViolent(0)` pardons the faction's jurisdiction and clears its punishments due (§3.4) | M3 |
| H4 | `GetCrimeGoldValue`, violent, non-violent | 40641–40643 | question | M3 |
| H5 | arrest on sight | 39748 | runs; when it says yes, CnP asks for an encounter with the guard (§3.2) and answers no | M3 |
| H6 | withdraw crimes | 41363 | runs; marks crime code and its bounty line. Vanilla Reports hooks the check it makes (§5.3) | M3 |
| H7 | `ConfrontAlarmTarget` | 40076 | runs; marks crime code. Where it would greet a wanted player who isn't hostile, CnP asks for an encounter with the actor, and H4 answers 0, so the alarm ends before the greeting (37200, not hooked) | M3 |
| H8 | `PayFine`, `GoToPrison` | 40659, 40655 | `PayFine` does nothing. `GoToPrison` runs, except a script's during a jail punishment of `cnp:jail`, which does nothing; without a real jail it ends in `ClearPrison` (H11) | M4 |
| H9 | `ServePrisonTime`, its skill loss | 40657, 41568 | run. During a jail punishment of `cnp:jail`, the skill loss takes the punishment's `skillLoss`, and when the engine releases the player, that punishment is done | M4 |
| H10 | `SetEscaping` | 40660 | runs; marks crime code and its bounty line. An escape is reported, and during a jail punishment of `cnp:jail` fails it | M4 |
| H11 | `ClearPrison` | 40709 | runs. A call that isn't CnP's, from `Game.ClearPrison` or a jail without a real jail, pardons the prison faction's jurisdiction and clears its punishments due | M4 |
| H12 | `DebugNotification` | 52933 | the bounty lines of H2, H6 and H10 aren't shown | M3 |

| CnP also uses | AE | For |
| --- | --- | --- |
| taking gold, with its HUD line; the Story Manager event of paying a fine, by its index; the source of the event Fines Paid counts; stopping combat and alarms | 37511; 380089; 41063; 41340 | `cnp:fine` |
| confiscate | 16120 | `cnp:confiscation` |
| `GoToPrison`; whether the player is in a paired animation | 40655; 32808 | `cnp:jail` |
| `ClearPrison` | 40709 | a cleared jail punishment of `cnp:jail` |
| Papyrus virtual machine | — | events to quests (`SendEvent`), CnP's Story Manager events (`Keyword.SendStoryEvent`) † |
| `TESFormDeleteEvent` | — | a form created in play names none from its deletion on ([02 §8](02-architecture.md#8-saves)) |

These functions were read in 1.7.104. In 1.6.1170 they have the same size and the same unwind data.

## 5. The original game

Four parts reproduce it: CnP's built-in definitions and handlers, and the three parts of the CnP Starter Pack, which come in CnP's download.
[02 §2](02-architecture.md#2-what-ships) says what ships where.

| Part | Kind | Holds |
| --- | --- | --- |
| CnP's built-in definitions and handlers | what the engine provides | the punishments `skyrim:fine`, `skyrim:confiscation` and `skyrim:jail`, and the crime `skyrim:jail_escape`, which CnP reports for an escape from the engine's jail ([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions)) |
| Vanilla Reports | content | the engine's crimes, and those the original game's scripts add a bounty for, reported as the original game does, with versions of those scripts (§5.3) |
| Vanilla Scenes | content | the encounter `guards:arrest`, with the original responses, and the presenter `guards:conversation`, both in a conversation with the enforcer; the encounter `guards:attack`; a Reach guard for Cidhna Mine's frame; its version of `WIDeadBody01`'s script; the Companions' encounter `companions:confront` and presenter `companions:payment`, in a conversation with a member of their Circle; the bounty collector and his encounter `collector:demand` (§5.2) |
| Vanilla Law | config | the law file *Vanilla*: the original game's values and options, for the player to import (§5.1). Once imported, it names Vanilla Reports' crimes and Vanilla Scenes' definitions, so without one of them it doesn't resolve, and CnP stops at load and lists what is missing ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)) |

### 5.1 The Vanilla law file

Vanilla Law installs [Vanilla.json](../../mods/VanillaLaw/SKSE/Plugins/CrimeAndPunishment/Laws/Vanilla.json), and the player imports it
([04 §5.3](04-definitions-and-the-law.md#53-law-files)). It holds the original game's values ([research §7](../research/vanilla-crime-system.md#7-numbers))
and arrest options ([research §4](../research/vanilla-crime-system.md#4-the-arrest-conversation)) as the law: a statute per crime, with its fine and
confiscation; the guards' own decisions as enforcement rules for the guards of each hold, Raven Rock and the Orc strongholds †; the arrest options as the
responses of `guards:arrest`; the Thieves Guild's payoff as a modifier; and going to jail as a conversion of the fine. Its jurisdictions are those of the
crime factions with guards: the nine holds, Raven Rock, the Orc strongholds, the Legion, the Stormcloaks and the Companions, whose guards are the members
of their Circle. The Legion's and the Stormcloaks' crime factions don't arrest: their enforcement rule has their soldiers who see the player begin
`guards:attack` while anything is charged or due. The Companions' rules reproduce their dialogue in Jorrvaskr: a member of the Circle comes after a crime
there, or asks when the player talks to them, with `companions:confront`; once the player refused to pay, a member who sees them attacks for a crime
reported after the refusal. Each hold's set also asks for Vanilla Scenes' bounty collector, who starts `collector:demand`, for a murder or a
werewolf sighting, or for ten incidents or more, while the player is outside the hold's territory, at most once a day; his price is 1000 gold for each
murder and werewolf sighting and 200 for each open incident, and once the player refused to pay, he attacks for about two hours if he sees them.
Reports made to the game's other crime factions are dropped: they have no guards, and nobody comes for them in the original
game ([research §8](../research/vanilla-crime-system.md#8-records-e)). Its comments say what each part reproduces. Its enforcement rules for the Reach's guards don't apply while Cidhna Mine's story has the player (`MS01GuardAmbushQuest` stage 10
done, `MS02` not completed), so that the Reach guard of the ambush comes instead, and the story takes the player to the mine (§5.2).

### 5.2 Vanilla Scenes

Vanilla Scenes replaces the game's arrest conversation, which reads crime gold, perks and Speech and acts through the engine's functions, the
Companions' confrontation in Jorrvaskr, which pays crime gold, and the bounty collector, whose script pays it, with topics of its own: their lines show what CnP answers, and their fragments call CnP.
They include the arrest fixes of the unofficial patches.

Its definitions are in
[guards.json](../../mods/VanillaScenes/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaScenes/guards.json),
[companions.json](../../mods/VanillaScenes/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaScenes/companions.json) and
[collector.json](../../mods/VanillaScenes/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaScenes/collector.json).

- **The game's arrest quests:** Vanilla Scenes stops `DialogueCrimeGuards` and Solstheim's `DLC2DialogueCrimeGuards`. Dragonborn's main quest starts
  Solstheim's again, so Vanilla Scenes stops it again after loading and when an encounter begins. It brings its own lines
  for chases, which share the original's text and voice, and for talking to a guard while wanted.
- **Talking to a guard while wanted:** the guard's first line, a blocking topic, asks CnP for an encounter with that guard (`RequestEncounter`), and once
  it is said the player chooses among the encounter's responses. The engine opens a conversation only when the player has a line to choose, and it
  looks before that first line's fragment runs, so never mind also has a line for a guard that isn't the enforcer: when the law begins no encounter, the
  player can only end the conversation.
- **Starting:** the enforcer alias carries a package that walks the enforcer up to the player and forces a greeting. When the encounter begins, the quest's
  script sets the globals its topics use in conditions and text, and the enforcer's first line sets them again: CnP's event can reach the script
  after the line has begun, and the choices that follow the line read them.
- **Refreshing:** the engine builds the list of lines again after each answer, and checks the conditions each time. Dynamic Dialogue Replacer keeps a line's
  text while the same response repeats, so each step of the conversation uses a response of its own.
- **Ending:** its fragments call CnP (`SubmitTo`, `CancelEncounter`) at the end of the enforcer's answer.
- **Submitting:** the line for coming quietly calls `SubmitTo`. CnP clears the encounter's alias and fills the presenter's with the guard, and the next topic presents the
  sentence: the conversation goes on.
- **The attack:** `guards:attack` has a quest of its own, without responses. Its script has the enforcer fight the player (`StartCombat`). Each second, a
  finder quest of its own fills aliases with the nearest guards who see the player, and those of the enforcer's crime faction join the fight. When the
  enforcer dies, it puts another attacker in the alias. When the player yields, putting their weapons away for two seconds (SKSE's actor
  action events), it stops the fight and calls `SubmitTo` with the nearest attacker. When no attacker is left, it cancels the encounter.
- **Responses:** its scripts carry them out, and say that the player submits to an NPC or cancel the encounter. The persuasion check, the Thane's favor
  and which guards were already bribed or persuaded are Vanilla Scenes' own.

  | Response | Offered | Then |
  | --- | --- | --- |
  | `guards:resist` | always | cancels the encounter; the law's enforcement rules then start the attack |
  | `guards:bribe` | to a guard not bribed or persuaded before | takes its param `price` in gold and cancels the encounter |
  | `guards:persuade` | to a guard not bribed or persuaded before | runs the persuasion, and cancels the encounter if it works |
  | `guards:influence` | to a Thane with the favor unused in that hold | uses the favor, pardons the hold's crimes, clears its punishments due and cancels the encounter |
  | `guards:never_mind` | when the player started the conversation | cancels the encounter; the law's enforcement rules let it go for a day |
- **Yielding:** when the player yields in the same way outside an encounter, the guards in sight who fight them stop, and it calls `SubmitTo` with the
  nearest. While Cidhna Mine's ambush waits, a Reach guard takes the player into its story instead (below).
- **Paying:** when a guard came for the player and the sentence is accepted with a fine, Vanilla Scenes moves the player to the jail's release
  marker if the param `moveAfterPaying` is true, as the original does, unless the guild's payoff was used.
- **The original game's scripts** work as they are, except those that add a bounty for a crime, of which the Starter Pack ships versions (§5.3). The
  quests that clear a bounty pardon (§3.4); `MS02` starts and ends Cidhna Mine's jail in its story itself. In `WIDeadBody01`, a guard asks the player
  about a body, adds a bounty when they refuse, and then arrests them and sends them to the engine's jail. Vanilla Scenes' version of its quest
  script, `QF_WIDeadBody01_0003833C`, reports `skyrim:obstruction` when the player refuses (stage 10), and at the arrest (stage 20) has the player
  submit to the guard (`SubmitTo`).
- **Cidhna Mine's frame:** the guards' ambush in `MS01` is its story's. The frame's crime gold does nothing, and no crime is reported. When the player
  runs, the ambush waits (`MS01GuardAmbushQuest` stage 10 done, 100 not), and in the original game every arrest by a Reach guard then leads into the
  story. Vanilla Scenes carries that case outside the law: while the ambush waits, and no encounter or custody runs, a Reach guard who sees the
  player comes to them with the original's two answers. Coming quietly sets the ambush's stage 100, and `MS02` takes the player to the mine; resisting
  starts a fight with the Reach's guards, as the original does (`SetPlayerResistingArrest`). The Reach's charges stay due until `MS02` ends by clearing
  the prison, which pardons the Reach (§3.4).
- **Jail:** when it accepts a sentence with jail, it runs the Thieves Guild's check and, in the Reach, sets up Cidhna Mine, as the original jail lines do.
- **A HUD line naming the crime** is shown by its script on CnP's event when an incident is recorded; the engine's own bounty lines are hidden (§3.4).
- **Any NPC:** its topics are conditioned on the alias (`GetIsAliasRef`), so an enforcement rule can give `guards:arrest` to Vigilants or a mod's hunters.
- **The Companions:** `companions:confront` and the presenter `companions:payment` have a quest of their own, whose lines share the original's in
  Jorrvaskr (`DialogueCompanionsJorrvaskr`), for a member of the Circle (`CompanionsCirclePlusKodlak`). Its blocking topic for a member the player
  talks to while the Companions charge them, which asks CnP for an encounter as the guards' does, has a higher priority than the guards' and the
  original's, so the original's script, which pays crime gold, doesn't run. The member asks the player to pay their debts. Apologizing submits
  (`SubmitTo`), and the next lines show the fine, which the player pays, or, when they can't pay it, are sent away (`EndCustody`), and the charges
  stay. Refusing (`companions:refuse`, always offered) cancels the encounter; the law's enforcement rules decide what follows. Yielding in the attack
  puts the player in the presenter's custody too, and the member greets them with the same question.
- **The bounty collector:** a quest of Vanilla Scenes keeps the original's collector (`WEBountyCollectorMaleNord`), disabled, in a faction of its
  own that the law's rules name. While CnP wants him (`IsEnforcerWanted`, checked on `CnP_EnforcementChanged`, after loading and on each location
  change) and the player is outdoors and outside towns and settlements, it brings him to the nearest wilderness-encounter center at least 2000
  units away, as the original's Story Manager event does, and CnP begins the encounter with him. Once he isn't wanted, isn't the enforcer and the
  player isn't in custody, it disables him out of the player's sight. `collector:demand` has a quest of its own, for any NPC the rules give it.
  Its lines say the original's (`WEBountyCollectorQST`), with the hold's own line for the nine holds. The engine keeps no text or voice for the
  lines of that quest, which never runs, so a line can't share them: each has the words, and the build copies the voice from the game's archives
  ([voices.json](../../mods/VanillaScenes/voices.json)). Going with him shares a guard's line. Paying (`collector:pay`, when the player has the
  price) takes the param `price` in gold, pardons the hold's incidents (`Pardon`) and cancels the encounter; refusing (`collector:refuse`),
  also by walking away, cancels it, and the law's enforcement rules decide what follows; going with him submits (`SubmitTo`), and the hold's
  presenter goes on. The original's quest never starts, since crime gold stays below its Story Manager's 1000.

### 5.3 Vanilla Reports

Vanilla Reports is an SKSE plugin ([source](../../mods/VanillaReports/src/Reports.cpp)) with a definitions file. It defines the engine's crimes
([04 §3.4](04-definitions-and-the-law.md#34-the-engines-definitions)) and reports them when the engine does, as the original game adds a bounty then: the
crime and its fields, the victim, and the crime faction the engine records it under. Its hooks let the engine's report and withdrawal run as in the original
game.

- **What is reported:** what the engine reports: a witnessed theft, pickpocketing, trespass, attack, murder or werewolf sighting, a stolen item kept after a
  warning, and a crime a late witness reports. An act no one witnessed isn't reported. A stolen horse is `skyrim:horse_theft`.
- **What a report holds:** what happened: the crime, its victim and crime faction, and for a theft the item, how many, what one is worth as the game values
  the item, and the owner. The bounty that the engine works out from the game's settings stays in the engine's record; the law sets what a crime costs.
- **The original game's scripts:** where one raises a crime faction's crime gold for a crime, Vanilla Reports ships a version of it that also reports
  the crime to that faction, with `CnP.Report`. The versions are in [Source/Scripts](../../mods/VanillaReports/Source/Scripts), and each says in its
  first line what it adds. The amount is the law's. Vanilla Reports defines the last two crimes below; the frame of `MS01` is its story's (§5.2).

  | Script | Where | Crime |
  | --- | --- | --- |
  | `TIF__0006C9EA`, `TIF__0006C9EB`, `TIF__000B785F` | *The Heart of Dibella*: Hamal's lines when the priestesses find the player in the Inner Sanctum | `skyrim:trespass` |
  | `SF_DB09MaroAmbushScene_00064269` | *To Kill an Empire*: Commander Maro's ambush, once the Emperor's double is killed | `skyrim:murder` |
  | `TIF__0002C6AA` | `WIRemoveItem01`: refusing a guard who wants gold for a dropped weapon. The version doesn't show the script's bounty message, as Vanilla Scenes' HUD line names the crime | `skyrim:disturbing_the_peace` |
  | `QF_WIDeadBody01_0003833C`, Vanilla Scenes' version (§5.2) | `WIDeadBody01`: refusing a guard's questions over a body | `skyrim:obstruction` |

- **The engine's `Crime` entry:** the engine fills it in with its own bounty, so its own uses of it, such as the Story Manager's crime gold event, see the
  original amount.
- **Withdrawal:** when the engine withdraws a crime (§3.1), Vanilla Reports pardons the incident it became (`PardonIncident`), so killing every witness
  right after a crime clears it, as in the original game †.
- **Replacing a crime:** a mod that decides whether and when the engine's crimes are reported, such as one where witnesses must reach a guard first,
  defines crimes of its own and reports them; the law turns off the crimes of Vanilla Reports' that they replace
  ([04 §4.1](04-definitions-and-the-law.md#41-crimes-and-statutes)), and the law's statutes match the mod's crimes ([07 §3](07-compatibility.md#3-building-on-cnp)).

## 6. Saves and proof

- **Adding:** bounties from before aren't carried over, and the engine's own record stays as it was. CnP is best added without a bounty and outside jail.
- **Removal:** the engine has the crime gold it had before CnP. CnP and the Starter Pack are uninstalled as any mod the law names
  ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)); then the arrest quests that Vanilla Scenes stopped are started again in
  the console (`startquest`).
- **Proof:** the Vanilla law file is right when a tour of all crimes in shadow mode shows no difference.

## 7. Tests in game

The plugin CnP Game Tests ([`tests/game`](../../tests/game)), which isn't shipped, holds these tests as Catch2 test cases, a file per feature. Each is
tagged with its feature, `[reports]`, `[guards]`, `[scenes]` (Vanilla Scenes), `[crime-gold]`, `[punishments]`, `[events]`,
`[definitions]`, `[saves]`, `[console]`, `[menu]`, `[shadow]`, `[examples]` or `[papyrus]`, and named for what the player or a mod does and what follows. A test that
changes the game's story is disabled and tagged `[story]`, and runs alone in a run of the game. Its framework, the
[Skyrim Test Framework](../../extern/SkyrimTestFramework), runs them in the game when the SKSE log folder holds a request for them, and writes the
results there. † marks a test still to be written.

### 7.1 Reports

Vanilla Reports reports the crimes the engine reports (§5.3); scripts report through the Papyrus API.

- A crime the player commits before a witness is reported to CnP once, with its fields: a theft, pickpocketing, trespass, an assault, a murder and a
  werewolf sighting. Every hook of CnP and of Vanilla Reports is installed on 1.6.1170 and sees the calls it should.
- An act no one witnesses isn't reported.
- A stolen item kept after the owner's warning is reported as the warning ends.
- A stolen horse is reported as horse theft, with the horse and its owner.
- A crime is reported once, whatever bounty the game's settings give it, however many of its witnesses report it, also after a load.
- Killing the only witness right after a theft takes the crime back, as in the original game, and its incident is pardoned.
- A crime whose witnesses live stays charged past the time in which the engine takes a crime back; the engine's record keeps its own bounty, which
  its Story Manager crime gold event carries.
- A crime the law turns off isn't recorded, and the engine taking it back pardons nothing.
- Vanilla Reports' versions of the original game's scripts each report their crime to its crime faction, once.
- A mod's report built in steps with the Papyrus API is recorded once it is sent, with the fields it had then; one never sent records nothing.

### 7.2 Guards

- Guards come for the player after a witnessed crime, and the one that reaches them begins the encounter that the law's enforcement rules give it; the
  engine's arrest conversation doesn't start.
- A guard that would arrest the player on sight begins the encounter that the law's enforcement rules give it, in place of the engine's arrest.
- Without an enforcement rule for them, guards come after a witnessed crime as in the original game, and the one that reaches the player ends its alarm
  without an arrest; the engine's bounty line isn't shown (H12).
- Guards who come for the player after a witnessed crime shout the original game's chase lines, which Vanilla Scenes brings.
- After a crime no guard saw, CnP begins the law's encounter with a loaded guard that an enforcement rule matches, and ends it when the hold pardons.
- A guard the law's enforcement rules choose walks up to the player and greets with Vanilla Scenes' lines.
- Coming quietly to a guard and paying, the player pays the fine and is moved to the jail's release marker; coming quietly and going to jail, the
  player is taken to the hold's jail.
- Talking to a guard while wanted, the guard asks CnP for an encounter; never mind cancels it, and the law lets it go for a day.
- † The lines' text shows CnP's current answers, such as the bribe's price; the alias is cleared and filled again.
- † With Guard Dialogue Overhaul, guards still chase and speak; the Orc strongholds' guards pass `IsGuard`.
- The alias works for an NPC held by another quest's alias with packages. † It works for one a mod requests while it is in a scene or in combat.
- Resisting a guard, the guards of its hold in sight attack; when the player yields, putting their weapon away, the fight ends in custody.
- Outside an encounter, the player yields to a guard who fights them, putting their weapon away: the fight ends in custody.
- When the attack's enforcer dies, another attacker takes its place; when no attacker is left, the encounter ends.
- Running from Cidhna Mine's ambush, coming quietly to a Reach guard leads into its story, while the Vanilla law's rules for the Reach wait.
- Running from Cidhna Mine's ambush and resisting a Reach guard, yielding to it, putting the weapon away, leads into its story too.
- Refusing the guard's questions over a body in `WIDeadBody01`, the player is charged with obstruction, and at the arrest submits to the guard.
- Soldiers in a Legion or Stormcloak camp fight the player who commits a crime they see, as in the original game: the Vanilla law's jurisdiction for
  the camp's crime faction charges it, and its rule begins the guards' attack.
- After a crime in Jorrvaskr, a member of the Companions' Circle walks up and asks the player to pay; apologizing puts the player in the custody of
  `companions:payment`, and they pay the fine.
- The player who can't pay a member of the Companions' Circle is sent away, and the charges stay.
- Refusing to pay a member of the Companions' Circle ends the encounter, and the charges stay; a member the player talks to then asks again.
- In the wilderness, the bounty collector of a hold that charges the player with a murder comes and asks them to pay; paying his price pardons
  the hold.
- Refusing to pay the bounty collector ends his demand, and he attacks; paying isn't offered to a player without his price.
- The bounty collector says each of his lines in the original game's voice.

### 7.3 Crime gold

- A script that reads crime gold gets CnP's answer; one that clears it pardons the jurisdiction, and its other changes do nothing.

### 7.4 Punishments

- CnP's fine, jail and serving time do what the original ones do: the gold, cell, belongings, outfit, days, skill progress, release, escape, Story
  Manager events and statistics.
- A script's payment does nothing; its `ClearPrison`, and a release without a real jail, pardon the faction's jurisdiction and clear its punishments
  due, a running jail punishment included.
- A jail a script starts runs as in the original game: serving it leaves everything due, an escape from it is reported, and enforcement waits while
  the player is in it. During a jail punishment, a script's `ServeTime` serves only that punishment and its `SendPlayerToJail` does nothing.
- A cleared jail punishment leaves the player where they are, out of the prison faction.

### 7.5 Events

- A mod's quest gets CnP's events in its scripts, and from the Story Manager, also after a load.

### 7.6 Definitions and saves

- A handler's alias is found on its quest by its name, whatever its case; a name its quest has no alias by isn't.
- A form created in play is saved by its ID; once the game has deleted it, the law reads it as none, also after a load, and the incident that names it
  stays.

### 7.7 The console command

- `cnp report` reports a crime against the console's selected reference, to its crime faction, or with the victim or the jurisdiction given; it prints
  the incident, or 0 for a crime that isn't registered.
- `cnp incidents` and `cnp charges` print a jurisdiction's open incidents and charges: all of them, or those of a crime, tag or statute.
- `cnp pardonincident` pardons an incident, and `cnp pardon` a jurisdiction's incidents of a crime, tag or statute, or all of them.
- `cnp submit` has the player submit to the selected NPC, and prints whether CnP took them into custody; `cnp clearpunishments` clears a
  jurisdiction's punishments due of a punishment, or all of them.

### 7.8 The menu

- A change of the law in the menu takes effect in the game at once: what CnP charges, and the crime gold the game reads; a change that fails its
  checks changes nothing.
- A crime turned off with its checkbox on the Installed page isn't recorded when the player commits it, and is once it is turned on again.
- The Status and Debug pages read the game: the Debug page reports a crime against the console's selected reference, and the Status page shows it in
  that NPC's jurisdiction, by its crime faction's name in the game.

### 7.9 Shadow mode

- In shadow mode, the engine's crime functions run as in the original game; CnP records incidents and works out charges, answers none of the engine's
  questions and begins nothing. The test is hidden; `game-tests.ps1 -Shadow` turns shadow mode on for a run and runs it.

### 7.10 The example mods

The example mods ([05 §6](05-extension-api.md#6-example-mods)) are in the tests' load order; a test merges an example's law file into the Vanilla
law, sets the rules that use its NPCs or content, or calls its scripts where the game would.

- With `example-vigilants` merged into the Vanilla law, a Vigilant who sees the player charged with heresy walks up and begins the guards' arrest;
  coming quietly puts the player in the hold's custody.
- With a rule of the law naming them, `example-hunters`' bounty hunters come to the player in the wilderness, and one of them begins the rule's
  encounter; once they aren't wanted, they go home.
- With `example-ambush` merged into the Vanilla law, a hunter of `example-hunters` ambushes the player with a gang and offers fighting, running and
  surrendering; surrendering puts the player in the hold's custody.
- Fighting the ambush, bringing the ambusher down cancels it, and the charges stay.
- Fighting the ambush and badly hurt, the player surrenders to the ambusher.
- Running from the ambush, the player who gets 4000 units from the ambusher gets away, which cancels it.
- When `example-war`'s siege of Whiterun begins, Whiterun gets a code of its own, a copy of its code with theft's fine tripled; when it ends,
  Whiterun's code is put back and the copy removed.
- When the siege ends, a code the player has given Whiterun since stays.
- While no siege runs, `example-war` ends the martial law it had begun when it next looks, as after a location change.
- With `example-magistrate` merged into the Vanilla law, the guard the player comes quietly to walks them to court, where the magistrate reads the
  sentence; accepting it, the player pays the fine.
- Before the court with a Speech of 50, the player pleads for its mercy and pays half the fine.
- Getting away from the bailiff on the way to court ends custody, and Whiterun charges the flight.
- With `example-cpp` merged into the Vanilla law, raising a dead citizen of Whiterun with Dread Zombie is reported to Whiterun, which fines it 100
  and 4 for each of the spell's 75 skill levels; accepting Whiterun's sentence lays the dead to rest.
- With `example-cpp`, raising a dead bandit, of no hold, reports nothing.

### 7.11 The Papyrus API

- A script's `SetLaw(path, "null")` removes that part of the law, whatever case the game keeps the string `null` in.
