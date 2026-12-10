// SPDX-License-Identifier: GPL-3.0-or-later
#include "FakeGame.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace cnp;
using namespace cnp::test;

namespace
{
	constexpr FormID kCompanions = 0x00048362;
	constexpr FormID kImperialLegion = 0x00028848;
	constexpr FormID kStormcloaks = 0x00028849;
	// Crime factions the Vanilla law doesn't name: the game's HousecarlWhiterunCrimeFaction, without guards, and one a mod adds.
	constexpr FormID kHousecarlWhiterun = 0x0010336E;
	constexpr FormID kModsFaction = 0x000C0001;

	constexpr std::array kJurisdictionsWithJail{ kWhiterun, kRift, kHaafingar, kEastmarch, kFalkreath, kPale, kHjaalmarch, kReach, kWinterhold, kRavenRock };
	constexpr std::array kHoldsRavenRockAndOrcs{ kWhiterun, kRift, kHaafingar, kEastmarch, kFalkreath, kPale, kHjaalmarch, kReach, kWinterhold, kRavenRock, kOrcs };

	constexpr std::string_view kArrest = "guards:arrest";
	constexpr std::string_view kConfront = "companions:confront";
	constexpr std::string_view kRefuse = "companions:refuse";
	constexpr std::string_view kPayment = "companions:payment";
	constexpr FormID kCircle = 0x00109C71;  // CompanionsCirclePlusKodlak

	// A member of the Companions' Circle, who is one of their guards, at a distance from the player, not seeing them.
	Npc& AddCircleMember(World& a_world, FormID a_id, double a_distance)
	{
		auto& member = a_world.game.AddGuard(a_id, kCompanions, a_distance);
		member.factions.insert(kCircle);
		member.seesPlayer = false;
		return member;
	}
	constexpr std::string_view kAttack = "guards:attack";
	constexpr std::string_view kGuild = "vanilla:guild_influence";

	bool NamesIgnoringCase(std::string_view a_text, std::string_view a_name)
	{
		return Lower(a_text).find(Lower(a_name)) != std::string::npos;
	}

	Npc& NpcOf(World& a_world, FormID a_id)
	{
		const auto it = std::ranges::find(a_world.game.npcs, a_id, &Npc::id);
		REQUIRE(it != a_world.game.npcs.end());
		return *it;
	}

	FormID HoldGuardBehindOthers(World& a_world, FormID a_hold)
	{
		a_world.game.AddGuard(0xB1, a_hold == kWhiterun ? kRift : kWhiterun, 100);
		a_world.game.npcs.push_back(Npc{ .id = 0xB2, .crimeFaction = a_hold, .factions = { a_hold }, .distance = 200 });
		a_world.game.AddGuard(0xA1, a_hold, 1000);
		return 0xA1;
	}

	void UpdateAt(World& a_world, double a_day)
	{
		a_world.game.now = a_day;
		a_world.core.Update();
	}

	// Minutes on, so that no crime counts as reported after the arrest ended.
	void EndEncounter(World& a_world)
	{
		a_world.Advance(0.1 / 24);
		if (const auto running = a_world.core.GetRunningEncounter(); !running.empty()) {
			a_world.core.CancelEncounter(running);
		}
	}

	bool ArrestsAgain(World& a_world)
	{
		EndEncounter(a_world);
		return a_world.core.GetRunningEncounter() == kArrest;
	}

	void WhiterunGuardArrestsFor(World& a_world, std::initializer_list<std::string_view> a_crimes)
	{
		a_world.game.AddGuard(0xA1, kWhiterun);
		for (const auto crime : a_crimes) {
			a_world.ReportCrime(crime, kWhiterun, crime == "skyrim:theft" ? Theft(1, 100) : Params{});
		}
		REQUIRE(a_world.core.GetRunningEncounter() == kArrest);
	}

	// The guard talks to the player, so that every rule that applies has an NPC.
	std::pair<Id, FormID> EncounterAfterMurders(int a_murders)
	{
		World w;
		for (int i = 0; i < a_murders; ++i) {
			w.ReportCrime("skyrim:murder", kWhiterun);
		}
		NpcOf(w, HoldGuardBehindOthers(w, kWhiterun)).inDialogueWithPlayer = true;
		w.core.Update();
		return { w.core.GetRunningEncounter(), w.Enforcer() };
	}

	std::uint32_t ConvertFineToJail(World& a_world, std::uint32_t a_sentence, double a_amount = 0.0)
	{
		const auto conversions = a_world.core.GetConversions(a_sentence, "skyrim:fine");
		REQUIRE(conversions.size() == 1);
		return a_world.core.Convert(a_sentence, "skyrim:fine", conversions[0], a_amount);
	}

	std::string VanillaLawFile()
	{
		return Data(std::string(kVanillaLawFolder) + "/Laws/Vanilla.json");
	}

	struct Installation
	{
		explicit Installation(const Installed& a_installed) :
			core(game)
		{
			Problems problems;
			auto& definitions = core.GetDefinitions();
			if (a_installed.vanillaReports) {
				definitions.LoadDirectory(Data(std::string(kVanillaReportsFolder) + "/Definitions"), problems);
			}
			if (a_installed.vanillaScenes) {
				definitions.LoadDirectory(Data(std::string(kVanillaScenesFolder) + "/Definitions"), problems);
			}
			if (a_installed.examples) {
				LoadExampleMods(definitions, problems);
				definitions.LoadDirectory(Data("tests/unit/data/Definitions"), problems);
			}
			CAPTURE(Describe(problems));
			REQUIRE(problems.empty());
			core.NewGame();
			REQUIRE(!core.Stopped());
		}

