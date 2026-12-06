; SPDX-License-Identifier: GPL-3.0-or-later
Scriptname CnPGT_ListenerScript extends Quest

GlobalVariable Property CnPGT_ModEventCount Auto
GlobalVariable Property CnPGT_ModEventIncident Auto
GlobalVariable Property CnPGT_ModEventSender Auto
GlobalVariable Property CnPGT_ListenerReady Auto

Event OnInit()
	RegisterForModEvent("CnP_IncidentRecorded", "OnIncidentRecorded")
	CnPGT_ListenerReady.SetValue(1.0)
EndEvent

Event OnIncidentRecorded(string asEventName, string asCrime, float afIncident, Form akSender)
	CnPGT_ModEventIncident.SetValue(afIncident)
	CnPGT_ModEventSender.SetValue(akSender.GetFormID() as float)
	CnPGT_ModEventCount.Mod(1.0)
EndEvent
