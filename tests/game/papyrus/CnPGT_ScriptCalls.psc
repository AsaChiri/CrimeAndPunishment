; SPDX-License-Identifier: GPL-3.0-or-later
Scriptname CnPGT_ScriptCalls Hidden
{A script's calls to the engine's crime functions, for the tests of crime gold, the script versions and shadow mode (tests/game/src/CrimeGold.cpp, ScriptReports.cpp, Shadow.cpp).}

Function SetCrimeGold(Faction akFaction, int aiGold) global
	akFaction.SetCrimeGold(aiGold)
EndFunction

Function SetCrimeGoldViolent(Faction akFaction, int aiGold) global
	akFaction.SetCrimeGoldViolent(aiGold)
EndFunction

Function ModCrimeGold(Faction akFaction, int aiGold, bool abViolent) global
	akFaction.ModCrimeGold(aiGold, abViolent)
EndFunction

int Function GetCrimeGold(Faction akFaction) global
	return akFaction.GetCrimeGold()
EndFunction

int Function GetCrimeGoldViolent(Faction akFaction) global
	return akFaction.GetCrimeGoldViolent()
EndFunction

int Function GetCrimeGoldNonViolent(Faction akFaction) global
	return akFaction.GetCrimeGoldNonViolent()
EndFunction

; A scene of the original game that the tests run disables the player's controls.
Function EnablePlayerControls() global
	Game.EnablePlayerControls()
EndFunction
