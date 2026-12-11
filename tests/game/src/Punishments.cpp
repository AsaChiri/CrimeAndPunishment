// SPDX-License-Identifier: GPL-3.0-or-later
// The engine's fine, confiscation and jail as CnP's built-in handlers carry them out, and the engine's jail as scripts use it. The
// player is charged with an assault in Whiterun, whose jail is in Dragonsreach, and accepts the sentence of the Vanilla law: confiscation,
// and a fine of 40 gold, or, served, a day in jail that takes the progress of 4 skills.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "ui/Client.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>
#include <engine/Address.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;
	constexpr RE::FormID kRift = 0x2816B;
	constexpr RE::FormID kIronDagger = 0x1397E;
	constexpr std::int32_t kFine = 40;
	constexpr std::int32_t kDays = 1;
	constexpr std::int32_t kSkillLoss = 4;

	using Skill = RE::PlayerCharacter::PlayerSkills::Data::Skill;

	// ---- What the engine sends and counts ----

	// The Story Manager events of the engine's fine and jail, which start the test plugin's quests: globals count them and keep the last one's
	// fields (tests/game/papyrus/CnPGT_JailEventScript.psc).
	struct StoryEvent
	{
		const char* name;
		RE::FormID count;
		RE::FormID faction;
		RE::FormID gold = 0;
		RE::FormID days = 0;
	};
	constexpr StoryEvent kPayFineEvent{ "PayFine", 0x80F, 0x810, 0x811 };
	constexpr StoryEvent kJailEvent{ "Jail", 0x812, 0x813, 0x814 };
	constexpr StoryEvent kServedTimeEvent{ "ServedTime", 0x815, 0x816, 0x817, 0x818 };
	constexpr StoryEvent kEscapeJailEvent{ "EscapeJail", 0x819, 0x81A };

	struct Sent
	{
		int count = 0;
		RE::FormID faction = 0;
		int gold = 0;
		int days = 0;
	};

	Sent Read(const StoryEvent& a_event)
	{
		return OnMain([a_event] {
			const auto read = [](RE::FormID a_global) { return a_global ? static_cast<int>(Global(a_global)) : 0; };
			return Sent{ read(a_event.count), static_cast<RE::FormID>(read(a_event.faction)), read(a_event.gold), read(a_event.days) };
		});
	}

	// The event sent after a_before, once its quest has run.
	Sent Next(const StoryEvent& a_event, const Sent& a_before)
	{
		Sent sent;
		const bool sentOnce = WaitFor([&] { return (sent = Read(a_event)).count > a_before.count; }, 30s) && sent.count == a_before.count + 1;
		UNSCOPED_INFO(std::format("the engine's Story Manager event {} is sent once: {} sent", a_event.name, sent.count - a_before.count));
		CHECK(sentOnce);
		return sent;
	}

	// ---- On the main thread: the jail and the player ----

	RE::TESObjectREFR* JailMarker() { return Faction(kWhiterun)->crimeData.factionJailMarker; }

	// Where the engine moves the player: the other end of the jail marker's teleport, a hidden door without a name (PrisonMarker), which no actor
	// can activate (TESObjectREFR::Activate, 19796).
	RE::TESObjectREFR* PrisonDoor()
	{
		const auto* teleport = JailMarker()->extraList.GetByType<RE::ExtraTeleport>();
		return teleport && teleport->teleportData ? teleport->teleportData->linkedDoor.get().get() : nullptr;
	}

	// The cell the engine moves the player to.
	RE::TESObjectCELL* JailCell()
	{
		const auto* door = PrisonDoor();
		return door ? door->GetParentCell() : nullptr;
	}

	RE::TESObjectREFR* BelongingsChest() { return Faction(kWhiterun)->crimeData.factionPlayerInventoryContainer; }
	RE::TESObjectREFR* EvidenceChest() { return Faction(kWhiterun)->crimeData.factionStolenContainer; }

	std::string CameraState()
	{
		const auto* camera = RE::PlayerCamera::GetSingleton();
		const auto* state = camera ? camera->currentState.get() : nullptr;
		return state ? std::to_string(std::to_underlying(state->id)) : std::string("none");
	}

	// Whether the player carries every armor of the jail's outfit, which the engine gives them as it jails them, if the crime faction has one. Jail
	// mods take it away later.
	bool CarriesJailOutfit()
	{
		const auto* outfit = Faction(kWhiterun)->crimeData.jailOutfit;
		return !outfit || std::ranges::all_of(outfit->outfitItems, [](RE::TESForm* a_item) {
			return !a_item->Is(RE::FormType::Armor) || ItemCount(Player(), a_item->GetFormID()) > 0;
		});
	}

	std::array<float, Skill::kTotal> Progress()
	{
		std::array<float, Skill::kTotal> progress{};
		const auto* data = Player()->GetInfoRuntimeData().skills->data;
		std::ranges::transform(data->skills, progress.begin(), [](const auto& a_skill) { return a_skill.xp; });
		return progress;
	}

	// The progress of each skill: 0, except one-handed to heavy armor, 1 to 6. Serving takes it from the 4 of them with the least.
	void SetProgress()
	{
		auto* data = Player()->GetInfoRuntimeData().skills->data;
		for (std::uint32_t skill = 0; skill < Skill::kTotal; ++skill) {
			data->skills[skill].xp = skill <= Skill::kHeavyArmor ? static_cast<float>(skill + 1) : 0.0f;
		}
	}

	struct Player_
	{
		RE::FormID prisonFaction = 0;
		std::int32_t sentence = 0;
		bool inJailCell = false;
		std::int32_t gold = 0;
		std::int32_t daggers = 0;
		bool carriesJailOutfit = false;
	};

	Player_ ReadPlayer()
	{
		auto* player = Player();
		return { PrisonFaction(), player->GetPlayerRuntimeData().jailSentence, player->GetParentCell() == JailCell() && Moved(), player->GetGoldAmount(),
			ItemCount(player, kIronDagger), CarriesJailOutfit() };
	}

	std::string Text(const Player_& a_player)
	{
		return std::format("prison faction {:X}, sentence {}, {}in the jail's cell, {} gold, {} iron daggers, {}carrying the jail's outfit", a_player.prisonFaction,
			a_player.sentence, a_player.inJailCell ? "" : "not ", a_player.gold, a_player.daggers, a_player.carriesJailOutfit ? "" : "not ");
	}

	// ---- On the test thread ----

	// The player carries 100 gold and two iron daggers, one of them stolen.
	void Belongings()
	{
		OnMain([] {
			auto* player = Player();
			SetPlayerGold(100);
			auto* dagger = RE::TESForm::LookupByID<RE::TESBoundObject>(kIronDagger);
			player->RemoveItem(dagger, ItemCount(player, kIronDagger), RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			player->AddObjectToContainer(dagger, nullptr, 1, nullptr);
			auto* stolen = new RE::ExtraDataList();
			stolen->SetOwner(Faction(kWhiterun));
			player->AddObjectToContainer(dagger, stolen, 1, nullptr);
			return true;
		});
	}

	// The player is charged with an assault in Whiterun, submits to one of its NPCs, and accepts the sentence, with the fine served or not.
	void Sentenced(const HoldNpcs& a_whiterun, bool a_serve)
	{
		Report("skyrim:assault", kWhiterun);
		const auto npc = PlaceNpc(a_whiterun, 0.0f);
		auto* cnp = &Api();
		const bool submitted = OnMain([cnp, npc] { return cnp->SubmitTo(ActorOf(npc)->GetFormID()); });
		const bool accepted = submitted && OnMain([cnp, a_serve] {
			auto sentence = cnp->GetSentence();
			if (a_serve) {
				sentence = cnp->Convert(sentence, "skyrim:fine", "serve", 0.0);
			}
			return sentence != 0 && cnp->AcceptSentence(sentence);
		});
		Remove(npc);
		REQUIRE(submitted);
		REQUIRE(accepted);
	}

	// The player as the engine has just jailed them, before it moves them: it gives them the jail's outfit then.
	Player_ Jailing()
	{
		Player_ player;
		const bool jailed = WaitFor([&] { return (player = OnMain(ReadPlayer)).prisonFaction != 0; }, 30s);
		INFO(Text(player));
		REQUIRE(jailed);
		return player;
	}

	// Waits until the engine has moved the player into Whiterun's jail.
	void InJail()
	{
		Player_ player;
		const bool jailed = WaitFor([&] { return (player = OnMain(ReadPlayer)).inJailCell; }, 2min);
		INFO(Text(player));
		REQUIRE(jailed);
	}

	// The setting bSaveOnWait that serving time reads: it autosaves while the setting is on, which the tests turn off, as they never save.
	const engine::Address kSaveOnWait{ "SaveOnWait", { { engine::kSE, 510568 }, { engine::kAE, 383643 } } };

	RE::Setting* SaveOnWait()
	{
		auto* setting = kSaveOnWait.As<RE::Setting>();
		const char* name = setting->GetName();
		return name && std::string_view(name).starts_with("bSaveOnWait") ? setting : nullptr;
	}

	// The player serves their time, as by sleeping in the cell.
	void ServeTime()
	{
		const auto previous = OnMain([] {
			auto* setting = SaveOnWait();
			const auto was = setting ? std::optional(setting->data.b) : std::nullopt;
			if (setting) {
				setting->data.b = false;
			}
			return was;
		});
		REQUIRE(previous);
		CallPapyrusGlobalAndWait(kScriptCalls, "ServeTime");
		const bool released = WaitOnMain([] { return PrisonFaction() == 0 && Moved(); }, 2min);
		OnMain([was = *previous] {
			SaveOnWait()->data.b = was;
			return true;
		});
		REQUIRE(released);
	}

	// The player passes through the jail's door out, which the test unlocks, as after picking the lock, once the cell has loaded the door. The
	// door out is the first of the cell's doors that lead elsewhere, apart from the prison door; the order changes from run to run.
	void Escape()
	{
		std::string state;
		const bool passed = WaitOnMain([&state] {
			RE::TESObjectREFR* door = nullptr;
			const auto* prison = PrisonDoor();
			JailCell()->ForEachReference([&](RE::TESObjectREFR* a_ref) {
				const auto* base = a_ref->GetBaseObject();
				if (a_ref != prison && base && base->Is(RE::FormType::Door) && a_ref->extraList.HasType<RE::ExtraTeleport>()) {
					door = a_ref;
					return RE::BSContainer::ForEachResult::kStop;
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			if (!door) {
				state = "the jail's cell has no door out";
				return false;
			}
			if (!door->Is3DLoaded()) {
				state = "the door out isn't loaded";
				return false;
			}
			auto* lock = door->GetLock();
			if (lock) {
				lock->SetLocked(false);
			}
			// The door's own activation, at once: otherwise the activation can go through the scripts' event queue and end later, and what it returns
			// says nothing (TESObjectREFR::Activate, 19796).
			if (door->ActivateRef(Player(), 0, nullptr, 0, true)) {
				return true;
			}
			// The door refuses a player who sits, sleeps or rides (TESObjectDOOR::Activate, 17922).
			// It also refuses while someone opens or closes it (ExtraOpenCloseActivateRef; TESObjectREFR::Activate, 19796).
			// It refuses any activator a door that is inaccessible (record flag 0x100), has the flag 0x800000 or activates only from its parents, and
			// any actor a door without a name.
			// The player activates nothing while the camera is in transition (kPCTransition; TESObjectREFR::Activate, 19796).
			auto* player = Player();
			const auto* opening = door->extraList.GetByType<RE::ExtraOpenCloseActivateRef>();
			const auto opener = opening ? opening->activateRef.get() : RE::NiPointer<RE::TESObjectREFR>();
			const auto* parents = door->extraList.GetByType<RE::ExtraActivateRef>();
			state = std::format("the door out {:X} '{}' doesn't let the player through: {}locked, activation {}blocked, open state {}, {}, record flags {:X}, {}; the camera's state {}; the player's sit and "
								"sleep state {}, life state {}, {}in combat, {}mounted",
				door->GetFormID(), door->GetName(), lock && lock->IsLocked() ? "" : "not ", door->IsActivationBlocked() ? "" : "not ",
				std::to_underlying(RE::BGSOpenCloseForm::GetOpenState(door)),
				!opening ? std::string("no one opens or closes it") : std::format("{} {:X} opens or closes it", opener ? opener->GetName() : "a reference that is gone", opener ? opener->GetFormID() : 0),
				door->GetFormFlags(), parents ? std::format("activate parents with the flags {:X}", parents->activateFlags) : std::string("no activate parents"),
				CameraState(),
				std::to_underlying(player->AsActorState()->GetSitSleepState()), std::to_underlying(player->AsActorState()->GetLifeState()),
				player->IsInCombat() ? "" : "not ", player->IsOnMount() ? "" : "not ");
			return false;
		},
			30s);
		INFO(state);
		REQUIRE(passed);
		const bool escaped = WaitOnMain([] { return PrisonFaction() == 0 && Moved(); }, 2min);
		REQUIRE(escaped);
	}

	bool Ended(std::size_t a_mark, const char* a_punishment, double a_how)
	{
		return WaitFor([&] { return std::ranges::any_of(EventsSince(a_mark, CnP::API::EventType::kPunishmentEnded, a_punishment), [&](const Recorded& a_event) { return a_event.number == a_how; }); }, 30s);
	}

	// A script calls a_function of the test script, whose engine function the game runs later, from a task of its own, and CnP's log gains a line that
	// holds a_logged.
	template <class... Args>
	void ScriptCallsLater(const char* a_function, const std::string& a_logged, Args... a_args)
	{
		const auto before = CountInLog(a_logged);
		CallPapyrusGlobalAndWait(kScriptCalls, a_function, a_args...);
		const bool logged = WaitFor([&] { return CountInLog(a_logged) > before; }, 30s);
		UNSCOPED_INFO(std::format("CnP's log should gain a line with \"{}\"", a_logged));
		CHECK(logged);
	}
	HoldNpcs Whiterun()
	{
		GodMode();
		ImportLaw("Vanilla");
		const auto holds = OnMain([] { return FindNpcs(); });
		const auto whiterun = std::ranges::find(holds, kWhiterun, [](const HoldNpcs& a_hold) { return a_hold.hold.crimeFaction; });
		REQUIRE(whiterun != holds.end());
		Pardon(kWhiterun);
		Pardon(kRift);
		return *whiterun;
	}
}

TEST_CASE("CnP's fine, jail and serving time do what the original ones do: the gold, cell, belongings, outfit, days, skill progress, release, escape, Story "
		  "Manager events and statistics",
	"[punishments]")
{
	const auto whiterun = Whiterun();
	const Comeback comeback;
	Belongings();
	auto mark = EventMark();

	SECTION("confiscation moves the stolen dagger to the evidence chest; the fine takes 40 gold, sends its event and counts Fines Paid")
	{
		const auto evidence = OnMain([] { return ItemCount(EvidenceChest(), kIronDagger); });
		const auto paid = Stat("Fines Paid");
		const auto before = Read(kPayFineEvent);
		Sentenced(whiterun, false);
		CHECK(Ended(mark, "skyrim:confiscation", 1));
		CHECK(Ended(mark, "skyrim:fine", 1));
		const auto player = OnMain(ReadPlayer);
		INFO(Text(player));
		CHECK(player.gold == 100 - kFine);
		CHECK(player.daggers == 1);
		CHECK(OnMain([] { return ItemCount(EvidenceChest(), kIronDagger); }) == evidence + 1);
		const auto sent = Next(kPayFineEvent, before);
		CHECK(sent.faction == kWhiterun);
		CHECK(sent.gold == kFine);
		CHECK(Stat("Fines Paid") == paid + kFine);
		CHECK(player.prisonFaction == 0);
		CHECK(OnMain([] { return Gold(kWhiterun); }) == 0);
	}
	SECTION("the fine fails when the player can't pay it, and stays due")
	{
		OnMain([] {
			SetPlayerGold(kFine - 1);
			return true;
		});
		const auto before = Read(kPayFineEvent);
		Sentenced(whiterun, false);
		CHECK(Ended(mark, "skyrim:fine", 0));
		CHECK(OnMain(PlayerGold) == kFine - 1);
		CHECK(Read(kPayFineEvent).count == before.count);
		CHECK(OnMain([] { return Gold(kWhiterun); }) > 0);
	}
	SECTION("the jail")
	{
		OnMain([] {
			SetProgress();
			return true;
		});
		const auto jailed = Stat("Times Jailed");
		const auto before = Read(kJailEvent);
		Sentenced(whiterun, true);
		CHECK(Jailing().carriesJailOutfit);
		InJail();
		auto player = OnMain(ReadPlayer);
		{
			INFO("in jail: " << Text(player));
			CHECK(player.prisonFaction == kWhiterun);
			CHECK(player.sentence == kDays);
			CHECK(player.gold == 0);
			CHECK(player.daggers == 0);
			CHECK(OnMain([] { return ItemCount(BelongingsChest(), kGold); }) == 100);
			CHECK(OnMain([] { return ItemCount(BelongingsChest(), kIronDagger); }) == 1);
			const auto sent = Next(kJailEvent, before);
			CHECK(sent.faction == kWhiterun);
			CHECK(sent.gold == OnMain([] { return static_cast<int>(Gold(kWhiterun)); }));  // crime gold, CnP's answer: the jail is due
			CHECK(Stat("Times Jailed") == jailed + 1);
		}

		SECTION("serving it passes the days, takes the skills' progress, gives the belongings back, and releases the player")
		{
			const auto served = Stat("Days Jailed");
			const auto servedBefore = Read(kServedTimeEvent);
			const auto day = OnMain([] { return RE::Calendar::GetSingleton()->GetDaysPassed(); });
			ServeTime();
			CHECK(Ended(mark, "skyrim:jail", 1));
			player = OnMain(ReadPlayer);
			INFO("released: " << Text(player));
			CHECK(OnMain([] { return RE::Calendar::GetSingleton()->GetDaysPassed(); }) >= day + kDays);
			const auto progress = OnMain(Progress);
			for (std::uint32_t skill = 0; skill <= Skill::kHeavyArmor; ++skill) {
				INFO("skill " << skill);
				CHECK(progress[skill] == (skill < kSkillLoss ? 0.0f : static_cast<float>(skill + 1)));
			}
			CHECK(player.gold == 100);
			CHECK(player.daggers == 1);
			CHECK_FALSE(player.inJailCell);
			CHECK(player.sentence == 0);
			const auto sent = Next(kServedTimeEvent, servedBefore);
			CHECK(sent.faction == kWhiterun);
			CHECK(sent.days == kDays);
			CHECK(Stat("Days Jailed") == served + kDays);
			CHECK(OnMain([] { return Gold(kWhiterun); }) == 0);
		}
		SECTION("escaping from it is reported, and the jail stays due; the engine's bounty line isn't shown")
		{
			const auto escapes = Stat("Jail Escapes");
			const auto escapedBefore = Read(kEscapeJailEvent);
			const auto lines = CountInLog("hid the engine's bounty line");
			Escape();
			CHECK(Ended(mark, "skyrim:jail", 0));
			CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded, "skyrim:jail_escape").empty(); }, 10s));
			const auto sent = Next(kEscapeJailEvent, escapedBefore);
			CHECK(sent.faction == kWhiterun);
			CHECK(Stat("Jail Escapes") == escapes + 1);
			CHECK(CountInLog("hid the engine's bounty line") > lines);
			OnMain([] {
				Api().Pardon(kWhiterun, "skyrim:jail_escape");
				return true;
			});
			CHECK(OnMain([] { return Gold(kWhiterun); }) > 0);  // the jail, due
			OnMain([] {
				Api().ClearPunishmentsDue(kWhiterun, "skyrim:jail");
				return true;
			});
			CHECK(WaitOnMain([] { return Gold(kWhiterun) == 0; }, 10s));
		}
	}
}