		std::string ImportVanillaLaw() { return core.ImportLawFile(VanillaLawFile(), false); }

		FakeGame game;
		Core core;
	};

	const Installed kStarterPack{ .examples = false };

	Json VanillaSave()
	{
		Installation from(kStarterPack);
		REQUIRE(from.ImportVanillaLaw().empty());
		return from.core.Save();
	}
}

TEST_CASE("a theft's fine is half of count times unitValue, rounded down, and at least 1", "[vanilla]")
{
	World w;
	SECTION("the Necklace: 150")
	{
		w.Necklace();
		CHECK(w.Fine(kWhiterun) == 150);
	}
	SECTION("one item worth 1: half of it is 0, so 1")
	{
		w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 1));
		CHECK(w.Fine(kWhiterun) == 1);
	}
	SECTION("3 items worth 25: 37.5, so 37")
	{
		w.ReportCrime("skyrim:theft", kWhiterun, Theft(3, 25));
		CHECK(w.Fine(kWhiterun) == 37);
	}
}

TEST_CASE("a stolen horse is fined 50, whatever it is worth", "[vanilla]")
{
	World w;
	w.ReportCrime("skyrim:horse_theft", kWhiterun);
	CHECK(w.Fine(kWhiterun) == 50);
}

TEST_CASE("flat fines, violent or not; no escape statute in the Reach", "[vanilla]")
{
	World w;
	SECTION("pickpocketing: 25")
	{
		w.ReportCrime("skyrim:pickpocket", kWhiterun);
		CHECK(w.Fine(kWhiterun) == 25);
	}
	SECTION("trespassing: 5")
	{
		w.ReportCrime("skyrim:trespass", kWhiterun);
		CHECK(w.Fine(kWhiterun) == 5);
	}
	SECTION("an assault: 40, violent")
	{
		w.ReportCrime("skyrim:assault", kWhiterun);
		CHECK(w.Fine(kWhiterun) == 40);
		CHECK(w.core.GetCrimeGold(kWhiterun).violent > 0);
	}
	SECTION("a murder: 1000, violent")
	{
		w.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(w.Fine(kWhiterun) == 1000);
		CHECK(w.core.GetCrimeGold(kWhiterun).violent > 0);
	}
	SECTION("a werewolf sighting: 1000, not violent")
	{
		w.ReportCrime("skyrim:werewolf", kWhiterun);
		CHECK(w.Fine(kWhiterun) == 1000);
		CHECK(w.core.GetCrimeGold(kWhiterun).violent == 0);
	}
	SECTION("a jail escape: 100")
	{
		w.ReportCrime("skyrim:jail_escape", kWhiterun);
		CHECK(w.Fine(kWhiterun) == 100);
	}
	SECTION("a jail escape in the Reach: none, as the Reach's code leaves the statute out")
	{
		w.ReportCrime("skyrim:jail_escape", kReach);
		REQUIRE(w.Known(kReach) == 1);
		CHECK(w.Charged(kReach) == 0);
		CHECK(w.Fine(kReach) == 0);
	}
}

