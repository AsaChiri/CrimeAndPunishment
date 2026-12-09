; SPDX-License-Identifier: GPL-3.0-or-later
; CnP Starter Pack - Vanilla Guard Scenes: the guards' arrest conversation (docs/design/03 §5.2). The quest handles the encounter guards:arrest, whose
; enforcer walks up to the player and greets them, and the presenter guards:conversation, with which the conversation goes on once the player submits
; to the guard. Its topics read the globals below in their conditions and text; their fragments call the functions below.
Scriptname VGS_ArrestScript extends Quest

ReferenceAlias Property Enforcer Auto
ReferenceAlias Property Custody Auto

; 1 while the line can be chosen.
GlobalVariable Property VGS_Resist Auto
GlobalVariable Property VGS_Bribe Auto
GlobalVariable Property VGS_Persuade Auto
GlobalVariable Property VGS_Influence Auto
GlobalVariable Property VGS_NeverMind Auto
GlobalVariable Property VGS_CanPay Auto
GlobalVariable Property VGS_CanServe Auto
GlobalVariable Property VGS_CanGuild Auto
; Gold, shown in the lines' text.
GlobalVariable Property VGS_BribePrice Auto
GlobalVariable Property VGS_Fine Auto
GlobalVariable Property VGS_GuildFine Auto

; The original game's arrest quests, which Vanilla Guard Scenes replaces.
Quest Property DialogueCrimeGuards Auto
Quest Property DLC2DialogueCrimeGuards Auto
; What the original lines call.
CrimeGuardsScript Property CrimeGuards Auto
TGRShellScript Property TGRShell Auto
FavorDialogueScript Property Favor Auto
FavorJarlsMakeFriendsScript Property Thane Auto
MiscObject Property Gold001 Auto
Faction Property CWImperialFaction Auto
Faction Property CrimeFactionReach Auto
; The crime factions of Whiterun, the Rift, Haafingar, Eastmarch, Falkreath, the Pale, Hjaalmarch, the Reach, Winterhold and Raven Rock, in this
; order, each with its jail's release marker at the same index.
Faction[] Property JailFactions Auto
ObjectReference[] Property ReleaseMarkers Auto

string Property Encounter = "guards:arrest" AutoReadOnly
string Property Presenter = "guards:conversation" AutoReadOnly
string Property Fine = "skyrim:fine" AutoReadOnly
string Property Jail = "skyrim:jail" AutoReadOnly
; The Vanilla law's Thieves Guild payoff, which the guild's line chooses.
string Property GuildPayoff = "vanilla:guild_influence" AutoReadOnly

; Whether the guard came for the player, rather than the player starting the conversation: the first line the guard says tells.
bool cameForPlayer
; The sentence as it is, with the fine served in jail, and with the guild's payoff; 0 if there is none.
int sentence
int served
int guild

; In a new game, the original game's quests start with this one, in any order.
Event OnInit()
	StopGameArrestQuests()
	RegisterForSingleUpdate(5.0)
EndEvent

Event OnUpdate()
	StopGameArrestQuests()
EndEvent

; Dragonborn's main quest starts Solstheim's arrest quest again: this runs after each load too (VGS_PlayerScript), and when an encounter begins.
Function StopGameArrestQuests()
	DialogueCrimeGuards.Stop()
	DLC2DialogueCrimeGuards.Stop()
EndFunction

; ---- The encounter ----

