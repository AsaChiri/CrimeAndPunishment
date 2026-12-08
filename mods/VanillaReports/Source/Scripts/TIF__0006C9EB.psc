; A version of the original game's script, which CnP Starter Pack - Vanilla Reports ships: it also reports skyrim:trespass to the faction T01 adds the bounty to (docs/design/03 §5.3).
;BEGIN FRAGMENT CODE - Do not edit anything between this and the end comment
;NEXT FRAGMENT INDEX 1
Scriptname TIF__0006C9EB Extends TopicInfo Hidden

;BEGIN FRAGMENT Fragment_0
Function Fragment_0(ObjectReference akSpeakerRef)
Actor akSpeaker = akSpeakerRef as Actor
;BEGIN CODE
(GetOwningQuest() as T01QuestScript).HamalShouldConfront = False
(GetOwningQuest() as T01QuestScript).StuffHitsTheFan()
CnP.Report("skyrim:trespass", None, (GetOwningQuest() as T01QuestScript).MarkarthCrime)
;END CODE
EndFunction
;END FRAGMENT

;END FRAGMENT CODE - Do not edit anything between this and the begin comment