TEST_CASE("the holds, Raven Rock and the Orc strongholds each send their own guards; the Legion's and the Stormcloaks' soldiers attack; the "
		  "Companions' Circle comes; the game's other crime factions have no jurisdiction; nothing is forgotten or shared; the presenter is "
		  "guards:conversation, and the Companions' companions:payment",
	"[vanilla]")
{
	SECTION("each of the nine holds, Raven Rock and the Orc strongholds charges a murder there and sends its own guard")
	{
		for (const FormID hold : kHoldsRavenRockAndOrcs) {
			CAPTURE(hold);
			World w;
			const auto guard = HoldGuardBehindOthers(w, hold);
			w.ReportCrime("skyrim:murder", hold);
			CHECK(w.Charged(hold) == 1);
			CHECK(w.core.GetRunningEncounter() == kArrest);
			CHECK(w.Enforcer() == guard);
		}
	}
	SECTION("the Companions: a theft in Jorrvaskr is charged, and a member of their Circle comes; their other members don't")
	{
		World w;
		w.game.AddGuard(0xC1, kCompanions, 100);
		w.ReportCrime("skyrim:theft", kCompanions, Theft(1, 100));
		CHECK(w.Charged(kCompanions) == 1);
		CHECK(w.core.GetCrimeGold(kCompanions).Total() > 0);
		CHECK(w.core.GetRunningEncounter().empty());
		AddCircleMember(w, 0xD1, 100);
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter() == kConfront);
		CHECK(w.Enforcer() == 0xD1);
	}
	SECTION("the Legion and the Stormcloaks: a theft in their camps is charged, and their soldier who sees the player attacks; one who doesn't "
			"see the player doesn't")
	{
		for (const FormID camp : { kImperialLegion, kStormcloaks }) {
			CAPTURE(camp);
			World w;
			w.game.AddGuard(0xC1, camp, 100).seesPlayer = false;
			w.ReportCrime("skyrim:theft", camp, Theft(1, 100));
			CHECK(w.Charged(camp) == 1);
			CHECK(w.core.GetCrimeGold(camp).Total() > 0);
			CHECK(w.core.GetRunningEncounter().empty());
			w.game.AddGuard(0xC2, camp, 100);
			w.Advance(1.0 / 24);
			CHECK(w.core.GetRunningEncounter() == kAttack);
			CHECK(w.Enforcer() == 0xC2);
		}
	}
	SECTION("the game's other crime factions, and a mod's: their reports are dropped")
	{
		World w;
		for (const FormID faction : { kHousecarlWhiterun, kModsFaction }) {
			CAPTURE(faction);
			CHECK(w.ReportCrime("skyrim:murder", faction) == 0);
			CHECK(w.Known(faction) == 0);
			CHECK(w.core.GetCrimeGold(faction).Total() == 0);
		}
	}
	SECTION("nothing is forgotten or shared: after 300 days, each knows its own crimes and no other's")
	{
		World w;
		std::vector<FormID> factions(kHoldsRavenRockAndOrcs.begin(), kHoldsRavenRockAndOrcs.end());
		factions.insert(factions.end(), { kImperialLegion, kStormcloaks, kCompanions });
		for (const FormID faction : factions) {
			w.ReportCrime("skyrim:theft", faction, Theft(1, 100));
			for (const std::string_view crime : { "skyrim:pickpocket", "skyrim:trespass", "skyrim:assault", "skyrim:murder", "skyrim:werewolf", "skyrim:jail_escape" }) {
				w.ReportCrime(crime, faction);
			}
		}
		for (int i = 0; i < 4; ++i) {
			w.Advance(100.0);
		}
		for (const FormID faction : factions) {
			CAPTURE(faction);
			CHECK(w.Known(faction) == 7);
		}
	}
	SECTION("the Companions name the presenter companions:payment; the others guards:conversation, with moveAfterPaying true where the faction "
			"has a jail: not in the Orc strongholds or the camps")
	{
		World w;
		w.ReportCrime("skyrim:pickpocket", kCompanions);
		REQUIRE(w.Custody(kCompanions));
		CHECK(w.core.GetCustody() == kPayment);
		std::vector<FormID> factions(kHoldsRavenRockAndOrcs.begin(), kHoldsRavenRockAndOrcs.end());
		factions.insert(factions.end(), { kImperialLegion, kStormcloaks });
		for (const FormID faction : factions) {
			w.ReportCrime("skyrim:pickpocket", faction);
		}
		for (const FormID faction : factions) {
			CAPTURE(faction);
			REQUIRE(w.Custody(faction));
			CHECK(w.core.GetCustody() == "guards:conversation");
			const bool jail = std::ranges::find(kJurisdictionsWithJail, faction) != kJurisdictionsWithJail.end();
			CHECK(w.core.GetParamFloat("guards:conversation", "moveAfterPaying") == (jail ? 1 : 0));
		}
	}
}

TEST_CASE("rule 1 comes first by order, then rules 2, 3 and 4: the hold's guards who see the player attack for three murders, "
		  "and for about two hours after the player resisted",
	"[vanilla]")
{
	SECTION("three murders: the hold's guard who sees the player attacks, though rules 2, 3 and 4 apply as well")
	{
		const auto [encounter, enforcer] = EncounterAfterMurders(3);
		CHECK(encounter == kAttack);
		CHECK(enforcer == 0xA1);
	}
	SECTION("two murders: no attack; the guard arrests")
	{
		const auto [encounter, enforcer] = EncounterAfterMurders(2);
		CHECK(encounter == kArrest);
		CHECK(enforcer == 0xA1);
	}
	SECTION("rule 2 comes before rule 3: the rule that begins the arrest for a murder is the one that begins it again once no crime "
			"was reported after the last arrest ended")
	{
		World w;
		w.game.AddGuard(0xA1, kWhiterun);
		w.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(w.Running());
		const Id first = w.Running()->rule;
		REQUIRE(ArrestsAgain(w));
		CHECK(w.Running()->rule == first);
	}
	SECTION("rule 3 comes before rule 4: for a theft, the nearest guard arrests, not a farther one the player talks to")
	{
		World w;
		w.game.AddGuard(0xA1, kWhiterun, 100);
		w.game.AddGuard(0xA2, kWhiterun, 3000).inDialogueWithPlayer = true;
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		CHECK(w.Enforcer() == 0xA1);
	}
	SECTION("after the player resisted and Vanilla Scenes cancelled the arrest, a guard who sees the player attacks, for about two hours")
	{
		World w;
		w.game.AddGuard(0xA1, kWhiterun);
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		w.Advance(0.1 / 24);
		const double resisted = w.game.now;
		REQUIRE(w.core.ChooseResponse(kArrest, "guards:resist"));
		w.core.CancelEncounter(kArrest);
		CHECK(w.core.GetRunningEncounter() == kAttack);
		CHECK(w.Enforcer() == 0xA1);

		UpdateAt(w, resisted + 1.5 / 24);
		CHECK(w.core.GetRunningEncounter() == kAttack);
		UpdateAt(w, resisted + 3.0 / 24);
		CHECK(w.core.GetRunningEncounter().empty());
	}
}

