// SPDX-License-Identifier: GPL-3.0-or-later
// The Vanilla law file with the Starter Pack's definitions: the original game's fines, jurisdictions, enforcement, responses and punishments.
#include "FakeGame.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace cnp;
using namespace cnp::test;

namespace
{
	// Crime factions that no jurisdiction of the Vanilla law names.
	constexpr FormID kOtherFaction = 0x000C0001;
	constexpr FormID kAnotherFaction = 0x000C0002;

	// The nine holds and Raven Rock, which have a jail.
	constexpr std::array kJails{ kWhiterun, kRift, kHaafingar, kEastmarch, kFalkreath, kPale, kHjaalmarch, kReach, kWinterhold, kRavenRock };
	// The jurisdictions with a faction: those, and the Orc strongholds.
	constexpr std::array kHolds{ kWhiterun, kRift, kHaafingar, kEastmarch, kFalkreath, kPale, kHjaalmarch, kReach, kWinterhold, kRavenRock, kOrcs };

	constexpr std::string_view kArrest = "guards:arrest";
	constexpr std::string_view kAttack = "guards:attack";
	constexpr std::string_view kGuild = "vanilla:guild_influence";

	bool Has(const std::vector<Id>& a_ids, std::string_view a_id)
	{
		return std::ranges::find(a_ids, Lower(a_id)) != a_ids.end();
	}

	// Whether a text names this, whatever its case.
	bool Names(std::string_view a_text, std::string_view a_name)
	{
		return Lower(a_text).find(Lower(a_name)) != std::string::npos;
	}

	Npc& NpcOf(World& a_world, FormID a_id)
	{
		const auto it = std::ranges::find(a_world.game.npcs, a_id, &Npc::id);
		REQUIRE(it != a_world.game.npcs.end());
		return *it;
	}

	// A guard of the hold, 0xA1, with a guard of another hold and a non-guard of the hold's crime faction nearer to the player.
	FormID HoldGuard(World& a_world, FormID a_hold)
	{
		a_world.game.AddGuard(0xB1, a_hold == kWhiterun ? kRift : kWhiterun, 100);
		a_world.game.npcs.push_back(Npc{ .id = 0xB2, .crimeFaction = a_hold, .factions = { a_hold }, .distance = 200 });
		a_world.game.AddGuard(0xA1, a_hold, 1000);
		return 0xA1;
	}

	// Sets the game time and updates.
	void At(World& a_world, double a_day)
	{
		a_world.game.now = a_day;
		a_world.core.Update();
	}

	// The running encounter goes on for a few minutes and is cancelled: no crime is then reported after the last arrest ended.
	void EndEncounter(World& a_world)
	{
		a_world.Advance(0.1 / 24);
		if (const auto running = a_world.core.GetRunningEncounter(); !running.empty()) {
			a_world.core.CancelEncounter(running);
		}
	}

	// Ends the running encounter; true if a guard begins guards:arrest again at once.
	bool ArrestsAgain(World& a_world)
	{
		EndEncounter(a_world);
		return a_world.core.GetRunningEncounter() == kArrest;
	}

	// A guard of Whiterun, 0xA1, near and seeing the player, begins guards:arrest for these crimes, reported in Whiterun.
	void ArrestFor(World& a_world, std::initializer_list<std::string_view> a_crimes)
	{
		a_world.game.AddGuard(0xA1, kWhiterun);
		for (const auto crime : a_crimes) {
			a_world.ReportCrime(crime, kWhiterun, crime == "skyrim:theft" ? Theft(1, 100) : Params{});
		}
		REQUIRE(a_world.core.GetRunningEncounter() == kArrest);
	}

	// The encounter that Whiterun's guard begins once the player is charged with this many murders there, and its enforcer. The guard
	// sees the player, is near and talks to the player, so every enforcement rule that applies has an NPC.
	std::pair<Id, FormID> AfterMurders(int a_murders)
	{
		World w;
		for (int i = 0; i < a_murders; ++i) {
			w.ReportCrime("skyrim:murder", kWhiterun);
		}
		NpcOf(w, HoldGuard(w, kWhiterun)).talking = true;
		w.core.Update();
		return { w.core.GetRunningEncounter(), w.Enforcer() };
	}

	// The fine's one conversion, to jail, with this amount (0: all of it).
	std::uint32_t ServeFine(World& a_world, std::uint32_t a_sentence, double a_amount = 0.0)
	{
		const auto conversions = a_world.core.GetConversions(a_sentence, "skyrim:fine");
		REQUIRE(conversions.size() == 1);
		return a_world.core.Convert(a_sentence, "skyrim:fine", conversions[0], a_amount);
	}

