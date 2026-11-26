# 04 — Definitions & the Law

The reference for the two data formats. Examples are illustrative. Terms are defined in [01 §2](01-concepts.md#2-terms).

## 1. Two kinds of data

| | Definitions | The law |
| --- | --- | --- |
| Is | content: what exists, and what carries it out | config: when content is used, and what follows |
| Top-level keys | the kinds `crimes`, `encounters`, `punishments`, `presenters` | the sections `jurisdictions`, `codes`, `statutes`, `enforcement`, `encounters`, `modifiers`, `punishments` |
| Comes from | CnP, for what the engine provides; definition files that mods ship | the player: CnP's menu, law files, and mods through the API |
| Kept | in the definition files ([02 §9](02-architecture.md#9-files)) | in the save, one per save |
| Changes | when the game loads | at any time ([§5](#5-changing-the-law)) |

The law names definitions by ID, so one mod's crime can be charged with another's punishment, and a third's NPCs can start a fourth's encounter.

A section of the law with the name of a definition kind configures the definitions of that kind, by ID: `/encounters/guards:arrest` in the law configures the
encounter `guards:arrest`, and `/punishments/skyrim:fine` the punishment `skyrim:fine`.

## 2. Format

1. **JSON with comments,** checked against a published JSON Schema: one for definitions, one for the law.
2. **IDs** look like `namespace:name` and are case-insensitive, because Papyrus strings ignore case.
3. **Maps with named entries** for anything that may be changed in part. Lists are only for plain sets such as tags, and are replaced as a whole.
4. **A string starting with `=` is an expression** ([§6](#6-expressions)). Everything else is literal.
5. **`when`** takes an expression. **`conditions`** takes Creation Kit conditions, and can be used wherever `when` can.
6. **Forms** are `Plugin.esp|0x123`. Editor IDs work with powerofthree's Tweaks.
7. **Player-visible text** can be a `$KEY` from a translation file.

## 3. Definitions

| Kind | Defines | Its handler |
| --- | --- | --- |
| `crimes` | what can be reported: fields, tags | — |
| `encounters` | an encounter: its quest, its enforcer alias, its timeout and its responses | the quest: brings the enforcer, shows the encounter, carries out the responses |
| `punishments` | something a sentence can impose: parameters, requirement | carries it out |
| `presenters` | a way to hold custody and show sentencing: its quest, its timeout, and an enforcer alias if it uses the enforcer | runs custody and sentencing |

`handler` names a running quest, such as `Labor.esp|0x800`, whose scripts receive CnP's events ([05 §2](05-extension-api.md#handlers)), or a built-in handler, such
as `cnp:fine`. A definition whose handler is missing is disabled until it exists.

### 3.1 Crimes

```jsonc
{ "crimes": {
    "talos:worship": { "title": "$Talos_Worship", "tags": ["heresy"], "fields": { "shrine": "form" } } } }
```

### 3.2 Encounters

```jsonc
{ "encounters": {
    // The guards' arrest conversation.
    "guards:arrest": {
      "title": "$Guards_Arrest",
      "handler": "GuardConversation.esp|0x800",
      "alias": "Enforcer",
      "timeoutHours": 1,
      "resist": "guards:resist",
      "responses": {
        "guards:resist":     { "label": "$Guards_Resist",    "description": "$Guards_Resist_Desc" },
        "guards:bribe":      { "label": "$Guards_Bribe",     "description": "$Guards_Bribe_Desc" },
        "guards:persuade":   { "label": "$Guards_Persuade",  "description": "$Guards_Persuade_Desc" },
        "guards:influence":  { "label": "$Guards_Influence", "description": "$Guards_Influence_Desc" },
        "guards:never_mind": { "label": "$Guards_NeverMind", "description": "$Guards_NeverMind_Desc" } } },

    // An ambush on the road.
    "ambush:roadside": {
      "title": "$Ambush_Roadside",
      "handler": "Ambush.esp|0x800",
      "alias": "Ambusher",
      "timeoutHours": 72,
      "responses": {
        "ambush:fight": { "label": "$Ambush_Fight", "description": "$Ambush_Fight_Desc" },
        "ambush:run":   { "description": "$Ambush_Run_Desc" } } } } }
```

| Field | Says |
| --- | --- |
| `handler` | the encounter's quest. Required |
| `alias` | the enforcer alias: exactly one reference alias on that quest. Required. CnP fills it to begin an encounter, and clears it when the encounter ends ([03 §3.6](03-engine-integration.md#36-beginning-an-encounter)) |
| `timeoutHours` | game hours from the encounter's beginning after which CnP cancels it. Required |
| `responses` | the responses the encounter has |
| `resist` | which of its responses the engine's resist call chooses ([03 §3.4](03-engine-integration.md#34-other-calls)) |

| Field of a response | Says |
| --- | --- |
| `label` | the text to pick it by. A response without one is noticed, not picked, such as running: the mod chooses it when it happens |
| `description` | a short text that tells the player what the response is. CnP's menu shows it with the label |

What a response costs, tests and leads to is in its mod's code ([01 §5](01-concepts.md#5-encounters), [05 §2](05-extension-api.md#handlers)).

**Adding responses.** Another mod's definitions can add responses to an encounter, and nothing else:

```jsonc
{ "encounters": { "guards:arrest": { "responses": {
    "duels:honor": { "label": "$Duel", "description": "$Duel_Desc" } } } } }
```

The mod that adds a response also shows it and carries it out, by the encounter's own means: for the guards' arrest, a topic in its conversation
([05 §3](05-extension-api.md#3-papyrus-examples)). The response is ignored while the encounter isn't installed.

### 3.3 Punishments and presenters

```jsonc
{ "punishments": {
    "labor:service": { "title": "$Labor", "params": { "days": "int" }, "handler": "Labor.esp|0x800",
                       "requires": "=offender.health >= 50" } },
  "presenters": {
    "magistrate:court": { "title": "$Courtroom", "handler": "Magistrate.esp|0x800", "alias": "Bailiff", "timeoutHours": 24 } } }
```

- `requires` says whether a punishment can be carried out now, so the presenter knows.
- A punishment can name a built-in handler: a second fine with `cnp:fine` is a punishment of its own, and merges apart from `skyrim:fine`.

| Field of a presenter | Says |
| --- | --- |
| `handler` | the presenter's quest. Required |
| `alias` | an enforcer alias on that quest. Optional. CnP fills it with the enforcer when the player submits, and clears it when custody ends ([01 §6](01-concepts.md#6-sentencing)) |
| `timeoutHours` | game hours from the beginning of custody after which CnP ends custody. Required |

A presenter runs custody and sentencing for the jurisdictions that name it ([§4.2](#42-codes-and-jurisdictions)).

### 3.4 Built-in definitions

CnP defines what the engine provides: the crimes it reports, an encounter for its attack on sight, and punishments for its fine, confiscation and jail.
Built-in handlers run them with the engine's own routines ([03 §3.5](03-engine-integration.md#35-built-in-handlers-for-punishments),
[§3.6](03-engine-integration.md#36-beginning-an-encounter)).

```jsonc
{ "crimes": {
    "skyrim:theft": { "title": "$CnP_Crime_Theft", "tags": ["property"],
                      "fields": { "item": "form", "count": "int", "unit_value": "int", "owner": "form" } } },
  "encounters": {
    "skyrim:attack": { "title": "$CnP_Attack", "handler": "cnp:attack", "timeoutHours": 1 } },
  "punishments": {
    "skyrim:fine":         { "title": "$CnP_Fine", "params": { "gold": "int", "toJail": "bool" }, "handler": "cnp:fine",
                             "requires": "=offender.gold >= params.gold" },
    "skyrim:confiscation": { "title": "$CnP_Confiscation", "handler": "cnp:confiscation" },
    "skyrim:jail":         { "title": "$CnP_Jail", "params": { "days": "int", "gold": "int", "belongings": "bool" },
                             "handler": "cnp:jail" } } }
```

- `skyrim:attack` needs no quest and no alias: `cnp:attack` works on the engine's attack on sight. It has no responses; yielding is submitting.
- `skyrim:jail`'s `gold` sets the skill loss.

| Crime | Reported when | Fields |
| --- | --- | --- |
| `skyrim:theft` | stealing | `item`, `count`, `unit_value`, `owner` |
| `skyrim:pickpocket`, `skyrim:trespass`, `skyrim:assault`, `skyrim:murder`, `skyrim:werewolf`, `skyrim:jail_escape` | as named | |
| `skyrim:bounty`, `skyrim:bounty_violent` | a script raises crime gold | `amount` |

`skyrim:assault`, `skyrim:murder` and `skyrim:bounty_violent` carry the tag `violent`.

## 4. The law

| Section | Says | § |
| --- | --- | --- |
| `statutes` | incident → charge, with punishments | 4.1 |
| `codes` | which statutes apply together | 4.2 |
| `jurisdictions` | faction → code, enforcement rules, presenter, what it forgets and shares, territory, crime gold | 4.2 |
| `enforcement` | named sets of enforcement rules: in which case, which NPCs start which encounter | 4.3 |
| `encounters` | per encounter: which of its responses can be used, and when | 4.4 |
| `modifiers` | what can change a sentence, and when it is available | 4.5 |
| `punishments` | per punishment: order, merging, conversions | 4.5 |

The law is data. What needs code is a
C++ function the law calls: `"gold": "=arson.damage(incident.building) * 0.8"`. Papyrus answers too late for an expression, so Papyrus mods set **facts** that the law reads. A
fact that was never set is 0.

| Need | How it is written |
| --- | --- |
| Fixed or proportional penalty | an expression |
| "Over 1000 gold, also jail" | `when` on one punishment |
| Repeat offenders, "third break-in in one night" | a query on the criminal record, with `withinDays` |
| Victim or offender status | variables, or Creation Kit conditions |
| War, curfew, a new jarl | a fact the law reads, or a mod that changes the law ([§5.4](#54-mods-that-change-the-law)) |
| Only crimes from a certain time | compare `incident.day` with a fact |
| Guards attack after you resisted | `hours_since('guards:resist')` in an enforcement rule |
| Chance | `roll(key, min, max)`, always the same for the same incident |

### 4.1 Statutes

```jsonc
{ "statutes": { "realism:theft": {
    "title": "$Realism_Theft",
    "match": { "crimes": ["skyrim:theft"] },
    "when": "=incident.unit_value > 0",

    // Named steps. A step is an expression or a query.
    "let": {
      "base":   "=floor(incident.count * incident.unit_value * crime_value('steal_mult'))",
      "priors": { "count": { "of": "record", "statutes": ["realism:theft"], "withinDays": 30 } } },

    "punishments": {
      "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=let.base" } },
      "goods": { "punishment": "skyrim:confiscation" },
      "cell":  { "punishment": "skyrim:jail", "when": "=let.priors >= 3", "params": { "days": 2 } }
    } } } }
```

| Field | Says |
| --- | --- |
| `match` | the incidents it is about, by `crimes` or `tags` |
| `when`, `conditions` | a further condition |
| `let` | named steps that later expressions read as `let.<name>` |
| `punishments` | named entries, each with the `punishment` it imposes, its `params`, and a `when` of its own |

### 4.2 Codes and jurisdictions

```jsonc
{ "codes": {
    "realism:hold":     { "statutes": { "realism:theft": {}, "realism:assault": {}, "realism:murder": {} } },
    "realism:whiterun": { "extends": "realism:hold", "statutes": {} } },
  "jurisdictions": {
    "skyrim:whiterun": { "faction": "CrimeFactionWhiterun", "code": "realism:whiterun", "enforcement": "realism:hold",
                         "presenter": "magistrate:court",
      "forget": { "petty": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" },
                  "brawl": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 30 } },
      "share":  { "allies": { "match": { "tags": ["violent"] }, "with": ["skyrim:haafingar", "skyrim:reach"], "afterDays": 2,
                              "when": "=fact('civilwar:over') == 0" } } },
    "skyrim:raven_rock": { "faction": "DLC2CrimeRavenRockFaction", "code": "realism:hold", "enforcement": "realism:hold",
                           "presenter": "guards:conversation", "territory": ["DLC2SolstheimLocation"] },
    "skyrim:others":   { "faction": "*", "code": "realism:hold", "enforcement": "realism:hold",
                         "presenter": "guards:conversation" } } }
```

**Codes.** An entry under a code's `statutes` can hold changes to the statute that apply in that code only. `extends` inherits another code's statutes; `null`
removes an inherited one.

| Field of a jurisdiction | Says |
| --- | --- |
| `faction` | the crime faction behind it. `*` covers every crime faction that has no jurisdiction of its own |
| `code` | the code it applies |
| `enforcement` | the set of enforcement rules it uses ([§4.3](#43-enforcement)) |
| `presenter` | the presenter of its sentencing |
| `forget`, `share` | what it forgets, and what it shares with which jurisdictions ([01 §3.1](01-concepts.md#31-what-a-jurisdiction-knows)) |
| `territory` | its locations, and those inside them. Without it: the locations that name its faction, as the nine holds do |
| `crimeGold` | expressions for the crime gold answers ([§4.6](#46-crime-gold)) |

- **`forget`:** what no entry matches is never forgotten; if several match, the longest time applies. `while` says when the days count.
- **`away()`** is true while the player's location isn't in the jurisdiction's territory. Open wilderness mostly has no location, so it counts as away.

### 4.3 Enforcement

The enforcement rules below, with `vigilants` from [01 §4](01-concepts.md#4-enforcement), make up the set `realism:hold`:

```jsonc
{ "enforcement": { "realism:hold": {
    "kill": {
      "order": 10,
      "match": { "crimes": ["skyrim:murder"] },
      "who": "guards",
      "encounter": "skyrim:attack" },
    "resisted": {
      "order": 15,
      "when": "=hours_since('guards:resist') < 2",
      "who": "guards",
      "encounter": "skyrim:attack" },
    "hunt": {
      "order": 20,
      "match": { "crimes": ["skyrim:murder"] },
      "afterDays": 7,
      "who": { "faction": "Hunters.esp|0x805" },
      "encounter": "ambush:roadside" },
    "arrest": {
      "order": 30,
      "when": "=hours_since('guards:arrest') >= 24 or hours_since_report() < 1",
      "who": "guards",
      "encounter": "guards:arrest" } } } }
```

| Field | Says |
| --- | --- |
| `match` | the charges it is about: `crimes`, `tags`, `statutes`, `punishments`, `due` (punishments still due). Without it: any charge or punishment due, so an entry without `match` and with a high `order` covers everything else |
| `when`, `conditions` | a further condition |
| `afterDays` | it applies from that many days after the incident |
| `who` | which NPCs: `"guards"`, the guards of the jurisdiction's faction; or `faction`, `keyword` and `conditions`, checked on the NPC with the player as target |
| `encounter` | the encounter they start. Required |
| `order` | lower wins. Required |

**How CnP chooses.** While enforcement rules apply and enforcement isn't waiting ([01 §4](01-concepts.md#4-enforcement)), CnP takes those that apply by `order`. For the first whose `who` matches a loaded NPC, it
begins the encounter that one names, with the nearest such NPC that is alive, not in combat, not in a scene and not the player's follower. So when several would
use the same NPC, the lowest `order` decides. One whose `who` matches no loaded NPC waits; a mod that wants its NPCs to come spawns them near the player.

- **Seeing and distance are conditions in `who`.** A condition that the NPC detects the player makes enforcement "on sight".
- **Retries are conditions.** `hours_since(id)` reads the jurisdiction's response log ([01 §5](01-concepts.md#5-encounters)): the time since that
  encounter last ended, or that response was last chosen. It is very large if the log has no entry. `hours_since_report()` is the time since the jurisdiction last learned of an incident. The entry `arrest` above sends a guard once a
  day, and at once after a new report.
- **Order in the example:** a murderer is attacked, because `kill` comes before `arrest`.

### 4.4 Encounters

```jsonc
{ "encounters": {
    "guards:arrest": { "responses": {
      "guards:resist": {},
      "guards:bribe":  { "when": "=not(charged_with('skyrim:murder'))" },
      "duels:honor":   { "when": "=offender.av('OneHanded') >= 50" } } },

    "ambush:roadside": { "responses": {
      "ambush:fight":     {},
      "ambush:run":       {} } } } }
```

The law says, per encounter, which of its responses can be used.

- `{}` means always; `when` and `conditions` limit a response. A response that isn't listed can't be used. CnP answers the mod from this section.
- Only responses are listed. An encounter without responses, such as `skyrim:attack`, has no entry.

### 4.5 Modifiers and punishments

```jsonc
{ "modifiers": { "vanilla:guild_influence": {
    "label": "$Vanilla_Guild",
    "conditions": ["GetInFaction ThievesGuildFaction == 1"],
    "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } } } } },

  "punishments": {
    "skyrim:confiscation": { "order": 10 },

    // Pay, or serve days to avoid paying.
    "skyrim:fine": { "order": 20, "merge": { "gold": "sum" },
      "conversions": { "serve": { "label": "$Vanilla_Serve", "to": "skyrim:jail",
        "params": { "gold": "=from.gold",
                    "days": "=clamp(1, trunc(from.gold / game_setting('iCrimeDaysInPrisonMod')), game_setting('iCrimeMaxNumberofDaysinJail'))" } } } },

    // Can't be converted.
    "labor:service": { "order": 30, "merge": { "days": "sum" } },

    // Serve, or pay to reduce the days, unless it was murder.
    "skyrim:jail": { "order": 40, "merge": { "days": "sum", "gold": "sum" },
      "conversions": { "buy_off": { "label": "$Realism_BuyOff", "to": "skyrim:fine", "partial": "days",
        "when": "=not(charged_with('skyrim:murder'))",
        "params": { "gold": "=from.days * 200" } } } } } }
```

- **Modifiers:** `when` and `conditions` say when one is available. `effects` scale, add or remove punishments. `select` limits a modifier to charges of a crime,
  tag or statute; without it, it applies to the whole sentence.
- **`order`:** punishments are carried out lower first. One without an order comes last.
- **`merge`** is `sum`, `max`, or an expression over two values, such as `"=min(total, next)"`. A parameter without one takes the largest value.
- **`conversions`:** `partial` names the parameter that can be converted in part; without it, a conversion is all or nothing. `from` holds the converted part. The
  result merges with the punishment it was converted to.

### 4.6 Crime gold

What scripts, conditions and dialogue text get when they ask for crime gold is the `gold` owed to all punishments with the handler `cnp:fine`. The part from crimes
tagged `violent` is the violent crime gold. A jurisdiction can set `crimeGold` to other expressions.

## 5. Changing the law

### 5.1 Changes and checks

CnP's menu, an import and a mod all change the law with the same calls ([05 §2](05-extension-api.md#2-papyrus)). A call names a part of the law by a path: a JSON
Pointer (RFC 6901) into the law, such as `/codes/realism:whiterun/statutes/realism:theft`. The empty path is the whole law.

Before a change takes effect, the resulting law is:

1. checked against the schema;
2. checked for broken references within the law;
3. compiled.

If a step fails, the change is rejected with an error and the law stays as it was. A change applies completely or not at all, and readers always see one
complete law. Each accepted change sends `CnP_LawChanged`.

### 5.2 Missing content

A part of the law that names something not installed stays in the law and has no effect until it is installed: a crime, an encounter, a response, a
punishment, a presenter, a function or a plugin. The menu flags it.

### 5.3 Law files

```text
Data/SKSE/Plugins/CrimeAndPunishment/Laws/<name>.json
```

A law file holds a whole law, or parts to merge into one as a JSON Merge Patch (RFC 7396). Mods install them and players share them; the player imports them
([02 §2](02-architecture.md#2-what-ships)). Exports are written to the same folder, so a law can be used in another save or shared.

### 5.4 Mods that change the law

The law stays the player's while a mod changes it. A mod is responsible for what it changes:

- It reads what the player has set, and changes only what it needs.
- It adds its content once, so that what the player removes stays removed.
- When it puts something back, it first checks that the player hasn't changed it in the meantime.

A war mod can triple Whiterun's theft fine when a siege begins and put back the player's value when it ends ([05 §3](05-extension-api.md#3-papyrus-examples)). It
can also add, once, a part of the law that reads a fact, and from then on only set the fact: `"when": "=fact('civilwar:whiterun_siege') == 1"`.

### 5.5 What a change affects

| In progress | When the law changes |
| --- | --- |
| open incidents | charges are worked out again, whenever the crime happened |
| what jurisdictions know | forgetting and sharing follow the new law; what was forgotten stays forgotten |
| enforcement | the enforcement rules are applied again |
| the running encounter | the responses that can be used are worked out again; it is cancelled if nothing is left to sentence |
| a sentence not accepted yet | is out of date; the presenter asks again |
| punishments due, the criminal record | stay as they are |

Removing a statute removes its charges; restoring it brings them back, because the incidents remain. Pardoned incidents stay closed.

## 6. Expressions

ExprTk with loops, assignment and local variables switched off, so an expression always ends and changes nothing. `if(condition, a, b)` is available.

| Where | Can read |
| --- | --- |
| statutes, `forget`, `share` | `incident`, `offender`, `victim`, `jurisdiction`, `record`; statutes also `let` |
| enforcement rules | `charge`, `jurisdiction`, `record`, `hours_since`, `hours_since_report` |
| responses | `offender`, `enforcer`, `jurisdiction`, `record`, `hours_since` |
| modifiers | `offender`, `sentence`, `charge`, `record` |
| requirements, conversions | `offender`, `jurisdiction`, `sentence`, `record`, `params`; conversions also `from` |
| `merge` | `total`, `next` |
| everywhere | facts, functions |

- **Actors and incidents** answer questions, such as `offender.av('Speechcraft')` and `incident.tagged('property')`.
- **Queries** count and sum over the open incidents or the criminal record (`count`, `sum`, `max`), filtered by crime, tag, statute and time.
- **Creation Kit conditions** are checked on the player, with the enforcer, if any, as target. Those in an enforcement rule's `who` are checked on the NPC.
- **Functions** are built in or registered by C++ mods under their own namespace. They must be quick and change nothing.