TEST_CASE("rule 2: the hold's guards who see the player arrest for a murder or a werewolf sighting, and for a day after an assault", "[vanilla]")
{
	// Each arrest is cancelled, so that rule 3 doesn't apply; no guard talks to the player (rule 4).
	World w;
	w.game.AddGuard(0xA1, kWhiterun);
	SECTION("a murder: yes")
	{
		w.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		CHECK(ArrestsAgain(w));
	}
	SECTION("a werewolf sighting: yes")
	{
		w.ReportCrime("skyrim:werewolf", kWhiterun);
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		CHECK(ArrestsAgain(w));
	}
	SECTION("an assault: yes 23 hours after it, no 25 hours after it")
	{
		const double reported = w.game.now;
		w.ReportCrime("skyrim:assault", kWhiterun);
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		UpdateAt(w, reported + 23.0 / 24);
		CHECK(ArrestsAgain(w));
		UpdateAt(w, reported + 25.0 / 24);
		CHECK(!ArrestsAgain(w));
	}
	SECTION("a theft alone: no")
	{
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		CHECK(!ArrestsAgain(w));
	}
}

TEST_CASE("rule 3: the hold's guards within 4000 units arrest when a crime was reported after the last arrest ended", "[vanilla]")
{
	World w;
	w.game.AddGuard(0xA1, kWhiterun);
	SECTION("never arrested: yes")
	{
		w.Necklace();
		CHECK(w.core.GetRunningEncounter() == kArrest);
		CHECK(w.Enforcer() == 0xA1);
	}
	SECTION("nothing reported since the last arrest ended: no")
	{
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		CHECK(!ArrestsAgain(w));
	}
	SECTION("a theft reported an hour after the last arrest ended: yes")
	{
		w.Necklace();
		REQUIRE(!ArrestsAgain(w));
		w.Advance(1.0 / 24);
		w.Necklace();
		CHECK(w.core.GetRunningEncounter() == kArrest);
	}
	SECTION("one reported since, but pardoned: no")
	{
		w.Necklace();
		REQUIRE(!ArrestsAgain(w));
		w.Advance(1.0 / 24);
		NpcOf(w, 0xA1).available = false;  // so that no arrest begins before the pardon
		const auto theft = w.Necklace();
		w.core.PardonIncident(theft);
		w.core.Flush();
		NpcOf(w, 0xA1).available = true;
		w.core.Update();
		CHECK(w.core.GetRunningEncounter().empty());
	}
	SECTION("a guard 4001 units away: no")
	{
		NpcOf(w, 0xA1).distance = 4001;
		w.Necklace();
		CHECK(w.core.GetRunningEncounter().empty());
	}
}

TEST_CASE("rule 4: a hold guard the player talks to arrests while anything is charged or due, with no new report, "
		  "but not within a day after never mind",
	"[vanilla]")
{
	World w;
	w.game.AddGuard(0xA1, kWhiterun);
	w.game.AddGuard(0xA2, kWhiterun);
	SECTION("after a cancelled arrest: yes")
	{
		w.Necklace();
		REQUIRE(!ArrestsAgain(w));
		NpcOf(w, 0xA2).inDialogueWithPlayer = true;
		CHECK(w.core.RequestEncounter(0xA2) == kArrest);
		CHECK(w.Enforcer() == 0xA2);
	}
	SECTION("with only a failed fine due: yes")
	{
		w.Necklace();
		REQUIRE(w.core.SubmitTo(0xA1));
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence()));
		REQUIRE(w.core.CurrentPunishment() == "skyrim:confiscation");
		w.Done();
		REQUIRE(w.core.CurrentPunishment() == "skyrim:fine");
		w.Done(false);
		REQUIRE(w.Charged(kWhiterun) == 0);
		EndEncounter(w);
		NpcOf(w, 0xA2).inDialogueWithPlayer = true;
		CHECK(w.core.RequestEncounter(0xA2) == kArrest);
		CHECK(w.Enforcer() == 0xA2);
	}
	SECTION("with nothing charged or due: no")
	{
		NpcOf(w, 0xA2).inDialogueWithPlayer = true;
		CHECK(w.core.RequestEncounter(0xA2).empty());
	}
	SECTION("after never mind: no guard of the hold for 23 hours; after 24, yes")
	{
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		w.Advance(0.1 / 24);
		const double chosen = w.game.now;
		REQUIRE(w.core.ChooseResponse(kArrest, "guards:never_mind"));
		w.core.CancelEncounter(kArrest);
		REQUIRE(w.core.GetRunningEncounter().empty());

		UpdateAt(w, chosen + 23.0 / 24);
		for (const FormID guard : { FormID{ 0xA1 }, FormID{ 0xA2 } }) {
			CAPTURE(guard);
			NpcOf(w, guard).inDialogueWithPlayer = true;
			CHECK(w.core.RequestEncounter(guard).empty());
			NpcOf(w, guard).inDialogueWithPlayer = false;
		}
		UpdateAt(w, chosen + 1.0);
		NpcOf(w, 0xA2).inDialogueWithPlayer = true;
		CHECK(w.core.RequestEncounter(0xA2) == kArrest);
	}
}

TEST_CASE("the Orc strongholds' guards follow the holds' rules: one who sees the player charged with a murder arrests", "[vanilla]")
{
	World w;
	w.game.AddGuard(0xD1, kOrcs);
	w.ReportCrime("skyrim:murder", kOrcs);
	CHECK(w.core.GetRunningEncounter() == kArrest);
	CHECK(w.Enforcer() == 0xD1);
}