	std::string VanillaLawFile()
	{
		return Data(std::string(kVanillaLaw) + "/Laws/Vanilla.json");
	}

	// A new game with CnP's built-ins and these definitions installed, and, with a_testReporter, a test reporter's definitions of the six
	// crimes the engine reports (tests/data/VanillaTests).
	struct Installation
	{
		explicit Installation(Installed a_installed, bool a_testReporter = false) :
			core(game)
		{
			Problems problems;
			auto& definitions = core.GetDefinitions();
			if (a_installed.vanillaReports) {
				definitions.LoadDirectory(Data(std::string(kVanillaReports) + "/Definitions"), problems);
			}
			if (a_testReporter) {
				definitions.LoadDirectory(Data("tests/data/VanillaTests/Definitions"), problems);
			}
			if (a_installed.vanillaGuardScenes) {
				definitions.LoadDirectory(Data(std::string(kVanillaGuardScenes) + "/Definitions"), problems);
			}
			if (a_installed.examples) {
				definitions.LoadDirectory(Data("tests/data/Definitions"), problems);
			}
			CAPTURE(Describe(problems));
			REQUIRE(problems.empty());
			core.NewGame();
			REQUIRE(!core.Stopped());
		}

		// Imports the Vanilla law file into the empty law; the error, "" if it was taken.
		std::string Import() { return core.ImportLawFile(VanillaLawFile(), false); }

		FakeGame game;
		Core core;
	};

	// CnP's built-ins, Vanilla Reports' and Vanilla Guard Scenes' definitions.
	constexpr Installed kStarterPack{ .examples = false };

	// A save with the Vanilla law, from a game with the Starter Pack.
	Json VanillaSave()
	{
		Installation from(kStarterPack);
		REQUIRE(from.Import().empty());
		return from.core.Save();
	}
}

TEST_CASE("VAN-01: a theft's fine is half of count times unitValue, rounded down, and at least 1", "[vanilla]")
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

TEST_CASE("VAN-03: flat fines, violent or not; no escape statute in the Reach", "[vanilla]")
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

