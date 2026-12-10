; SPDX-License-Identifier: MIT
; CnP Example - Hunters: after each load, the mod event is registered again, and after each load and location change, the hunters come if they
; are wanted.
Scriptname CnPExampleHuntersPlayerScript extends ReferenceAlias

Event OnPlayerLoadGame()
	(GetOwningQuest() as CnPExampleHuntersScript).Watch()
EndEvent

Event OnLocationChange(Location akOldLoc, Location akNewLoc)
	(GetOwningQuest() as CnPExampleHuntersScript).Watch()
EndEvent
