; SPDX-License-Identifier: MIT
; CnP Example - War: martial law in Whiterun while the original game's siege of the city runs. During the siege, war:theft, a copy of
; Whiterun's theft statute with its fine tripled, takes theft's place among Whiterun's statutes. When the siege ends, the mod puts theft back
; and removes war:theft, unless the player has taken war:theft out or put theft back since. It looks after each load and each location
; change of the player (CnPExampleWarPlayerScript).
Scriptname CnPExampleWarScript extends Quest

; The siege of a city (CWSiege), and the alias that holds the city.
Quest Property CWSiege Auto
int Property CityAlias = 110 AutoReadOnly
Location Property WhiterunLocation Auto

string Property Statutes = "/jurisdictions/skyrim:whiterun/statutes/" AutoReadOnly
string Property Theft = "vanilla:theft" AutoReadOnly
string Property MartialTheft = "war:theft" AutoReadOnly
; Merged into the copy of theft.
string Property Tripled = "{ \"punishments\": { \"fine\": { \"params\": { \"gold\": \"=max(1, floor(incident.count * incident.unitValue * 1.5))\" } } } }" AutoReadOnly

; Whiterun's theft statute before the siege, as JSON; "" while there is no martial law.
string before

Event OnInit()
	Watch()
EndEvent

Function Watch()
	bool siege = CWSiege.IsRunning() && (CWSiege.GetAlias(CityAlias) as LocationAlias).GetLocation() == WhiterunLocation
	If siege && before == ""
		SiegeBegins()
	ElseIf !siege && before != ""
		SiegeEnds()
	EndIf
EndFunction

; Only if Whiterun charges theft with the Vanilla law's statute.
Function SiegeBegins()
	string statute = CnP.GetLaw(Statutes + Theft)
	If statute == "" || CnP.GetLaw(Statutes + MartialTheft) != ""
		Return
	EndIf
	string error = CnP.SetLaw(Statutes + MartialTheft, statute)
	If error == ""
		error = CnP.PatchLaw(Statutes + MartialTheft, Tripled)
	EndIf
	If error == ""
		error = CnP.SetLaw(Statutes + Theft, "null")
	EndIf
	If error != ""
		Debug.Trace("CnP Example - War: " + error)
		CnP.SetLaw(Statutes + MartialTheft, "null")
		Return
	EndIf
	before = statute
EndFunction

Function SiegeEnds()
	If CnP.GetLaw(Statutes + MartialTheft) != "" && CnP.GetLaw(Statutes + Theft) == ""
		CnP.SetLaw(Statutes + Theft, before)
		CnP.SetLaw(Statutes + MartialTheft, "null")
	EndIf
	before = ""
EndFunction