TEST_CASE("the Thieves Guild's payoff is available in the five holds by their globals; it halves the fine and removes confiscation", "[vanilla]")
{
	World w;
	SECTION("Whiterun, with TGCrimeWhiterunTaken 1: available")
	{
		w.ReportCrime("skyrim:pickpocket", kWhiterun);
		w.game.globals[kTGWhiterun] = 1;
		CHECK(Has(w.Modifiers(kWhiterun), kGuild));
	}
	SECTION("Whiterun, with it 0: not")
	{
		w.ReportCrime("skyrim:pickpocket", kWhiterun);
		w.game.globals[kTGWhiterun] = 0;
		CHECK(!Has(w.Modifiers(kWhiterun), kGuild));
	}
	SECTION("the other four holds, each by its own global")
	{
		const std::array<std::pair<FormID, FormID>, 4> holds{ { { kReach, kTGMarkarth }, { kRift, kTGRiften }, { kHaafingar, kTGSolitude }, { kEastmarch, kTGWindhelm } } };
		for (const auto& [hold, global] : holds) {
			CAPTURE(hold);
			w.ReportCrime("skyrim:pickpocket", hold);
			for (const FormID other : { kTGWhiterun, kTGMarkarth, kTGRiften, kTGSolitude, kTGWindhelm }) {
				w.game.globals[other] = other == global ? 1 : 0;
			}
			CHECK(Has(w.Modifiers(hold), kGuild));
			for (const FormID other : { kTGWhiterun, kTGMarkarth, kTGRiften, kTGSolitude, kTGWindhelm }) {
				w.game.globals[other] = other == global ? 0 : 1;
			}
			CHECK(!Has(w.Modifiers(hold), kGuild));
		}
	}
	SECTION("never in Falkreath, with every global 1")
	{
		w.ReportCrime("skyrim:pickpocket", kFalkreath);
		for (const FormID global : { kTGWhiterun, kTGMarkarth, kTGRiften, kTGSolitude, kTGWindhelm }) {
			w.game.globals[global] = 1;
		}
		CHECK(!Has(w.Modifiers(kFalkreath), kGuild));
	}
	SECTION("it halves the fine, rounded down, 151 to 75, and removes confiscation")
	{
		w.game.globals[kTGWhiterun] = 1;
		w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 302));
		REQUIRE(w.Fine(kWhiterun) == 151);
		const auto sentence = w.Sentence(kWhiterun, { Id(kGuild) });
		CHECK(w.core.GetSentenceValue(sentence, "skyrim:fine", "gold") == 75);
		CHECK(!Has(w.core.GetPunishments(sentence), "skyrim:confiscation"));
	}
}

TEST_CASE("punishments are carried out in order: confiscation, then the fine, then jail", "[vanilla]")
{
	World w;
	w.Necklace();
	REQUIRE(w.core.AcceptSentence(ConvertFineToJail(w, w.Sentence(kWhiterun))));
	REQUIRE(w.core.CurrentPunishment() == "skyrim:confiscation");
	w.Done();
	REQUIRE(w.core.CurrentPunishment() == "skyrim:jail");
	w.Done(false);
	w.ReportCrime("skyrim:pickpocket", kWhiterun);
	REQUIRE(w.core.AcceptSentence(w.Sentence(kWhiterun)));

	std::vector<Id> order;
	while (!w.core.CurrentPunishment().empty()) {
		order.push_back(w.core.CurrentPunishment());
		w.Done();
	}
	CHECK(order == std::vector<Id>{ "skyrim:confiscation", "skyrim:fine", "skyrim:jail" });
}

TEST_CASE("every Vanilla statute imposes confiscation besides its fine", "[vanilla]")
{
	World w;
	const auto imposes = [&](std::string_view a_crime, Params a_fields = {}) {
		w.ReportCrime(a_crime, kWhiterun, std::move(a_fields));
		const auto punishments = w.core.GetPunishments(w.Sentence(kWhiterun));
		CHECK(Has(punishments, "skyrim:confiscation"));
		CHECK(Has(punishments, "skyrim:fine"));
	};
	SECTION("a theft") { imposes("skyrim:theft", Theft(1, 300)); }
	SECTION("a pickpocketing") { imposes("skyrim:pickpocket"); }
	SECTION("a trespass") { imposes("skyrim:trespass"); }
	SECTION("an assault") { imposes("skyrim:assault"); }
	SECTION("a murder") { imposes("skyrim:murder"); }
	SECTION("a werewolf sighting") { imposes("skyrim:werewolf"); }
	SECTION("a jail escape") { imposes("skyrim:jail_escape"); }
}

