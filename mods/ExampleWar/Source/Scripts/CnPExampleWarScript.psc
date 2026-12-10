; SPDX-License-Identifier: MIT
; CnP Example - War (docs/design/05 §6): martial law in Whiterun while the original game's siege of the city runs. In the player's law Whiterun can
; share its code with other jurisdictions, as in the Vanilla law, so during the siege it gets a code of its own, war:martial: a copy of its code in
; which theft's fine is tripled. When the siege ends, the mod puts Whiterun's code back, unless the player has changed it since, and removes
; war:martial. It looks after each load and each location change of the player (CnPExampleWarPlayerScript).
Scriptname CnPExampleWarScript extends Quest

; The siege of a city (CWSiege), and the alias that holds the city.
Quest Property CWSiege Auto
int Property CityAlias = 110 AutoReadOnly
Location Property WhiterunLocation Auto

string Property CodePath = "/jurisdictions/skyrim:whiterun/code" AutoReadOnly
string Property Martial = "war:martial" AutoReadOnly
; A code's entry for a statute is a merge patch on it in that code: this one on the Vanilla law's theft.
string Property Theft = "vanilla:theft" AutoReadOnly
string Property Tripled = "{ \"punishments\": { \"fine\": { \"params\": { \"gold\": \"=max(1, floor(incident.count * incident.unitValue * 1.5))\" } } } }" AutoReadOnly

; Whiterun's code before the siege, as JSON; "" while there is no martial law.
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

; Only if Whiterun's code charges theft with the Vanilla law's statute.
Function SiegeBegins()
	string code = CnP.GetLaw(CodePath)
	If code == "" || code == Quoted(Martial)
		Return
	EndIf
	string name = StringUtil.Substring(code, 1, StringUtil.GetLength(code) - 2)
	If CnP.GetLaw("/codes/" + name + "/statutes/" + Theft) == ""
		Return
	EndIf
	string error = CnP.SetLaw("/codes/" + Martial, CnP.GetLaw("/codes/" + name))
	If error == ""
		error = CnP.PatchLaw("/codes/" + Martial + "/statutes/" + Theft, Tripled)
	EndIf
	If error == ""
		error = CnP.SetLaw(CodePath, Quoted(Martial))
	EndIf
	If error != ""
		Debug.Trace("CnP Example - War: " + error)
		CnP.SetLaw("/codes/" + Martial, "null")
		Return
	EndIf
	before = code
EndFunction

; CnP refuses to remove war:martial while a jurisdiction names it.
Function SiegeEnds()
	If CnP.GetLaw(CodePath) == Quoted(Martial)
		CnP.SetLaw(CodePath, before)
	EndIf
	CnP.SetLaw("/codes/" + Martial, "null")
	before = ""
EndFunction

string Function Quoted(string asText)
	Return "\"" + asText + "\""
EndFunction
