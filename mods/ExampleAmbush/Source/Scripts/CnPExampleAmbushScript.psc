; SPDX-License-Identifier: MIT
; CnP Example - Ambush (docs/design/05 §6): the encounter ambush:roadside. The NPC an enforcement rule gives it, such as a hunter of
; example-hunters, comes to the player with the rest of a gang, as many as the rule's param gang, and asks them to give up. The player fights,
; runs or surrenders, and the law says whether fighting and running can be chosen. Surrendering, or losing the fight, is submitting to the
; ambusher: the jurisdiction's presenter takes the player into custody. Bringing the ambusher down, or getting away, cancels the encounter, and
; the law's enforcement rules decide what follows. The ambusher's lines read the globals below in their conditions; their fragments call the
; functions below.
Scriptname CnPExampleAmbushScript extends Quest

ReferenceAlias Property Ambusher Auto
ReferenceAlias[] Property Gang Auto
; 1 while the line can be chosen.
GlobalVariable Property CnPExampleAmbushFight Auto
GlobalVariable Property CnPExampleAmbushRun Auto

string Property Encounter = "ambush:roadside" AutoReadOnly
string Property Fighting = "ambush:fight" AutoReadOnly
string Property Running = "ambush:run" AutoReadOnly
; How far from the ambusher the player gets away, and how hurt the player loses the fight.
float Property AwayDistance = 4000.0 AutoReadOnly
float Property LosingHealth = 0.25 AutoReadOnly

Event OnCnPEncounter(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	GotoState("")
	Offer()
	BringGang(CnP.GetParamFloat(Encounter, "gang") as int)
	Ambusher.GetActorReference().EvaluatePackage()
EndEvent

Event OnCnPEncounterEnded(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	StopFight()
	GotoState("Leaving")
	RegisterForSingleUpdate(5.0)
EndEvent

; Which lines can be chosen, as CnP answers from the law. The ambusher's greeting asks again.
Function Offer()
	string[] usable = CnP.GetResponses(Encounter)
	CnPExampleAmbushFight.SetValue((usable && usable.Find(Fighting) >= 0) as int)
	CnPExampleAmbushRun.SetValue((usable && usable.Find(Running) >= 0) as int)
EndFunction

; Beside the ambusher.
Function BringGang(int aiCount)
	Actor enforcer = Ambusher.GetActorReference()
	int i = 0
	While i < Gang.Length && i < aiCount
		Actor member = Gang[i].GetActorReference()
		If member.IsDead()
			member.Resurrect()
		EndIf
		member.MoveTo(enforcer, 150.0 * (i + 1), -150.0, 0.0)
		member.Enable()
		i += 1
	EndWhile
EndFunction

Function Fight()
	If CnP.ChooseResponse(Encounter, Fighting)
		StartFight()
		GotoState("Fighting")
		RegisterForSingleUpdate(1.0)
	EndIf
EndFunction

; The gang chases the player, who gets away beyond AwayDistance.
Function Run()
	If CnP.ChooseResponse(Encounter, Running)
		StartFight()
		GotoState("Running")
		RegisterForSingleUpdate(1.0)
	EndIf
EndFunction

Function Surrender()
	CnP.SubmitTo(Ambusher.GetActorReference())
EndFunction

Function StartFight()
	Actor player = Game.GetPlayer()
	Ambusher.GetActorReference().StartCombat(player)
	int i = 0
	While i < Gang.Length
		Actor member = Gang[i].GetActorReference()
		If member.IsEnabled() && !member.IsDead()
			member.StartCombat(player)
		EndIf
		i += 1
	EndWhile
EndFunction

Function StopFight()
	Actor enforcer = Ambusher.GetActorReference()
	If enforcer
		enforcer.StopCombat()
	EndIf
	int i = 0
	While i < Gang.Length
		Gang[i].GetActorReference().StopCombat()
		i += 1
	EndWhile
	Game.GetPlayer().StopCombatAlarm()
EndFunction

; Bringing the ambusher down cancels the encounter; badly hurt, the player submits to the ambusher. True once the fight is over.
bool Function FightOver()
	Actor enforcer = Ambusher.GetActorReference()
	Actor player = Game.GetPlayer()
	If !enforcer || enforcer.IsDead() || enforcer.IsBleedingOut()
		CnP.CancelEncounter(Encounter)
		Return true
	EndIf
	If player.GetActorValuePercentage("Health") < LosingHealth
		StopFight()
		CnP.SubmitTo(enforcer)
		Return true
	EndIf
	Return false
EndFunction

State Fighting
	Event OnUpdate()
		If !FightOver()
			RegisterForSingleUpdate(1.0)
		EndIf
	EndEvent
EndState

State Running
	Event OnUpdate()
		Actor enforcer = Ambusher.GetActorReference()
		If enforcer && enforcer.GetDistance(Game.GetPlayer()) > AwayDistance
			CnP.CancelEncounter(Encounter)
		ElseIf !FightOver()
			RegisterForSingleUpdate(1.0)
		EndIf
	EndEvent
EndState

; Once the player can't see the gang, it is disabled.
State Leaving
	Event OnUpdate()
		Actor player = Game.GetPlayer()
		int i = 0
		While i < Gang.Length
			Actor member = Gang[i].GetActorReference()
			If member.IsEnabled() && player.HasLOS(member) && member.GetDistance(player) < AwayDistance
				RegisterForSingleUpdate(5.0)
				Return
			EndIf
			i += 1
		EndWhile
		i = 0
		While i < Gang.Length
			Gang[i].GetActorReference().Disable()
			i += 1
		EndWhile
		GotoState("")
	EndEvent
EndState
