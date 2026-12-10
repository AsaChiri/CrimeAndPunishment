# 04 — Definitions & the Law

What the two kinds of data are for, and how CnP reads and changes them. Their formats, with examples, are in the [reference](../guide/reference.md),
and their shapes in the JSON Schemas for [definitions](../../CrimeAndPunishment/schemas/definitions.schema.json) and
[the law](../../CrimeAndPunishment/schemas/law.schema.json). Terms are defined in [01 §2](01-concepts.md#2-terms).

## 1. Two kinds of data

| | Definitions | The law |
| --- | --- | --- |
| Is | content: what exists, and what carries it out | config: when content is used, and what follows |
| Comes from | CnP, for the engine's fine, confiscation and jail and the escape from the engine's jail; definition files that mods ship | the player: CnP's menu, law files, and mods through the API |
| Kept | in the definition files | in the save, one per save |
| Changes | when the game starts | at any time (§5) |

The law names definitions by ID, so one mod's crime can be charged with another's punishment, and a third's NPCs can start a fourth's encounter. Its
sections `crimes`, `encounters` and `punishments` configure the definitions of the same kind, by ID.

## 2. Format

- **JSON with comments,** checked against its schema, so that the menu, mods and players edit the same data, and an editor can check a file.
- **IDs** are `namespace:name`, so that each mod defines its own; tags, fields and params are plain names. Names ignore case.
- **Maps with named entries** for anything that may be changed in part, so that a JSON Pointer names each part and a JSON Merge Patch changes it. Lists
  are only for plain sets, such as tags, and are replaced as a whole.
- **A string starting with `=` is an expression** ([05 §3](05-extension-api.md#3-expressions)); everything else is literal.
- **Forms** are `0x123~Plugin.esp`, the form's ID within its plugin, and **conditions** are Creation Kit conditions as text, both read as Dynamic String
  Distributor's condition parser reads them ([06 §2](06-tooling-and-roadmap.md#2-dependencies)).

## 3. Definitions

| Kind | Defines | Its handler |
| --- | --- | --- |
| `crimes` | what can be reported: fields, tags | — |
| `encounters` | an encounter: its quest, its enforcer alias, its timeout and its responses | the quest: brings the enforcer, shows the encounter, carries out the responses |
| `punishments` | something a sentence can impose: params, requirement | carries it out |
| `presenters` | a way to hold custody and show sentencing: its quest, its timeout, and an enforcer alias if it uses the enforcer | runs custody and sentencing |

Definition files are checked when the game starts: each must match its schema, every handler, alias and form it names must exist, and each ID is
defined only once, across crimes, encounters, responses, punishments and presenters. An error stops CnP ([02 §6](02-architecture.md#6-lifecycle)).

CnP's built-in definitions ([builtin-definitions.json](../../CrimeAndPunishment/src/core/data/builtin-definitions.json)) are the engine's fine,
confiscation and jail, as punishments that its built-in handlers carry out ([03 §3.5](03-engine-integration.md#35-built-in-handlers-for-punishments)),
and the crime `skyrim:jail_escape`. The engine's other crimes are Vanilla Reports' ([03 §5.3](03-engine-integration.md#53-vanilla-reports)).

## 4. The law

The law is data, and holds its own numbers. What needs code is a C++ function the law calls, such as `necromancy.skill` of
[`example-cpp`](../../mods/ExampleCpp). Expressions call only C++ functions, so a Papyrus mod keeps what the law should read in a global variable of
its own plugin, read with `global(form)` or the condition `GetGlobalValue`.

| Need | How it is written |
| --- | --- |
| Fixed or proportional penalty | a number, or an expression |
| "Over 1000 gold, also jail" | `when` on one punishment |
| Repeat offenders, "third break-in in one night" | `record.charges(name, days)`, `incidents(name, days)` |
| Victim or offender status | `victim.…` and `offender.…`; for the offender, also Creation Kit conditions |
| War, curfew, a new jarl | a global variable the law reads, or a mod that changes the law (§5.4) |
| Only crimes from a certain time | `incident.days` against `today()` and a day a mod keeps in a global variable |
| Guards attack after the player resisted | `days_since('guards:resist')` in an enforcement rule |
| Chance | `roll(key, min, max)` in a statute, always the same for the same incident |

- Each **jurisdiction** names its crime faction, which no other names, and holds its **statutes**, which make charges, its enforcement rules and its
  presenter. A statute's ID names it in each jurisdiction that has one by that ID, so a modifier or an expression can name theft in every hold.
- **Enforcement rules** are chosen lowest `order` first, in every jurisdiction, and the first whose NPCs are there wins
  ([01 §4](01-concepts.md#4-enforcement)).
- **Modifiers** with `match` change the charges they match before they merge; the others change the merged punishments. Punishments still due join
  the sentence after the modifiers.

## 5. Changing the law

### 5.1 Changes and checks

CnP's menu, an import and a mod all change the law with the same calls. A call names a part of the law by a JSON Pointer (RFC 6901), such as
`/jurisdictions/skyrim:whiterun/statutes/realism:theft`. Before a change takes effect, the resulting law must match the schema, resolve everything it names
(§5.2) and compile. If a step fails, the change is refused with an error and the law stays as it was; readers never see a partly changed law. Each
accepted change sends `CnP_LawChanged`.

### 5.2 Everything it names resolves

Every name in the law must resolve to a part of the law, an installed definition or a param it declares, a registered function, or a form of a
loaded plugin, also the names an expression passes to a built-in function, such as the crime in `incidents('skyrim:theft')`. Tags need no installed
crime.

When a save is loaded, the saved law is checked the same way, and what the save has running must be installed: the running encounter, the presenter of
custody, the punishments due or being carried out, and the crimes of open incidents. If a check fails, CnP stops for that session
([02 §6](02-architecture.md#6-lifecycle)). To uninstall a mod, the player takes its content out of the law, pardons the open incidents of its crimes,
clears its punishments due, lets what it has running end, saves, and then uninstalls it.

### 5.3 Law files

A law file, in the folder `Laws`, holds a whole law, or parts to merge into one as a JSON Merge Patch (RFC 7396). Mods install them and players share
them; the player imports them, and a mod can merge its own into the law. Exports are written to the same folder.

### 5.4 Mods that change the law

The law is the player's, so a mod that changes it:

- reads what the player has set, and changes only what it needs;
- adds its content once, so that what the player removes stays removed;
- puts something back only if the player hasn't changed it in the meantime.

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

Taking a statute out of a jurisdiction removes its charges there; putting it back brings them back, because the incidents remain. A statute that the law
names elsewhere can't be taken out of the last jurisdiction that has it. Pardoned incidents stay closed.
