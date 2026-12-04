# 04 — Definitions & the Law

The reference for the two data formats. Examples are illustrative. Terms are defined in [01 §2](01-concepts.md#2-terms).

## 1. Two kinds of data

| | Definitions | The law |
| --- | --- | --- |
| Is | content: what exists, and what carries it out | config: when content is used, and what follows |
| Top-level keys | the kinds `crimes`, `encounters`, `punishments`, `presenters` | the sections `jurisdictions`, `codes`, `statutes`, `enforcement`, `encounters`, `modifiers`, `punishments` |
| Comes from | CnP, for the engine's fine, confiscation and jail and the escape from its jail ([§3.4](#34-the-engines-definitions)); definition files that mods ship | the player: CnP's menu, law files, and mods through the API |
| Kept | in the definition files ([02 §9](02-architecture.md#9-files)) | in the save, one per save |
| Changes | when the game starts | at any time ([§5](#5-changing-the-law)) |

The law names definitions by ID, so one mod's crime can be charged with another's punishment, and a third's NPCs can start a fourth's encounter.

The law's sections `encounters` and `punishments` configure the definitions of the same kind, by ID: `/encounters/guards:arrest` in the law configures the
encounter `guards:arrest`, and `/punishments/skyrim:fine` the punishment `skyrim:fine`.

## 2. Format

1. **JSON with comments,** checked against a published JSON Schema: one for definitions, one for the law.
2. **IDs** look like `namespace:name`, with letters, digits, `_`, `.` and `-` on each side. Definitions, an encounter's responses and the law's top-level entries
   (jurisdictions, codes, statutes, enforcement sets, modifiers) have IDs; other entries inside them, such as a statute's punishments, a set's rules or a conversion, have a
   plain name or an ID. Tags, fields and parameters are plain names: letters, digits and `_`, not starting with a digit, so a tag has no colon. IDs and
   every other name ignore case. Paths and merges
   find a key whatever its case, and a key keeps the spelling it was first written with. Two keys that differ only in case are an error.
3. **Maps with named entries** for anything that may be changed in part. Lists are only for plain sets such as tags, and are replaced as a whole.
4. **A string starting with `=` is an expression** ([05 §4](05-extension-api.md#4-expressions)). Everything else is literal.
5. **`when`** takes an expression, which holds when its value isn't 0. **`conditions`** takes a list of Creation Kit conditions, which holds when all of them
   hold, and can be used wherever `when` can. Where both are given, both must hold.
6. **Forms** are `Plugin.esp|0x123`, the form's ID within its plugin, without the load-order index. Editor IDs work with powerofthree's Tweaks. Forms created in play (`0xFF`) can't be named.
7. **Player-visible text** can be a `$KEY` from a translation file.

## 3. Definitions

| Kind | Defines | Its handler |
| --- | --- | --- |
| `crimes` | what can be reported: fields, tags | — |
| `encounters` | an encounter: its quest, its enforcer alias, its timeout and its responses | the quest: brings the enforcer, shows the encounter, carries out the responses |
| `punishments` | something a sentence can impose: parameters, requirement | carries it out |
| `presenters` | a way to hold custody and show sentencing: its quest, its timeout, and an enforcer alias if it uses the enforcer | runs custody and sentencing |

`handler` names a running quest, such as `Labor.esp|0x800`, whose scripts receive CnP's events ([05 §2](05-extension-api.md#handlers)). A punishment can
instead name a built-in handler: `cnp:fine`, `cnp:confiscation` or `cnp:jail`.

Definition files are checked when the game starts. Each must match its schema, every handler, alias and form it names must exist, and each ID is defined
only once, across crimes, encounters, responses, punishments and presenters, so two mods that define the same crime, such as two reporters of the engine's
crimes, are an error. An error stops CnP ([02 §6](02-architecture.md#6-lifecycle)).

### 3.1 Crimes

```jsonc
{ "crimes": {
    "talos:worship": { "title": "$Talos_Worship", "tags": ["heresy"], "fields": { "shrine": "form" } } } }
```

| Field of a crime | Says |
| --- | --- |
| `title` | its name, shown to the player |
| `tags` | plain names that the law matches it by, such as `violent` |
| `fields` | what a report of it carries, each with its type, as params are declared ([§3.3](#33-punishments-and-presenters)) |

### 3.2 Encounters

```jsonc
{ "encounters": {
    // The guards' arrest conversation.
    "guards:arrest": {
      "title": "$Guards_Arrest",
      "handler": "VanillaGuardScenes.esp|0x800",
      "alias": "Enforcer",
      "timeoutHours": 1,
      "responses": {
        "guards:resist":     { "label": "$Guards_Resist",    "description": "$Guards_Resist_Desc" },
        "guards:bribe":      { "label": "$Guards_Bribe",     "description": "$Guards_Bribe_Desc", "params": { "price": "int" } },
        "guards:persuade":   { "label": "$Guards_Persuade",  "description": "$Guards_Persuade_Desc" },
        "guards:influence":  { "label": "$Guards_Influence", "description": "$Guards_Influence_Desc" },
        "guards:never_mind": { "label": "$Guards_NeverMind", "description": "$Guards_NeverMind_Desc" } } },

    // An ambush on the road.
    "ambush:roadside": {
      "title": "$Ambush_Roadside",
      "handler": "Ambush.esp|0x800",
      "alias": "Ambusher",
      "timeoutHours": 72,
      "params": { "gang": "int" },
      "responses": {
        "ambush:fight": { "label": "$Ambush_Fight", "description": "$Ambush_Fight_Desc" },
        "ambush:run":   { "label": "$Ambush_Run", "description": "$Ambush_Run_Desc" } } } } }
```

| Field | Says |
| --- | --- |
| `title` | the name shown for it |
| `handler` | the encounter's quest. Required |
| `alias` | the name of the enforcer alias, a reference alias on that quest. Required. CnP fills it to begin an encounter, and clears it when the encounter ends ([03 §3.6](03-engine-integration.md#36-beginning-an-encounter)) |
| `timeoutHours` | game hours from the encounter's beginning after which CnP cancels it. Required |
| `responses` | the responses the encounter has |
| `params` | its parameters, with their types ([§3.3](#33-punishments-and-presenters)). The enforcement rule that starts it sets their values |

| Field of a response | Says |
| --- | --- |
| `label` | the text shown for it. Required |
| `description` | a short text that tells the player what the response is. CnP's menu shows it with the label |
| `params` | the parameters the law sets for it, with their types, such as a bribe's price |

What a response tests and leads to is in its mod's code ([01 §5](01-concepts.md#5-encounters), [05 §2](05-extension-api.md#handlers)).

### 3.3 Punishments and presenters

```jsonc
{ "punishments": {
    "labor:service": { "title": "$Labor", "params": { "days": "int" }, "handler": "Labor.esp|0x800",
                       "requires": "=offender.av('Health') >= 50" } },
  "presenters": {
    "magistrate:court": { "title": "$Courtroom", "handler": "Magistrate.esp|0x800", "alias": "Bailiff", "timeoutHours": 24,
                          "params": { "courtroom": "form" } } } }
```

- `params` gives each parameter's type: `int`, `float`, `bool`, `string` or `form`. A parameter that the law doesn't set has its type's empty value: 0,
  false, empty text or no form. Encounters, responses and presenters declare params the same way, and crimes their `fields`.
- `requires` is an expression that says whether the punishment can be carried out now; presenters ask with `MeetsRequirement`. CnP starts the
  punishment even when it is false, and the handler fails a punishment it can't carry out.
- A punishment that names a built-in handler declares the params that handler reads: `gold` for `cnp:fine`; `days`, `skillLoss` and
  `keepBelongings` for `cnp:jail`; none for `cnp:confiscation`. A second fine with `cnp:fine` is a punishment of its own, and merges apart from
  `skyrim:fine`.

| Field of a presenter | Says |
| --- | --- |
| `title` | the name shown for it |
| `handler` | the presenter's quest. Required |
| `alias` | the name of an enforcer alias, a reference alias on that quest. Optional. CnP fills it with the NPC the player submits to, and clears it when custody ends ([01 §6.1](01-concepts.md#61-submitting-to-an-npc)) |
| `timeoutHours` | game hours from the beginning of custody after which CnP ends custody. Required |
| `params` | its parameters, with their types. Each jurisdiction sets their values in `presenterParams` ([§4.2](#42-codes-and-jurisdictions)) |

A presenter runs custody and sentencing for the jurisdictions that name it ([§4.2](#42-codes-and-jurisdictions)).

### 3.4 The engine's definitions

CnP's built-in definitions are the engine's fine, confiscation and jail, as punishments that its built-in handlers carry out as the original game does
([03 §3.5](03-engine-integration.md#35-built-in-handlers-for-punishments)), and the crime `skyrim:jail_escape`, which its jail reports. The engine's other
crimes are defined and reported by CnP Starter Pack - Vanilla Reports, or by a mod installed in its place
([03 §5.3](03-engine-integration.md#53-vanilla-reports)); any mod can report them.

```jsonc
// CnP's built-in definitions
{ "crimes": {
    "skyrim:jail_escape": { "title": "$CnP_Crime_JailEscape" } },
  "punishments": {
    "skyrim:fine":         { "title": "$CnP_Fine", "params": { "gold": "int" }, "handler": "cnp:fine",
                             "requires": "=offender.gold >= params.gold" },
    "skyrim:confiscation": { "title": "$CnP_Confiscation", "handler": "cnp:confiscation" },
    "skyrim:jail":         { "title": "$CnP_Jail", "handler": "cnp:jail",
                             "params": { "days": "int", "skillLoss": "int", "keepBelongings": "bool" } } } }
```

```jsonc
// Vanilla Reports' definitions, in part
{ "crimes": {
    "skyrim:theft": { "title": "$VanillaReports_Theft", "tags": ["property"],
                      "fields": { "item": "form", "count": "int", "unitValue": "int", "owner": "form" } } } }
```

- `skyrim:jail`'s `skillLoss` is how many times a skill loses its progress. `keepBelongings` leaves the player their belongings and clothes.

| Crime | Defined by | Reported when | Tags | Fields |
| --- | --- | --- | --- | --- |
| `skyrim:theft` | Vanilla Reports | stealing | `property` | `item`, `count`, `unitValue`, `owner` |
| `skyrim:pickpocket` | Vanilla Reports | pickpocketing | `property` | |
| `skyrim:trespass`, `skyrim:werewolf` | Vanilla Reports | as named | | |
| `skyrim:assault`, `skyrim:murder` | Vanilla Reports | as named | `violent` | |
| `skyrim:jail_escape` | CnP | escaping from a jail punishment of `cnp:jail` | | |

## 4. The law

| Section | Says | § |
| --- | --- | --- |
| `statutes` | incident → charge, with punishments | 4.1 |
| `codes` | which statutes apply together | 4.2 |
| `jurisdictions` | faction → code, enforcement rules, presenter, what it forgets and shares, territory | 4.2 |
| `enforcement` | named sets of enforcement rules: in which case, which NPCs start which encounter | 4.3 |
| `encounters` | per encounter: which of its responses can be used, and when | 4.4 |
| `modifiers` | what can change a sentence, and when it is available | 4.5 |
| `punishments` | per punishment: order, merging, conversions | 4.5 |

The law is data, and holds its own numbers. What needs code is a C++ function the law calls: `"gold": "=arson.damage(incident.building) * 0.8"`.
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

### 4.1 Statutes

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

| Field | Says |
| --- | --- |
| `title` | the name shown for it |
| `match` | the incidents it is about, by `crimes` and `tags`. Without it: every incident |
| `when`, `conditions` | a further condition |
| `punishments` | named entries, each with the `punishment` it imposes (required), its `params`, and its own `when` and `conditions` |

- **`match`:** an item matches if, for each field given, it matches one entry of that field's list. So `crimes` and `tags` together match the listed
  crimes that carry a listed tag. An enforcement rule's `due` selects punishments due apart from the charge fields ([§4.3](#43-enforcement)).
- **Each statute of the code whose `match`, `when` and `conditions` hold for an incident makes a charge,** even when none of its punishments
  apply: the incident is then sentenced with nothing imposed. Two entries of one statute that impose the same punishment merge by its rule ([§4.5](#45-modifiers-and-punishments)).

### 4.2 Codes and jurisdictions

```jsonc
{ "codes": {
    "realism:hold":     { "statutes": { "realism:theft": {}, "realism:assault": {}, "realism:murder": {} } },
    // Whiterun has a code of its own, so that a change to it applies there only.
    "realism:whiterun": { "statutes": { "realism:theft": {}, "realism:assault": {}, "realism:murder": {} } } },
  "jurisdictions": {
    "skyrim:whiterun": { "faction": "CrimeFactionWhiterun", "code": "realism:whiterun", "enforcement": "realism:whiterun",
                         "presenter": "magistrate:court", "presenterParams": { "courtroom": "Magistrate.esp|0x812" },
      "forget": { "petty": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" },
                  "brawl": { "match": { "crimes": ["skyrim:assault"] }, "afterDays": 30 } },
      "share":  { "allies": { "match": { "tags": ["violent"] }, "with": ["skyrim:haafingar", "skyrim:reach"], "afterDays": 2,
                              "when": "=global('CivilWar.esp|0x801') == 0" } } },
    "skyrim:raven_rock": { "faction": "DLC2CrimeRavenRockFaction", "code": "realism:hold", "enforcement": "realism:raven_rock",
                           "presenter": "guards:conversation", "territory": ["DLC2SolstheimLocation"] },
    // Every other crime faction.
    "skyrim:others":   { "code": "realism:hold", "presenter": "guards:conversation" } } }
```

**Codes.** A code lists its statutes by ID. `{}` applies a statute as it is; any other value is a JSON Merge Patch (RFC 7396) of the statute that applies
in this code only: `{ "when": "=false" }` turns it off there.

| Field of a jurisdiction | Says |
| --- | --- |
| `faction` | the crime faction behind it. Without it, the jurisdiction covers every crime faction that no other jurisdiction names, and acts for each of them separately. One jurisdiction per faction, and one without |
| `code` | the code it applies. Required |
| `enforcement` | the set of enforcement rules it uses ([§4.3](#43-enforcement)). Without it, no NPC comes for its charges |
| `presenter` | the presenter of its sentencing. Required |
| `presenterParams` | the values of its presenter's params |
| `forget`, `share` | what it forgets, and what it shares with which jurisdictions ([01 §3.1](01-concepts.md#31-what-a-jurisdiction-knows)) |
| `territory` | its locations, and those inside them. Without it: the locations that name its faction, as the nine holds do |

| Field of a `forget` entry | Says |
| --- | --- |
| `match` | the incidents it is about, by `crimes` and `tags`. Without it: every incident |
| `afterDays` | the days after which they are forgotten. Required |
| `while` | when the days count |

| Field of a `share` entry | Says |
| --- | --- |
| `match` | the incidents it is about, by `crimes` and `tags`. Without it: every incident |
| `with` | the jurisdictions it shares them with. Required |
| `afterDays` | the days after which they are shared. Without it: at once |
| `when`, `conditions` | a further condition |

- **`forget`:** an incident that no entry matches is never forgotten. If several entries match, the one with the largest `afterDays` applies. The days
  count from when the jurisdiction learned of the incident, while the entry's `while` holds. When the jurisdiction learns of another incident that the
  entry matches, the count starts again for every incident that entry applies to.
- **Forgetting and sharing** are worked out together from what the jurisdictions knew before, so `incidents` in `forget` or `share` doesn't see what is
  forgotten or shared at the same time.
- **`share`:** only the jurisdiction an incident was reported to shares it, and only while it knows it. For the jurisdiction it is shared with, learning
  of it starts the incident's `days_known` there ([05 §4](05-extension-api.md#4-expressions)). What was shared stays known after
  the entry is removed.
- **`away()`** is true while the player's location isn't in the jurisdiction's territory. Open wilderness mostly has no location, so it counts as away.

### 4.3 Enforcement

The enforcement rules below, with `vigilants` from [01 §4](01-concepts.md#4-enforcement), make up Whiterun's set `realism:whiterun`. Raven Rock's set
`realism:raven_rock` has the same rules for its own faction's guards.

```jsonc
{ "enforcement": { "realism:whiterun": {
    "kill": {
      "order": 10,
      "match": { "crimes": ["skyrim:murder"] },
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["IsGuard == 1"] },
      "encounter": "guards:attack" },
    "resisted": {
      "order": 15,
      "when": "=days_since('guards:resist') < 2 / 24",
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["IsGuard == 1"] },
      "encounter": "guards:attack" },
    "hunt": {
      "order": 20,
      "match": { "crimes": ["skyrim:murder"] },
      "when": "=charge.days >= 7",
      "who": { "faction": "Hunters.esp|0x805" },
      "encounter": "ambush:roadside",
      "params": { "gang": "=clamp(1, charges('skyrim:murder'), 5)" } },
    "arrest": {
      "order": 30,
      "when": "=days_since('guards:arrest') >= 1 or charge.days < 1 / 24",
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["IsGuard == 1"] },
      "encounter": "guards:arrest" } } } }
```

| Field | Says |
| --- | --- |
| `match` | what it is about. `crimes`, `tags`, `statutes` and `punishments` (charges that impose one of them) select charges; `due` selects punishments due, by ID. A rule with only charge fields ignores punishments due, one with only `due` ignores charges, and one with both matches the charges its charge fields select and the punishments due that `due` selects. Without `match`: every charge and punishment due, so a rule without `match` and with a high `order` covers everything else |
| `when`, `conditions` | a further condition, tested for each charge it matches: it applies if one passes. For a punishment due, `charge.days` is the days since it became due, and the rest of `charge` is empty |
| `who` | which NPCs: at least one of `faction`, `keyword` and `conditions`, and an NPC must match all that are given. The conditions are checked on the NPC, with the player as target: `{ "faction": "CrimeFactionWhiterun", "conditions": ["IsGuard == 1", "GetDetected PlayerRef == 1"] }` is Whiterun's guards who see the player. Required |
| `encounter` | the encounter they start. Required |
| `params` | the values of that encounter's params |
| `order` | lower wins; with equal orders, by the jurisdiction's ID, then the rule's name, alphabetically. Required |

**How CnP chooses.** While enforcement isn't waiting ([01 §4](01-concepts.md#4-enforcement)), CnP goes through the rules that apply, in every jurisdiction,
lowest `order` first. It takes the first rule that has a usable NPC and begins that rule's encounter with the usable NPC nearest the player. A usable NPC is
loaded, alive, matched by the rule's `who`, not in combat, not in a scene and not the player's follower. A rule without one is passed over.

- **Seeing and distance are conditions in `who`.** A condition that the NPC detects the player makes enforcement "on sight".
- **Retries are conditions** on the response log, `days_since(id)` ([05 §4](05-extension-api.md#4-expressions)), and on when a charge was reported, `charge.days`: the rule
  `arrest` above sends a guard once a day, and at once after a new report.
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

The law says, per encounter, which of its responses can be used, and with which params.

- `{}` means always; `when` and `conditions` limit a response, and `params` sets its params. A response that isn't listed can't be used. CnP answers
  `GetResponses` from this section.
- An encounter's entry holds only `responses`, so an encounter without responses, such as `guards:attack`, has no entry.
- **Params** of encounters, responses and presenters are worked out when their mod reads them. An encounter's come from the enforcement rule that began
  it, and have their types' empty values if the law doesn't have that rule.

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

| Field of a modifier | Says |
| --- | --- |
| `label` | the text the presenter offers it by. Required |
| `when`, `conditions` | when it is available: tested once for the whole sentence, so it reads the charges (`charges`) but not `charge` |
| `match` | the charges it changes, by `crimes`, `tags` and `statutes`. Without it: all the charges |
| `effects` | named entries, each one of `scale` (`punishment`, `param`, `by`), `add` (`punishment`, `params`) or `remove` (`punishment`) |

| Field of a conversion | Says |
| --- | --- |
| `label` | the text the presenter offers it by. Required |
| `to` | the punishment it converts into. Required |
| `partial` | the parameter that can be converted in part |
| `when`, `conditions` | when it is available |
| `params` | the values of the punishment it converts into. They can read `from`, the part being converted, and `params`, the whole punishment being converted |

- **Modifiers:** `effects` scale, add or remove punishments: a modifier's scales apply first, then its adds, then its removes. `match` limits a modifier to the charges it matches, whose values it changes before they merge; its effects can read `charge`, and an `add`
  adds once per matched charge. Without `match`, it applies to the punishments of all the charges, once they merge. Modifiers with `match` apply first, then the others,
  each in the order the presenter gives them. Punishments still due join the sentence after the modifiers, as they are.
- **Whole numbers:** an `int` parameter is cut toward zero after each step, so halving 151 gives 75.
- **`order`:** punishments are carried out lower first, and those with equal orders by ID, alphabetically. One without an order comes last.
- **`merge`** is `sum`, `max`, or an expression over two values, such as `"=min(total, next)"`. A parameter without `merge` keeps the largest number,
  true if any `bool` is true, and the first text or form. Values merge in the order the incidents were reported, then punishments due.
- **`conversions`:** without `partial`, a conversion is all or nothing. In a partial conversion, the parameters merged by `sum` are split in
  proportion, and the others stay whole on both sides. The punishment it produces merges with any punishment of that kind already in the sentence.
  Only what didn't come from a conversion can be converted; what remains after a partial conversion can be converted again.

## 5. Changing the law

### 5.1 Changes and checks

CnP's menu, an import and a mod all change the law with the same calls ([05 §2](05-extension-api.md#2-papyrus)). A call names a part of the law by a path: a JSON
Pointer (RFC 6901) into the law, such as `/codes/realism:whiterun/statutes/realism:theft`. The empty path is the whole law.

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

To uninstall a mod, the player takes its content out of the law, pardons the open incidents of its crimes and clears its punishments due (in CnP's menu or the console), lets what it has
running end, saves, and then uninstalls it.

### 5.3 Law files

```text
Data/SKSE/Plugins/CrimeAndPunishment/Laws/<name>.json
```

A law file holds a whole law, or parts to merge into one as a JSON Merge Patch (RFC 7396). Mods install them and players share them; the player imports them, and a mod can merge its
own into the law ([05 §3](05-extension-api.md#3-papyrus-examples)). Exports are written to the same folder, so a law can be used in another save or shared.

### 5.4 Mods that change the law

A mod that changes the law is responsible for what it changes:

- It reads what the player has set, and changes only what it needs.
- It adds its content once, so that what the player removes stays removed.
- When it puts something back, it first checks that the player hasn't changed it in the meantime.

A war mod can triple Whiterun's theft fine when a siege begins and put back the player's value when it ends ([05 §3](05-extension-api.md#3-papyrus-examples)). It
can also add, once, a part of the law that reads a global variable of its plugin, and from then on only set the variable:
`"when": "=global('CivilWar.esp|0x802') == 1"`.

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
