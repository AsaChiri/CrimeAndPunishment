# 04 — Definitions & Laws

Examples are illustrative.

## 1. Laws are data

A law is always data, so another mod can change one part of it, a presenter can explain it, world events can change it and change it back, and errors are found when it is
loaded. What needs code is a C++ function the law calls: `"gold": "=arson_damage(incident.building) * 0.8"`. Papyrus can't answer instantly, so Papyrus mods set **facts**
that laws read. A fact that was never set is 0, or its default if it is a setting.

| Need | How it is written |
| --- | --- |
| Fixed or proportional penalty | expression |
| "Over 1000 gold, also jail" | `when` on one punishment |
| Repeat offenders, "third break-in in one night" | a query on the criminal record, with `withinDays` |
| Victim or offender status | variables, or Creation Kit conditions |
| War, curfew, a new jarl | facts and amendments (§5) |
| Something the player can adjust | a setting (§4.6) |
| Only crimes from a certain time | compare `incident.day` with a fact |
| Chance | `roll(key, min, max)`, always the same for the same incident |

## 2. Format

1. **JSON with comments,** checked against a published JSON Schema.
2. **IDs** look like `namespace:name` and are case-insensitive, because Papyrus strings ignore case.
3. **Maps with named entries** for anything another mod may change. Lists are only for plain sets such as tags and are replaced as a whole.
4. **A string starting with `=` is an expression.** Everything else is literal.
5. **Forms** are `Plugin.esp|0x123`. Editor IDs work with powerofthree's Tweaks.
6. **Player-visible text** can be a `$KEY` from a translation file.
7. **`handler`, `presenter` and `sentencing`** name something built into CnP (`cnp:fine`), an ID registered by a C++ mod (`mymod:duel`), or a running quest whose scripts receive the
   events (`Duels.esp|0x800`).
8. **Merge rules** are `sum`, `max`, or an expression over two values: `"=min(total, next)"`.

## 3. Kinds of definition

| Kind | Defines |
| --- | --- |
| `crimes` | what can be reported |
| `jurisdictions` | faction → code, awareness, enforcement, encounter, sentencing presenter, territory, crime gold |
| `codes` | which laws apply, and inheritance |
| `laws` | incident → charge |
| `enforcement` | charges → measures |
| `measures` | parameters, merge rules, handler |
| `encounters` | which responses, the presenter |
| `responses` | availability, values, outcomes, effects, handler |
| `modifiers` | availability, effect on a sentence |
| `punishments` | parameters, merge rules, order, requirement, conversions, handler |
| `settings` | facts that the player can change in CnP's menu |
| `amendments` | changes to any of the above |

## 4. Anatomy

### 4.1 Law

```jsonc
{ "laws": { "realism:theft": {
    "title": "$CnP_Law_Theft",
    "match": { "crimes": ["skyrim:theft"] },
    "when": "=incident.unit_value > 0",

    // Named steps. A step is an expression or a query.
    "let": {
      "base":   "=floor(incident.count * incident.unit_value * crime_value('steal_mult'))",
      "priors": { "count": { "of": "record", "laws": ["realism:theft"], "withinDays": 30 } } },

    "punishments": {
      "fine":  { "type": "skyrim:fine", "params": { "gold": "=let.base" } },
      "goods": { "type": "skyrim:confiscation" },
      "cell":  { "type": "skyrim:jail", "when": "=let.priors >= 3", "params": { "days": 2 } }
    } } } }
```

### 4.2 Code and jurisdiction

```jsonc
{ "codes": {
    "realism:hold":     { "laws": { "realism:theft": {}, "skyrim:assault": {}, "skyrim:murder": {} } },
    "realism:whiterun": { "extends": "realism:hold", "laws": {} } },
  "jurisdictions": {
    "skyrim:whiterun": { "faction": "CrimeFactionWhiterun", "code": "realism:whiterun", "enforcement": "realism:hold",
                         "encounter": "realism:guard_stop", "sentencing": "Magistrate.esp|0x800",
      "awareness": {
        "forget": { "petty": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" },
                    "brawl": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 30 } },
        "share":  { "allies": { "match": { "tags": ["violent"] }, "with": ["skyrim:haafingar", "skyrim:reach"], "afterDays": 2,
                                "when": "=fact('civilwar:over') == 0" } } } },
    "skyrim:raven_rock": { "faction": "DLC2CrimeRavenRockFaction", "code": "skyrim:hold", "enforcement": "skyrim:hold",
                           "encounter": "skyrim:guard_stop", "sentencing": "CnPVanilla.esp|0x802",
                           "territory": ["DLC2SolstheimLocation"] },
    "skyrim:others":   { "faction": "*", "code": "skyrim:hold", "enforcement": "skyrim:hold",
                         "encounter": "skyrim:guard_stop", "sentencing": "CnPVanilla.esp|0x802" } } }
```

An entry under `laws` can hold changes that apply in that code only. `null` removes an inherited law. The jurisdiction with faction `*` covers every crime faction that has
none of its own.

What no `forget` rule matches is never forgotten; if several match, the longest time applies. `while` says when the days count.

