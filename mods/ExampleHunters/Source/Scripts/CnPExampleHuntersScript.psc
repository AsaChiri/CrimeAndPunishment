; SPDX-License-Identifier: MIT
; CnP Example - Hunters (docs/design/05 §6): bounty hunters of this mod, which the player's law can send. An enforcement rule whose who names
; their faction (CnPExampleHuntersFaction) asks for them; the encounter is the rule's, such as the guards' arrest. The quest keeps three hunters,
; disabled. While a rule asks for them (IsEnforcerWanted) and the player is in the wilderness, it brings them to the nearest
; wilderness-encounter center in the loaded area, and CnP begins the rule's encounter with the nearest. Once they aren't wanted, none is the
; enforcer and the player isn't in custody, it sends them home: it disables them out of the player's sight.
Scriptname CnPExampleHuntersScript extends Quest

ReferenceAlias[] Property Hunters Auto
; Finds the wilderness-encounter center they come from.
Quest Property CnPExampleHuntersCenter Auto
ReferenceAlias Property Center Auto
; The location types of towns and settlements, where they don't come.
Keyword[] Property Settlements Auto

Event OnInit()
	Watch()
EndEvent

; After each load, on CnP's event and on each location change (CnPExampleHuntersPlayerScript), and while they are out and no longer wanted.
Function Watch()
	RegisterForModEvent("CnP_EnforcementChanged", "OnEnforcementChanged")
	Actor leader = Hunters[0].GetActorReference()
	If !leader
		Return
	EndIf
	If CnP.IsEnforcerWanted(leader)
		If leader.IsDisabled() && InWilderness()
			Bring()
		EndIf
	ElseIf !leader.IsDisabled() && CnP.GetCustody() == "" && !IsHunter(CnP.GetEnforcer(CnP.GetRunningEncounter()))
		SendHome()
	EndIf
EndFunction

Event OnEnforcementChanged(string asEvent, string asArg, float afArg, Form akSender)
	Watch()
EndEvent

Event OnUpdate()
	Watch()
EndEvent

bool Function IsHunter(Actor akNpc)
	int i = 0
	While akNpc && i < Hunters.Length
		If Hunters[i].GetActorReference() == akNpc
			Return true
		EndIf
		i += 1
	EndWhile
	Return false
EndFunction

; Outdoors, away from towns and settlements.
bool Function InWilderness()
	Actor player = Game.GetPlayer()
	If player.IsInInterior() || player.IsInCombat()
		Return false
	EndIf
	Location here = player.GetCurrentLocation()
	int i = 0
	While here && i < Settlements.Length
		If here.HasKeyword(Settlements[i])
			Return false
		EndIf
		i += 1
	EndWhile
	Return true
EndFunction

; At the nearest center in the loaded area, out of the player's way; none, and they wait for the next location.
Function Bring()
	CnPExampleHuntersCenter.Stop()
	CnPExampleHuntersCenter.Start()
	ObjectReference place = Center.GetReference()
	CnPExampleHuntersCenter.Stop()
	If !place
		Return
	EndIf
	int i = 0
	While i < Hunters.Length
		Actor hunter = Hunters[i].GetActorReference()
		If hunter.IsDead()
			hunter.Resurrect()
		EndIf
		hunter.MoveTo(place, 100.0 * i, 0.0, 0.0)
		hunter.Enable()
		i += 1
	EndWhile
EndFunction

; Once the player can't see them.
Function SendHome()
	Actor player = Game.GetPlayer()
	int i = 0
	While i < Hunters.Length
		Actor hunter = Hunters[i].GetActorReference()
		If player.HasLOS(hunter) && hunter.GetDistance(player) < 4000.0
			RegisterForSingleUpdate(5.0)
			Return
		EndIf
		i += 1
	EndWhile
	i = 0
	While i < Hunters.Length
		Hunters[i].GetActorReference().Disable()
		i += 1
	EndWhile
EndFunction