TEST_CASE("the fine converts as a whole to jail where there is a jail; confiscation can't be converted", "[vanilla]")
{
	World w;
	const auto serves = [&](double a_gold, double a_days, double a_skillLoss) {
		REQUIRE(w.Fine(kWhiterun) == a_gold);
		const auto served = ConvertFineToJail(w, w.Sentence(kWhiterun));
		CHECK(!Has(w.core.GetPunishments(served), "skyrim:fine"));
		CHECK(w.core.GetSentenceValue(served, "skyrim:jail", "days") == a_days);
		CHECK(w.core.GetSentenceValue(served, "skyrim:jail", "skillLoss") == a_skillLoss);
	};
	SECTION("40 gold: 1 day, the least, and skillLoss 4")
	{
		w.ReportCrime("skyrim:assault", kWhiterun);
		serves(40, 1, 4);
	}
	SECTION("250 gold: 2 days and skillLoss 25")
	{
		w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 500));
		serves(250, 2, 25);
	}
	SECTION("1000 gold: 7 days, the most, and skillLoss 100")
	{
		w.ReportCrime("skyrim:murder", kWhiterun);
		serves(1000, 7, 100);
	}
	SECTION("converting 20 of 40 gold converts all of it")
	{
		w.ReportCrime("skyrim:assault", kWhiterun);
		const auto served = ConvertFineToJail(w, w.Sentence(kWhiterun), 20);
		CHECK(!Has(w.core.GetPunishments(served), "skyrim:fine"));
		CHECK(w.core.GetSentenceValue(served, "skyrim:jail", "days") == 1);
		CHECK(w.core.GetSentenceValue(served, "skyrim:jail", "skillLoss") == 4);
	}
	SECTION("confiscation can't be converted")
	{
		w.Necklace();
		const auto sentence = w.Sentence(kWhiterun);
		REQUIRE(Has(w.core.GetPunishments(sentence), "skyrim:confiscation"));
		CHECK(w.core.GetConversions(sentence, "skyrim:confiscation").empty());
	}
	SECTION("the fine converts in the nine holds and Raven Rock, not in the Orc strongholds or for any other crime faction")
	{
		std::vector<FormID> factions(kHoldsRavenRockAndOrcs.begin(), kHoldsRavenRockAndOrcs.end());
		factions.insert(factions.end(), { kImperialLegion, kStormcloaks, kCompanions });
		for (const FormID faction : factions) {
			w.ReportCrime("skyrim:pickpocket", faction);
		}
		for (const FormID faction : factions) {
			CAPTURE(faction);
			const auto sentence = w.Sentence(faction);
			REQUIRE(Has(w.core.GetPunishments(sentence), "skyrim:fine"));
			const bool jail = std::ranges::find(kJurisdictionsWithJail, faction) != kJurisdictionsWithJail.end();
			CHECK(w.core.GetConversions(sentence, "skyrim:fine").empty() == !jail);
		}
	}
}

TEST_CASE("serving in Winterhold keeps the player's belongings; elsewhere not", "[vanilla]")
{
	World w;
	const auto keeps = [&](FormID a_hold) {
		w.ReportCrime("skyrim:assault", a_hold);
		return w.core.GetSentenceValue(ConvertFineToJail(w, w.Sentence(a_hold)), "skyrim:jail", "keepBelongings");
	};
	SECTION("Winterhold: keepBelongings 1")
	{
		CHECK(keeps(kWinterhold) == 1);
	}
	SECTION("the other holds and Raven Rock: 0")
	{
		for (const FormID hold : kJurisdictionsWithJail) {
			if (hold != kWinterhold) {
				CAPTURE(hold);
				CHECK(keeps(hold) == 0);
			}
		}
	}
}

TEST_CASE("guards:resist and guards:influence can always be used", "[vanilla]")
{
	World w;
	SECTION("for a theft")
	{
		WhiterunGuardArrestsFor(w, { "skyrim:theft" });
		CHECK(CanRespond(w.core, kArrest, "guards:resist"));
		CHECK(CanRespond(w.core, kArrest, "guards:influence"));
	}
	SECTION("for a murder")
	{
		WhiterunGuardArrestsFor(w, { "skyrim:murder" });
		CHECK(CanRespond(w.core, kArrest, "guards:resist"));
		CHECK(CanRespond(w.core, kArrest, "guards:influence"));
	}
}

