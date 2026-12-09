; SPDX-License-Identifier: GPL-3.0-or-later
; CnP Starter Pack - Vanilla Guard Scenes: Cidhna Mine's frame (docs/design/03 §5.2). While the guards' ambush of MS01 waits for the player who ran
; from it, and no encounter or custody runs, the nearest Reach guard who sees the player comes to them with the original's two answers: coming
; quietly leads into MS02, which takes the player to the mine, and resisting into a fight with the Reach's guards. Yielding to a Reach guard is
; coming quietly.
Scriptname VGS_FrameScript extends Quest

ReferenceAlias Property Guard Auto
Quest Property MS01GuardAmbushQuest Auto
CrimeGuardsScript Property CrimeGuards Auto
Faction Property CrimeFactionReach Auto
; The attack's finder: started again, it fills these with the nearest guards who see the player, the nearest first.
Quest Property VGS_AttackGuards Auto
ReferenceAlias[] Property Found Auto

; How often the quest looks for a guard, in seconds.
float Property Interval = 3.0 AutoReadOnly

; After each load and location change (VGS_PlayerScript): while the ambush waits, the quest looks for a Reach guard.
Function Watch()
	If Waits()
		Start()
		RegisterForSingleUpdate(Interval)
	EndIf
EndFunction

; The player ran from the ambush (stage 10), and hasn't come quietly (stage 100).
bool Function Waits()
	Return MS01GuardAmbushQuest.GetStageDone(10) && !MS01GuardAmbushQuest.GetStageDone(100)
EndFunction

Event OnUpdate()
	If !Waits()
		Stop()
		Return
	EndIf
	Actor current = Guard.GetActorReference()
	If CnP.GetRunningEncounter() != "" || CnP.GetCustody() != ""
		Guard.Clear()
	ElseIf !current || current.IsDead() || !current.Is3DLoaded()
		Guard.Clear()
		Actor nearest = NearestReachGuard()
		If nearest
			Guard.ForceRefTo(nearest)
			nearest.EvaluatePackage()
		EndIf
	EndIf
	RegisterForSingleUpdate(Interval)
EndEvent

Actor Function NearestReachGuard()
	Actor nearest
	VGS_AttackGuards.Stop()
	VGS_AttackGuards.Start()
	int i = 0
	While i < Found.Length && !nearest
		Actor seen = Found[i].GetActorReference()
		If seen && seen.GetCrimeFaction() == CrimeFactionReach
			nearest = seen
		EndIf
		i += 1
	EndWhile
	VGS_AttackGuards.Stop()
	Return nearest
EndFunction

; Coming quietly, as the ambush's own line does: Cidhna Mine's setup, and the ambush's stage 100, which has MS02 take the player to the mine.
Function ComeQuietly()
	Guard.Clear()
	CrimeGuards.SetupCidhnaMine()
	MS01GuardAmbushQuest.SetStage(100)
	Stop()
EndFunction

; Resisting: the guard's crime faction fights the player, as the original does; the quest looks for a guard again.
Function Resist(Actor akGuard)
	Guard.Clear()
	akGuard.SetPlayerResistingArrest()
EndFunction

; Yielding to a guard (VGS_AttackScript): true if it is a Reach guard while the ambush waits, and the player comes quietly.
bool Function TakeIn(Actor akGuard)
	If !akGuard || akGuard.GetCrimeFaction() != CrimeFactionReach || !Waits()
		Return false
	EndIf
	ComeQuietly()
	Return true
EndFunction