Event OnCnPEncounter(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	StopGameArrestQuests()
	Offer()
	Enforcer.GetActorReference().EvaluatePackage()
EndEvent

Event OnCnPEncounterEnded(string asEncounter)
	If asEncounter != Encounter
		Return
	EndIf
	VGS_Resist.SetValue(0)
	VGS_Bribe.SetValue(0)
	VGS_Persuade.SetValue(0)
	VGS_Influence.SetValue(0)
	VGS_NeverMind.SetValue(0)
EndEvent

; The guard who came for the player greets.
Function Greet()
	cameForPlayer = true
	Offer()
EndFunction

; The player talks to a guard while wanted: the guard's line asks CnP for an encounter with it, unless CnP began one with it already, as the
; law's rules can when the player talks to a guard.
Function Talk(Actor akGuard)
	cameForPlayer = false
	If Enforcer.GetActorReference() != akGuard
		CnP.RequestEncounter(akGuard)
	EndIf
	Offer()
EndFunction

; Which lines the player can choose: those of the responses CnP says can be used now, with what is Vanilla Guard Scenes' own. The guard's first line asks again.
Function Offer()
	Actor guard = Enforcer.GetActorReference()
	If !guard
		Return
	EndIf
	Actor player = Game.GetPlayer()
	string[] usable = CnP.GetResponses(Encounter)
	int price = CnP.GetParamFloat("guards:bribe", "price") as int
	VGS_Resist.SetValue(Contains(usable, "guards:resist") as int)
	; A guard takes a bribe, or is persuaded, once.
	VGS_Bribe.SetValue((Contains(usable, "guards:bribe") && !guard.IsBribed() && player.GetItemCount(Gold001) >= price) as int)
	VGS_Persuade.SetValue((Contains(usable, "guards:persuade") && !guard.IsBribed()) as int)
	VGS_Influence.SetValue((Contains(usable, "guards:influence") && ThaneFavor(guard) == 1) as int)
	; Only when the player started the conversation.
	VGS_NeverMind.SetValue((Contains(usable, "guards:never_mind") && !cameForPlayer) as int)
	VGS_BribePrice.SetValue(price)
	UpdateCurrentInstanceGlobal(VGS_BribePrice)
EndFunction

; The player comes quietly, as the guard begins to answer, so that the lines that follow find the guard in custody.
Function Submit(Actor akGuard)
	If CnP.SubmitTo(akGuard)
		Present()
	EndIf
EndFunction

; The law's enforcement rules then start the attack.
Function Resist()
	If CnP.ChooseResponse(Encounter, "guards:resist")
		CnP.CancelEncounter(Encounter)
	EndIf
EndFunction

; The guard takes the price, and is bribed.
Function Bribe(Actor akGuard)
	int price = CnP.GetParamFloat("guards:bribe", "price") as int
	If CnP.ChooseResponse(Encounter, "guards:bribe")
		Game.GetPlayer().RemoveItem(Gold001, price, true, akGuard)
		akGuard.SetBribed()
		Game.IncrementStat("Bribes")
		Game.GetPlayer().StopCombatAlarm()
		CnP.CancelEncounter(Encounter)
	EndIf
EndFunction

; The law offers persuasion where it works; the guard is persuaded, as the original's FavorDialogueScript does it.
Function Persuade(Actor akGuard)
	If CnP.ChooseResponse(Encounter, "guards:persuade")
		Favor.ArrestPersuade(akGuard)
		Game.GetPlayer().StopCombatAlarm()
		CnP.CancelEncounter(Encounter)
	EndIf
EndFunction

; The Thane's favor in this hold is used: the hold's crimes are pardoned and its punishments due cleared, which ends the encounter.
Function Influence(Actor akGuard)
	Faction hold = CnP.GetJurisdiction(Encounter)
	If CnP.ChooseResponse(Encounter, "guards:influence")
		SetThaneFavor(akGuard, 2)
		CnP.Pardon(hold)
		CnP.ClearPunishmentsDue(hold)
		Game.GetPlayer().StopCombatAlarm()
		CnP.CancelEncounter(Encounter)
	EndIf
EndFunction

; The law's enforcement rules let it go for a day.
Function NeverMind()
	If CnP.ChooseResponse(Encounter, "guards:never_mind")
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
	served = 0
	guild = 0
	cameForPlayer = false
	VGS_CanPay.SetValue(0)
	VGS_CanServe.SetValue(0)
	VGS_CanGuild.SetValue(0)
EndEvent

; Asks CnP for the sentence three ways: as it is, to pay; with the fine served in jail, by the fine's conversion to jail; and with the guild's payoff.
Function Present()
	sentence = CnP.GetSentence()
	served = 0
	string[] punishments = CnP.GetPunishments(sentence)
	If Contains(punishments, Fine)
		string[] conversions = CnP.GetConversions(sentence, Fine)
		int i = 0
		While conversions && i < conversions.Length && !served
			If CnP.GetLaw("/punishments/" + Fine + "/conversions/" + conversions[i] + "/to") == "\"" + Jail + "\""
				served = CnP.Convert(sentence, Fine, conversions[i])
			EndIf
			i += 1
		EndWhile
	ElseIf Contains(punishments, Jail)
		served = sentence
	EndIf
	guild = CnP.ApplyModifier(sentence, GuildPayoff)  ; 0 if the law doesn't make it available
	VGS_Fine.SetValue(CnP.GetSentenceValue(sentence, Fine, "gold"))
	VGS_GuildFine.SetValue(CnP.GetSentenceValue(guild, Fine, "gold"))
	VGS_CanPay.SetValue(CanPay(sentence) as int)
	VGS_CanServe.SetValue((served != 0) as int)
	VGS_CanGuild.SetValue(CanPay(guild) as int)
	UpdateCurrentInstanceGlobal(VGS_Fine)
	UpdateCurrentInstanceGlobal(VGS_GuildFine)
EndFunction

; Paying: a sentence without jail whose fine the player can pay.
bool Function CanPay(int aiSentence)
	string[] punishments = CnP.GetPunishments(aiSentence)
	Return aiSentence && !Contains(punishments, Jail) && (!Contains(punishments, Fine) || CnP.MeetsRequirement(aiSentence, Fine))
EndFunction

; The player pays the fine. When the guard came for them, the law's param moveAfterPaying moves them to the jail's release marker, as the original does.
Function Pay()
	Faction hold = CnP.GetJurisdiction(Presenter)
	bool move = cameForPlayer && CnP.GetParamFloat(Presenter, "moveAfterPaying") != 0.0
	If Accept(0) && move
		int i = JailFactions.Find(hold)
		If i >= 0
			Game.GetPlayer().MoveTo(ReleaseMarkers[i])
		EndIf
	EndIf
EndFunction

; The player serves the fine in jail, after the Thieves Guild's check and, in the Reach, Cidhna Mine's setup, as the original jail lines do.
Function Serve(Actor akGuard)
	TGRShell.TGArrestedCheck()
	If akGuard.GetCrimeFaction() == CrimeFactionReach
		CrimeGuards.SetupCidhnaMine()
	EndIf
	Accept(1)
EndFunction

; The player pays the guild's price, and keeps their stolen goods.
Function PayGuild()
	Accept(2)
EndFunction

; Accepts the sentence as it is (0), served (1) or with the guild's payoff (2). One that changed meanwhile is asked for again.
bool Function Accept(int aiWay)
	If CnP.AcceptSentence(SentenceOf(aiWay))
		Return true
	EndIf
	Present()
	Return CnP.AcceptSentence(SentenceOf(aiWay))
EndFunction

int Function SentenceOf(int aiWay)
	If aiWay == 1
		Return served
	ElseIf aiWay == 2
		Return guild
	EndIf
	Return sentence
EndFunction

; ---- The Thane's favor ----

; 0 if the player isn't the Thane of the guard's hold, 1 if the favor with the guard's side in the civil war is unused, 2 once it is used.
int Function ThaneFavor(Actor akGuard)
	int hold = JailFactions.Find(akGuard.GetCrimeFaction())
	If akGuard.IsInFaction(CWImperialFaction)
		If hold == 0
			Return Thane.WhiterunImpGetOutofJail
		ElseIf hold == 1
			Return Thane.RiftImpGetoutofJail
		ElseIf hold == 2
			Return Thane.HaafingarImpGetOutofJail
		ElseIf hold == 3
			Return Thane.EastmarchImpGetOutofJail
		ElseIf hold == 4
			Return Thane.FalkreathImpGetOutofJail
		ElseIf hold == 5
			Return Thane.PaleImpGetOutofJail
		ElseIf hold == 6
			Return Thane.HjaalmarchImpGetOutofJail
		ElseIf hold == 7
			Return Thane.ReachImpGetOutofJail
		ElseIf hold == 8
			Return Thane.WinterholdImpGetOutofJail
		EndIf
	ElseIf hold == 0
		Return Thane.WhiterunSonsGetOutofJail
	ElseIf hold == 1
		Return Thane.RiftSonsGetOutofJail
	ElseIf hold == 2
		Return Thane.HaafingarSonsGetOutofJail
	ElseIf hold == 3
		Return Thane.EastmarchSonsGetOutofJail
	ElseIf hold == 4
		Return Thane.FalkreathSonsGetOutofJail
	ElseIf hold == 5
		Return Thane.PaleSonsGetOutofJail
	ElseIf hold == 6
		Return Thane.HjaalmarchSonsGetOutofJail
	ElseIf hold == 7
		Return Thane.ReachSonsGetOutofJail
	ElseIf hold == 8
		Return Thane.WinterholdSonsGetOutofJail
	EndIf
	Return 0
EndFunction

Function SetThaneFavor(Actor akGuard, int aiValue)
	int hold = JailFactions.Find(akGuard.GetCrimeFaction())
	If akGuard.IsInFaction(CWImperialFaction)
		If hold == 0
			Thane.WhiterunImpGetOutofJail = aiValue
		ElseIf hold == 1
			Thane.RiftImpGetoutofJail = aiValue
		ElseIf hold == 2
			Thane.HaafingarImpGetOutofJail = aiValue
		ElseIf hold == 3
			Thane.EastmarchImpGetOutofJail = aiValue
		ElseIf hold == 4
			Thane.FalkreathImpGetOutofJail = aiValue
		ElseIf hold == 5
			Thane.PaleImpGetOutofJail = aiValue
		ElseIf hold == 6
			Thane.HjaalmarchImpGetOutofJail = aiValue
		ElseIf hold == 7
			Thane.ReachImpGetOutofJail = aiValue
		ElseIf hold == 8
			Thane.WinterholdImpGetOutofJail = aiValue
		EndIf
	ElseIf hold == 0
		Thane.WhiterunSonsGetOutofJail = aiValue
	ElseIf hold == 1
		Thane.RiftSonsGetOutofJail = aiValue
	ElseIf hold == 2
		Thane.HaafingarSonsGetOutofJail = aiValue
	ElseIf hold == 3
		Thane.EastmarchSonsGetOutofJail = aiValue
	ElseIf hold == 4
		Thane.FalkreathSonsGetOutofJail = aiValue
	ElseIf hold == 5
		Thane.PaleSonsGetOutofJail = aiValue
	ElseIf hold == 6
		Thane.HjaalmarchSonsGetOutofJail = aiValue
	ElseIf hold == 7
		Thane.ReachSonsGetOutofJail = aiValue
	ElseIf hold == 8
		Thane.WinterholdSonsGetOutofJail = aiValue
	EndIf
EndFunction

; Whether the list holds the item. CnP returns None for an empty list.
bool Function Contains(string[] asList, string asItem) global
	Return asList && asList.Find(asItem) >= 0
EndFunction