TEST_CASE("VAN-05: the holds, Raven Rock and the Orc strongholds each send their own guards; every other crime faction has no enforcement; "
		  "nothing is forgotten or shared; the presenter is guards:conversation",
	"[vanilla]")
{
	SECTION("each of the nine holds, Raven Rock and the Orc strongholds charges a murder there and sends its own guard")
	{
		for (const FormID hold : kHolds) {
			CAPTURE(hold);
			World w;
			const auto guard = HoldGuard(w, hold);
			w.ReportCrime("skyrim:murder", hold);
			CHECK(w.Charged(hold) == 1);
			CHECK(w.core.GetRunningEncounter() == kArrest);
			CHECK(w.Enforcer() == guard);
		}
	}
	SECTION("every other crime faction: charged by the jurisdiction without a faction, and nobody comes, not even its guards")
	{
		World w;
		w.game.AddGuard(0xC1, kOtherFaction, 100);
		w.game.AddGuard(0xC2, kAnotherFaction, 100);
		for (const FormID faction : { kOtherFaction, kAnotherFaction }) {
			CAPTURE(faction);
			w.ReportCrime("skyrim:murder", faction);
			CHECK(w.Charged(faction) == 1);
			CHECK(w.core.GetRunningEncounter().empty());
		}
	}
	SECTION("nothing is forgotten or shared: after 300 days, each knows its own crimes and no other's")
	{
		World w;
		std::vector<FormID> factions(kHolds.begin(), kHolds.end());
		factions.push_back(kOtherFaction);
		for (const FormID faction : factions) {
			w.ReportCrime("skyrim:theft", faction, Theft(1, 100));
			for (const auto crime : { "skyrim:pickpocket", "skyrim:trespass", "skyrim:assault", "skyrim:murder", "skyrim:werewolf", "skyrim:jail_escape" }) {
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
	SECTION("each names the presenter guards:conversation, with moveAfterPaying true, but false in the Orc strongholds")
	{
		World w;
		std::vector<FormID> factions(kHolds.begin(), kHolds.end());
		factions.push_back(kOtherFaction);
		for (const FormID faction : factions) {
			w.ReportCrime("skyrim:pickpocket", faction);
		}
		for (const FormID faction : factions) {
			CAPTURE(faction);
			REQUIRE(w.Custody(faction));
			CHECK(w.core.GetCustody() == "guards:conversation");
			CHECK(w.core.GetParamFloat("guards:conversation", "moveAfterPaying") == (faction == kOrcs ? 0 : 1));
		}
	}
}

TEST_CASE("VAN-06: rule 1 comes first by order, then rules 2, 3 and 4: the hold's guards who see the player attack for three murders, "
		  "and for about two hours after the player resisted",
	"[vanilla]")
{
	SECTION("three murders: the hold's guard who sees the player attacks, though rules 2, 3 and 4 apply as well")
	{
		const auto [encounter, enforcer] = AfterMurders(3);
		CHECK(encounter == kAttack);
		CHECK(enforcer == 0xA1);
	}
	SECTION("two murders: no attack; the guard arrests")
	{
		const auto [encounter, enforcer] = AfterMurders(2);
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
		w.game.AddGuard(0xA2, kWhiterun, 3000).talking = true;
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		CHECK(w.Enforcer() == 0xA1);
	}
	SECTION("after the player resisted and Vanilla Guard Scenes cancelled the arrest, a guard who sees the player attacks, for about two hours")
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

		At(w, resisted + 1.5 / 24);
		CHECK(w.core.GetRunningEncounter() == kAttack);
		At(w, resisted + 3.0 / 24);
		CHECK(w.core.GetRunningEncounter().empty());
	}
}

TEST_CASE("VAN-07: rule 2: the hold's guards who see the player arrest for a murder or a werewolf sighting, and for a day after an assault", "[vanilla]")
{
	// In each case the arrest is cancelled, so that rule 3, for crimes reported after the last arrest ended, doesn't apply to them; no guard
	// talks to the player (rule 4).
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
		At(w, reported + 23.0 / 24);
		CHECK(ArrestsAgain(w));
		At(w, reported + 25.0 / 24);
		CHECK(!ArrestsAgain(w));
	}
	SECTION("a theft alone: no")
	{
		w.Necklace();
		REQUIRE(w.core.GetRunningEncounter() == kArrest);
		CHECK(!ArrestsAgain(w));
	}
}

TEST_CASE("VAN-08: rule 3: the hold's guards within 4000 units arrest when a crime was reported after the last arrest ended", "[vanilla]")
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
		NpcOf(w, 0xA1).available = false;  // busy while the theft is reported and pardoned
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

TEST_CASE("VAN-26: rule 4: a hold guard the player talks to arrests while anything is charged or due, with no new report, "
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
		NpcOf(w, 0xA2).talking = true;
		CHECK(w.core.RequestEncounter(0xA2) == kArrest);
		CHECK(w.Enforcer() == 0xA2);
	}
	SECTION("with only a failed fine due: yes")
	{
		w.Necklace();
		REQUIRE(w.core.SubmitTo(0xA1));
		REQUIRE(w.core.AcceptSentence(w.core.GetSentence({})));
		REQUIRE(w.core.CurrentPunishment() == "skyrim:confiscation");
		w.Done();
		REQUIRE(w.core.CurrentPunishment() == "skyrim:fine");
		w.Done(false);
		REQUIRE(w.Charged(kWhiterun) == 0);
		EndEncounter(w);  // whatever came for the fine is cancelled
		NpcOf(w, 0xA2).talking = true;
		CHECK(w.core.RequestEncounter(0xA2) == kArrest);
		CHECK(w.Enforcer() == 0xA2);
	}
	SECTION("with nothing charged or due: no")
	{
		NpcOf(w, 0xA2).talking = true;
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

		At(w, chosen + 23.0 / 24);
		for (const FormID guard : { FormID{ 0xA1 }, FormID{ 0xA2 } }) {
			CAPTURE(guard);
			NpcOf(w, guard).talking = true;
			CHECK(w.core.RequestEncounter(guard).empty());
			NpcOf(w, guard).talking = false;
		}
		At(w, chosen + 1.0);
		NpcOf(w, 0xA2).talking = true;
		CHECK(w.core.RequestEncounter(0xA2) == kArrest);
	}
}

TEST_CASE("VAN-28: the Orc strongholds' guards follow the holds' rules: one who sees the player charged with a murder arrests", "[vanilla]")
{
	World w;
	w.game.AddGuard(0xD1, kOrcs);
	w.ReportCrime("skyrim:murder", kOrcs);
	CHECK(w.core.GetRunningEncounter() == kArrest);
	CHECK(w.Enforcer() == 0xD1);
}

TEST_CASE("VAN-10: the Thieves Guild's payoff is available in the five holds by their globals; it halves the fine and removes confiscation", "[vanilla]")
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

