; SPDX-License-Identifier: MIT
; CnP Example - War: after each load and location change, the mod looks whether the siege of Whiterun has begun or ended.
Scriptname CnPExampleWarPlayerScript extends ReferenceAlias

Event OnPlayerLoadGame()
	(GetOwningQuest() as CnPExampleWarScript).Watch()
EndEvent

Event OnLocationChange(Location akOldLoc, Location akNewLoc)
	(GetOwningQuest() as CnPExampleWarScript).Watch()
EndEvent