TEST_CASE("a script's payment does nothing; its ClearPrison, and a release without a real jail, pardon the faction's jurisdiction and clear its "
		  "punishments due, a running jail punishment included",
	"[punishments]")
{
	const auto whiterun = Whiterun();
	const Comeback comeback;
	auto mark = EventMark();

	SECTION("a script's payment does nothing")
	{
		const auto incident = Report("skyrim:assault", kWhiterun);
		OnMain([] {
			SetPlayerGold(100);
			return true;
		});
		const auto before = Read(kPayFineEvent);
		ScriptCalls("PlayerPayCrimeGold", "Faction.PlayerPayCrimeGold", Faction(kWhiterun), true, false);
		CHECK(OnMain(PlayerGold) == 100);
		CHECK(std::ranges::contains(OnMain([] { return Charges(kWhiterun); }), incident));
		CHECK(Read(kPayFineEvent).count == before.count);
	}
	SECTION("a script's jail without a real jail pardons, and the player stays where they are")
	{
		Report("skyrim:assault", kWhiterun);
		const auto cell = OnMain([] { return Player()->GetParentCell(); });
		ScriptCallsLater("SendPlayerToJail", "(000267EA) and cleared its punishments due: its prison was cleared from", Faction(kWhiterun), false, false);
		CHECK(WaitOnMain([] { return Charges(kWhiterun).empty() && Gold(kWhiterun) == 0; }, 10s));
		std::this_thread::sleep_for(3s);
		CHECK(OnMain(PrisonFaction) == 0);
		CHECK(OnMain([] { return Player()->GetParentCell(); }) == cell);
	}
	SECTION("a script's ClearPrison during a jail punishment pardons and clears it, and the player stays in the cell")
	{
		Belongings();
		Sentenced(whiterun, true);
		InJail();
		Report("skyrim:trespass", kWhiterun);
		ScriptCalls("ClearPrison", "Game.ClearPrison");
		CHECK(Ended(mark, "skyrim:jail", -1));
		CHECK(WaitOnMain([] { return Charges(kWhiterun).empty() && Gold(kWhiterun) == 0; }, 10s));
		std::this_thread::sleep_for(3s);
		const auto player = OnMain(ReadPlayer);
		INFO(Text(player));
		CHECK(player.prisonFaction == 0);
		CHECK(player.inJailCell);
	}
}

