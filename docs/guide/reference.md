# Reference

The data formats, the expressions, and the events of CnP's API. The shapes of the files, with their required keys and defaults, are the JSON Schemas
for [definitions](../../CrimeAndPunishment/schemas/definitions.schema.json) and [the law](../../CrimeAndPunishment/schemas/law.schema.json); the
functions are in [`CnP.psc`](../../CrimeAndPunishment/papyrus/CnP.psc) and [`CnP/API.h`](../../CrimeAndPunishment/include/CnP/API.h). The words
used here are defined in the [concepts](../design/01-concepts.md#2-terms).

## Files

```text
Data/SKSE/Plugins/CrimeAndPunishment/
├── Definitions/<mod>/*.json   a mod's definitions, split in any way
└── Laws/<name>.json           law files: mods', shared ones, and exports
```

- **JSON with comments.** Add `"$schema"` to check a file in your editor.
- **IDs** are `namespace:name`, such as `skyrim:theft`. Tags, fields and params are plain names, so a tag has no colon. IDs and every other name
  ignore case.
- **Forms** are `0x123~Plugin.esp`, the form's ID within its plugin, so `0x800~MyMod.esp` works for a light plugin too. With powerofthree's Tweaks,
  an editor ID works too. With MergeMapper, a form of a plugin merged into another is found in the merge. Forms created in play can't be named.
- **A text starting with `=` is an [expression](#expressions).** Everything else is literal.
- **`when`** holds when its expression isn't 0. **`conditions`** are Creation Kit conditions, `Subject Function Param [Param] Op Value [AND|OR]`,
  with `NONE` for a parameter the function doesn't take, such as `"Self IsGuard NONE == 1"`; all of them must hold. Where both are given, both must
  hold.
- **Titles, labels and descriptions** are text, or a `$KEY` of a translation file, `Interface/Translations/<name>_<LANGUAGE>.txt`, where `<name>`
  is the folder of definitions or the law file's name ([Translating](modding.md#translating)).

## Definitions

A mod's content, read when the game starts. Each ID is defined once across all mods, so each mod defines its own in its own namespace. A definition
file that doesn't match its schema, or names a quest, alias or form that doesn't exist, stops CnP for that session, and the menu lists the errors.

| Kind | Defines | Its handler |
| --- | --- | --- |
| `crimes` | what can be reported: its fields and tags | none |
| `encounters` | what happens when an NPC comes for the player: its quest, its enforcer alias, its timeout, its params and its responses | the quest |
| `punishments` | what a sentence can impose: its params, and what it requires | a quest, or a built-in handler |
| `presenters` | how custody and sentencing go: its quest, its timeout, its params, and an enforcer alias if it uses the enforcer | the quest |

A handler is a quest that runs, whose scripts get [CnP's events](#handlers), named by its form, such as `"handler": "0x800~MyMod.esp"`.

```jsonc
{ "crimes": {
    "talos:worship": { "title": "$Talos_Worship", "tags": ["heresy"], "fields": { "shrine": "form" } } },

  "encounters": {
    "ambush:roadside": {
      "title": "$Ambush_Roadside",
      "handler": "0x800~CnPExampleAmbush.esp",
      "alias": "Ambusher",
      "timeoutHours": 72,
      "params": { "gang": "int" },
      "responses": {
        "ambush:fight": { "label": "$Ambush_Fight", "description": "$Ambush_Fight_Desc" },
        "ambush:run":   { "label": "$Ambush_Run", "description": "$Ambush_Run_Desc" } } } },

  "punishments": {
    "labor:service": { "title": "$Labor", "params": { "days": "int" }, "handler": "0x800~Labor.esp",
                       "requires": "=offender.av('Health') >= 50" } },

  "presenters": {
    "magistrate:court": { "title": "$Magistrate_Court", "handler": "0x800~CnPExampleMagistrate.esp", "alias": "Bailiff",
                          "timeoutHours": 24, "params": { "courtroom": "form" } } } }
```

- **Params** are `int`, `float`, `bool`, `string` or `form`. The law sets their values: an encounter's in the enforcement rule that starts it, a
  response's in the law's encounter, a presenter's in each jurisdiction, a punishment's in the statute, modifier or conversion that gives it.
- **`requires`** says what a punishment needs to be carried out now, such as enough gold for a fine. A presenter asks it (`MeetsRequirement`); CnP
  starts the punishment even when it doesn't hold, and its handler fails it.
- **CnP's own definitions** are the engine's punishments `skyrim:fine`, `skyrim:confiscation` and `skyrim:jail`, carried out by the built-in handlers
  `cnp:fine`, `cnp:confiscation` and `cnp:jail`, and the crime `skyrim:jail_escape`, which CnP reports for an escape from the engine's jail
  ([builtin-definitions.json](../../CrimeAndPunishment/src/core/data/builtin-definitions.json)). A punishment of a mod can name a built-in handler,
  with the params that handler reads: it is a punishment of its own, and merges apart from CnP's.
- **The engine's crimes** are Vanilla Reports' ([crimes.json](../../mods/VanillaReports/SKSE/Plugins/CrimeAndPunishment/Definitions/VanillaReports/crimes.json)):
  `skyrim:theft` and `skyrim:horse_theft` (tagged `property`, with the item, how many, what one is worth and the owner), `skyrim:pickpocket`
  (`property`), `skyrim:assault` and `skyrim:murder` (`violent`), `skyrim:trespass`, `skyrim:werewolf`, `skyrim:disturbing_the_peace` and
  `skyrim:obstruction`.

## The law

The player's config, saved with the game; a law file holds a law, or the parts to merge into one. Its sections:

| Section | Holds |
| --- | --- |
| `crimes` | per installed crime, whether it is turned off |
| `jurisdictions` | per crime faction: its statutes, its enforcement rules, its presenter, what it forgets and shares, its territory |
| `encounters` | per encounter: which of its responses can be used, when, and with which params |
| `modifiers` | what can change a sentence, and when it is available |
| `punishments` | per punishment: its order, how its params merge, and its conversions |

### Crimes

A crime is registered while a mod defines it and the law doesn't turn it off; only a registered crime's reports are taken. A mod that reports theft
its own way defines its own crime, and the law turns Vanilla Reports' off:

```jsonc
{ "crimes": { "skyrim:theft": { "off": true } } }
```

What was recorded before stays.

### Jurisdictions

```jsonc
{ "jurisdictions": {
    "skyrim:whiterun": { "faction": "CrimeFactionWhiterun",
                         "presenter": "magistrate:court", "presenterParams": { "courtroom": "0xDD050~Skyrim.esm" },
      "forget": { "petty": { "match": { "tags": ["property"] }, "afterDays": 7, "while": "=away()" } },
      "share":  { "allies": { "match": { "tags": ["violent"] }, "with": ["skyrim:haafingar", "skyrim:reach"], "afterDays": 2 } } },
    // Haafingar knows of the Legion's crimes at once.
    "skyrim:legion": { "faction": "CrimeFactionImperial", "presenter": "guards:conversation",
                       "share": { "solitude": { "with": ["skyrim:haafingar"] } } } } }
```

- **Each jurisdiction names its crime faction**, which no other names, and holds its statutes and its enforcement rules. A report to a crime faction
  without a jurisdiction is dropped; the menu lists the game's crime factions that have none.
- **`forget`:** an incident an entry matches is forgotten after `afterDays`, counting only while `while` holds; the days start again when the
  jurisdiction learns of another such crime. One no entry matches is never forgotten. `away()` holds while the player is outside the territory:
  the locations that name the faction, or those `territory` lists, and those inside them. Open wilderness mostly has no location, so it counts as
  away.
- **`share`:** the jurisdiction tells others of the incidents it matches, after `afterDays` and while `when` holds. They judge them by their own
  statutes. Only the jurisdiction an incident was reported to shares it.

### Statutes

```jsonc
{ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:theft": {
    "title": "$Realism_Theft",
    "match": { "crimes": ["skyrim:theft"] },
    "when": "=incident.unitValue > 0",
    "punishments": {
      "fine":  { "punishment": "skyrim:fine", "params": { "gold": "=floor(incident.count * incident.unitValue * 0.5)" } },
      "goods": { "punishment": "skyrim:confiscation" },
      // Jail once three thefts were sentenced within 30 days.
      "cell":  { "punishment": "skyrim:jail", "when": "=record.charges('realism:theft', 30) >= 3", "params": { "days": 2 } }
    } } } } } }
```

Each statute of a jurisdiction whose `match`, `when` and `conditions` hold for an incident makes one charge, even when none of its punishments
apply. `match` names crimes, tags or both; without it, the statute matches every incident.

A statute's ID names the statutes with that ID in every jurisdiction: `record.charges('realism:theft', 30)` above counts the thefts sentenced in any
hold, and a modifier that matches `realism:theft` changes those charges in every hold. Jurisdictions that charge a crime alike each have the same
statute; one that charges it differently, such as Whiterun with a higher fine, has its own version under the same ID.

### Enforcement

```jsonc
{ "jurisdictions": { "skyrim:whiterun": { "enforcement": {
    "kill": {
      "order": 10,
      "match": { "crimes": ["skyrim:murder"] },
      "who": { "faction": "CrimeFactionWhiterun", "conditions": ["Self IsGuard NONE == 1", "Self GetDetected PlayerRef == 1"] },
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
      "encounter": "guards:arrest" } } } } }
```

- **A rule applies** while a charge or punishment due of its jurisdiction matches it (`match`: a charge by `crimes`, `tags`, `statutes` or
  `punishments`, a punishment due by `due`) and its `when` holds for it.
- **`who`** is a faction, a keyword and conditions, all of which an NPC must match. Conditions are checked on the NPC, with the player as target:
  seeing the player and distance are conditions.
- **How CnP chooses:** while enforcement isn't waiting, it goes through the rules that apply, in every jurisdiction, lowest `order` first, and
  takes the first that has a usable NPC: loaded, alive, matched by `who`, not in combat, not in a scene and not the player's follower. It begins
  that rule's encounter with the usable NPC nearest the player. Above, a murderer seen by a guard is attacked, because `kill` comes before
  `arrest`.
- **Retries are conditions:** `days_since` reads when an encounter last ended or a response was last chosen, and `charge.days` the days since the charge's
  incident was reported. `arrest` above begins an arrest once a day, and at once after a new report.

### Encounters

```jsonc
{ "encounters": {
    "guards:arrest": { "responses": {
      "guards:resist": {},
      "guards:bribe":  { "when": "=charges('skyrim:murder') == 0", "params": { "price": "=300 * incidents('')" } },
      "guards:persuade": { "when": "=offender.av('Speechcraft') >= 50" } } } } }
```

A response that the law's encounter doesn't list can't be used; `{}` means always. Params are worked out from the law in force when the encounter's
mod reads them.

### Modifiers and punishments

```jsonc
{ "modifiers": { "vanilla:guild_influence": {
    "label": "$Vanilla_Guild",
    "when": "=jurisdiction.is('skyrim:whiterun') and global('TGCrimeWhiterunTaken') == 1",
    "effects": { "halve": { "scale": { "punishment": "skyrim:fine", "param": "gold", "by": 0.5 } },
                 "keep":  { "remove": { "punishment": "skyrim:confiscation" } } } } },

  "punishments": {
    "skyrim:confiscation": { "order": 10 },
    // Pay, or serve days to avoid paying.
    "skyrim:fine": { "order": 20, "merge": { "gold": "sum" },
      "conversions": { "serve": { "label": "$Vanilla_Serve", "to": "skyrim:jail",
        "params": { "days": "=clamp(1, trunc(from.gold / 100), 7)", "skillLoss": "=trunc(from.gold / 10)" } } } },
    // Serve, or pay 200 a day to reduce the days, unless it was murder.
    "skyrim:jail": { "order": 30, "merge": { "days": "sum", "skillLoss": "sum" },
      "conversions": { "buy_off": { "label": "$Realism_BuyOff", "to": "skyrim:fine", "partial": "days",
        "when": "=charges('skyrim:murder') == 0", "params": { "gold": "=from.days * 200" } } } } } }
```

- **A modifier's effect** scales, adds or removes a punishment. A modifier with `match` changes the charges it matches, before they merge; one
  without changes the merged punishments. A presenter chooses which available modifiers to apply.
- **Merging:** the charges' punishments merge per punishment. `merge` says how each param combines: `sum`, `max`, or an expression of `total`
  and `next`. A param without `merge` keeps the largest number, `true` if any is true, and the first text or form.
- **Punishments still due** join the sentence after the modifiers, as they are.
- **Conversions** turn a punishment, or the part `partial` names, into another; what a conversion makes can't be converted again. Punishments are
  carried out by `order`, lowest first.

### Changing the law

The menu, an import and a mod make the same changes. A change names a part of the law by a JSON Pointer, such as
`/jurisdictions/skyrim:whiterun/statutes/realism:murder`, and is refused, leaving the law as it was, unless the resulting law matches the schema, everything
it names exists, and its expressions compile.

| When the law changes | |
| --- | --- |
| open incidents | their charges are worked out again, whenever the crime happened |
| what jurisdictions know | forgetting and sharing follow the new law; what was forgotten stays forgotten |
| enforcement | the rules are applied again |
| the running encounter | its usable responses are worked out again; it is cancelled if nothing is left to sentence |
| custody | ends if nothing is left to sentence |
| a sentence not yet accepted | is out of date: the presenter asks again |
| punishments due, the criminal record | stay as they are |

## Expressions

A text starting with `=` is an [ExprTk](https://www.partow.net/programming/exprtk/) expression without loops, assignment or variables, so it always
ends and changes nothing. `if(condition, a, b)` is available, and text is written in single quotes: `charges('skyrim:murder')`. Each place of the law
reads what it has: statutes, `forget` and `share` make the charges, so they can't read them.

| Name | Gives |
| --- | --- |
| `incident.<field>`, `incident.days`, `incident.days_known`, `incident.id`, `incident.is(name)` | the incident a statute, `forget` or `share` looks at; `days` since it was reported, `days_known` since the jurisdiction learned of it |
| `charge.<field>`, `charge.days`, `charge.days_known` | the charge an enforcement rule tests, or a modifier with `match` changes; for a punishment due, the days count from when it became due |
| `roll(key, min, max)` | in statutes, `forget` and `share`: a whole number from `min` to `max`, always the same for the same incident and key |
| `offender`, `victim`, `enforcer`: `.av(name)`, `.gold`, `.level` | the player, the victim, the enforcer: an actor value such as `.av('Health')`, the gold carried, the level |
| the same: `.in_faction(form)`, `.has_perk(form)`, `.has_keyword(form)`, `.item_count(form)`, `.worn(form)` | 1 or 0, and how many for `item_count`; a form list matches if any of its forms does |
| `jurisdiction.is(id)`, `away()` | the jurisdiction; whether the player is outside its territory |
| `incidents(name, days, from)` | how many open incidents of a crime, tag or statute the jurisdiction knows of, or of all with `''`; reported within `days` if given, or learned of within them with `from` = `'known'` |
| `charges(name)` | how many charges of a crime, tag or statute the jurisdiction has, or of all with `''` |
| `record.charges(name, days, from)`, `record.charges_here(name, days, from)` | sentenced charges in the whole criminal record, or of those this jurisdiction sentenced; within `days` of the sentence if given, or of the report with `from` = `'report'` |
| `days_since(id)` | game days since an encounter last ended or a response was last chosen in this jurisdiction, a very large number if never; the log is cleared when the player is taken into its custody |
| `sentence.value(punishment, param)`, `sentence.has(punishment)` | the sentence being worked out |
| `params.<name>`, `from.<name>` | the punishment's params; the part being converted |
| `total`, `next` | in `merge`: the value merged so far, and the next one |
| `global(form)`, `today()` | a global variable's value; the current day, in game days |
| `<namespace>.<name>(...)` | a function a C++ mod registers |

- **Values:** `is`, `has`, `in_faction`, `worn` and `away` give 1 or 0; days are game days, so an hour is `1 / 24`.
- **Names:** a name without a colon is a tag; with one, it is a crime if one is installed with that ID, otherwise a statute.

## Handlers

CnP sends events to the scripts on a handler's quest:

| Named by | Event | The scripts then |
| --- | --- | --- |
| an encounter | `OnCnPEncounter(string asEncounter)`: it begins, and the enforcer alias is filled | let the alias bring the enforcer; offer submitting and the usable responses; call `ChooseResponse` and carry it out; call `SubmitTo` or `CancelEncounter` |
| | `OnCnPEncounterEnded(string asEncounter)`: it ended, however it ended, and the alias is cleared | stop |
| a presenter | `OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)`: the player is in custody, and the presenter's alias, if any, holds the NPC submitted to | hold the player; ask for modifiers, the sentence and conversions; present; call `AcceptSentence`, or `EndCustody` if the player gets away |
| | `OnCnPCustodyEnded(Faction akJurisdiction)`: custody ended, however it ended | stop presenting |
| a punishment | `OnCnPPunishment(string asPunishment)`: carry it out now | carry it out, then call `PunishmentDone` |
| | `OnCnPPunishmentEnded(string asPunishment)`: it ended: done, failed or cleared | stop |

## Events

Scripts listen with SKSE's `RegisterForModEvent`; the sender is the jurisdiction's faction. Each event is also sent to the Story Manager as a Script
Event, with the keyword of the same name from `CrimeAndPunishment.esm`, so a quest can start from it. C++ listens with `Listen`.

| Event | Text argument | Number argument |
| --- | --- | --- |
| `CnP_IncidentRecorded` | crime | incident |
| `CnP_EnforcementChanged` | — | — |
| `CnP_EncounterBegan` | encounter | — |
| `CnP_EncounterEnded` | encounter | 1 if the player submitted, 0 if it was cancelled |
| `CnP_ResponseChosen` | response | — |
| `CnP_SentenceAccepted` | — | — |
| `CnP_PunishmentEnded` | punishment | 1 if done, 0 if it failed, -1 if cleared |
| `CnP_SentenceDone` | `done`, or `failed` when a punishment failed | — |
| `CnP_LawChanged` | the path that changed, `""` for the whole law; no sender | — |

`CnP_EnforcementChanged`, without a sender, is sent when the rules that apply change, and when enforcement begins or stops waiting.
