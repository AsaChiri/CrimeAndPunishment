; SPDX-License-Identifier: GPL-3.0-or-later
; CnP Starter Pack - Vanilla Scenes: the Companions' confrontation over what the player took in Jorrvaskr (docs/design/03 §5.2). The quest handles
; the encounter companions:confront, in which a member of the Circle asks the player to pay their debts, and the presenter companions:payment, with
; which the conversation goes on once the player submits: they pay, or are sent away when they can't. Its topics share the original game's lines
; and read the globals below in their conditions and text; their fragments call the functions below.
Scriptname VS_CompanionsScript extends Quest

ReferenceAlias Property Enforcer Auto
ReferenceAlias Property Custody Auto
; 1 while the line can be chosen.
GlobalVariable Property VS_CompanionsRefuse Auto
GlobalVariable Property VS_CompanionsCanPay Auto
; Gold, shown in the lines' text.
GlobalVariable Property VS_CompanionsFine Auto

string Property Encounter = "companions:confront" AutoReadOnly
string Property Presenter = "companions:payment" AutoReadOnly
string Property Refusal = "companions:refuse" AutoReadOnly
string Property Fine = "skyrim:fine" AutoReadOnly
string Property Jail = "skyrim:jail" AutoReadOnly

int sentence

; ---- The encounter ----

Event OnCnPEncounter(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	Offer()
	Enforcer.GetActorReference().EvaluatePackage()
EndEvent

; The player talks to a member of the Circle whom the Companions' charges concern: the line asks CnP for an encounter with them, unless CnP began
; one with them already.
Function Talk(Actor akCompanion)
	If Enforcer.GetActorReference() != akCompanion
		CnP.RequestEncounter(akCompanion)
	EndIf
	Offer()
EndFunction

; Whether refusing can be chosen, as CnP answers from the law. The member's first line asks again.
Function Offer()
	string[] usable = CnP.GetResponses(Encounter)
	VS_CompanionsRefuse.SetValue((usable && usable.Find(Refusal) >= 0) as int)
EndFunction

; The player apologizes, as the member begins to answer, so that the lines that follow find them in custody.
Function Submit(Actor akCompanion)
	If CnP.SubmitTo(akCompanion)
		Present()
	EndIf
EndFunction

; The law's enforcement rules decide what follows.
Function Refuse()
	If CnP.ChooseResponse(Encounter, Refusal)
		CnP.CancelEncounter(Encounter)
	EndIf
EndFunction

; ---- Custody ----

Event OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)
	If CnP.GetCustody() != Presenter
		Return
	EndIf
	Present()
	If akEnforcer
		akEnforcer.EvaluatePackage()
	EndIf
EndEvent

Event OnCnPCustodyEnded(Faction akJurisdiction)
	sentence = 0
	VS_CompanionsCanPay.SetValue(0)
EndEvent

; The sentence, and whether the player can pay it: one without jail, whose fine they have the gold for.
Function Present()
	sentence = CnP.GetSentence()
	string[] punishments = CnP.GetPunishments(sentence)
	bool payable = sentence && punishments.Find(Jail) < 0 && (punishments.Find(Fine) < 0 || CnP.MeetsRequirement(sentence, Fine))
	VS_CompanionsFine.SetValue(CnP.GetSentenceValue(sentence, Fine, "gold"))
	VS_CompanionsCanPay.SetValue(payable as int)
	UpdateCurrentInstanceGlobal(VS_CompanionsFine)
EndFunction

; The player pays. A sentence that changed meanwhile is asked for again.
Function Pay()
	If !CnP.AcceptSentence(sentence)
		Present()
		CnP.AcceptSentence(sentence)
	EndIf
EndFunction

; The player can't pay: the member sends them away, and the charges stay.
Function SendAway()
	CnP.EndCustody(Presenter)
EndFunction
