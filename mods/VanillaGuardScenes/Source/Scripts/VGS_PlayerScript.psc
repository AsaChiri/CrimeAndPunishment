; SPDX-License-Identifier: GPL-3.0-or-later
; Vanilla Guard Scenes: after each load, Dragonborn's main quest has started Solstheim's arrest quest again, so it is stopped, and the attack listens
; for the player yielding. After each load and location change, Cidhna Mine's frame looks for a Reach guard while its ambush waits.
Scriptname VGS_PlayerScript extends ReferenceAlias

VGS_AttackScript Property VGS_Attack Auto
VGS_FrameScript Property VGS_Frame Auto

Event OnPlayerLoadGame()
	(GetOwningQuest() as VGS_ArrestScript).StopGameArrestQuests()
	VGS_Attack.ListenForYielding()
	VGS_Frame.Watch()
EndEvent

Event OnLocationChange(Location akOldLoc, Location akNewLoc)
	VGS_Frame.Watch()
EndEvent