`away()` is true while the player's location isn't in the jurisdiction's territory: the locations it lists and those inside them, or else those that name its faction, as the
nine holds do. Open wilderness mostly has no location, so it counts as away.

### 4.3 Encounter and responses

```jsonc
{ "encounters": { "realism:guard_stop": {
    "presenter": "RealismGuards.esp|0x800",
    "responses": {
      "submit": { "use": "skyrim:submit", "order": 10 },
      "bribe":  { "use": "skyrim:bribe",  "order": 20, "when": "=not(charged_with('skyrim:murder'))" },
      "duel":   { "use": "duels:honor",   "order": 30 },
      "run":    { "use": "realism:run",   "inCustody": true },
      "fight":  { "use": "skyrim:resist", "order": 90 } } } },

  "responses": {
    "skyrim:submit": { "label": "$CnP_Submit", "onSuccess": { "outcome": "sentencing" } },

    "skyrim:bribe":  { "label": "$CnP_Bribe",
                       "params": { "gold": "=enforcer.bribe_amount" },
                       "handler": "CnPVanilla.esp|0x801",
                       "onSuccess": { "outcome": "averted",
                                      "effects": { "lookAway": { "suspend": "skyrim:confront", "forHours": 24 } } },
                       "onFailure": { "outcome": "continue", "offerAgain": false } },

    "skyrim:resist": { "label": "$CnP_Resist",
                       "onSuccess": { "outcome": "averted",
                                      "effects": { "fight": { "start": { "type": "skyrim:confront",
                                                                         "params": { "onSight": true, "lethal": true } },
                                                              "forHours": 2 } } } },

    "realism:run":   { "onSuccess": { "outcome": "averted",
                                      "effects": { "evading": { "report": { "crime": "realism:evading_arrest" } } } } },

    "duels:honor":   { "label": "$Duel", "handler": "Duels.esp|0x800",
                       "onSuccess": { "outcome": "averted" }, "onFailure": { "outcome": "sentencing" } } } }
```

A response without a `label` isn't offered. A mod chooses it when it happens, such as running. `suspend` holds for the enforcer of this encounter.

### 4.4 Modifier and punishment

```jsonc
{ "modifiers": { "skyrim:guild_influence": {
    "label": "$CnP_Guild",
    "conditions": ["GetInFaction ThievesGuildFaction == 1"],
    "effects": { "halve": { "scale": { "type": "skyrim:fine", "param": "gold", "by": 0.5 } } } } },

  "punishments": {
    // Pay, or serve days instead.
    "skyrim:fine": { "title": "$CnP_Fine", "params": { "gold": "int" }, "merge": { "gold": "sum" }, "order": 20, "handler": "cnp:fine",
      "requires": "=offender.gold >= params.gold",
      "conversions": { "serve": { "label": "$CnP_Serve", "to": "skyrim:jail",
        "params": { "gold": "=from.gold",
                    "days": "=clamp(1, trunc(from.gold / game_setting('iCrimeDaysInPrisonMod')), game_setting('iCrimeMaxNumberofDaysinJail'))" } } } },

    // Serve, or pay to reduce the days, unless it was murder.
    "realism:prison": { "title": "$Prison", "params": { "days": "int" }, "merge": { "days": "sum" }, "order": 40, "handler": "cnp:jail",
      "conversions": { "buy_off": { "label": "$BuyOff", "to": "skyrim:fine", "partial": "days",
        "when": "=not(charged_with('skyrim:murder'))",
        "params": { "gold": "=from.days * 200" } } } },

    // Another fine with the same handler. It is a punishment of its own.
    "tax:arrears": { "title": "$Arrears", "params": { "gold": "int" }, "merge": { "gold": "max" }, "order": 25, "handler": "cnp:fine" },

    // Can't be converted.
    "labor:service": { "title": "$Labor", "params": { "days": "int" }, "merge": { "days": "sum" }, "order": 30,
                       "handler": "Labor.esp|0x800" } } }
```

A modifier can `select` charges by crime, tag or law; without it, it applies to the whole sentence. `partial` names the parameter that can be converted in part; without it, a
conversion is all or nothing. `from` holds the converted part. The result merges with punishments of its type.

### 4.5 Built-in handlers and the engine's reports

A definition names a built-in handler like any other. Several definitions can name the same one.

```jsonc
{ "measures":    { "skyrim:confront":     { "params": { "onSight": "bool", "lethal": "bool" },
                                            "merge": { "onSight": "max", "lethal": "max" }, "handler": "cnp:guards" } },
  "punishments": { "skyrim:confiscation": { "title": "$CnP_Confiscation", "order": 10, "handler": "cnp:confiscate" },
                   "skyrim:jail":         { "title": "$CnP_Jail", "params": { "days": "int", "gold": "int" },
                                            "merge": { "days": "sum", "gold": "sum" }, "order": 30, "handler": "cnp:jail" } } }
```

| Handler | Carries out | Parameters |
| --- | --- | --- |
| `cnp:guards` | a measure: the engine's guards confront you | `onSight`: come when you are seen. `lethal`: attack |
| `cnp:fine` | a punishment | `gold`, `toJail` |
| `cnp:confiscate` | a punishment | |
| `cnp:jail` | a punishment | `days`, `gold` (for the skill loss), `belongings` |

