; SPDX-License-Identifier: GPL-3.0-or-later
; CnP Starter Pack - Vanilla Scenes: the bounty collector (docs/design/03 §5.2). The quest keeps him, disabled, in a faction of his own that the
; Vanilla law's rules name. While an enforcement rule asks for him (IsEnforcerWanted) and the player is in the wilderness, it brings him to the
; nearest wilderness-encounter center, as the original game does, and CnP begins the rule's encounter with him. Once he isn't wanted, it sends him
; away.
Scriptname VS_BountyCollectorWatchScript extends Quest

ReferenceAlias Property Collector Auto
; Finds the wilderness-encounter center he comes from.
Quest Property VS_BountyCollectorCenter Auto
ReferenceAlias Property Center Auto
; The location types of towns and settlements, where he doesn't come.
Keyword[] Property Settlements Auto

Event OnInit()
	Watch()
EndEvent

; After each load, on CnP's event and on each location change (VS_PlayerScript), and while he is out and no longer wanted.
Function Watch()
	RegisterForModEvent("CnP_EnforcementChanged", "OnEnforcementChanged")
	Actor npc = Collector.GetActorReference()
	If !npc
		Return
	EndIf
	If CnP.IsEnforcerWanted(npc)
		If npc.IsDisabled() && InWilderness()
			Bring(npc)
		EndIf
	ElseIf !npc.IsDisabled() && npc != CnP.GetEnforcer(CnP.GetRunningEncounter()) && CnP.GetCustody() == ""
		SendAway(npc)
	EndIf
EndFunction

Event OnEnforcementChanged(string asEvent, string asArg, float afArg, Form akSender)
	Watch()
EndEvent

Event OnUpdate()
	Watch()
EndEvent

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

; At the nearest center in the loaded area, out of the player's way; none, and he waits for the next location.
Function Bring(Actor akCollector)
	VS_BountyCollectorCenter.Stop()
	VS_BountyCollectorCenter.Start()
	ObjectReference place = Center.GetReference()
	VS_BountyCollectorCenter.Stop()
	If !place
		Return
	EndIf
	If akCollector.IsDead()
		akCollector.Resurrect()
	EndIf
	akCollector.MoveTo(place)
	akCollector.Enable()
EndFunction

; Once the player can't see him.
Function SendAway(Actor akCollector)
	If Game.GetPlayer().HasLOS(akCollector) && akCollector.GetDistance(Game.GetPlayer()) < 4000.0
		RegisterForSingleUpdate(5.0)
		Return
	EndIf
	akCollector.Disable()
EndFunction
