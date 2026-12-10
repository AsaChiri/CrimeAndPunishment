; SPDX-License-Identifier: GPL-3.0-or-later
; CnP Starter Pack - Vanilla Scenes: the bounty collector's encounter collector:demand (docs/design/03 §5.2), with the NPC an enforcement rule gives
; it, such as the collector that VS_BountyCollectorWatchScript brings. Its lines say the original game's words (WEBountyCollectorQST) and read
; the globals below in their conditions and text; their fragments call the functions below.
Scriptname VS_BountyCollectorScript extends Quest

ReferenceAlias Property Enforcer Auto
; The holds whose lines the collector has, in the order of VS_BountyCollectorHold's values from 1.
Faction[] Property Holds Auto
MiscObject Property Gold001 Auto
; The line for the encounter's hold, 0 for another jurisdiction.
GlobalVariable Property VS_BountyCollectorHold Auto
; Gold, shown in the line's text.
GlobalVariable Property VS_BountyCollectorPrice Auto
; 1 while the line can be chosen.
GlobalVariable Property VS_BountyCollectorPay Auto
GlobalVariable Property VS_BountyCollectorRefuse Auto

string Property Encounter = "collector:demand" AutoReadOnly
string Property Payment = "collector:pay" AutoReadOnly
string Property Refusal = "collector:refuse" AutoReadOnly

Event OnCnPEncounter(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	Offer()
	Enforcer.GetActorReference().EvaluatePackage()
EndEvent

; Which hold's line he says, his price, and which lines can be chosen, as CnP answers from the law. His greeting asks again.
Function Offer()
	VS_BountyCollectorHold.SetValue(Holds.Find(CnP.GetJurisdiction(Encounter)) + 1)
	int price = CnP.GetParamFloat(Payment, "price") as int
	string[] usable = CnP.GetResponses(Encounter)
	VS_BountyCollectorPrice.SetValue(price)
	VS_BountyCollectorPay.SetValue((usable && usable.Find(Payment) >= 0 && Game.GetPlayer().GetItemCount(Gold001) >= price) as int)
	VS_BountyCollectorRefuse.SetValue((usable && usable.Find(Refusal) >= 0) as int)
	UpdateCurrentInstanceGlobal(VS_BountyCollectorPrice)
EndFunction

; The player pays his price, and the hold pardons what it charges.
Function Pay(Actor akEnforcer)
	Faction hold = CnP.GetJurisdiction(Encounter)
	int price = CnP.GetParamFloat(Payment, "price") as int
	If CnP.ChooseResponse(Encounter, Payment)
		Game.GetPlayer().RemoveItem(Gold001, price, true, akEnforcer)
		CnP.Pardon(hold)
		CnP.CancelEncounter(Encounter)
	EndIf
EndFunction

; The law's enforcement rules decide what follows.
Function Refuse()
	If CnP.ChooseResponse(Encounter, Refusal)
		CnP.CancelEncounter(Encounter)
	EndIf
EndFunction

; The player goes with him: the hold's presenter takes the player into custody.
Function Submit(Actor akEnforcer)
	CnP.SubmitTo(akEnforcer)
EndFunction
