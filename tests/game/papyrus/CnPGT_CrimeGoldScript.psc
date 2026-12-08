; SPDX-License-Identifier: GPL-3.0-or-later
Scriptname CnPGT_CrimeGoldScript extends Quest

GlobalVariable Property CnPGT_CrimeGoldEventCount Auto
GlobalVariable Property CnPGT_CrimeGoldEventAmount Auto
GlobalVariable Property CnPGT_CrimeGoldEventCrime Auto
GlobalVariable Property CnPGT_CrimeGoldEventFaction Auto

Event OnStoryCrimeGold(ObjectReference akVictim, ObjectReference akCriminal, Form akFaction, int aiGoldAmount, int aiCrime)
	CnPGT_CrimeGoldEventAmount.SetValue(aiGoldAmount as float)
	CnPGT_CrimeGoldEventCrime.SetValue(aiCrime as float)
	float factionId = 0.0
	if akFaction
		factionId = akFaction.GetFormID() as float
	endif
	CnPGT_CrimeGoldEventFaction.SetValue(factionId)
	CnPGT_CrimeGoldEventCount.Mod(1.0)
	Stop()
EndEvent