TEST_CASE("VAN-11: punishments are carried out in order: confiscation, then the fine, then jail", "[vanilla]")
{
	// Jail left due after a theft, and a pickpocketing's confiscation and fine, in one sentence.
	World w;
	w.Necklace();
	REQUIRE(w.core.AcceptSentence(ServeFine(w, w.Sentence(kWhiterun))));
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

TEST_CASE("VAN-29: every Vanilla statute imposes confiscation besides its fine", "[vanilla]")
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

TEST_CASE("VAN-12: the fine converts as a whole to jail where there is a jail; confiscation can't be converted", "[vanilla]")
{
	World w;
	const auto serves = [&](double a_gold, double a_days, double a_skillLoss) {
		REQUIRE(w.Fine(kWhiterun) == a_gold);
		const auto served = ServeFine(w, w.Sentence(kWhiterun));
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
		const auto served = ServeFine(w, w.Sentence(kWhiterun), 20);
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
		std::vector<FormID> factions(kHolds.begin(), kHolds.end());
		factions.push_back(kOtherFaction);
		for (const FormID faction : factions) {
			w.ReportCrime("skyrim:pickpocket", faction);
		}
		for (const FormID faction : factions) {
			CAPTURE(faction);
			const auto sentence = w.Sentence(faction);
			REQUIRE(Has(w.core.GetPunishments(sentence), "skyrim:fine"));
			const bool jail = std::ranges::find(kJails, faction) != kJails.end();
			CHECK(w.core.GetConversions(sentence, "skyrim:fine").empty() == !jail);
		}
	}
}

TEST_CASE("VAN-14: serving in Winterhold keeps the player's belongings; elsewhere not", "[vanilla]")
{
	World w;
	const auto keeps = [&](FormID a_hold) {
		w.ReportCrime("skyrim:assault", a_hold);
		return w.core.GetSentenceValue(ServeFine(w, w.Sentence(a_hold)), "skyrim:jail", "keepBelongings");
	};
	SECTION("Winterhold: keepBelongings 1")
	{
		CHECK(keeps(kWinterhold) == 1);
	}
	SECTION("the other holds and Raven Rock: 0")
	{
		for (const FormID hold : kJails) {
			if (hold != kWinterhold) {
				CAPTURE(hold);
				CHECK(keeps(hold) == 0);
			}
		}
	}
}

TEST_CASE("VAN-15: guards:resist and guards:influence can always be used", "[vanilla]")
{
	World w;
	SECTION("for a theft")
	{
		ArrestFor(w, { "skyrim:theft" });
		CHECK(CanRespond(w.core, kArrest, "guards:resist"));
		CHECK(CanRespond(w.core, kArrest, "guards:influence"));
	}
	SECTION("for a murder")
	{
		ArrestFor(w, { "skyrim:murder" });
		CHECK(CanRespond(w.core, kArrest, "guards:resist"));
		CHECK(CanRespond(w.core, kArrest, "guards:influence"));
	}
}

TEST_CASE("VAN-16: guards:bribe needs a Thieves Guild member or the Bribery perk, no murder and no trespassing now; its price is 100 per open incident", "[vanilla]")
{
	World w;
	const auto guildMember = [&] { w.game.has.insert({ kPlayer, "faction", kThievesGuild }); };
	const auto bribery = [&] { w.game.has.insert({ kPlayer, "perk", kBribery }); };
	SECTION("a guild member with an assault: yes")
	{
		guildMember();
		ArrestFor(w, { "skyrim:assault" });
		CHECK(CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("the Bribery perk with a theft: yes")
	{
		bribery();
		ArrestFor(w, { "skyrim:theft" });
		CHECK(CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("a guild member with a murder: no")
	{
		guildMember();
		ArrestFor(w, { "skyrim:murder" });
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("the Bribery perk with a murder: no")
	{
		bribery();
		ArrestFor(w, { "skyrim:murder" });
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("neither: no")
	{
		ArrestFor(w, { "skyrim:theft" });
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("a guild member trespassing now: no")
	{
		guildMember();
		ArrestFor(w, { "skyrim:theft" });
		w.game.trespassing = true;
		CHECK(!CanRespond(w.core, kArrest, "guards:bribe"));
	}
	SECTION("its price with two open incidents: 200")
	{
		bribery();
		ArrestFor(w, { "skyrim:theft", "skyrim:theft" });
		CHECK(w.core.GetParamFloat("guards:bribe", "price") == 200);
	}
}

TEST_CASE("VAN-17: guards:persuade needs Speech 75 or an Amulet of Articulation worn", "[vanilla]")
{
	World w;
	ArrestFor(w, { "skyrim:theft" });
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

TEST_CASE("VAN-19: guards:never_mind only for thefts, pickpocketing and trespassing", "[vanilla]")
{
	World w;
	SECTION("a theft and a trespass: yes")
	{
		ArrestFor(w, { "skyrim:theft", "skyrim:trespass" });
		CHECK(CanRespond(w.core, kArrest, "guards:never_mind"));
	}
	SECTION("with an assault as well: no")
	{
		ArrestFor(w, { "skyrim:theft", "skyrim:trespass", "skyrim:assault" });
		CHECK(!CanRespond(w.core, kArrest, "guards:never_mind"));
	}
	SECTION("with a werewolf sighting as well: no")
	{
		ArrestFor(w, { "skyrim:theft", "skyrim:trespass", "skyrim:werewolf" });
		CHECK(!CanRespond(w.core, kArrest, "guards:never_mind"));
	}
}

TEST_CASE("VAN-27: in the Orc strongholds only guards:resist can be used", "[vanilla]")
{
	// A guild member with the Bribery perk and Speech 100, charged only with a trespass there.
	World w;
	w.game.has.insert({ kPlayer, "faction", kThievesGuild });
	w.game.has.insert({ kPlayer, "perk", kBribery });
	w.game.actorValues[{ kPlayer, "speechcraft" }] = 100;
	w.game.AddGuard(0xD1, kOrcs);
	w.ReportCrime("skyrim:trespass", kOrcs);
	REQUIRE(w.core.GetRunningEncounter() == kArrest);
	CHECK(w.core.GetResponses(kArrest) == std::vector<Id>{ "guards:resist" });
}

TEST_CASE("VAN-31: the Vanilla law file needs the six crimes' definitions, from any reporter, and Vanilla Guard Scenes'", "[vanilla]")
{
	constexpr std::array<std::string_view, 6> kSixCrimes{ "skyrim:theft", "skyrim:pickpocket", "skyrim:trespass", "skyrim:assault", "skyrim:murder",
		"skyrim:werewolf" };
	constexpr std::array<std::string_view, 9> kGuardScenes{ "guards:arrest", "guards:attack", "guards:conversation", "guards:resist", "guards:bribe",
		"guards:persuade", "guards:influence", "guards:never_mind", "moveAfterPaying" };

	SECTION("with Vanilla Reports' definitions: it imports into the empty law, and a save with it loads")
	{
		Installation game(kStarterPack);
		CHECK(game.Import() == "");
		Installation loading(kStarterPack);
		Problems problems;
		CHECK(loading.core.Load(game.core.Save(), problems));
		CHECK(!loading.core.Stopped());
	}
	SECTION("with a test reporter's definitions of the six crimes: it imports, and a save with it loads")
	{
		const Installed reporter{ .vanillaReports = false, .examples = false };
		Installation game(reporter, true);
		CHECK(game.Import() == "");
		Installation loading(reporter, true);
		Problems problems;
		CHECK(loading.core.Load(game.core.Save(), problems));
		CHECK(!loading.core.Stopped());
	}
	SECTION("without the six crimes' definitions: refused, and a save with it stops CnP; the errors name the six, not skyrim:jail_escape")
	{
		Installation game(Installed{ .vanillaReports = false, .examples = false });
		const auto error = game.Import();
		CHECK(!error.empty());
		Problems problems;
		CHECK(!game.core.Load(VanillaSave(), problems));
		CHECK(game.core.Stopped());
		for (const auto& text : { error, Describe(game.core.Errors()) }) {
			CAPTURE(text);
			for (const auto crime : kSixCrimes) {
				CHECK(Names(text, crime));
			}
			CHECK(!Names(text, "skyrim:jail_escape"));
		}
	}
	SECTION("without Vanilla Guard Scenes' definitions: refused, and a save with it stops CnP; the errors name its encounters, presenter, "
			"responses and moveAfterPaying")
	{
		Installation game(Installed{ .vanillaGuardScenes = false, .examples = false });
		const auto error = game.Import();
		CHECK(!error.empty());
		Problems problems;
		CHECK(!game.core.Load(VanillaSave(), problems));
		CHECK(game.core.Stopped());
		for (const auto& text : { error, Describe(game.core.Errors()) }) {
			CAPTURE(text);
			for (const auto name : kGuardScenes) {
				CHECK(Names(text, name));
			}
		}
	}
}
