; SPDX-License-Identifier: MIT
; CnP Example - Magistrate (docs/design/05 §6): the presenter magistrate:court. The NPC the player submitted to, in the alias Bailiff, walks them
; to the courtroom, the reference the jurisdiction's param courtroom names (where the player stands, without one). Getting away from the bailiff
; on the way is a flight, a crime of this mod's own, and ends custody; the law's enforcement rules then match it. At the courtroom the magistrate
; reads the sentence. The player accepts it, serves it in jail by the law's conversion of the fine, or pleads for the modifier magistrate:mercy
; where the law makes it available. The lines read the globals below in their conditions and text; their fragments call Accept.
Scriptname CnPExampleMagistrateScript extends Quest

ReferenceAlias Property Bailiff Auto
ReferenceAlias Property Courtroom Auto
; Made by the alias, kept disabled out of court.
ReferenceAlias Property Magistrate Auto
; 1 while the court sits, and while each answer can be chosen.
GlobalVariable Property CnPExampleMagistrateInSession Auto
GlobalVariable Property CnPExampleMagistrateCanAccept Auto
GlobalVariable Property CnPExampleMagistrateCanServe Auto
GlobalVariable Property CnPExampleMagistrateCanPlead Auto
; What the lines say: the fine, the days in jail that serve it, and the fine with mercy.
GlobalVariable Property CnPExampleMagistrateFine Auto
GlobalVariable Property CnPExampleMagistrateDays Auto
GlobalVariable Property CnPExampleMagistrateMercyFine Auto

string Property Presenter = "magistrate:court" AutoReadOnly
string Property Flight = "magistrate:flight" AutoReadOnly
string Property Mercy = "magistrate:mercy" AutoReadOnly
string Property Fine = "skyrim:fine" AutoReadOnly
string Property Jail = "skyrim:jail" AutoReadOnly
; How far from the bailiff the player gets away, and how near the courtroom the court sits.
float Property EscapeDistance = 2000.0 AutoReadOnly
float Property CourtDistance = 300.0 AutoReadOnly

Faction jurisdiction
; The sentence as it is, served in jail, and with mercy; 0 for none.
int sentence
int served
int merciful

Event OnCnPCustody(Faction akJurisdiction, Actor akEnforcer)
	If CnP.GetCustody() != Presenter
		Return
	EndIf
	jurisdiction = akJurisdiction
	ObjectReference court = CnP.GetParamForm(Presenter, "courtroom") as ObjectReference
	If !court
		court = Game.GetPlayer()
	EndIf
	Courtroom.ForceRefTo(court)
	Actor judge = Magistrate.GetActorReference()
	judge.MoveTo(court)
	judge.Enable()
	judge.EvaluatePackage()
	If akEnforcer
		akEnforcer.EvaluatePackage()
	EndIf
	GotoState("Escort")
	RegisterForSingleUpdate(1.0)
EndEvent

Event OnCnPCustodyEnded(Faction akJurisdiction)
	CnPExampleMagistrateInSession.SetValue(0)
	sentence = 0
	served = 0
	merciful = 0
	GotoState("Leaving")
	RegisterForSingleUpdate(5.0)
EndEvent

; The court sits once the player and the bailiff are at the courtroom.
State Escort
	Event OnUpdate()
		Actor player = Game.GetPlayer()
		Actor guard = Bailiff.GetActorReference()
		ObjectReference court = Courtroom.GetReference()
		If !guard || guard.IsDead() || player.GetDistance(guard) > EscapeDistance
			Flee()
		ElseIf player.GetDistance(court) < CourtDistance && guard.GetDistance(court) < CourtDistance
			Sit()
		Else
			RegisterForSingleUpdate(1.0)
		EndIf
	EndEvent
EndState

; Once the player can't see the magistrate, the magistrate is disabled.
State Leaving
	Event OnUpdate()
		Actor judge = Magistrate.GetActorReference()
		If Game.GetPlayer().HasLOS(judge)
			RegisterForSingleUpdate(5.0)
		Else
			judge.Disable()
			Courtroom.Clear()
			GotoState("")
		EndIf
	EndEvent
EndState

Function Flee()
	GotoState("")
	CnP.SendReport(CnP.BeginReport(Flight, None, jurisdiction))
	CnP.EndCustody(Presenter)
EndFunction

; The magistrate greets the player with the sentence.
Function Sit()
	GotoState("")
	Present()
	CnPExampleMagistrateInSession.SetValue(1)
	Magistrate.GetActorReference().EvaluatePackage()
EndFunction

; Asks CnP for the sentence three ways: as it is; with the fine served in jail, by the fine's conversion to jail; and with mercy.
Function Present()
	sentence = CnP.GetSentence()
	served = 0
	string[] conversions = CnP.GetConversions(sentence, Fine)
	int i = 0
	While conversions && i < conversions.Length && !served
		If CnP.GetLaw("/punishments/" + Fine + "/conversions/" + conversions[i] + "/to") == "\"" + Jail + "\""
			served = CnP.Convert(sentence, Fine, conversions[i])
		EndIf
		i += 1
	EndWhile
	merciful = CnP.ApplyModifier(sentence, Mercy)  ; 0 if the law doesn't make it available
	CnPExampleMagistrateFine.SetValue(CnP.GetSentenceValue(sentence, Fine, "gold"))
	CnPExampleMagistrateDays.SetValue(CnP.GetSentenceValue(served, Jail, "days"))
	CnPExampleMagistrateMercyFine.SetValue(CnP.GetSentenceValue(merciful, Fine, "gold"))
	CnPExampleMagistrateCanAccept.SetValue(CanPay(sentence) as int)
	CnPExampleMagistrateCanServe.SetValue((served != 0) as int)
	CnPExampleMagistrateCanPlead.SetValue(CanPay(merciful) as int)
	UpdateCurrentInstanceGlobal(CnPExampleMagistrateFine)
	UpdateCurrentInstanceGlobal(CnPExampleMagistrateDays)
	UpdateCurrentInstanceGlobal(CnPExampleMagistrateMercyFine)
EndFunction

; A sentence whose fine, if it has one, the player can pay.
bool Function CanPay(int aiSentence)
	If !aiSentence
		Return false
	EndIf
	string[] punishments = CnP.GetPunishments(aiSentence)
	Return !punishments || punishments.Find(Fine) < 0 || CnP.MeetsRequirement(aiSentence, Fine)
EndFunction

; Accepts the sentence as it is (0), served (1) or with mercy (2). One that changed meanwhile is asked for again.
Function Accept(int aiWay)
	If !CnP.AcceptSentence(SentenceOf(aiWay))
		Present()
		CnP.AcceptSentence(SentenceOf(aiWay))
	EndIf
EndFunction

int Function SentenceOf(int aiWay)
	If aiWay == 1
		Return served
	ElseIf aiWay == 2
		Return merciful
	EndIf
	Return sentence
EndFunction
