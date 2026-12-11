# Working on Crime and Punishment

The design is in `docs/design` (01–07), with research in `docs/research`. Read the documents a change touches before changing it. Private notes, which are git-ignored,
are in `local/`: `verification-plan.md` (conversions, schedule, dev machine), `installed-mods.md`.

Keep what is learned about this project where it belongs (the docs, the test spec, the code), not in Claude's memory or in a file that collects notes.

## Design

- **CnP is the center, from the report on.** It takes over what the engine does by itself with a crime; all crime state is in CnP. It works out charges, which enforcement rules apply, usable
  responses, sentences and conversions, chooses the NPC that starts an encounter, tells handlers when to act, and answers the engine's questions, such as a faction's crime gold. The
  engine's jail carries out CnP's jail punishments. When scripts call the engine's crime functions, clearing a faction's crime gold or the prison pardons its
  jurisdiction, other changes to crime gold and paying it do nothing, and a jail they start is the engine's, as in the original game, and settles nothing
  in CnP: mods use CnP's API, and the CnP Starter Pack's versions of the original game's scripts report the crimes they add a bounty for (below). Detection,
  witnesses and whether and when a crime is reported are the reporter's: the engine and the mod that reports it. Dialogue and NPCs come from the engine and mods. CnP defines the engine's fine, confiscation and jail as punishments,
  with the built-in handlers `cnp:fine`, `cnp:confiscation` and `cnp:jail`, and escaping the engine's jail as a crime.
- **The law is the config, and it is the player's.** One per save, starting empty: the crimes it turns off, jurisdictions (each with its statutes, its enforcement rules, and what it forgets and shares), encounters (their responses),
  modifiers, and how punishments merge, convert and are ordered. The player sets it in CnP's menu and imports and exports it as JSON. Mods change it only through the API the menu uses,
  and are responsible for reading what the player has set first. A mod's own options belong in its own menu; what decides when something happens belongs in the law.
- **Mods provide content:** crimes and their reports, NPCs, encounters with their responses, punishments, presenters. The original game is among them, as the
  CnP Starter Pack, three parts in CnP's download, each developed as a separate mod that uses only CnP's public API: Vanilla Reports defines and reports the
  engine's crimes, also where the original game's scripts add a bounty, with versions of those scripts; Vanilla Scenes brings the guards', the
  Companions' and the bounty collector's encounters and presenters; and Vanilla Law is the Vanilla law file. Example law files that reproduce other mods ship as separate mods.
- **A crime is registered** while a mod defines it and the law doesn't turn it off; only registered crimes' reports are taken. Each mod defines crimes in its
  own namespace, so a mod that reports theft its own way defines its own, and the law turns off Vanilla Reports'.
- **An enforcement rule says in which case, which NPCs start which encounter.** "Which NPCs" (`who`) is the law's; any NPC can be an enforcer, and the engine's
  guards act on a crime as enforcers. Enforcement rules have an `order`; timing is a condition.
- **An encounter begins when CnP fills its enforcer alias.** An encounter has a quest with exactly one enforcer alias, a timeout, and params, which the enforcement rule that starts it sets. CnP chooses the NPC, fills
  the alias once it is free, and clears it at the end. CnP only starts an encounter: everything after is its
  mod's, such as other NPCs, who holds the alias, and when it ends; Vanilla Scenes' attack brings the guards of the enforcer's crime faction in sight. What the enforcer does is the mod's, on the alias: packages, greeting, dialogue conditions. CnP cancels an
  encounter when its timeout runs out or nothing is left to sentence; if the enforcer dies, its mod decides. One encounter at a time. Mods' handlers are quests:
  encounters, punishments and presenters. The C++ API has each call of the Papyrus API, and adds expression functions and listeners.
- **Alarms and fights are the engine's,** as in the original game, guards' included. Where the engine would arrest the player, CnP begins the encounter that the
  law's enforcement rules give that NPC; CnP also begins encounters itself, by the same rules, with a loaded NPC they match.
