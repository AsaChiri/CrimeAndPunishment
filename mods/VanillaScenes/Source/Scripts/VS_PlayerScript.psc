; SPDX-License-Identifier: GPL-3.0-or-later
; Vanilla Scenes: after each load, Dragonborn's main quest has started Solstheim's arrest quest again, so it is stopped, and the attack listens
; for the player yielding. After each load and location change, Cidhna Mine's frame looks for a Reach guard while its ambush waits, and the bounty
; collector comes if he is wanted.
Scriptname VS_PlayerScript extends ReferenceAlias

VS_AttackScript Property VS_Attack Auto
VS_FrameScript Property VS_Frame Auto
VS_BountyCollectorWatchScript Property VS_BountyCollectorWatch Auto

Event OnPlayerLoadGame()
	(GetOwningQuest() as VS_ArrestScript).StopGameArrestQuests()
	VS_Attack.ListenForYielding()
	VS_Frame.Watch()
	VS_BountyCollectorWatch.Watch()
EndEvent

Event OnLocationChange(Location akOldLoc, Location akNewLoc)
	VS_Frame.Watch()
	VS_BountyCollectorWatch.Watch()
EndEvent
