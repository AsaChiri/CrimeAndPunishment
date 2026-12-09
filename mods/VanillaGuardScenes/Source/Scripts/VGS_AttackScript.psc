; SPDX-License-Identifier: GPL-3.0-or-later
; CnP Starter Pack - Vanilla Guard Scenes: the guards' attack, and yielding (docs/design/03 §5.2). The quest handles the encounter guards:attack: the
; enforcer fights the player, with the guards of its crime faction who see them, until the player yields or no attacker is left. Outside an encounter,
; the player yields to the nearest guard who fights them.
Scriptname VGS_AttackScript extends Quest

ReferenceAlias Property Attacker Auto
; Started again while the fight goes on, it fills these with the nearest guards who see the player; those of the attacker's crime faction join.
Quest Property VGS_AttackGuards Auto
ReferenceAlias[] Property Found Auto
; Cidhna Mine's frame, which takes the player into its story when they yield to a Reach guard while its ambush waits.
VGS_FrameScript Property VGS_Frame Auto

string Property Encounter = "guards:attack" AutoReadOnly
; How often the quest looks at the fight, and how long the player keeps away the weapons they put away before they yield, in seconds.
float Property Interval = 1.0 AutoReadOnly
float Property YieldAfter = 2.0 AutoReadOnly
; SKSE's actor action for weapons put away.
int Property SheatheEnd = 10 AutoReadOnly

; Those who fight the player, and the crime faction whose guards join them.
Actor[] attackers
Faction crimeFaction

Event OnInit()
	ListenForYielding()
EndEvent

; Also after each load (VGS_PlayerScript), for a save from before the quest listened.
Function ListenForYielding()
	RegisterForActorAction(SheatheEnd)
EndFunction

Event OnCnPEncounter(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	attackers = new Actor[32]
	Actor enforcer = Attacker.GetActorReference()
	crimeFaction = enforcer.GetCrimeFaction()
	Join(enforcer)
	BringGuards()
	RegisterForSingleUpdate(Interval)
EndEvent

Event OnCnPEncounterEnded(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	UnregisterForUpdate()
	StopFight()
	crimeFaction = None
EndEvent

Event OnUpdate()
	If CnP.GetRunningEncounter() != Encounter
		Return
	EndIf
	BringGuards()
	; When the enforcer dies, the nearest attacker takes its place; when none is left, the encounter ends.
	Actor enforcer = Attacker.GetActorReference()
	If !enforcer || enforcer.IsDead()
		Actor nearest = NearestAttacker()
		If !nearest
			CnP.CancelEncounter(Encounter)
			Return
		EndIf
		Attacker.ForceRefTo(nearest)
	EndIf
	RegisterForSingleUpdate(Interval)
EndEvent

; The player yields when they put their weapons away and keep them away: in the attack, to the nearest attacker; outside an encounter, to the
; nearest guard who fights them.
Event OnActorAction(int aiActionType, Actor akActor, Form akSource, int aiSlot)
	Actor player = Game.GetPlayer()
	If akActor != player
		Return
	EndIf
	Utility.Wait(YieldAfter)
	If player.IsWeaponDrawn()
		Return
	EndIf
	string running = CnP.GetRunningEncounter()
	If running == Encounter
		Yield()
	ElseIf running == "" && CnP.GetCustody() == ""
		YieldOutside()
	EndIf
EndEvent

; The fight stops, and the player submits to the nearest attacker, or Cidhna Mine's frame takes them in and the encounter ends.
Function Yield()
	Actor nearest = NearestAttacker()
	StopFight()
	If VGS_Frame.TakeIn(nearest)
		CnP.CancelEncounter(Encounter)
	Else
		CnP.SubmitTo(nearest)
	EndIf
EndFunction

; Outside an encounter, the guards who see the player and fight them stop, and the player submits to the nearest.
Function YieldOutside()
	Actor player = Game.GetPlayer()
	Actor nearest
	VGS_AttackGuards.Stop()
	VGS_AttackGuards.Start()
	int i = Found.Length
	While i > 0
		i -= 1
		Actor guard = Found[i].GetActorReference()
		If guard && guard.GetCombatTarget() == player
			guard.StopCombat()
			If !nearest || guard.GetDistance(player) < nearest.GetDistance(player)
				nearest = guard
			EndIf
		EndIf
	EndWhile
	VGS_AttackGuards.Stop()
	If nearest
		player.StopCombatAlarm()
		If !VGS_Frame.TakeIn(nearest)
			CnP.SubmitTo(nearest)
		EndIf
	EndIf
EndFunction

Function Join(Actor akGuard)
	If !akGuard || akGuard.IsDead() || attackers.Find(akGuard) >= 0
		Return
	EndIf
	int free = attackers.Find(None)
	If free >= 0
		attackers[free] = akGuard
		akGuard.StartCombat(Game.GetPlayer())
	EndIf
EndFunction

Function BringGuards()
	VGS_AttackGuards.Stop()
	VGS_AttackGuards.Start()
	int i = Found.Length
	While i > 0
		i -= 1
		Actor guard = Found[i].GetActorReference()
		If guard && guard.GetCrimeFaction() == crimeFaction
			Join(guard)
		EndIf
	EndWhile
	VGS_AttackGuards.Stop()
EndFunction

Actor Function NearestAttacker()
	If !attackers
		Return None
	EndIf
	Actor player = Game.GetPlayer()
	Actor nearest
	float distance
	int i = attackers.Length
	While i > 0
		i -= 1
		Actor guard = attackers[i]
		If guard && !guard.IsDead() && (!nearest || guard.GetDistance(player) < distance)
			nearest = guard
			distance = guard.GetDistance(player)
		EndIf
	EndWhile
	Return nearest
EndFunction

Function StopFight()
	If !attackers
		Return
	EndIf
	int i = attackers.Length
	While i > 0
		i -= 1
		If attackers[i]
			attackers[i].StopCombat()
			attackers[i] = None
		EndIf
	EndWhile
	Game.GetPlayer().StopCombatAlarm()
EndFunction
