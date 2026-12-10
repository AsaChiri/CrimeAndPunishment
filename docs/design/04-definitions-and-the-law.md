# 04 — Definitions & the Law

What each part of the two data formats is for, and how CnP reads it. Their shapes, required keys and defaults are in the JSON Schemas for
[definitions](../../CrimeAndPunishment/schemas/definitions.schema.json) and [the law](../../CrimeAndPunishment/schemas/law.schema.json). Examples
are illustrative. Terms are defined in [01 §2](01-concepts.md#2-terms).

## 1. Two kinds of data

| | Definitions | The law |
| --- | --- | --- |
| Is | content: what exists, and what carries it out | config: when content is used, and what follows |
| Comes from | CnP, for the engine's fine, confiscation and jail and the escape from the engine's jail ([§3.4](#34-the-engines-definitions)); definition files that mods ship | the player: CnP's menu, law files, and mods through the API |
| Kept | in the definition files ([02 §9](02-architecture.md#9-files)) | in the save, one per save |
| Changes | when the game starts | at any time ([§5](#5-changing-the-law)) |

The law names definitions by ID, so one mod's crime can be charged with another's punishment, and a third's NPCs can start a fourth's encounter.

The law's sections `crimes`, `encounters` and `punishments` configure the definitions of the same kind, by ID: `/encounters/guards:arrest` in the law
configures the encounter `guards:arrest`, and `/punishments/skyrim:fine` the punishment `skyrim:fine`.

## 2. Format

1. **JSON with comments,** checked against its schema.
2. **IDs** look like `namespace:name`. Tags, fields and parameters are plain names, so a tag has no colon. IDs and every other name ignore case.
3. **Maps with named entries** for anything that may be changed in part. Lists are only for plain sets such as tags, and are replaced as a whole.
4. **A string starting with `=` is an expression** ([05 §4](05-extension-api.md#4-expressions)). Everything else is literal.
5. **`when`** holds when its expression's value isn't 0. **`conditions`** are Creation Kit conditions, written as the condition parser reads them
   ([06 §2](06-tooling-and-roadmap.md#2-dependencies)), and hold when all of them hold. Where both are given, both must hold.
6. **Forms** are `0x123~Plugin.esp`, the form's ID within its plugin, read as the condition parser reads them
   ([06 §2](06-tooling-and-roadmap.md#2-dependencies)). With MergeMapper, a form of a plugin merged into another is found in the merge. Editor IDs work
   with powerofthree's Tweaks. Forms created in play (`0xFF`) can't be named.

## 3. Definitions

| Kind | Defines | Its handler |
| --- | --- | --- |
| `crimes` | what can be reported: fields, tags | — |
| `encounters` | an encounter: its quest, its enforcer alias, its timeout and its responses | the quest: brings the enforcer, shows the encounter, carries out the responses |
| `punishments` | something a sentence can impose: parameters, requirement | carries it out |
| `presenters` | a way to hold custody and show sentencing: its quest, its timeout, and an enforcer alias if it uses the enforcer | runs custody and sentencing |

A handler is a running quest whose scripts receive CnP's events ([05 §2](05-extension-api.md#handlers)), or, for a punishment, one of CnP's built-in
handlers ([§3.4](#34-the-engines-definitions)).

Definition files are checked when the game starts. Each must match its schema, every handler, alias and form it names must exist, and each ID is defined
only once, across crimes, encounters, responses, punishments and presenters, so two mods that define the same crime are an error. Each mod defines its
own, in its own namespace. An error stops CnP ([02 §6](02-architecture.md#6-lifecycle)).

### 3.1 Crimes

```jsonc
{ "crimes": {
    "talos:worship": { "title": "$Talos_Worship", "tags": ["heresy"], "fields": { "shrine": "form" } } } }
```

### 3.2 Encounters

The guards' arrest and attack, the Companions' confrontation and the bounty collector's demand are Vanilla Scenes'
([guards.json](../../mods/VanillaScenes/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaScenes/guards.json),
[companions.json](../../mods/VanillaScenes/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaScenes/companions.json),
[collector.json](../../mods/VanillaScenes/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaScenes/collector.json)). An ambush on the road:

```jsonc
{ "encounters": {
    "ambush:roadside": {
      "title": "$Ambush_Roadside",
      "handler": "0x800~CnPExampleAmbush.esp",
      "alias": "Ambusher",
      "timeoutHours": 72,
      "params": { "gang": "int" },
      "responses": {
        "ambush:fight": { "label": "$Ambush_Fight", "description": "$Ambush_Fight_Desc" },
        "ambush:run":   { "label": "$Ambush_Run", "description": "$Ambush_Run_Desc" } } } } }
```

What a response tests and leads to is in its mod's code ([01 §5](01-concepts.md#5-encounters), [05 §2](05-extension-api.md#handlers)).

### 3.3 Punishments and presenters

```jsonc
{ "punishments": {
    "labor:service": { "title": "$Labor", "params": { "days": "int" }, "handler": "0x800~Labor.esp",
                       "requires": "=offender.av('Health') >= 50" } },
  "presenters": {
    "magistrate:court": { "title": "$Magistrate_Court", "handler": "0x800~CnPExampleMagistrate.esp", "alias": "Bailiff",
                          "timeoutHours": 24, "params": { "courtroom": "form" } } } }
```

- Presenters ask a punishment's `requires` with `MeetsRequirement`. CnP starts the punishment even when it is false, and the handler fails a punishment it
  can't carry out.
- A punishment that names a built-in handler declares the params that handler reads, as CnP's own do ([§3.4](#34-the-engines-definitions)). A second fine
  with `cnp:fine` is a punishment of its own, and merges apart from `skyrim:fine`.

### 3.4 The engine's definitions

CnP's built-in definitions ([builtin-definitions.json](../../CrimeAndPunishment/src/core/data/builtin-definitions.json)) are the engine's fine,
confiscation and jail, as punishments that its built-in handlers carry out as the original game does
([03 §3.5](03-engine-integration.md#35-built-in-handlers-for-punishments)), and the crime `skyrim:jail_escape`, which CnP reports for an escape from the engine's jail. The engine's other
crimes, and those the original game's scripts add a bounty for, are defined and reported by CnP Starter Pack - Vanilla Reports
([crimes.json](../../mods/VanillaReports/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaReports/crimes.json),
[03 §5.3](03-engine-integration.md#53-vanilla-reports)); any mod can report them. A mod that reports them its own way defines crimes of its own, and the law
turns off Vanilla Reports' ([§4.1](#41-crimes-and-statutes)).

## 4. The law

The law is data, and holds its own numbers. What needs code is a C++ function the law calls: `"gold": "=100 + 4 * necromancy.skill(incident.effect)"`, with the
function of [`example-cpp`](../../mods/ExampleCpp).
Expressions call only C++ functions, so a Papyrus mod keeps what the law should read in a global variable of its own plugin, read with `global(form)` or the
condition `GetGlobalValue`.

| Need | How it is written |
| --- | --- |
| Fixed or proportional penalty | a number, or an expression |
| "Over 1000 gold, also jail" | `when` on one punishment |
| Repeat offenders, "third break-in in one night" | `record.charges(name, days)`, `incidents(name, days)` |
| Victim or offender status | `victim.…` and `offender.…`; for the offender, also Creation Kit conditions |
| War, curfew, a new jarl | a global variable the law reads, or a mod that changes the law ([§5.4](#54-mods-that-change-the-law)) |
| Only crimes from a certain time | `incident.days` against `today()` and a day a mod keeps in a global variable |
| Guards attack after the player resisted | `days_since('guards:resist')` in an enforcement rule |
| Chance | `roll(key, min, max)` in a statute, always the same for the same incident |

### 4.1 Crimes and statutes

A crime is registered while a mod defines it and the law doesn't turn it off; only a registered crime's reports are taken, and a report of another is refused.
The law's `crimes` section turns a crime off, so that a mod's own theft replaces Vanilla Reports':

```jsonc
{ "crimes": { "skyrim:theft": { "off": true } } }
```

What was recorded before stays, and turning the crime on again takes its reports from then on. A statute matches incidents by their crime:

```jsonc
{ "statutes": { "realism:theft": {
    "title": "$Realism_Theft",
    "match": { "crimes": ["skyrim:theft"] },
    "when": "=incident.unitValue > 0",
    "punishments": {
      "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=floor(incident.count * incident.unitValue * 0.5)" } },
      "goods": { "punishment": "skyrim:confiscation" },
      // Jail once three thefts were sentenced within 30 days. Thefts reported within 30 days, sentenced or not, would be
      // record.charges('realism:theft', 30, 'report') + incidents('realism:theft', 30).
      "cell":  { "punishment": "skyrim:jail", "when": "=record.charges('realism:theft', 30) >= 3", "params": { "days": 2 } }
    } } } }
```

Each statute of the code whose `match`, `when` and `conditions` hold for an incident makes a charge, even when none of its punishments apply: the incident is
then sentenced with nothing imposed.

### 4.2 Codes and jurisdictions

```jsonc
{ "codes": {
    "realism:hold":     { "statutes": { "realism:theft": {}, "realism:assault": {}, "realism:murder": {} } },
    // Whiterun has a code of its own, so that a change to it applies there only.
    "realism:whiterun": { "statutes": { "realism:theft": {}, "realism:assault": {}, "realism:murder": {} } } },
  "jurisdictions": {
    "skyrim:whiterun": { "faction": "CrimeFactionWhiterun", "code": "realism:whiterun", "enforcement": "realism:whiterun",
                         "presenter": "magistrate:court", "presenterParams": { "courtroom": "0xDD050~Skyrim.esm" },
      "forget": { "petty": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" },
                  "brawl": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 30 } },
      "share":  { "allies": { "match": { "tags": ["violent"] }, "with": ["skyrim:haafingar", "skyrim:reach"], "afterDays": 2,
                              "when": "=global('0x801~CivilWar.esp') == 0" } } },
    "skyrim:raven_rock": { "faction": "DLC2CrimeRavenRockFaction", "code": "realism:hold", "enforcement": "realism:raven_rock",
                           "presenter": "guards:conversation", "territory": ["DLC2SolstheimLocation"] },
    // Nobody comes for the Legion's charges, and Haafingar knows of its crimes at once.
    "skyrim:imperial_legion": { "faction": "CrimeFactionImperial", "code": "realism:hold", "presenter": "guards:conversation",
                                "share": { "solitude": { "with": ["skyrim:haafingar"] } } } } }
```

Each jurisdiction names its crime faction, and no other jurisdiction names it. A report made to a crime faction that no jurisdiction names is
dropped ([01 §3](01-concepts.md#3-crimes-statutes-and-charges)); the menu lists the game's crime factions that have none. Jurisdictions that act
as one share with each other. A code can change a statute for itself alone: `{ "when": "=false" }` turns it off there. What a jurisdiction forgets and shares is described in
[01 §3.1](01-concepts.md#31-what-a-jurisdiction-knows). `away()` is true while the player is outside the
jurisdiction's territory; open wilderness mostly has no location ([research §6](../research/vanilla-crime-system.md#6-locations-e)), so it counts as away.

### 4.3 Enforcement

The enforcement rules below, with `vigilants` from [01 §4](01-concepts.md#4-enforcement), make up Whiterun's set `realism:whiterun`. Raven Rock's set
`realism:raven_rock` has the same rules for its own faction's guards.

```jsonc
{ "enforcement": { "realism:whiterun": {
    "kill": {
      "order": 10,
      "match": { "crimes": ["skyrim:murder"] },
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1"] },
      "encounter": "guards:attack" },
    "resisted": {
      "order": 15,
      "when": "=days_since('guards:resist') < 2 / 24",
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1"] },
      "encounter": "guards:attack" },
    "hunt": {
      "order": 20,
      "match": { "crimes": ["skyrim:murder"] },
      "when": "=charge.days >= 7",
      "who": { "faction": "0x805~CnPExampleHunters.esp" },
      "encounter": "ambush:roadside",
      "params": { "gang": "=clamp(1, charges('skyrim:murder'), 5)" } },
    "arrest": {
      "order": 30,
      "when": "=days_since('guards:arrest') >= 1 or charge.days < 1 / 24",
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1"] },
      "encounter": "guards:arrest" } } } }
```

**How CnP chooses.** While enforcement isn't waiting ([01 §4](01-concepts.md#4-enforcement)), CnP goes through the rules that apply, in every jurisdiction,
lowest `order` first. It takes the first rule that has a usable NPC and begins that rule's encounter with the usable NPC nearest the player. A usable NPC is
loaded, alive, matched by the rule's `who`, not in combat, not in a scene and not the player's follower. A rule without one is passed over.

- **Seeing and distance are conditions in `who`.** A condition that the NPC detects the player makes enforcement "on sight".
- **Retries are conditions** on the response log, `days_since(id)` ([05 §4](05-extension-api.md#4-expressions)), and on when a charge was reported, `charge.days`: the rule
  `arrest` above begins an arrest once a day, and at once after a new report.
- **Order in the example:** a murderer is attacked, because `kill` comes before `arrest`.

### 4.4 Encounters

```jsonc
{ "encounters": {
    "guards:arrest": { "responses": {
      "guards:resist": {},
      "guards:bribe":  { "when": "=charges('skyrim:murder') == 0",
                         "params": { "price": "=300 * incidents('')" } },
      "guards:persuade": { "when": "=offender.av('Speechcraft') >= 50" } } },

    "ambush:roadside": { "responses": {
      "ambush:fight":     {},
      "ambush:run":       {} } } } }
```

The law says, per encounter, which of its responses can be used, and with which params. The params of encounters, responses and presenters are worked out
from the law in force when their mod reads them.

### 4.5 Modifiers and punishments

```jsonc
{ "modifiers": { "vanilla:guild_influence": {
    "label": "$Vanilla_Guild",
    // Where the guild's quests unlocked it; the Vanilla law file names the five holds.
    "when": "=jurisdiction.is('skyrim:whiterun') and global('TGCrimeWhiterunTaken') == 1",
    "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } },
                 "keep":  { "remove": { "punishment": "skyrim:confiscation" } } } } },

  "punishments": {
    "skyrim:confiscation": { "order": 10 },

    // Pay, or serve days to avoid paying.
    "skyrim:fine": { "order": 20, "merge": { "gold": "sum" },
      "conversions": { "serve": { "label": "$Vanilla_Serve", "to": "skyrim:jail",
        "params": { "days": "=clamp(1, trunc(from.gold / 100), 7)",
                    "skillLoss": "=trunc(from.gold / 10)" } } } },

    // Can't be converted.
    "labor:service": { "order": 30, "merge": { "days": "sum" } },

    // Serve, or pay to reduce the days, unless it was murder.
    "skyrim:jail": { "order": 40, "merge": { "days": "sum", "skillLoss": "sum" },
      "conversions": { "buy_off": { "label": "$Realism_BuyOff", "to": "skyrim:fine", "partial": "days",
        "when": "=charges('skyrim:murder') == 0",
        "params": { "gold": "=from.days * 200" } } } } } }
```

A modifier with `match` changes the charges it matches, before they merge; one without changes the punishments once they merge. Punishments still due
join the sentence after the modifiers, as they are.

## 5. Changing the law

### 5.1 Changes and checks

CnP's menu, an import and a mod all change the law with the same calls ([05 §2](05-extension-api.md#2-papyrus)). A call names a part of the law by a JSON
Pointer (RFC 6901), such as `/codes/realism:whiterun/statutes/realism:theft`.

Before a change takes effect, the resulting law must:

1. match the schema;
2. resolve everything it names ([§5.2](#52-everything-it-names-resolves));
3. compile.

If a step fails, the change is rejected with an error and the law stays as it was; readers never see a partly changed law. Each accepted change sends
`CnP_LawChanged`.

### 5.2 Everything it names resolves

Every name in the law must resolve to:

- a part of the law, such as a code or a jurisdiction;
- an installed crime, encounter, response, punishment or presenter, or a parameter its definition declares;
- a registered function;
- a form of a loaded plugin.

This includes the names an expression passes to a built-in function, such as the crime in `incidents('skyrim:theft')`, and the names
in the `requires` of the punishments the law uses. Tags need no installed crime.

When a save is loaded, the saved law is checked the same way, and what the save has running must be installed: the running encounter, the presenter of
custody, the punishments due or being carried out, and the crimes of open incidents. If a check fails, here or in a definition file, CnP stops for that
session ([02 §6](02-architecture.md#6-lifecycle)).

To uninstall a mod, the player takes its content out of the law in CnP's menu, pardons the open incidents of its crimes and clears its punishments due on the
menu's Debug page, lets what it has running end, saves, and then uninstalls it.

### 5.3 Law files

A law file, in the folder `Laws` ([02 §9](02-architecture.md#9-files)), holds a whole law, or parts to merge into one as a JSON Merge Patch (RFC 7396).
Mods install them and players share them; the player imports them, and a mod can merge its own into the law ([05 §3](05-extension-api.md#3-papyrus-examples)).
Exports are written to the same folder, so a law can be used in another save or shared.

### 5.4 Mods that change the law

A mod that changes the law is responsible for what it changes:

- It reads what the player has set, and changes only what it needs.
- It adds its content once, so that what the player removes stays removed.
- When it puts something back, it first checks that the player hasn't changed it in the meantime.

A war mod can triple Whiterun's theft fine when a siege begins, with a code of its own for Whiterun, and put back the player's code when it ends
([05 §3](05-extension-api.md#3-papyrus-examples)). It can also add, once, a part of the law that reads a global variable of its plugin, and from
then on only set the variable: `"when": "=global('0x802~CivilWar.esp') == 1"`.

### 5.5 What a change affects

| In progress | When the law changes |
| --- | --- |
| open incidents | charges are worked out again, whenever the crime happened |
| what jurisdictions know | forgetting and sharing follow the new law; what was forgotten stays forgotten |
| enforcement | the enforcement rules are applied again |
| the running encounter | the responses that can be used are worked out again; it is cancelled if nothing is left to sentence |
| custody | ends if nothing is left to sentence |
| a sentence not accepted yet | is out of date; the presenter asks again |
| punishments due, the criminal record | stay as they are |

Taking a statute out of a code removes its charges; putting it back brings them back, because the incidents remain. A statute that a code lists can't be
deleted. Pardoned incidents stay closed.