- **Responses are the encounter's** (what they are; its mod carries them out, and its code says what each leads to). Only the encounter's mod defines them: a
  mod has full control of its encounter and its presenter, and no mod adds to another's. A definition holds a response's ID, label,
  description and params. The law says whether each can be used and sets its params, and CnP answers the mod from the law. CnP logs, per jurisdiction, when each response was last
  chosen and each encounter last ended; a jurisdiction's log is cleared when the player submits to it, and when everything it
  knows is forgotten or pardoned.
- **Submitting is the one way into custody.** A mod says that the player submits to an NPC (`SubmitTo`): an encounter's mod, such as the attack's when the player
  yields, or a defeat mod, however the fight started and with or without an encounter. The player is then in custody of the running encounter's
  jurisdiction, whoever the NPC is, or else of the NPC's crime faction's. The player can
  always submit: every encounter's mod offers it. It does nothing if that jurisdiction has nothing to sentence. An encounter otherwise ends when its mod cancels it (`CancelEncounter`).
- **The presenter owns custody and sentencing,** where and how it chooses, and applies the modifiers it chooses among those the law makes available; the
  player can define modifiers of their own. It has a quest, a timeout, and params, which each jurisdiction sets, and can declare an enforcer alias: when the player
  submits, CnP clears the encounter's alias and puts the NPC submitted to in the presenter's. Custody ends when the sentence is accepted, the presenter ends it (`EndCustody`,
  as for an escape), its timeout runs out or nothing is left to sentence. A punishment begins where sentencing left the player.
- **Enforcement waits,** for every jurisdiction, while an encounter runs, during custody, until the punishments are over, and while the player is in the
  engine's jail. An escape
  ends the wait: the presenter ends custody, or a punishment's handler reports that it failed, and the interrupted punishment and those after it stay due.
  Enforcement rules match what is reported for the escape.
- **Each part says what happened in its own part:** the player submitted, the encounter is cancelled, the sentence is accepted, the punishment is done. CnP then
  runs what follows.
- Punishments merge, crimes don't.
- The law is data and may call registered C++ functions. It holds its own numbers, and reads the world through expressions and Creation Kit conditions; mods
  keep their state in their own global variables. The law in force applies until a sentence is accepted.
- **Everything the law names resolves** when it is compiled, on import and on every change; otherwise the change is refused.
- **Everything is checked at load:** the definition files, the law, and what the save has running. If anything fails, CnP stops for that session and shows the
  errors; its saved data is kept as it was. The player fixes the cause and loads again.

## Development rules

- **Prefer the simpler design** when two work. Don't add a domain concept that crimes, statutes, enforcement, encounters, sentences and punishments can express; if
  one is needed, say so and why.
- **Reuse before build:** use a maintained library or Skyrim framework where one fits, and note its license and maintenance.
- Reproducing the original game means its overall flow, for what CnP makes customizable: who comes for the player, which choices they have, and what
  follows. Its exact rules and numbers needn't match, and nothing is built only to match the engine's bookkeeping.
- **Structure before prose:** code, types, schemas, data, tests and lint say and enforce what they can; comments, documents and notes say only the
  rest, briefly.
- `ctest` runs the tests and the checks, `ctest -L lint` the checks alone. `cmake --build --preset <preset> --target deploy` deploys the mods into Mod
  Organizer 2, `--target package` makes the downloads, and `tests/game/game-tests.ps1` in the build folder builds, deploys and runs the tests in game; a machine's paths are in its
  `CMakeUserPresets.json`.

## Documents

- A document describes the current design only. No history, no "earlier", "removed", "no longer" or "instead of", no rejected alternatives, no answers addressed to
  someone. Explain changes in the conversation or the commit message.
- When a concept changes, rewrite every affected document so the set stays consistent, then check links and examples and search for history wording.
- Use simple terms, and prefer ones that show how things relate.
- State what the design is and does. Don't defend it: no "X is not Y", no answers to imagined objections, no reassurances.
- Look for the user's own edits before overwriting a file.
- Public files hold only public information useful to other developers: no machine paths, no scans or counts from a personal setup, no names of mods that aren't on
  Nexus, no internal process notes. Those go in `local/`.

## Commits

- Commit or publish only when asked. The repository is planned to be public on GitHub; confirm before publishing.
- Messages may end with a `Co-Authored-By: Claude …` line, but never with a session link. The same goes for PR descriptions.
- Keep the author email configured in this repository.
