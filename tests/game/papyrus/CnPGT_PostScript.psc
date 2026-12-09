; SPDX-License-Identifier: GPL-3.0-or-later
Scriptname CnPGT_PostScript extends Quest
{An NPC the tests place stands where it is, as at its post, until a quest of higher priority gives it a package (tests/game/src/GuardScenes.cpp).
Without it, a guard walks back to its post in its hold, which it can't reach from the test's cell.}

ReferenceAlias Property Npc Auto

Function Hold(Actor akNpc)
	Npc.ForceRefTo(akNpc)
	akNpc.EvaluatePackage()
EndFunction

Function Release()
	Npc.Clear()
EndFunction