TEST_CASE("guards:bribe needs a Thieves Guild member or the Bribery perk, no murder and no trespassing now; its price is 100 per open incident", "[vanilla]")
{
	World w;
	const auto guildMember = [&] { w.game.has.insert({ kPlayer, "faction", kThievesGuild }); };
	const auto bribery = [&] { w.game.has.insert({ kPlayer, "perk", kBribery }); };
	SECTION("a guild member with an assault: yes")
	{
		guildMember();
		WhiterunGuardArrestsFor(w, { "skyrim:assault" });
		CHECK(CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("the Bribery perk with a theft: yes")
	{
		bribery();
		WhiterunGuardArrestsFor(w, { "skyrim:theft" });
		CHECK(CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("a guild member with a murder: no")
	{
		guildMember();
		WhiterunGuardArrestsFor(w, { "skyrim:murder" });
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("the Bribery perk with a murder: no")
	{
		bribery();
		WhiterunGuardArrestsFor(w, { "skyrim:murder" });
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("neither: no")
	{
		WhiterunGuardArrestsFor(w, { "skyrim:theft" });
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("a guild member trespassing now: no")
	{
		guildMember();
		WhiterunGuardArrestsFor(w, { "skyrim:theft" });
		w.game.playerTrespassing = true;
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("its price with two open incidents: 200")
	{
		bribery();
		WhiterunGuardArrestsFor(w, { "skyrim:theft", "skyrim:theft" });
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 200);
	}
}

TEST_CASE("guards:persuade needs Speech 75 or an Amulet of Articulation worn", "[vanilla]")
{
	World w;
	WhiterunGuardArrestsFor(w, { "skyrim:theft" });
	SECTION("Speech 74: no")
	{
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 74;
		CHECK(!CanRespond(w.core, kArrest, "guards:persuade"));
	}
	SECTION("Speech 75: yes")
	{
		w.game.actorValues[{ kPlayer, "speechcraft" }] = 75;
		CHECK(CanRespond(w.core, kArrest, "guards:persuade"));
	}
	SECTION("an amulet of the form list worn: yes")
	{
		w.game.has.insert({ kPlayer, "worn", kAmuletList });
		CHECK(CanRespond(w.core, kArrest, "guards:persuade"));
	}
}

TEST_CASE("guards:never_mind only for thefts, pickpocketing and trespassing", "[vanilla]")
{
	World w;
	SECTION("a theft and a trespass: yes")
	{
		WhiterunGuardArrestsFor(w, { "skyrim:theft", "skyrim:trespass" });
		CHECK(CanRespond(w.core, kArrest, "guards:never_mind"));
	}
	SECTION("a stolen horse and pickpocketing: yes")
	{
		WhiterunGuardArrestsFor(w, { "skyrim:horse_theft", "skyrim:pickpocket" });
		CHECK(CanRespond(w.core, kArrest, "guards:never_mind"));
	}
	SECTION("with an assault as well: no")
	{
		WhiterunGuardArrestsFor(w, { "skyrim:theft", "skyrim:trespass", "skyrim:assault" });
		CHECK(!CanRespond(w.core, kArrest, "guards:never_mind"));
	}
	SECTION("with a werewolf sighting as well: no")
	{
		WhiterunGuardArrestsFor(w, { "skyrim:theft", "skyrim:trespass", "skyrim:werewolf" });
		CHECK(!CanRespond(w.core, kArrest, "guards:never_mind"));
	}
}

TEST_CASE("in the Orc strongholds only guards:resist can be used", "[vanilla]")
{
	World w;
	w.game.has.insert({ kPlayer, "faction", kThievesGuild });
	w.game.has.insert({ kPlayer, "perk", kBribery });
	w.game.actorValues[{ kPlayer, "speechcraft" }] = 100;
	w.game.AddGuard(0xD1, kOrcs);
	w.ReportCrime("skyrim:trespass", kOrcs);
	REQUIRE(w.core.GetRunningEncounter() == kArrest);
	CHECK(w.core.GetResponses(kArrest) == std::vector<Id>{ "guards:resist" });
}

TEST_CASE("the Vanilla law file needs Vanilla Reports' and Vanilla Scenes' definitions", "[vanilla]")
{
	constexpr std::array<std::string_view, 8> kCrimes{ "skyrim:theft", "skyrim:pickpocket", "skyrim:trespass", "skyrim:assault", "skyrim:murder",
		"skyrim:werewolf", "skyrim:disturbing_the_peace", "skyrim:obstruction" };
	constexpr std::array<std::string_view, 15> kScenes{ "guards:arrest", "guards:attack", "guards:conversation", "guards:resist", "guards:bribe",
		"guards:persuade", "guards:influence", "guards:never_mind", "moveAfterPaying", "companions:confront", "companions:refuse", "companions:payment",
		"collector:demand", "collector:pay", "collector:refuse" };

	SECTION("with Vanilla Reports' definitions: it imports into the empty law, and a save with it loads")
	{
		Installation game(kStarterPack);
		CHECK(game.ImportVanillaLaw().empty());
		Installation loading(kStarterPack);
		Problems problems;
		CHECK(loading.core.Load(game.core.Save(), problems));
		CHECK(!loading.core.Stopped());
	}
	SECTION("without Vanilla Reports' definitions: refused, and a save with it stops CnP; the errors name its crimes, not skyrim:jail_escape")
	{
		Installation game(Installed{ .vanillaReports = false, .examples = false });
		const auto error = game.ImportVanillaLaw();
		CHECK(!error.empty());
		Problems problems;
		CHECK(!game.core.Load(VanillaSave(), problems));
		CHECK(game.core.Stopped());
		for (const auto& text : { error, Describe(game.core.Errors()) }) {
			CAPTURE(text);
			for (const auto crime : kCrimes) {
				CHECK(NamesIgnoringCase(text, crime));
			}
			CHECK(!NamesIgnoringCase(text, "skyrim:jail_escape"));
		}
	}
	SECTION("without Vanilla Scenes' definitions: refused, and a save with it stops CnP; the errors name its encounters, presenters, "
			"responses and moveAfterPaying")
	{
		Installation game(Installed{ .vanillaScenes = false, .examples = false });
		const auto error = game.ImportVanillaLaw();
		CHECK(!error.empty());
		Problems problems;
		CHECK(!game.core.Load(VanillaSave(), problems));
		CHECK(game.core.Stopped());
		for (const auto& text : { error, Describe(game.core.Errors()) }) {
			CAPTURE(text);
			for (const auto name : kScenes) {
				CHECK(NamesIgnoringCase(text, name));
			}
		}
	}
}

TEST_CASE("the Companions' Circle asks the player to pay for a crime in Jorrvaskr: a member within 4000 units comes for a crime reported after "
		  "the last confrontation ended, and one the player talks to asks again; after the player refuses, a member who sees them attacks for a "
		  "new crime; paying settles it",
	"[vanilla]")
{
	World w;
	auto& member = AddCircleMember(w, 0xD1, 5000);
	w.ReportCrime("skyrim:theft", kCompanions, Theft(1, 100));
	w.Advance(1.0 / 24);
	REQUIRE(w.core.GetRunningEncounter().empty());

	SECTION("a member within 4000 units comes, once: not again for the same crime once the confrontation ended")
	{
		member.distance = 1000;
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter() == kConfront);
		CHECK(w.Enforcer() == 0xD1);
		w.core.CancelEncounter(kConfront);
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter().empty());
	}
	SECTION("a member the player talks to asks them to pay, while anything is charged")
	{
		member.inDialogueWithPlayer = true;
		CHECK(w.core.RequestEncounter(0xD1) == kConfront);
	}
	SECTION("refusing can be chosen; once the player refused, a member who sees them attacks for a crime reported after the refusal, not for one before")
	{
		member.distance = 1000;
		w.Advance(1.0 / 24);
		REQUIRE(w.core.GetRunningEncounter() == kConfront);
		REQUIRE(w.core.ChooseResponse(kConfront, kRefuse));
		w.core.CancelEncounter(kConfront);
		member.seesPlayer = true;
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter().empty());
		w.ReportCrime("skyrim:theft", kCompanions, Theft(1, 100));
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter() == kAttack);
		CHECK(w.Enforcer() == 0xD1);
	}
	SECTION("submitting puts the player in the custody of companions:payment; once they paid, a new crime brings a member to ask again, not an attack")
	{
		member.distance = 1000;
		w.Advance(1.0 / 24);
		REQUIRE(w.core.ChooseResponse(kConfront, kRefuse));
		w.core.CancelEncounter(kConfront);
		member.inDialogueWithPlayer = true;
		REQUIRE(w.core.RequestEncounter(0xD1) == kConfront);
		REQUIRE(w.core.SubmitTo(0xD1));
		CHECK(w.core.GetCustody() == kPayment);
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence()));
		while (!w.core.CurrentPunishment().empty()) {
			w.Done();
		}
		member.inDialogueWithPlayer = false;
		member.seesPlayer = true;
		w.ReportCrime("skyrim:theft", kCompanions, Theft(1, 100));
		CHECK(w.core.GetRunningEncounter() == kConfront);
	}
}

TEST_CASE("the holds' bounty collector comes for a murder or a werewolf sighting, or for ten incidents or more, while the player is outside the "
		  "hold's territory, at most once a day; his price is 1000 for each murder and werewolf sighting and 200 for each open incident; after "
		  "the player refused, he attacks if he sees them, for about two hours",
	"[vanilla]")
{
	constexpr std::string_view kDemand = "collector:demand";
	World w;
	// Vanilla Scenes' collector, brought near the player while he is wanted.
	auto& collector = w.game.npcs.emplace_back(Npc{ .id = 0xE1, .factions = { kCollectorFaction }, .distance = 3000, .seesPlayer = false });

	SECTION("a murder in Whiterun: he is wanted, and comes for Whiterun")
	{
		collector.available = false;
		w.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(w.core.IsEnforcerWanted(0xE1));
		CHECK(w.core.GetRunningEncounter().empty());
		collector.available = true;
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter() == kDemand);
		CHECK(w.Enforcer() == 0xE1);
		CHECK(w.core.GetJurisdiction(kDemand) == kWhiterun);
	}
	SECTION("a werewolf sighting: he comes")
	{
		w.ReportCrime("skyrim:werewolf", kRift);
		CHECK(w.core.GetRunningEncounter() == kDemand);
	}
	SECTION("in the hold's territory: he isn't wanted")
	{
		w.game.present.insert(kWhiterun);
		w.ReportCrime("skyrim:murder", kWhiterun);
		CHECK(!w.core.IsEnforcerWanted(0xE1));
		CHECK(w.core.GetRunningEncounter().empty());
	}
	SECTION("nine thefts: he isn't wanted; the tenth: he comes")
	{
		for (int i = 0; i < 9; ++i) {
			w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));
		}
		CHECK(!w.core.IsEnforcerWanted(0xE1));
		w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));
		CHECK(w.core.GetRunningEncounter() == kDemand);
	}
	SECTION("once his demand ended, not again within a day")
	{
		w.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(w.core.GetRunningEncounter() == kDemand);
		w.core.CancelEncounter(kDemand);
		w.Advance(0.5);
		CHECK(w.core.GetRunningEncounter().empty());
		CHECK(!w.core.IsEnforcerWanted(0xE1));
		w.Advance(0.6);
		CHECK(w.core.GetRunningEncounter() == kDemand);
	}
	SECTION("his price for a murder and two thefts: 1600")
	{
		w.ReportCrime("skyrim:murder", kWhiterun);
		w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));
		w.ReportCrime("skyrim:theft", kWhiterun, Theft(1, 100));
		REQUIRE(w.core.GetRunningEncounter() == kDemand);
		CHECK(CanRespond(w.core, kDemand, "collector:pay"));
		CHECK(w.core.GetParamFloat("collector:pay", "price") == 1600);
	}
	SECTION("once the player refused, he attacks when he sees them within two hours, not after")
	{
		w.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(w.core.GetRunningEncounter() == kDemand);
		REQUIRE(w.core.ChooseResponse(kDemand, "collector:refuse"));
		w.core.CancelEncounter(kDemand);
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter().empty());
		CHECK(w.core.IsEnforcerWanted(0xE1));

		SECTION("seen within two hours: he attacks")
		{
			collector.seesPlayer = true;
			w.Advance(1.0 / 24);
			CHECK(w.core.GetRunningEncounter() == kAttack);
			CHECK(w.Enforcer() == 0xE1);
		}
		SECTION("seen after three hours: nothing")
		{
			w.Advance(2.0 / 24);
			collector.seesPlayer = true;
			w.Advance(1.0 / 24);
			CHECK(w.core.GetRunningEncounter().empty());
		}
	}
	SECTION("paying pardons the hold: nothing is left to sentence, the demand ends, and he isn't wanted")
	{
		w.ReportCrime("skyrim:murder", kWhiterun);
		REQUIRE(w.core.ChooseResponse(kDemand, "collector:pay"));
		w.core.Pardon(kWhiterun, "");
		w.Advance(1.0 / 24);
		CHECK(w.core.GetRunningEncounter().empty());
		CHECK(!w.core.IsEnforcerWanted(0xE1));
	}
}
