; SPDX-License-Identifier: GPL-3.0-or-later
Scriptname CnPGT_StoryScript extends Quest

GlobalVariable Property CnPGT_StoryEventCount Auto
GlobalVariable Property CnPGT_StoryEventIncident Auto

Event OnStoryScript(Keyword akKeyword, Location akLocation, ObjectReference akRef1, ObjectReference akRef2, int aiValue1, int aiValue2)
	CnPGT_StoryEventIncident.SetValue(aiValue1 as float)
	CnPGT_StoryEventCount.Mod(1.0)
	Stop()
EndEvent
