; SPDX-License-Identifier: GPL-3.0-or-later
Scriptname CnPGT_JailEventScript extends Quest
{The Story Manager events of the engine's fine and jail, each of which starts a quest with this script: it counts them and keeps the last one's
fields, for tests/game/src/Punishments.cpp.}

GlobalVariable Property EventCount Auto
GlobalVariable Property EventFaction Auto
GlobalVariable Property EventGold Auto
GlobalVariable Property EventDays Auto

Function Record(Form akFaction, int aiGold, int aiDays)
	float factionId = 0.0
	if akFaction
		factionId = akFaction.GetFormID() as float
	endif
	EventFaction.SetValue(factionId)
	if EventGold
		EventGold.SetValue(aiGold as float)
	endif
	if EventDays
		EventDays.SetValue(aiDays as float)
	endif
	EventCount.Mod(1.0)
	Stop()
EndFunction

Event OnStoryPayFine(ObjectReference akCriminal, ObjectReference akGuard, Form akCrimeGroup, int aiCrimeGold)
	Record(akCrimeGroup, aiCrimeGold, 0)
EndEvent

Event OnStoryJail(ObjectReference akGuard, Form akCrimeGroup, Location akLocation, int aiCrimeGold)
	Record(akCrimeGroup, aiCrimeGold, 0)
EndEvent

Event OnStoryServedTime(Location akLocation, Form akCrimeGroup, int aiCrimeGold, int aiDaysJail)
	Record(akCrimeGroup, aiCrimeGold, aiDaysJail)
EndEvent

Event OnStoryEscapeJail(Location akLocation, Form akCrimeGroup)
	Record(akCrimeGroup, 0, 0)
EndEvent