The engine reports the original game's crimes, like a mod would. A module defines them; Vanilla does.

| Reported as | When | Fields |
| --- | --- | --- |
| `skyrim:theft` | stealing | `item`, `count`, `unit_value`, `owner` |
| `skyrim:pickpocket`, `skyrim:trespass`, `skyrim:assault`, `skyrim:murder`, `skyrim:werewolf`, `skyrim:jail_escape` | as named | |
| `skyrim:bounty`, `skyrim:bounty_violent` | a script raises crime gold | `amount` |

What scripts, conditions and dialogue text get when they ask for crime gold is the `gold` owed to all punishments with `cnp:fine`; the part from crimes tagged `violent` is the violent
crime gold. A jurisdiction can set `crimeGold` to other expressions.

### 4.6 Settings

```jsonc
{ "settings": {
    "fines:scale":   { "title": "$Fines_Scale", "help": "$Fines_Scale_Help", "type": "slider", "min": 0.5, "max": 5.0, "step": 0.1, "default": 1.0 },
    "fines:repeat":  { "title": "$Fines_Repeat", "type": "toggle", "default": 1, "order": 20 },
    "fines:tariff":  { "title": "$Fines_Tariff", "type": "choice", "choices": ["$Mild", "$Harsh"], "default": 0, "order": 30 } },

  "laws": { "fines:theft": {
    "match": { "crimes": ["skyrim:theft"] },
    "punishments": { "fine": { "type": "skyrim:fine", "params": { "gold": "=incident.unit_value * incident.count * fact('fines:scale')" } } } } } }
```

A setting is a fact with an entry on the module's page in CnP's menu. Expressions read it with `fact`, and scripts with `GetFact`. A toggle is 0 or 1, and a choice is its position in
the list. A change takes effect like any other fact, and is kept in the save. A toggle can switch an amendment on and off, through its `when`.

A mod with a menu of its own declares no settings and calls `SetFact`.

## 5. Changing definitions during play

### 5.1 Layers

The rules in force are the module files plus every active amendment, in priority order. Removing an amendment restores what is beneath it.

A change is merged, checked against the schema, checked for broken references and compiled before it takes effect. If a step fails, it is rejected with an error and the
current rules stay. An amendment applies completely or not at all, and readers always see one complete set of rules.

### 5.2 Amendments

An amendment is a **JSON Merge Patch** (RFC 7396) with a target and a priority. The target is one definition, or empty for all of them.

```jsonc
{ "amendments": { "civilwar:martial_law": {
    "title": "Martial law in Whiterun",
    "target": "codes/realism:whiterun",
    "when": "=fact('civilwar:whiterun_siege') == 1",
    "priority": 50,
    "patch": { "laws": { "realism:theft": { "punishments": { "fine": { "params": { "gold": "=3 * let.base" } } } } } } } } }
```

A script that listens for the siege only sets the fact: `CnP.SetFact("civilwar:whiterun_siege", 1.0)`. Amendments can also be made in play through Papyrus or C++. These are
stored in the save with the plugin that owns them, and lie dormant while that plugin is missing. When two change the same value, the higher priority wins, then module order,
then ID.

### 5.3 What a change affects

| In progress | When the rules change |
| --- | --- |
| open incidents | charges are recalculated, whenever the crime happened |
| awareness | forgetting and sharing follow the new rules; what was forgotten stays forgotten |
| measures | re-evaluated, and their handlers told |
| the open encounter | its responses are recalculated; it ends undecided if no charges are left |
| a sentence not accepted yet | is out of date; the presenter asks again |
| punishments due, the criminal record | stay as they are |

Removing a law removes its charges; restoring it brings them back, because the incidents remain. Pardoned incidents stay closed.

Code (hooks, handlers, functions), the type of an existing crime field, and IDs can't change during play.

## 6. Expressions

ExprTk with loops, assignment and local variables switched off, so an expression always ends and changes nothing. `if(condition, a, b)` is available.

| Where | Can read |
| --- | --- |
| laws, awareness | `incident`, `offender`, `victim`, `jurisdiction`, `record`; laws also `let` |
| enforcement | `charge`, `record` |
| responses | `offender`, `enforcer`, `jurisdiction`, `record` |
| modifiers | `offender`, `sentence`, `charge`, `record` |
| requirements, conversions | `offender`, `jurisdiction`, `sentence`, `record`, `params`; conversions also `from` |
| merge rules | `total`, `next` |
| everywhere | facts, functions |

- **Actors and incidents** answer questions, such as `offender.av('Speechcraft')` and `incident.tagged('property')`.
- **Queries** count and sum over the open incidents or the criminal record (`count`, `sum`, `max`), filtered by crime, tag, law and time.
- **Creation Kit conditions** can be used wherever `when` can, through `conditions`. They are checked on the player, with the enforcer, if any, as target.
- **Functions** are built in or added by C++ mods under their own namespace. They must be quick and change nothing.
