# 05 — Extension API

How mods reach CnP. Writing a mod is in the [mod author guide](../guide/modding.md); the functions are in [`CnP.psc`](../../CrimeAndPunishment/papyrus/CnP.psc)
and [`CnP/API.h`](../../CrimeAndPunishment/include/CnP/API.h), and the events in the [reference](../guide/reference.md#handlers).

## 1. Surfaces

| Surface | For |
| --- | --- |
| JSON | definitions and law files ([04](04-definitions-and-the-law.md)) |
| Papyrus | reports, handlers, sentencing, pardons, submitting, the law; events as SKSE mod events and Story Manager events |
| Expressions | the law's calculations, with functions that C++ mods register |
| C++ | everything Papyrus has, and expression functions, listeners, the law files that `ImportLaw` can name, and why CnP stopped at load |

- **Each part says what happened in its own part,** and CnP runs what follows: the player submitted (`SubmitTo`) or the encounter is cancelled
  (`CancelEncounter`), the sentence is accepted (`AcceptSentence`) or custody ended (`EndCustody`), the punishment is done (`PunishmentDone`).
- **A handler is a quest** that a definition names, and CnP sends events to the scripts on it. A mod's handler calls CnP from the quest's scripts or
  from its C++.
- **CnP's menu uses the API** as mods do.
- **The API only grows:** each function and event keeps what it takes and gives, and C++ gets new calls in a new interface version beside `IAPI1`.

## 2. Papyrus

`Scriptname CnP`'s functions are natives that each call the C++ function of the same name. Those that need a result are latent: the script waits for
the main thread ([02 §7](02-architecture.md#7-threading)).

- **While CnP is stopped** by a failed check at load, every call does nothing and returns 0, false, None or "".
- **A call that names an encounter, presenter or punishment that isn't running** does nothing. A sentence ID is valid until a game is loaded.
- **Events** are SKSE mod events, whose sender is the jurisdiction's faction, and Script Events to the Story Manager, with the keyword of the same
  name from `CrimeAndPunishment.esm`, so a quest can start from one without a script.
- **The game keeps one copy of each string,** in the case it was first seen, so CnP reads IDs and JSON literals whatever their case.

## 3. Expressions

A value of the law or of a definition that starts with `=` is an ExprTk expression, with loops, assignment and local variables switched off, so it
always ends and changes nothing.

- **Each place reads what it has,** as `Place` in [`Expression.h`](../../CrimeAndPunishment/src/core/Expression.h) lists. Statutes, `forget` and
  `share` make the charges, so they can't read them.
- **Names:** wherever a crime, tag or statute can be named, a name without a colon is a tag; with one, it is a crime if one is installed with that
  ID, otherwise a statute, so a statute can't have the ID of an installed crime. The names an expression passes are resolved when it is compiled
  ([04 §5.2](04-definitions-and-the-law.md#52-everything-it-names-resolves)).
- **Functions** are built in, or registered by C++ mods as `namespace.name`. A function is called on the main thread, is quick, and changes nothing.

## 4. C++

[`CnP/API.h`](../../CrimeAndPunishment/include/CnP/API.h) is one header, MIT. Forms are form IDs, so it works with any CommonLib fork, and no STL
types, exceptions or ownership cross the boundary. `Request()` finds CnP's DLL at `kPostLoad` or later and asks it for the interface version it was
written for. `Report` takes a report's fields at once. Listeners are called on the main thread, during the call or update that caused the event.