TEST_CASE("a jail a script starts runs as in the original game: serving it leaves everything due, an escape from it is reported, and enforcement waits "
		  "while the player is in it; during a jail punishment, a script's ServeTime serves only that punishment and its SendPlayerToJail does nothing",
	"[punishments]")
{
	const auto whiterun = Whiterun();
	const Comeback comeback;
	auto mark = EventMark();
	auto* cnp = &Api();

	SECTION("a script's jail, served: the charges stay, and enforcement waits until the player is out")
	{
		const auto incident = Report("skyrim:assault", kWhiterun);
		CallPapyrusGlobalAndWait(kScriptCalls, "SendPlayerToJail", Faction(kWhiterun), true, true);
		InJail();
		// Any NPC of Whiterun's crime faction comes for the player.
		SetLaw("/jurisdictions/skyrim:whiterun/enforcement/anyone", R"({ "order": 5, "who": { "faction": "0x267EA~Skyrim.esm" }, "encounter": "guards:arrest" })");
		const auto running = [cnp] { return OnMain([cnp] { return cnp::ui::Client(*cnp).GetRunningEncounter(); }); };
		const auto inJail = PlaceNpc(whiterun, 0.0f);
		const auto inJailId = OnMain([inJail] { return ActorOf(inJail)->GetFormID(); });
		std::this_thread::sleep_for(3s);
		CHECK_FALSE(OnMain([cnp, inJailId] { return cnp->IsEnforcerWanted(inJailId); }));
		CHECK(OnMain([cnp, inJailId] { return cnp::ui::TextOf([&](auto& a_scratch) { return cnp->RequestEncounter(inJailId, a_scratch); }); }).empty());
		CHECK(running().empty());
		Remove(inJail);
		ServeTime();
		CHECK(std::ranges::contains(OnMain([] { return Charges(kWhiterun); }), incident));
		CHECK(EventsSince(mark, CnP::API::EventType::kPunishmentEnded).empty());
		// Out of jail, an NPC by the player is wanted, unless CnP has begun an encounter with another already.
		const auto outside = PlaceNpc(whiterun, 0.0f);
		const auto outsideId = OnMain([outside] { return ActorOf(outside)->GetFormID(); });
		CHECK(WaitFor([&] { return OnMain([cnp, outsideId] { return cnp->IsEnforcerWanted(outsideId); }) || !running().empty(); }, 10s));
		Remove(outside);
	}
	SECTION("an escape from a script's jail is reported")
	{
		const auto incident = Report("skyrim:assault", kWhiterun);
		CallPapyrusGlobalAndWait(kScriptCalls, "SendPlayerToJail", Faction(kWhiterun), false, true);
		InJail();
		Escape();
		CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded, "skyrim:jail_escape").empty(); }, 10s));
		CHECK(std::ranges::contains(OnMain([] { return Charges(kWhiterun); }), incident));
	}
	SECTION("during a jail punishment, a script's SendPlayerToJail does nothing, and its ServeTime serves only that punishment")
	{
		Sentenced(whiterun, true);
		InJail();
		const auto incident = Report("skyrim:trespass", kWhiterun);
		ScriptCallsLater("SendPlayerToJail", "(0002816B), removeInventory true, realJail true) during a jail punishment", Faction(kRift), true, true);
		std::this_thread::sleep_for(3s);
		auto player = OnMain(ReadPlayer);
		{
			INFO(Text(player));
			CHECK(player.prisonFaction == kWhiterun);
			CHECK(player.sentence == kDays);
			CHECK(player.inJailCell);
		}
		ServeTime();
		CHECK(Ended(mark, "skyrim:jail", 1));
		CHECK(std::ranges::contains(OnMain([] { return Charges(kWhiterun); }), incident));
	}
}

TEST_CASE("a cleared jail punishment leaves the player where they are, out of the prison faction", "[punishments]")
{
	const auto whiterun = Whiterun();
	const Comeback comeback;
	Belongings();
	const auto mark = EventMark();
	Sentenced(whiterun, true);
	InJail();
	OnMain([] {
		Api().ClearPunishmentsDue(kWhiterun, "skyrim:jail");
		return true;
	});
	CHECK(Ended(mark, "skyrim:jail", -1));
	std::this_thread::sleep_for(3s);
	const auto player = OnMain(ReadPlayer);
	INFO(Text(player));
	CHECK(player.prisonFaction == 0);
	CHECK(player.sentence == 0);
	CHECK(player.inJailCell);
	CHECK(player.gold == 0);
	CHECK(OnMain([] { return ItemCount(BelongingsChest(), kGold); }) == 100);
}
