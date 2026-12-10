; SPDX-License-Identifier: GPL-3.0-or-later
; Vanilla Scenes, the Companions: the player talks to a member of the Circle while the Companions charge them, and the member asks CnP for an encounter with them.
;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 1
Scriptname VS_TIF_CompanionsTalk Extends TopicInfo Hidden

;BEGIN FRAGMENT Fragment_0
Function Fragment_0(ObjectReference akSpeakerRef)
Actor akSpeaker = akSpeakerRef as Actor
;BEGIN CODE
(GetOwningQuest() as VS_CompanionsScript).Talk(akSpeaker)
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment
