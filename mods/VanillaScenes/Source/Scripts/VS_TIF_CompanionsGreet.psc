; SPDX-License-Identifier: GPL-3.0-or-later
; Vanilla Scenes, the Companions: a member of the Circle greets the player in the encounter, and the player chooses among the lines that can be used now.
;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 1
Scriptname VS_TIF_CompanionsGreet Extends TopicInfo Hidden

;BEGIN FRAGMENT Fragment_0
Function Fragment_0(ObjectReference akSpeakerRef)
Actor akSpeaker = akSpeakerRef as Actor
;BEGIN CODE
(GetOwningQuest() as VS_CompanionsScript).Offer()
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment
