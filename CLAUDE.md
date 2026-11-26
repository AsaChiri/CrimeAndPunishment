# Working on Crime and Punishment

The design is in `docs/design` (01–07), with research in `docs/research`. Read the documents a change touches before changing it. Private notes, which are git-ignored,
are in `local/`: `notes.md` (status, choices to confirm), `verification-plan.md` (conversions, schedule, dev machine), `installed-mods.md`.

Keep what is learned about this project in these files, not in Claude's memory.

## Design

- **CnP is the center.** It takes over the engine's crime functions; all crime state is in CnP. It works out charges, which enforcement rules apply, usable
  responses, sentences and conversions, chooses the NPC that starts an encounter, tells handlers when to act, and answers the engine's questions. Detection,
  dialogue and NPCs come from the engine and mods. It defines what the engine provides: the engine's crimes, combat (`skyrim:attack`), fine, confiscation and jail, with
  the built-in handlers `cnp:attack`, `cnp:fine`, `cnp:confiscation` and `cnp:jail`.
- **The law is the config, and it is the player's.** One per save, starting empty: jurisdictions (with what each forgets and shares), codes, statutes, enforcement rules, encounters (their responses),
  modifiers, and how punishments merge, convert and are ordered. The player sets it in CnP's menu and imports and exports it as JSON. Mods change it only through the API the menu uses,
  and are responsible for reading what the player has set first. A mod's own options belong in its own menu; what decides when something happens belongs in the law.
- **Mods provide content:** crimes, NPCs, encounters with their responses, punishments, presenters. The original game is among them:
  Guard Conversation, with the Vanilla law file. Example law files that reproduce other mods ship as separate mods.
- **An enforcement rule says in which case, which NPCs start which encounter.** "Which NPCs" (`who`) is the law's; any NPC can be an enforcer, and the engine's
  guards act on a crime as enforcers. Enforcement rules have an `order`; timing is a condition.
- **An encounter begins when CnP fills its enforcer alias.** An encounter has a quest, exactly one enforcer alias on it, and a timeout. CnP chooses the NPC, fills
  the alias once it is free, and clears it at the end. What the enforcer does is the mod's, on the alias: packages, greeting, dialogue conditions. CnP cancels an
  encounter when its timeout runs out, its mod is gone or nothing is left to sentence; if the enforcer dies, its mod decides. One encounter at a time. Handlers are quests:
  encounters, punishments and presenters. C++ is for reports, facts, pardons, submitting, the law, expression functions and listeners.
- **Alarms:** the engine alarms bystanders as before and leaves guards out. Arrests and attacks over a crime come from encounters.
- **Responses are the encounter's** (what they are; its mod carries them out, and its code says what each leads to). A definition holds a response's ID, label
  and description. The law says whether each can be used, and CnP answers the mod from the law. CnP logs, per jurisdiction, when each response was last
  chosen and each encounter last ended; a jurisdiction's log is cleared when the player submits to it, and when everything it
  knows is forgotten or pardoned.
- **Submitting is the one way into custody.** A mod says that the player submits to an NPC (`SubmitTo`): an encounter's mod, CnP's attack when the player yields, or
  a defeat mod, however the fight started and with or without an encounter. The player is then in custody of the jurisdiction that NPC stands for. The player can
  always submit: every encounter's mod offers it. It does nothing if nothing is owed. An encounter otherwise ends when its mod cancels it (`CancelEncounter`).
- **The presenter owns custody and sentencing,** where and how it chooses. It has a quest and a timeout, and can declare an enforcer alias: when the player
  submits, CnP moves the enforcer from the encounter's alias to the presenter's. Custody ends when the sentence is accepted, the presenter ends it (`EndCustody`,
  as for an escape), its timeout runs out, its mod is gone or nothing is left to sentence. A punishment begins where sentencing left the player.
- **Enforcement waits,** for every jurisdiction, while an encounter runs, and from the player's submitting until custody and the punishments are over. An escape
  ends the wait: the presenter ends custody, or a punishment's handler reports that it failed, and the interrupted punishment stays due. Enforcement rules match
  what is reported for the escape.
- **Each part says what happened in its own part:** the player submitted, the encounter is cancelled, the sentence is accepted, the punishment is done. CnP then
  runs what follows.
- Punishments merge, crimes don't.
- The law is data and may call registered C++ functions. The law in force applies until a sentence is accepted.

## Development rules

- **Prefer the simpler design** when two work. Don't add a domain concept that crimes, statutes, enforcement, encounters, sentences and punishments can express; if
  one is needed, say so and why.
- **Reuse before build:** use a maintained library or Skyrim framework where one fits, and note its license and maintenance.
- Reproducing the original game covers what CnP makes customizable. Differences that come from CnP's own baseline, such as recording incidents where the engine kept crime
  gold, are fine; nothing is built only to match the engine's bookkeeping.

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
